// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "facts.hpp"

#include <llvm/ADT/ArrayRef.h>
#include <llvm/IR/CycleInfo.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>

namespace llvm
{
    class GlobalVariable;
    class Function;
    class Argument;
    class DataLayout;
    class Instruction;
    class Value;
    class Module;
    class AAResults;
    class BasicBlock;
    class DominatorTree;
    class BranchInst;
    class Constant;
    class CallBase;
} // namespace llvm

namespace ctrace::concurrency::internal::analysis
{
    struct ResolvedSourceLocations
    {
        SourceLocation loweredLocation;
        SourceLocation userLocation;
    };

    /// Global identifiers the program defines somewhere, or null when the analysis sees a
    /// single unit. A unit alone cannot tell an `extern` backed by real storage from an
    /// unresolved symbol, so it drops both; a whole-project run knows the difference.
    using ProgramDefinedGlobals = std::unordered_set<std::string>;

    /// True when a global is storage threads can share, whether or not this unit defines it:
    /// not constant, not thread-local, and not a synchronization object the runtime owns.
    [[nodiscard]] bool canBeSharedState(const llvm::GlobalVariable& global);

    [[nodiscard]] bool shouldTrackSharedGlobal(const llvm::GlobalVariable& global,
                                               const ProgramDefinedGlobals* programDefined);

    struct FunctionBinding
    {
        const llvm::Function* function = nullptr;
        std::optional<unsigned> argumentIndex;
    };

    struct AliasResolvedGlobal
    {
        std::string symbol;
        /// The global the access was attributed to, so callers can weigh how much the answer is
        /// a resolution and how much it is a guess.
        const llvm::GlobalVariable* global = nullptr;
        AliasProvenance aliasProvenance = AliasProvenance::Direct;
    };

    /// True when `pointerOperand` designates a synchronization primitive (a POSIX mutex/rwlock/
    /// condition variable, or their C++ standard library counterparts) rather than user data.
    /// Such objects are mutated by the runtime under its own synchronization, so treating them as
    /// shared data reports the synchronization itself as a race.
    [[nodiscard]] bool designatesSynchronizationPrimitive(const llvm::Value& pointerOperand);

    /// True when `pointerOperand` designates a lock type that may legally be reacquired by the
    /// thread already holding it (`std::recursive_mutex`, `std::recursive_timed_mutex`).
    [[nodiscard]] bool designatesRecursiveLockType(const llvm::Value& pointerOperand);

    /// Directory of the translation unit's own source, from its first compile unit. Used to tell
    /// code the user wrote from code a standard library header brought in.
    [[nodiscard]] std::optional<std::filesystem::path>
    primarySourceRoot(const llvm::Module& module);
    [[nodiscard]] bool isLikelyUserLocation(const SourceLocation& location,
                                            const std::optional<std::filesystem::path>& sourceRoot);

    [[nodiscard]] const llvm::GlobalVariable* resolveBaseGlobal(const llvm::Value& value);
    /// The global, or the parameter, a pointer is based on, following copies through local
    /// variables; null for anything else. A parameter stands for whatever object its caller passes.
    [[nodiscard]] const llvm::Value* resolveBaseObject(const llvm::Value& value);
    [[nodiscard]] std::optional<std::string> canonicalGlobalId(const llvm::Value& value);
    /// Canonical identity of a lock object, field-sensitive so that two mutexes stored in the same
    /// global aggregate are not conflated. Without a data layout the offset cannot be folded and
    /// every member of an aggregate shares the base identity, as before.
    [[nodiscard]] std::optional<std::string> canonicalLockId(const llvm::Value& value,
                                                             const llvm::DataLayout* layout);
    [[nodiscard]] std::optional<std::string> canonicalStorageGroupId(const llvm::Value& value);

    /// The module-level global a handle group id designates, or null when the id names a stack
    /// slot or a parameter. Only a global can be the same object in two translation units.
    [[nodiscard]] const llvm::GlobalVariable*
    globalOfStorageGroupId(const llvm::Module& module, std::string_view handleGroupId);

    /// Identity of a lock a function receives as a parameter, as seen from inside that function.
    /// It stands for whatever the caller passed, and is only meaningful while summarising the
    /// callee: every consumer sees it substituted by the caller's own lock.
    [[nodiscard]] std::optional<std::string> parameterLockId(const llvm::Value& value);

    /// Identity of a lock that is, or is a field of, the object a parameter points at, as seen
    /// from inside the function: the parameter's placeholder and the field's offset. Like
    /// `parameterLockId`, it only means something once a call site substitutes what it passes.
    [[nodiscard]] std::optional<std::string> parameterFieldLockId(const llvm::Value& value,
                                                                  const llvm::DataLayout* layout);

    /// Where a parameter lock id points: the parameter, and the place in the object it passes.
    struct ParameterLockPlace
    {
        unsigned argumentIndex = 0;
        MemoryRegion place;
    };

    /// Reads back a parameter lock id; nothing for any other lock id.
    [[nodiscard]] std::optional<ParameterLockPlace> parameterLockPlace(std::string_view lockId);

    /// The id of the lock at `place` within `object`: the object's name and the combined offset
    /// for a named object, the caller's own parameter placeholder for one it received itself.
    [[nodiscard]] std::string lockIdAt(const RootBinding& object, const MemoryRegion& place);

    /// Reads back the object a lock id names and the place in it. Every lock id is its object's
    /// name followed by the suffix of that place, so `lockIdAt(lockIdRoot(id), {})` is `id`.
    [[nodiscard]] RootBinding lockIdRoot(std::string_view lockId);

    /// Identity of an access made through a pointer the program holds in a named slot, when
    /// that slot is one the spawn sites identified as shared.
    ///
    /// The thread that hands an object over usually keeps using it, and its own accesses reach
    /// the object by loading the same variable the spawn read. Following that load to the
    /// allocation gives nothing nameable; stopping at the slot gives the identity both sides
    /// already agree on.
    [[nodiscard]] std::optional<RootBinding>
    resolveSharedObjectRoot(const llvm::Value& value, const llvm::DataLayout* layout,
                            std::uint64_t byteSize,
                            const std::unordered_set<std::string>& sharedObjectIds);

    /// The local variable a pointer leads into, named after its storage, with where the pointer
    /// points in it and what it designates. Whether that local is anything more than a local is
    /// for the caller to decide.
    [[nodiscard]] std::optional<RootBinding> resolveLocalStorageRoot(const llvm::Value& value,
                                                                     const llvm::DataLayout* layout,
                                                                     std::uint64_t byteSize);

    /// Identity of an access to a local object the spawn sites handed to a thread, under the
    /// same name the thread's own accesses to it receive. Any other local is left out.
    [[nodiscard]] std::optional<RootBinding>
    resolveLocalObjectRoot(const llvm::Value& value, const llvm::DataLayout* layout,
                           std::uint64_t byteSize,
                           const std::unordered_set<std::string>& localObjectIds);

    /// Identity of a lock that is a field of a local object handed to a thread.
    [[nodiscard]] std::optional<std::string>
    localObjectLockId(const llvm::Value& value, const llvm::DataLayout* layout,
                      const std::unordered_set<std::string>& localObjectIds);

    /// Identity of a lock that is a field of the object a parameter points at.
    ///
    /// A thread-safe class keeps its mutex beside the data it guards, so once the object has an
    /// identity the lock has one too: the same base, plus the offset of the field. Without this
    /// the data would be identifiable and the lock protecting it would not, which reports every
    /// correctly guarded access as a race.
    [[nodiscard]] std::optional<std::string> objectFieldLockId(const llvm::Value& value,
                                                               const llvm::DataLayout* layout,
                                                               unsigned argumentIndex,
                                                               const RootBinding& object);
    /// A pointer into the element of an array that one variable index picks, every other
    /// indexing step being constant: `&base[c][index].field`.
    struct VariablyIndexedPointer
    {
        /// The object indexed, before any indexing step.
        const llvm::Value* base = nullptr;
        /// The variable index, without the integer extension the lowering adds.
        const llvm::Value* index = nullptr;
        /// Where element zero starts in `base`, and the distance between two elements.
        std::int64_t elementStart = 0;
        std::uint64_t elementSize = 0;
        /// Where the pointer sits inside its element.
        std::int64_t position = 0;
    };

    /// Reads a pointer as a chain of indexing steps with exactly one variable index; nothing for
    /// any other pointer. Only casts and indexing steps are followed: a pointer read back from
    /// memory may have been computed in an earlier iteration, with another index.
    [[nodiscard]] std::optional<VariablyIndexedPointer>
    variablyIndexedPointer(const llvm::Value& pointer, const llvm::DataLayout& layout);

    /// Resolves the tracked root of a pointer: where in it the pointer points, with `byteSize` as
    /// the extent (zero when unknown), and the object the pointer designates. When an integer
    /// parameter of the function picks the place, that is recorded as its `index`.
    [[nodiscard]] std::optional<RootBinding>
    resolveTrackedRoot(const llvm::Value& value, const llvm::DataLayout* layout,
                       std::uint64_t byteSize,
                       const ProgramDefinedGlobals* programDefined = nullptr);

    /// Strips casts and aliases while leaving indexing steps in place.
    ///
    /// `stripPointerCastsAndAliases` also removes a GEP whose indices are all zero, because it
    /// computes the same address. It does not describe the same thing: the first field of an
    /// aggregate sits at offset zero, so that GEP is where its type and offset appear.
    [[nodiscard]] const llvm::Value* stripCastsKeepingIndexing(const llvm::Value* value);

    /// Where a pointer handed to a synchronization call points into the object a parameter of its
    /// function designates.
    struct SynchronizationPlace
    {
        unsigned argumentIndex = 0;
        /// Where the pointer points, with an unknown extent.
        MemoryRegion region;
        /// The object the pointer designates there.
        MemoryRegion designated;
        /// Whether the designated object's type names a synchronization primitive, which makes
        /// its size in the data layout the size of the primitive a call changes there.
        bool designatesPrimitive = false;
        /// Whether the pointer is the parameter's own value: no indexing step names an object,
        /// and it points where the parameter does.
        bool isParameterItself = false;
    };

    /// Resolves a pointer as `resolveTrackedRoot` does, through synchronization primitives as
    /// well, which that refuses: an access there is the runtime's, not data, yet a synchronization
    /// call is handed exactly such a pointer. Nothing unless the access path ends at a parameter.
    [[nodiscard]] std::optional<SynchronizationPlace>
    resolveSynchronizationPlace(const llvm::Value& pointer, const llvm::DataLayout& layout);

    /// The object a pointer designates, as `RootBinding::designated` is, wherever its access path
    /// ends: how far from the pointer it starts, zero or less, and its bytes. Nothing when no
    /// indexing step names it.
    struct DesignatedObject
    {
        std::int64_t begin = 0;
        std::uint64_t bytes = 0;
    };
    [[nodiscard]] std::optional<DesignatedObject> designatedObject(const llvm::Value& pointer,
                                                                   const llvm::DataLayout& layout);

    /// The part of an object `call` reaches around the pointer it takes as `operand`, when it keeps
    /// to what it is handed, as the C++ library does: what the type of a reference gives or, for a
    /// pointer, what an indexing step names.
    [[nodiscard]] std::optional<DesignatedObject>
    partHanded(const llvm::CallBase& call, unsigned operand, const llvm::DataLayout& layout);

    /// An integer as the enclosing function receives or fixes it: a non-negative constant, or
    /// one of its integer parameters, including through the local variable unoptimized code keeps
    /// it in and a sign or zero extension. Anything the function computes from it is left unknown.
    [[nodiscard]] std::optional<LinearIndex> resolveLinearIndex(const llvm::Value& value);
    /// An integer parameter of the enclosing function an integer is computed from, through local
    /// variables, conversions and arithmetic; empty when it comes from none.
    [[nodiscard]] std::optional<unsigned> integerSourceParameter(const llvm::Value& value);
    /// `outer` with its parameter replaced by `inner`; empty when the arithmetic overflows.
    /// Widened as soon as either is.
    [[nodiscard]] std::optional<LinearIndex> substituteLinearIndex(const LinearIndex& outer,
                                                                   const LinearIndex& inner);
    [[nodiscard]] std::optional<AliasResolvedGlobal>
    resolveAliasGlobal(const llvm::Instruction& accessInstruction, llvm::AAResults& aaResults,
                       const std::vector<const llvm::GlobalVariable*>& candidateGlobals,
                       const ProgramDefinedGlobals* programDefined = nullptr);
    [[nodiscard]] std::optional<FunctionBinding> resolveFunctionBinding(const llvm::Value& value);
    [[nodiscard]] const llvm::Function* resolveFunctionValue(const llvm::Value& value);
    [[nodiscard]] std::string functionId(const llvm::Function& function);
    [[nodiscard]] std::string functionDisplayName(const llvm::Function& function);

    /// A function's name read from its mangled one: the scope it is declared in and its own name,
    /// without template arguments, return type or libc++'s ABI tags.
    struct DemangledName
    {
        std::string context;
        std::string base;
        /// The function constructs an object of its class, handed as its first parameter.
        bool constructor = false;
        /// The types of its parameters, but the object of a member function.
        std::vector<std::string> parameters;
    };

    /// `mangled` as a demangler reads it. Clang names some packs of types as none knows: those it
    /// has replaced, and those of an alias. The assignment of a `std::tuple` of libc++ names the
    /// first, and the constructor of its constant iterators the second.
    [[nodiscard]] std::string readableName(std::string_view mangled);
    /// Nothing when `mangled` names no function.
    [[nodiscard]] std::optional<DemangledName> demangleFunction(std::string_view mangled);
    /// The parts of `text`, a list the bracket before it opens, between its commas and up to the
    /// bracket that closes it.
    [[nodiscard]] std::vector<std::string> splitList(std::string_view text);
    [[nodiscard]] ResolvedSourceLocations
    resolveSourceLocations(const llvm::Instruction& instruction);
    [[nodiscard]] SourceLocation makeSourceLocation(const llvm::Instruction& instruction);

    /// The runs a block makes at most in one run of its function, and the tests of the cycles
    /// repeating it, each with its cycle: once the block has made all its runs, none of those
    /// tests stays in its cycle any more.
    struct BlockRuns
    {
        unsigned runs = 1;
        /// None when no cycle passes through the block.
        std::vector<std::pair<const llvm::BasicBlock*, const llvm::Cycle*>> tests;
    };

    /// An operand of an `invariantCondition`: a value, and the conversions it goes through, the
    /// last one first, each with its opcode and the type it gives; a load of another type than the
    /// one stored reads the value's bytes, and counts as one. A conversion may change the value:
    /// operands hold the same one when they are equal, conversions included.
    struct InvariantOperand
    {
        const llvm::Value* value = nullptr;
        std::vector<std::pair<unsigned, llvm::Type*>> conversions;

        bool operator==(const InvariantOperand&) const = default;
        friend bool operator<(const InvariantOperand& lhs, const InvariantOperand& rhs)
        {
            return std::tie(lhs.value, lhs.conversions) < std::tie(rhs.value, rhs.conversions);
        }
    };

    /// The predicate and operands of a branch's condition, as `invariantCondition` keys it.
    using InvariantCondition = std::tuple<unsigned, InvariantOperand, InvariantOperand>;

    /// A branch condition every evaluation of which in one call of the function gives the
    /// same value: a comparison of invariant operands, or an invariant value tested as it is,
    /// such as a `bool` kept in a local. An operand is invariant when it is a constant, a
    /// parameter, or an instruction outside every cycle, `goto`-built ones included, read
    /// back through -O0 spills, or a conversion of one: a local slot stored once, by a store
    /// dominating the load, reads back what was stored. Conditions of equal keys hold the same
    /// value throughout a call; two that always agree may get different ones. Where the function
    /// calls one that returns twice, as `setjmp` does, all this holds between two returns of it
    /// only: coming back there runs what lies past it again, on no edge.
    [[nodiscard]] std::optional<InvariantCondition>
    invariantCondition(const llvm::BranchInst& branch, const llvm::DominatorTree& dominators,
                       const llvm::CycleInfo& cycles);

    /// The constant `value`, in the function `call` runs, stands for in that call, when what
    /// the call passes alone decides it: a constant, a parameter the call gives a constant of its
    /// type, unless `byval` makes it the address of a copy, a local slot stored once, by a store
    /// dominating the load, read back whole, and the casts and comparisons of those, folded as the
    /// program computes them. Null otherwise, and for an undefined value, which each use may see
    /// differently. No parameter is decided when `call` is null, for a run whose call is not known.
    [[nodiscard]] const llvm::Constant* constantInCall(const llvm::Value& value,
                                                       const llvm::CallBase* call,
                                                       const llvm::DominatorTree& dominators,
                                                       const llvm::DataLayout& layout,
                                                       unsigned depth = 0);

    /// `BlockRuns` of `block`: one run when no cycle, `goto`-built ones included, passes through
    /// it. In a cycle, a loop or one of several entries, the stays of a test every cycle through
    /// the block passes, the block making one run more when an entry reaches it before that test.
    /// As -O0 lowers a counted loop, the test leaves on a comparison of a local counter, which it
    /// reads or raises itself, with a value the run fixes; the counter is stored constants outside
    /// the cycle, one of them in a block dominating its entries, and in one block of the cycle its
    /// sum with a positive constant, read in that block, integer conversions standing anywhere
    /// between; nothing else writes it nor takes its address. A way out early takes runs away, none
    /// adds one. A cycle nested in another counts its enterings and the stores of its counter's
    /// constants by the runs of the blocks making them. Nothing otherwise, or past a few dozen
    /// stays, or in a function calling one that returns twice, as `setjmp` does: coming back there
    /// is on no edge, and the one run of a block in no cycle is that between two such returns.
    ///
    /// A branch on an `invariantCondition` goes one way throughout a run. When `calls` lists every
    /// call that may run the function, a null one for a run whose values none tells, a run takes
    /// the values of one of them, and a branch whose condition `constantInCall` decides goes that
    /// way; any other invariant condition holds throughout the run or not, or, past a few of them,
    /// may hold at one branch and not at the next. The most runs over all those runs, each counted
    /// on the ways it may take; the tests are those every run making that many ends.
    [[nodiscard]] std::optional<BlockRuns>
    blockRuns(const llvm::BasicBlock& block, const llvm::CycleInfo& cycles,
              const llvm::DominatorTree& dominators,
              llvm::ArrayRef<const llvm::CallBase*> calls = {});
} // namespace ctrace::concurrency::internal::analysis
