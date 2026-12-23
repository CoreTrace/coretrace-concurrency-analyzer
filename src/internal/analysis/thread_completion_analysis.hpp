// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "concurrency_symbol_classifier.hpp"

#include <llvm/ADT/STLFunctionalExtras.h>

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace llvm
{
    class AllocaInst;
    class BasicBlock;
    class CallBase;
    class DataLayout;
    class DominatorTree;
    class Function;
    class GlobalVariable;
    class Instruction;
    class Loop;
    class LoopInfo;
    class Module;
    class StoreInst;
    class Use;
    class Value;
} // namespace llvm

namespace ctrace::concurrency::internal::analysis
{
    class ConcurrencySymbolClassifier;
    class LlvmFunctionAnalysisProvider;
    class ParameterFootprints;
    class ProgramSymbolIndex;
    struct GlobalAddressKeeping;

    /// Where a join has certainly waited for its thread: after a `std::thread::join`, which
    /// throws otherwise, and after a `pthread_join` whose result is unused; on the branch taken
    /// when its result, compared with zero, reads as success. The result may first be kept in a
    /// local. A result used any other way gives no such place, and the join then ends nothing.
    struct JoinSuccess
    {
        const llvm::Instruction* after = nullptr;
        const llvm::BasicBlock* branch = nullptr;
        const llvm::BasicBlock* successor = nullptr;

        /// Dominance, not reachability: the failure branch may rejoin the success one, and an
        /// invoked join has returned only past its normal edge.
        [[nodiscard]] bool covers(const llvm::Instruction& point,
                                  const llvm::DominatorTree& dominators) const;
    };

    /// Where `join` has certainly waited, if anywhere. A call returning the status of a join it
    /// makes is read as that join, with `PThreadJoin` as its kind.
    [[nodiscard]] std::optional<JoinSuccess> joinSuccessOf(const llvm::CallBase& join,
                                                           CallKind kind);

    /// Whether anything that may run before `at` in its function may write memory other than
    /// the function's own locals: `at` included when a cycle brings it back. A pointer read out
    /// of a parameter's object where this is false is the one the caller left there.
    [[nodiscard]] bool mayWriteOutsideLocalsBefore(const llvm::Instruction& at);

    /// The offset into `object`, a local of the function `read` is in or a static global, of
    /// the object's own address `read` finds `slot` bytes into it, `size` bytes long, when every
    /// write of those bytes that may come before `read` keeps that address there (#241).
    /// Nothing when a write, a copy or a call that may change them goes unjudged. A static
    /// global's bytes follow the order of a run only in the entry `globals` tells runs once.
    [[nodiscard]] std::optional<std::int64_t>
    ownAddressRead(const llvm::Value& object, std::int64_t slot, std::uint64_t size,
                   const llvm::Instruction& read, ParameterFootprints& footprints,
                   const GlobalAddressKeeping* globals = nullptr);

    /// What `read` may find in the same bytes, as `ownAddressRead` judges them (#241):
    /// `ownOffset` when they hold the object's own address; `settled` when every write of them
    /// leaves a known pointer there, one comes ahead of `read` on every path and none may follow
    /// it, so that every later read finds what `read` does: those pointers, each an object and
    /// an offset into it, a null pointer left out. A static global's bytes in a function running
    /// one run at a time, as `GlobalAddressKeeping` tells, are settled the same way without a
    /// write ahead of `read`, the initializer's pointer counted among those it may find, and
    /// every later read of the run finds what `read` does. Neither when a write goes unjudged.
    struct FieldRead
    {
        std::optional<std::int64_t> ownOffset;
        std::optional<std::vector<std::pair<const llvm::Value*, std::int64_t>>> settled;
    };
    [[nodiscard]] FieldRead fieldRead(const llvm::Value& object, std::int64_t slot,
                                      std::uint64_t size, const llvm::Instruction& read,
                                      ParameterFootprints& footprints,
                                      const GlobalAddressKeeping* globals = nullptr);

    /// The pointer one store left in the `size` bytes `offset` bytes into `object`, a local of
    /// the function making `call`, when `call` hands the local on. The local's address goes
    /// nowhere but into its own bytes, never read back here, to `call`, and to calls that write
    /// none of those bytes, themselves or through the thread they start, at any time: a
    /// creation filling a handle elsewhere in the local or reading its attributes, a thread or a
    /// function this unit holds the code of, whose footprint writes none of them, keeps no
    /// address and hands the local on to nothing. No instruction unseen here, in this thread or
    /// another, can then write those bytes before the call. The store covers them exactly, comes
    /// ahead of `call` on every path, and no other write to them can follow it before the call,
    /// which a cycle would bring back. Null otherwise.
    [[nodiscard]] const llvm::Value*
    storedBefore(const llvm::AllocaInst& object, std::int64_t offset, std::uint64_t size,
                 const llvm::CallBase& call, const llvm::DataLayout& layout,
                 const llvm::DominatorTree& dominators, ParameterFootprints& footprints);

    /// The pthread_create that left the thread of the handle of `size` bytes `offset` bytes into
    /// `object` before `call`, on the same terms as `storedBefore`: the creation fills those bytes
    /// exactly, ahead of the call on every path, and nothing else can write them before it, the
    /// thread it starts included. Null otherwise.
    [[nodiscard]] const llvm::CallBase*
    creationBefore(const llvm::AllocaInst& object, std::int64_t offset, std::uint64_t size,
                   const llvm::CallBase& call, const llvm::DataLayout& layout,
                   const llvm::DominatorTree& dominators, ParameterFootprints& footprints);

    /// A pthread_join made before an instruction, of the handle of `size` bytes read `offset`
    /// bytes into what the parameter `parameter` designates.
    struct JoinBefore
    {
        unsigned parameter = 0;
        std::int64_t offset = 0;
        std::uint64_t size = 0;
    };

    /// The joins that may run before `at` in its function, `at` included when a cycle brings it
    /// back, when they are all that may write memory other than the function's own locals there:
    /// each a pthread_join, its result discarded, of a handle read at a constant offset into what
    /// a parameter designates. Nothing when anything else may write that memory. A join brings in
    /// what the threads it may end wrote, which only the calls of the function can tell.
    [[nodiscard]] std::optional<std::vector<JoinBefore>>
    joinsBefore(const llvm::Instruction& at, const ConcurrencySymbolClassifier& classifier,
                const llvm::DataLayout& layout);

    /// Bytes written: `bytes` of them, or any when not given, from `offset` on, and again `times`
    /// times in all, `every` bytes apart.
    struct WrittenBytes
    {
        std::int64_t offset = 0;
        std::optional<std::uint64_t> bytes;
        std::uint64_t every = 0;
        std::uint64_t times = 1;
    };

    /// Where a pointer may lie: `offset` bytes past `base`, or in the `array` bytes from there. In
    /// each `element` of that array, when its size is known, it lies `within` bytes from the start,
    /// or in the `span` bytes from there when an index picks a place in the element too.
    struct PointedPlace
    {
        /// The array is the one `base` itself points into, whose bounds nothing here tells.
        static constexpr std::uint64_t kUnbounded = ~std::uint64_t{0};
        const llvm::Value* base = nullptr;
        std::int64_t offset = 0;
        std::uint64_t array = 0;
        std::uint64_t element = 0;
        std::int64_t within = 0;
        std::uint64_t span = 0;

        /// What a write of `bytes` through the pointer may write, past `base`.
        [[nodiscard]] WrittenBytes written(std::optional<std::uint64_t> bytes) const;
    };

    /// Every place `pointer`, through which an object of `width` bytes is reached when that is
    /// known, may lie at: one for each side of the choices it comes from and each value stored in the
    /// local variables it goes through. A variable index, or a variable moved along, keeps to the
    /// array it starts in, as the language requires, unless what is reached is larger than that
    /// array. Nothing when a side is no pointer, or goes from an element back to what holds it.
    [[nodiscard]] std::optional<std::vector<PointedPlace>>
    placesPointed(const llvm::Value& pointer, std::uint64_t width, const llvm::DataLayout& layout);

    /// Whether `function`, which this unit does not define, is the C library's fill or copy of
    /// bytes, checked or not: it writes where its first parameter points while it runs, as many
    /// bytes as `kFilledLengthOperand` gives, and keeps none of the pointers it is handed.
    [[nodiscard]] bool fillsBytesOnly(const llvm::Function& function);
    constexpr unsigned kFilledLengthOperand = 2;

    /// The value the pointer `address` is a constant number of bytes past, and that number,
    /// `extra` added: through the locals unoptimized code keeps a pointer in, as
    /// `invariantValue` follows them, and the offsets, in bounds or constant from a global, the
    /// data layout computes exactly. Any step LLVM cannot compute stops there, so the value found is the
    /// pointer that step produces; a sum that overflows, or locals forwarding a pointer around
    /// a cycle, give nothing.
    [[nodiscard]] std::optional<std::pair<const llvm::Value*, std::int64_t>>
    constantOffsetFrom(const llvm::Value& address, std::int64_t extra,
                       const llvm::DataLayout& layout);

    /// Whether every return of the function holding `call` hands back what `call` returns: directly,
    /// or read back from a local only it is stored into. Other reads of the result, logging it for
    /// instance, return nothing else. A value computed from it, such as a comparison, is not it.
    [[nodiscard]] bool returnsResultOf(const llvm::Instruction& call);

    /// A proof that every thread a spawn starts is joined on every path to a normal return. Two
    /// questions read it. Whether the program joined each thread: the entry says so, even for a
    /// join that fails, since the join was made. Whether each thread has certainly ended: only
    /// `ended` says so. Absence means unknown, never completion. IR remains immutable.
    /// A join loop that, in every round, waits for the thread its spawn loop started in the
    /// round where the spawn loop's counter had the value the join loop's counter has: each loop
    /// reads its slot at its own counter, in the same array, at the same place and spacing.
    struct RoundJoin
    {
        const llvm::Loop* loop = nullptr;
        /// Where a round's join has certainly waited: past it, that round's thread has ended.
        JoinSuccess success;
    };

    struct ThreadCompletion
    {
        /// Where every thread the spawn starts has certainly ended, on every path to a normal
        /// return. Absent when the result of a join leaves its success unproven there.
        std::optional<JoinSuccess> ended;
        /// Set along with `ended` when the join loop proving it joins each round's thread.
        std::optional<RoundJoin> roundJoin;
        /// The call a proof pairing the spawn with one join rests on: that join, written in place,
        /// or the call to the function making it. From the spawn to that call nothing the spawning
        /// function does changes the storage of the handle. A function making the join changes it
        /// before none of its own joins, and only where one of them has certainly waited, on every
        /// path from its entry, those that never return included: wherever the storage may hold
        /// another thread there, this one has ended. Where the call is handed the storage, no
        /// thread handed it can have replaced the handle either, which a join written in place
        /// does not prove (#210). Null for every other proof: a join loop, threads moved into a
        /// vector, a hand-off; and for a join made by a function that may change the storage
        /// before any of its joins has certainly waited.
        const llvm::CallBase* joinedBy = nullptr;
    };

    /// Keyed by the spawn, or by a call to a function filling a vector with every thread it leaves
    /// running: the proof then covers every thread that call leaves running in its caller.
    using ThreadCompletionMap = std::unordered_map<const llvm::CallBase*, ThreadCompletion>;

    /// A parameter a function joins on every normal return, by position. A `pthread_t` travels by
    /// value; a `std::thread` is handed over by reference.
    struct JoinedParameter
    {
        unsigned index = 0;
        bool byValue = false;
        /// Bytes past the address the parameter holds where the handle joined lies: a function
        /// joining a member of the object it is handed. Always 0 for a handle handed by value. One
        /// function may join a parameter at several offsets, each its own entry.
        std::int64_t offset = 0;
        /// The join also succeeds on every normal return: the thread has ended once a call to the
        /// function returns.
        bool ended = false;
        /// The function returns the join's status as its own: a caller's test of that result tells
        /// where the thread has ended.
        bool reported = false;
    };

    /// The parameters each function joins on every normal return. A call passing a thread handle
    /// there, or the address of an object holding one at the offset a summary names, waits for
    /// that thread exactly as a join written in place does.
    using JoiningHelpers = std::unordered_map<const llvm::Function*, std::vector<JoinedParameter>>;

    /// Summarises the functions this module defines, starting from `known`: what other units
    /// established about functions this module only declares.
    [[nodiscard]] JoiningHelpers
    collectJoiningHelpers(const llvm::Module& module, const ConcurrencySymbolClassifier& classifier,
                          JoiningHelpers known = {});

    /// The entry `creation` names itself: none when it takes it from anywhere else, which only
    /// the calls of the function making it may settle.
    [[nodiscard]] const llvm::Function* entryNamedBy(const llvm::CallBase& creation);

    /// Whether the thread `creation` starts on `entry` may write the bytes of `handle`, which the
    /// argument `handed` gives it a pointer into the storage of: itself, through the functions it
    /// calls, or through anything it hands that storage on to. The attributes a pthread_create is
    /// handed give its thread nothing, as the call only reads them. Otherwise, only a
    /// pthread_create handing the storage as its thread's argument, to an entry the unit defines,
    /// with the handle and the pointer at constant places from one object, local or a
    /// parameter's, can be found not to: any other creation, an unknown entry, an unknown effect,
    /// an escape, or a thread it starts on the storage may write it.
    [[nodiscard]] bool threadMayReplaceHandle(const llvm::CallBase& creation, CallKind kind,
                                              const llvm::Function* entry, const llvm::Use& handed,
                                              const llvm::Value& handle,
                                              ParameterFootprints& footprints);

    /// A pointer as one function names it: `offset` bytes past `base` when that distance is
    /// known. No base stands for a pointer read from memory or returned by a call, which the
    /// function cannot name. With `readAt`, `base` is a parameter and the pointer lies `offset`
    /// bytes past the one read `*readAt` bytes into the object it designates, read where
    /// nothing has yet written memory the function does not own: the one each caller left
    /// there.
    struct PlacedPointer
    {
        const llvm::Value* base = nullptr;
        std::optional<std::int64_t> offset;
        std::optional<std::int64_t> readAt;
        /// Without a base, the value itself, in whatever function gives it.
        const llvm::Value* given = nullptr;
    };

    /// A question the function starting a thread cannot answer alone, because one side is an
    /// object a caller passes: whether `handed`, the pointer the thread receives, points into
    /// the object holding the `size` bytes of the handle at `handle`. A base is a parameter of
    /// the function asked, or a global. The size is unknown while the handle's address is a
    /// parameter itself, which no type sizes; the call passing a field's address for it tells.
    /// `entry` is the thread's entry when what it writes past its parameter is known; without
    /// it, `written` is the number of bytes the thread writes at `handed` when that is all it
    /// writes there, as for a place it writes directly, and again `times` times in all, `every`
    /// bytes apart, as for a field of each element of an array. Two places found in one object can be
    /// compared only with one of them: without, the thread may write the handle from anywhere
    /// in the object. With `leadsOn`, `handed` is what the thread receives, and it may write
    /// through the pointers it finds there as well: that one is no address of the handle's object
    /// does not tell them apart. With `byUnknownCode`, `handed` stands for nothing: the thread runs code
    /// without a body here, which may write any global another unit names and any object whose
    /// address may come back; the question is whether the handle may lie in one. With `keptHere`,
    /// the function keeps the address of what its parameter designates where `handed` may be read:
    /// a call of it, which names that object, may tell them apart, and with none in sight they
    /// may be one.
    struct HandleAliasQuestion
    {
        PlacedPointer handle;
        std::optional<std::uint64_t> size;
        PlacedPointer handed;
        const llvm::Function* entry = nullptr;
        std::optional<std::uint64_t> written;
        std::uint64_t every = 0;
        std::uint64_t times = 1;
        bool leadsOn = false;
        bool byUnknownCode = false;
        bool keptHere = false;
    };

    /// What a function writes, for the units that call it without its body. By other ways than the
    /// pointers it is handed: the globals it writes, by program symbol, with the bytes written in
    /// each, from the first to past the last, or anywhere in it when none are given; the functions
    /// it calls or starts a thread on that may write further, by program symbol; whether it writes
    /// past a pointer it reads from memory or a call gives it, to any object whose address is kept;
    /// and whether it may write anything else, by code no call names. Past each pointer it is
    /// handed, by parameter: the bytes it writes, from that pointer, and for those of
    /// `withinArray`, anywhere in the array it points into; past one not given, it may write
    /// anywhere, or hand it on (#241).
    struct WritesAside
    {
        using Bytes = std::optional<std::pair<std::int64_t, std::int64_t>>;
        std::set<std::pair<std::string, Bytes>> globals;
        std::unordered_set<std::string> calls;
        bool pastPointers = false;
        bool anywhere = false;
        std::map<unsigned, std::set<std::pair<std::int64_t, std::int64_t>>> past;
        std::set<unsigned> withinArray;
    };

    /// What `function` itself writes, outside its locals and the objects it allocates, and the
    /// functions it calls or starts a thread on that are not the library's (#241).
    [[nodiscard]] WritesAside ownWritesAside(const llvm::Function& function,
                                             ParameterFootprints& footprints);

    /// What a unit analysed within a project knows of the globals other units name. A global
    /// another unit keeps the address of may be designated by a pointer read from memory, as one
    /// this unit keeps the address of; with `assumeKept`, every global another unit may name
    /// counts as such. The globals this unit judges no unit keeps the address of are added to
    /// `judgedNotKept`, so that the unit can be analysed again once another one turns out to.
    /// What a function without a body here writes is read from `program`, which knows the units
    /// defining it; the functions it does not know yet are added to `judgedUnknownCode`, for the
    /// same reason. `entryRunningOnce` is the program's entry when it runs once as the unit sees
    /// it, no call in sight naming it and no other unit of a project either: what it does to a
    /// static global follows its own order within that run (#241). `firstRunOf` is a function
    /// judged in its first run, which a caller has proven no other run of it precedes or
    /// overlaps: no earlier run left anything in a static global, so that run follows its own
    /// order as the entry's does. `runningOneAtATime` is a function a caller has proven no run of
    /// overlaps another: when that function alone writes a static global's field, each write
    /// leaving a known pointer and none able to follow a read of it in the run, the read finds one
    /// of those pointers, left by this run or an earlier one, or the initializer's, and every later
    /// read of the run finds the same, whichever run it is. A unit analysed alone knows nothing
    /// else.
    struct GlobalAddressKeeping
    {
        bool assumeKept = false;
        const std::unordered_set<std::string>* keptElsewhere = nullptr;
        std::unordered_set<std::string>* judgedNotKept = nullptr;
        const ProgramSymbolIndex* program = nullptr;
        std::unordered_set<std::string>* judgedUnknownCode = nullptr;
        const llvm::Function* entryRunningOnce = nullptr;
        const llvm::Function* firstRunOf = nullptr;
        const llvm::Function* runningOneAtATime = nullptr;
    };

    /// Whether the address of `global` goes, in this unit, where it can be read back from memory
    /// or returned by a call.
    [[nodiscard]] bool globalAddressKept(const llvm::GlobalVariable& global,
                                         const ConcurrencySymbolClassifier& classifier);

    /// Whether a thread may replace its own handle: always, or when a caller of the function
    /// asked answers yes to one of the questions.
    struct OwnHandleRewrite
    {
        bool always = false;
        std::vector<HandleAliasQuestion> ifCallersAlias;
    };

    /// Whether `creation` hands the thread it starts on `entry` a pointer into the storage of the
    /// handle it fills, through which `threadMayReplaceHandle` says the thread may write that
    /// handle. A handle whose place is unknown counts as such. Two objects are distinct only on
    /// proof: a local or a fresh allocation is not what a parameter or a global designates; two
    /// globals are two objects; a pointer read from memory or returned by a call designates a
    /// local, a global or a parameter's object only once that object's address has gone where it
    /// can be read back. What depends on the objects the callers pass is left to them as
    /// questions, in terms of the creating function's parameters.
    [[nodiscard]] OwnHandleRewrite
    ownHandleRewriteBy(const llvm::CallBase& creation, CallKind kind, const llvm::Function* entry,
                       ParameterFootprints& footprints,
                       const GlobalAddressKeeping* globals = nullptr);

    /// Whether the thread `creation` starts on `entry` may write the bytes of `handle`, a handle
    /// another creation fills, judged as `ownHandleRewriteBy` judges a thread's own: through the
    /// places it writes aside and the code without a body here it runs, and, with
    /// `handedInFrame`, through the pointers `creation` hands it, which then lie in the frame of
    /// the function `handle` is formed in. Without it, those pointers are left to the caller.
    [[nodiscard]] OwnHandleRewrite handleRewriteBy(const llvm::Value& handle,
                                                   const llvm::CallBase& creation, CallKind kind,
                                                   const llvm::Function* entry, bool handedInFrame,
                                                   ParameterFootprints& footprints,
                                                   const GlobalAddressKeeping* globals = nullptr);

    /// What `call` answers to `question`, asked of `callee`, the function it runs: the question
    /// again with what the call passes for each parameter, in the frame of the function making
    /// the call, `dominators` being that function's. A pointer read from a parameter's object
    /// is the one the caller provably left there: stored by the caller into a local only this
    /// call is handed, or read in turn from one of its own parameters' objects with nothing
    /// written before the call. Otherwise it is a pointer the caller cannot name either.
    [[nodiscard]] OwnHandleRewrite
    answerAtCall(const llvm::CallBase& call, const llvm::Function& callee,
                 const HandleAliasQuestion& question, const llvm::DominatorTree& dominators,
                 ParameterFootprints& footprints, const GlobalAddressKeeping* globals = nullptr);

    /// Whether `first` and `second`, two pointers a function hands a call, may designate one
    /// object, as far as that function can tell: always, or when a caller of the function
    /// answers yes to one of the questions left. A null `second` stands for a pointer read from
    /// memory or returned by a call. Two places in one object count as one object: nothing tells
    /// what the callee does with them.
    [[nodiscard]] OwnHandleRewrite
    pointersMayDesignateOneObject(const llvm::Value& first, const llvm::Value* second,
                                  const llvm::DataLayout& layout, ParameterFootprints& footprints,
                                  const GlobalAddressKeeping* globals = nullptr);

    /// A place as every frame names it: `offset` bytes into an object, a local, a global or an
    /// allocation, the offset unknown when not given. Without an object, the place lies `offset`
    /// bytes past `through`, a pointer read from memory or returned by a call, which may
    /// designate any object whose address may come back; no `through` when not known.
    struct RootedPlace
    {
        const llvm::Value* object = nullptr;
        std::optional<std::int64_t> offset;
        const llvm::Value* through = nullptr;
    };

    /// A call that may run a function, handing it its parameters: a call of it, or, with
    /// `startsThread`, a creation starting it as a thread's entry, which hands its fourth
    /// operand as the first parameter.
    struct CallInto
    {
        const llvm::CallBase* call = nullptr;
        bool startsThread = false;
        /// Or the registration of a destructor, run on the second operand once the program exits.
        bool destroysAtExit = false;
    };

    /// The calls that may run a function. Nothing when some may not show.
    using CallsInto =
        llvm::function_ref<std::optional<std::vector<CallInto>>(const llvm::Function&)>;

    /// The calls of `function` and the creations starting it as a thread's entry, for a
    /// function local to the unit whose address goes nowhere else. Nothing otherwise: another
    /// unit, or a pointer to it, may call it with anything.
    [[nodiscard]] std::optional<std::vector<CallInto>>
    callsIntoLocal(const llvm::Function& function, const ConcurrencySymbolClassifier& classifier);

    /// The same of the calls this unit makes, whether or not another one may call `function` too.
    [[nodiscard]] std::optional<std::vector<CallInto>>
    callsHere(const llvm::Function& function, const ConcurrencySymbolClassifier& classifier);

    /// The rooted places `pointer`, `offset` bytes further, may lie at: followed through the
    /// constant offsets and the locals unoptimized code keeps pointers in, a parameter up to what
    /// each call `callsInto` gives passes there. A parameter met again while followed adds
    /// nothing: every other path to it is followed. Nothing when a call may not show, or deeper
    /// than the callers followed for aliases.
    [[nodiscard]] std::optional<std::vector<RootedPlace>>
    rootedPlaces(const llvm::Value& pointer, std::int64_t offset, CallsInto callsInto,
                 const llvm::DataLayout& layout);

    /// Whether every write `instruction` makes is done before the thread a creation starts, as
    /// the code making that creation can tell: the creation fills its handle afterwards.
    using WrittenBeforeStart = llvm::function_ref<bool(const llvm::Instruction&)>;

    /// Whether `instruction` runs only before `creation` in a run of the function holding both:
    /// no path leads from the creation to it, and the function calls nothing returning twice,
    /// which could run earlier code again. Whether that function runs once in the program is the
    /// caller's to tell.
    [[nodiscard]] bool runsOnlyBeforeCreation(const llvm::Instruction& instruction,
                                              const llvm::CallBase& creation,
                                              const llvm::DominatorTree& dominators,
                                              const llvm::LoopInfo& loops);

    /// Whether the code `runners` run, themselves and through the functions they call but not
    /// the threads they start, may write the bytes of the handle the pthread_create `creation`
    /// fills past a pointer read out of memory the object it starts its thread on may lead to,
    /// where that thread may have left a copy of a pointer read there: followed through the
    /// pointers formed from it, those read through it, the locals and bytes it is copied into,
    /// and the calls handed it or returning it, or put where the walk does not follow it, such a
    /// pointer may lead to any object whose address may come back. A write an instruction makes
    /// past such a pointer while it runs does not count when `writtenBeforeStart` tells it is
    /// done before the thread starts; such a pointer put where the walk does not follow it counts
    /// wherever that is done, as it may be written past later. Code without a body here, run
    /// on their thread, may write the handle as `ownHandleRewriteBy` judges such code and, handed
    /// memory the object may lead to, may follow the copy there and write past it, whatever the
    /// units defining it tell of what they write aside. Both pointers are followed to the objects
    /// every frame names through `callsInto`.
    [[nodiscard]] OwnHandleRewrite
    writesPastReadOut(const llvm::CallBase& creation,
                      const std::vector<const llvm::Function*>& runners, CallsInto callsInto,
                      WrittenBeforeStart writtenBeforeStart, ParameterFootprints& footprints,
                      const GlobalAddressKeeping* globals = nullptr);

    /// Whether `firstSize` bytes at `first` and `secondSize` bytes at `second` may overlap, a
    /// size unknown covering the rest of the object. Two identified objects are distinct; a
    /// place without an object may lie in one only once its address may come back, as
    /// `KeptAddresses` judges it.
    [[nodiscard]] bool rootedPlacesMayOverlap(const RootedPlace& first,
                                              std::optional<std::uint64_t> firstSize,
                                              const RootedPlace& second,
                                              std::optional<std::uint64_t> secondSize,
                                              const ConcurrencySymbolClassifier& classifier,
                                              const GlobalAddressKeeping* globals = nullptr);

    /// The bytes a thread handle at `address` occupies, from the type the address is formed
    /// with; nothing when it does not tell.
    [[nodiscard]] std::optional<std::uint64_t> handleBytes(const llvm::Value& address,
                                                           const llvm::DataLayout& layout);

    /// The globals `pointer` may designate, as the function handing it can tell; nothing when it
    /// may designate any, being read from memory, returned by a call or a parameter.
    [[nodiscard]] std::optional<std::vector<const llvm::GlobalVariable*>>
    globalsDesignatedBy(const llvm::Value& pointer, const llvm::DataLayout& layout);

    /// Where two pointers lie when both are a constant number of bytes into one object: those
    /// numbers, and the bytes the types the pointers are formed with give them when known.
    struct PlacesInOneObject
    {
        std::int64_t first = 0;
        std::int64_t second = 0;
        std::optional<std::uint64_t> firstSize;
        std::optional<std::uint64_t> secondSize;
    };
    [[nodiscard]] std::optional<PlacesInOneObject>
    placesInOneObject(const llvm::Value& first, const llvm::Value& second,
                      const llvm::DataLayout& layout);

    /// Whether the thread `question` asks about may write its handle when a call puts the
    /// handle's base `handleAt` bytes and the pointer handed `handedAt` bytes into one object,
    /// the handle being `sizeAtCall` bytes long where the question cannot tell. Without its
    /// entry or the bytes it writes, the handle's size or either place, it may.
    [[nodiscard]] bool rewritesHandleInOneObject(const HandleAliasQuestion& question,
                                                 std::int64_t handleAt, std::int64_t handedAt,
                                                 std::optional<std::uint64_t> sizeAtCall,
                                                 ParameterFootprints& footprints);

    /// Whether the thread `creation` starts on `entry` may replace its own handle on some call
    /// of the function making it, as far as that function can tell: `ownHandleRewriteBy` says
    /// always, or leaves a question to its callers.
    [[nodiscard]] bool creationMayReplaceOwnHandle(const llvm::CallBase& creation, CallKind kind,
                                                   const llvm::Function* entry,
                                                   ParameterFootprints& footprints);

    /// The `std::thread` constructors this module defines whose body starts no thread but the
    /// one they build: every start they make, themselves or through the functions they call, is
    /// handed the object they construct. A spawn calling one of them counts every thread its body
    /// starts; any other constructor may also start threads of their own, as the copy of an
    /// argument may.
    [[nodiscard]] std::unordered_set<const llvm::Function*>
    selfContainedThreadConstructors(const llvm::Module& module,
                                    const ConcurrencySymbolClassifier& classifier);

    [[nodiscard]] ThreadCompletionMap
    collectThreadCompletions(const llvm::Module& module,
                             const ConcurrencySymbolClassifier& classifier,
                             LlvmFunctionAnalysisProvider& analyses, const JoiningHelpers& helpers);

    /// The variable counting the rounds of a counted loop (`i` from an invariant start,
    /// `i < end`, `++i` once per round, address never taken), and the store raising it.
    struct LoopCounter
    {
        const llvm::Value* variable = nullptr;
        const llvm::StoreInst* increment = nullptr;
    };

    /// Nothing when `loop` is not a counted loop.
    [[nodiscard]] std::optional<LoopCounter> loopCounter(const llvm::Loop& loop,
                                                         const llvm::DominatorTree& dominators);

    /// Normal-return contract shared by lifecycle and contained-entry summaries. Exceptional
    /// exits are deliberately not normal returns (the existing lifecycle contract).
    [[nodiscard]] bool completionCoversReturns(const llvm::Instruction& start,
                                               const llvm::Instruction& completion);

    /// The same contract for where a join has certainly waited, which may be past one edge of a
    /// branch.
    [[nodiscard]] bool completionCoversReturns(const llvm::Instruction& start,
                                               const JoinSuccess& completion);

    /// Whether every path from `start` to `point` passes one of `completions`: the thread has
    /// ended there when they are where its joins certainly waited. Without a point, every path
    /// from `start` to a normal return must.
    [[nodiscard]] bool completedOnEveryPath(const llvm::Instruction& start,
                                            const std::vector<JoinSuccess>& completions,
                                            const llvm::Instruction* point = nullptr);
} // namespace ctrace::concurrency::internal::analysis
