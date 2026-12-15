// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "lock_wrapper_summaries.hpp"
#include "thread_completion_analysis.hpp"

#include "coretrace_concurrency_analysis.hpp"

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace llvm
{
    class Function;
    class Instruction;
} // namespace llvm

namespace ctrace::concurrency::internal::analysis
{
    using ThreadEntrySet = std::unordered_set<std::string>;

    /// Synthetic task identifier for code executed by the initial thread of the program
    /// (`main` and everything it reaches outside of a spawned entry). Modelling it as a task
    /// keeps main-vs-worker conflicts inside the same may-happen-in-parallel relation as
    /// worker-vs-worker conflicts.
    [[nodiscard]] inline const std::string& rootTaskId()
    {
        static const std::string id = "<main-task>";
        return id;
    }

    [[nodiscard]] inline bool isRootTask(const std::string& entryId)
    {
        return entryId == rootTaskId();
    }

    struct EntryConcurrencyInfo
    {
        std::size_t staticSpawnCount = 0;
        bool hasSpawnInLoop = false;

        [[nodiscard]] bool isSelfConcurrent() const noexcept
        {
            return staticSpawnCount >= 2 || hasSpawnInLoop;
        }
    };

    struct SpawnFact
    {
        std::string entryFunctionId;
        SourceLocation location;
        bool insideLoop = false;
    };

    enum class RootBindingKind
    {
        Global,
        Argument,
    };

    /// Where an access with an unknown offset lies among the elements a spawn loop hands its
    /// threads, one element each (#108).
    enum class ElementOwner
    {
        None,
        /// In the element the accessing thread, an instance of the entry, was handed.
        AccessingThread,
        /// In the element the spawning thread's current round is about to hand over: the thread
        /// that will own it is not started yet.
        NotYetHandedOver,
        /// In the element of the thread the current round of a join loop has joined with success.
        JoinedThisRound,
    };

    /// Whether the element belongs to the spawning thread's side of the hand-over: its thread is
    /// not started yet, or was joined with success.
    [[nodiscard]] constexpr bool heldBySpawningThread(ElementOwner owner) noexcept
    {
        return owner == ElementOwner::NotYetHandedOver || owner == ElementOwner::JoinedThisRound;
    }

    /// Byte range touched inside a root object. Field sensitivity is expressed as an offset and a
    /// size rather than a chain of indices, because the lowering elides the index of the first
    /// element: `g[0]` and `g.first` reach the IR as a plain pointer to `g`.
    struct MemoryRegion
    {
        /// False when a variable index makes the offset unknown; such a region overlaps any other.
        bool hasKnownOffset = true;
        std::int64_t byteOffset = 0;
        /// Extent in bytes; zero means unknown, and therefore covers the whole object.
        std::uint64_t byteSize = 0;
        /// The offset is unknown, but the element is known relative to the threads of the one
        /// spawn handing out this object's elements, whose entry is `elementEntry`. The region
        /// still names the object's memory: the owner of an element and the thread that spawns
        /// reach the same bytes.
        ElementOwner elementOwner = ElementOwner::None;
        std::string elementEntry;

        [[nodiscard]] bool mayOverlap(const MemoryRegion& other) const noexcept
        {
            // Two accesses running at once in threads of the entry are made by two instances,
            // which hold two distinct elements.
            if (elementOwner == ElementOwner::AccessingThread &&
                other.elementOwner == ElementOwner::AccessingThread &&
                elementEntry == other.elementEntry)
                return false;

            if (!hasKnownOffset || !other.hasKnownOffset)
                return true;

            if (byteSize == 0 || other.byteSize == 0)
                return true;

            const std::int64_t lhsEnd = byteOffset + static_cast<std::int64_t>(byteSize);
            const std::int64_t rhsEnd =
                other.byteOffset + static_cast<std::int64_t>(other.byteSize);
            return byteOffset < rhsEnd && other.byteOffset < lhsEnd;
        }

        /// Composes a callee-relative region with where its argument points in the caller.
        ///
        /// A callee region of unknown extent starting at its parameter covers the whole object
        /// the parameter designates. In the caller, that object is the one the argument
        /// designates — a field handed to a helper, or the whole array an element pointer
        /// belongs to — as it already is for an effect inferred at the caller's own call.
        [[nodiscard]] MemoryRegion rebasedOn(const MemoryRegion& argument,
                                             const MemoryRegion& designated) const noexcept
        {
            if (hasKnownOffset && byteOffset == 0 && byteSize == 0)
                return designated;

            MemoryRegion composed = *this;
            composed.hasKnownOffset = hasKnownOffset && argument.hasKnownOffset;
            composed.byteOffset = byteOffset + argument.byteOffset;
            return composed;
        }

        /// Whether, of an access by a thread of the entry to its own element and one by the
        /// spawning thread, neither can run while the other reaches the same element: the
        /// spawning thread's element belongs to a thread not started yet, or joined with success,
        /// and the threads still running hold other elements.
        [[nodiscard]] bool orderedWithElementOwner(const MemoryRegion& other) const noexcept
        {
            return elementEntry == other.elementEntry &&
                   ((elementOwner == ElementOwner::AccessingThread &&
                     heldBySpawningThread(other.elementOwner)) ||
                    (other.elementOwner == ElementOwner::AccessingThread &&
                     heldBySpawningThread(elementOwner)));
        }

        /// Places the region in an element of a spawn loop, `owner` saying whose. Only a region
        /// the loop's counter indexes is placed: its offset is then unknown. A known offset names
        /// the same bytes in every round, which no round owns, so such a region stays unplaced and
        /// keeps every pair.
        void placeInElement(ElementOwner owner, std::string entry)
        {
            if (hasKnownOffset)
                return;
            elementOwner = owner;
            elementEntry = std::move(entry);
        }

        /// Every field telling two regions apart, for the keys that merge accesses. `suffix()`
        /// names the place only and leaves out the extent. An unknown offset is left out: it
        /// overlaps every place anyway, and a recursion advancing a pointer would otherwise make
        /// keys without end.
        [[nodiscard]] std::string identity() const
        {
            std::string key = (hasKnownOffset ? "@" + std::to_string(byteOffset) : "@?") + "+" +
                              std::to_string(byteSize);
            if (elementOwner != ElementOwner::None)
                key += "/" + std::to_string(static_cast<int>(elementOwner)) + ":" + elementEntry;
            return key;
        }

        [[nodiscard]] std::string suffix() const
        {
            if (!hasKnownOffset)
            {
                switch (elementOwner)
                {
                case ElementOwner::AccessingThread:
                    return "[own]";
                case ElementOwner::NotYetHandedOver:
                    return "[next]";
                case ElementOwner::JoinedThisRound:
                    return "[joined]";
                case ElementOwner::None:
                    break;
                }
                return "[*]";
            }

            return byteOffset == 0 ? std::string() : "+" + std::to_string(byteOffset);
        }
    };

    /// `offset + scale * parameter`, over one integer parameter of the enclosing function, or
    /// the constant `offset` when there is none.
    struct LinearIndex
    {
        std::optional<unsigned> parameter;
        std::int64_t scale = 0;
        std::int64_t offset = 0;
        /// Moved around a call cycle, so the place is unknown whatever the parameter holds, as
        /// for a pointer the cycle moves (#118). The access still waits on `parameter`: the call
        /// entering the cycle makes it an access of its own caller.
        bool widened = false;
    };

    struct RootBinding
    {
        RootBindingKind kind = RootBindingKind::Global;
        std::string symbol;
        unsigned argumentIndex = 0;
        /// Where the pointer points, with the extent of the access made through it.
        MemoryRegion region;
        /// The object the pointer designates, which an access of unknown extent may reach in
        /// full. For a pointer to an array element it is the whole array, starting before
        /// `region`.
        MemoryRegion designated;
        /// The byte offset `region` starts at, when an integer parameter of the function picks
        /// it, as for `slots[index]`. Until a call supplies the parameter, `region` itself has an
        /// unknown offset, which is what everything reading only `region` sees.
        std::optional<LinearIndex> index;

        [[nodiscard]] static RootBinding global(std::string globalSymbol, MemoryRegion region = {})
        {
            return RootBinding{
                .kind = RootBindingKind::Global,
                .symbol = std::move(globalSymbol),
                .region = region,
            };
        }

        [[nodiscard]] static RootBinding argument(unsigned index, MemoryRegion region = {})
        {
            return RootBinding{
                .kind = RootBindingKind::Argument,
                .argumentIndex = index,
                .region = region,
            };
        }
    };

    struct AccessFact
    {
        std::string symbol;
        /// Byte range touched inside `symbol`; two accesses only conflict when their ranges overlap.
        MemoryRegion region;
        std::string functionId;
        AccessKind kind = AccessKind::Read;
        AliasProvenance aliasProvenance = AliasProvenance::Direct;
        SourceLocation loweredLocation;
        SourceLocation userLocation;
        bool allowCallsiteProjection = false;
        /// True for atomic loads/stores and read-modify-write instructions: two atomic accesses to
        /// the same location never form a data race.
        bool isAtomic = false;
        /// True when the access was inferred from a call's memory effects rather than observed on
        /// an instruction. Such an effect summarizes a whole callee, so its region bounds the
        /// object the pointer designates rather than the bytes actually touched.
        bool coarseCallEffect = false;
        /// True when the symbol identity was guessed by alias analysis rather than resolved.
        bool guessedIdentity = false;
        /// The symbol names an object handed to a thread, not a global. Its identity is the
        /// storage the pointer was read from, which is an internal name and must not reach the
        /// message the way a global's own name does.
        bool sharedObject = false;
        /// True when the access executes on the initial thread rather than inside a spawned entry.
        bool inRootTask = false;
        /// Spawned entries already running when a root-task access executes.
        ThreadEntrySet liveEntries;
        /// The part of `liveEntries` started in the frame of `functionId`, by the function or by
        /// what it calls, rather than brought in by its callers: they run beside the access at
        /// every call to the function.
        ThreadEntrySet startedEntries;
        /// The symbol is the object a spawn hands its thread, which only that thread's run of the
        /// entry reaches: a direct call of the entry reaches what the call passes. A copy of this
        /// access at a call site keeps the flag, and the object it names.
        bool boundBySpawn = false;
        /// The entry whose spawns hand each of its instances an object of its own, when the access
        /// reaches that object in the entry's own frame: a constructor starting the thread on the
        /// object it builds, whose lifetime begins with that construction. Two instances of the
        /// entry reach two objects through it, however alike their names. A copy of the access
        /// at a direct call of the entry runs in the caller, not in an instance, and has none.
        std::string instanceOwner;
        std::set<std::string> heldLocks;
        /// Atomic flags whose releasing publication this access happens before, and flags whose
        /// observed publication it happens after. An access before a release and one after the
        /// acquire that observed it are ordered, the way two accesses under one lock are.
        std::set<std::string> beforeRelease;
        std::set<std::string> afterAcquire;
    };

    struct LockOrderFact
    {
        std::string functionId;
        std::string firstLockId;
        std::string secondLockId;
        SourceLocation location;
        /// Every lock held at the acquisition, including `firstLockId`; used to detect a common
        /// outer "gate" lock that serializes an otherwise inconsistent order. A lock named after
        /// an object its thread is kept on for lack of proof is left out, being no gate.
        std::set<std::string> heldLocks;
        bool inRootTask = false;
        ThreadEntrySet liveEntries;
        /// The part of `liveEntries` started in the frame of `functionId`, by the function or by
        /// what it calls, rather than brought in by its callers: they run beside the acquisition
        /// at every call to the function.
        ThreadEntrySet startedEntries;
        /// The function takes this order only when the first lock's object sits at the lower
        /// address: a branch comparing the two objects' addresses leads here, and to the opposite
        /// order when the first one is the higher.
        bool lowerAddressFirst = false;
        /// The second lock's type lets its owner take it again. A lock named after a parameter
        /// has no identity of its own to look this up by, so the order carries it.
        bool secondIsRecursive = false;
        /// Taken by the thread a spawn starts on the object its function is bound to, on the
        /// locks named after that object, and by no other run of the function: a direct call
        /// takes the function's orders on what it passes, apart (#235).
        bool boundBySpawn = false;
    };

    enum class ThreadHandleKind
    {
        PThread,
        StdThread,
    };

    enum class ThreadLifecycleAction
    {
        Create,
        Join,
        Detach,
        Move,
    };

    struct ThreadLifecycleFact
    {
        ThreadHandleKind handleKind = ThreadHandleKind::PThread;
        ThreadLifecycleAction action = ThreadLifecycleAction::Create;
        std::string handleGroupId;
        std::optional<std::string> sourceHandleGroupId;
        std::string functionId;
        SourceLocation location;
        /// For a Create: some join or detach of the same handle runs on every path leaving it.
        /// A conditional join leaves this false even though the counts balance.
        bool resolvedOnAllPaths = true;
        /// For a Create: the site sits in a loop, so it produces one handle per iteration while a
        /// join outside the loop resolves only the last one.
        bool insideLoop = false;
        /// For a Create: the handle was moved into storage the analysis cannot follow (a container,
        /// the heap), so its fate is unknown and reporting it would be a guess.
        bool escapedToUntrackedStorage = false;
        /// True once the fact has been rewritten onto a caller. Path-sensitive conclusions drawn
        /// inside the callee no longer describe the caller's control flow, so they are dropped.
        bool propagated = false;
        /// For a Detach: the creation itself, starting its thread detached or on an entry that
        /// detaches itself. It resolves that thread alone, not whatever else is started into the
        /// same storage.
        bool atCreation = false;
    };

    struct PendingAccess
    {
        const llvm::Function* function = nullptr;
        const llvm::Instruction* instruction = nullptr;
        RootBinding root;
        AccessFact fact;
        /// An effect inferred at a call for what the callee's own accesses already show there.
        /// The publication analysis, which reads each function apart from its callees, needs
        /// it; the access facts do not, since the callee's accesses reach the call with the
        /// locks held around them.
        bool restatesCalleeAccesses = false;
        /// For an effect inferred at a call, the operand of the call it is the effect on.
        std::optional<unsigned> callOperand;
    };

    /// Unordered pair of thread entries proven to never overlap, because one is joined before the
    /// other is spawned.
    using EntryPair = std::pair<std::string, std::string>;

    struct EntryPairHash
    {
        [[nodiscard]] std::size_t operator()(const EntryPair& pair) const noexcept
        {
            const std::size_t first = std::hash<std::string>{}(pair.first);
            const std::size_t second = std::hash<std::string>{}(pair.second);
            return first ^ (second + 0x9e3779b97f4a7c15ULL + (first << 6) + (first >> 2));
        }
    };

    [[nodiscard]] inline EntryPair makeEntryPair(std::string lhs, std::string rhs)
    {
        if (rhs < lhs)
            std::swap(lhs, rhs);
        return EntryPair{std::move(lhs), std::move(rhs)};
    }

    /// A condition-variable wait that rechecks nothing on wake-up, and whether anything around
    /// it makes that safe.
    struct ConditionWaitFact
    {
        std::string functionId;
        SourceLocation location;
        /// Where the wait itself sits, which for a wait reached through a helper is not where
        /// the missing loop belongs.
        SourceLocation loweredLocation;
        /// A loop around the wait is the caller's way of saying "recheck": with one, a wake-up
        /// that proves nothing simply waits again.
        bool guardedByLoop = false;
        /// The wait is reached through a helper rather than written here. The obligation to loop
        /// travels to the caller, because a helper cannot recheck a condition it does not know.
        bool viaHelper = false;
    };

    /// A thread handed a pointer into the frame that created it, with nothing keeping that
    /// frame alive until the thread is done with it.
    struct ThreadArgumentEscapeFact
    {
        std::string functionId;
        std::string entryFunctionId;
        SourceLocation location;
    };

    /// A signal handler that calls something a handler may not call.
    struct SignalHandlerFact
    {
        /// Where the handler is installed, which is where the choice was made.
        SourceLocation location;
        std::string handlerFunctionId;
        /// Where the offending call sits, which may be several calls deep inside the handler.
        SourceLocation unsafeCallLocation;
        std::string unsafeCallFunctionId;
    };

    /// Memory handed to a thread and freed by its creator while the thread may still run.
    struct ThreadArgumentFreeFact
    {
        std::string functionId;
        std::string entryFunctionId;
        SourceLocation creationLocation;
        SourceLocation freeLocation;
    };

    /// A thread-local object reached through a pointer after every thread that could have
    /// published its address has ended, taking the object with it.
    struct ExpiredThreadLocalFact
    {
        std::string functionId;
        std::string entryFunctionId;
        std::string threadLocal;
        std::string pointer;
        SourceLocation publishLocation;
        SourceLocation useLocation;
    };

    /// Data published through an atomic flag whose store does not release or whose observing
    /// load does not acquire: the reader can see the flag set and still read the data as it was
    /// before the store.
    struct WeakPublicationFact
    {
        /// The flag and the data it publishes, named the way accesses name their symbols.
        std::string flag;
        std::vector<std::string> data;
        bool storeReleases = false;
        bool loadAcquires = false;
        SourceLocation storeLocation;
        SourceLocation loadLocation;
        std::string publisherFunctionId;
        std::string readerFunctionId;
    };

    /// A place where the program duplicates itself.
    struct ProcessForkFact
    {
        std::string functionId;
        SourceLocation location;
        /// The forking function reaches an `exec`, directly or through a callee. The child then
        /// replaces its image, which discards the inherited locks and makes the unreaped-child
        /// question the caller's own design rather than an oversight.
        bool execReachable = false;
    };

    /// What the program-wide passes look up about this unit, recorded while its module is live
    /// so that the symbol index and the second-pass gate never need the IR again. Every entry is
    /// a program symbol (`GlobalValue::getGlobalIdentifier`), which is what keeps two
    /// `static int counter` in different files apart.
    struct ProgramSymbolFacts
    {
        /// Target triple and data layout. Two units may only exchange byte offsets and lock
        /// identities when both were compiled against the same ones.
        std::string abiKey;
        /// Globals this unit defines, and globals it only declares, among those threads can
        /// share (`canBeSharedState`).
        std::unordered_set<std::string> definedGlobals;
        std::unordered_set<std::string> declaredGlobals;
        /// Program symbol of every function, keyed by the function id the other facts use.
        std::unordered_map<std::string, std::string> functionSymbolsById;
        /// Functions this unit only declares; every other symbol in `functionSymbolsById` is
        /// defined here.
        std::unordered_set<std::string> declaredFunctions;
        /// Functions of this unit other units may call that a thread entry's object relies on,
        /// where calls handing the entry down settle it: the entry, and those whose parameters
        /// carry the object to the calls. Called elsewhere, or defined there too, one may run the
        /// entry on another object (#235).
        std::unordered_set<std::string> settlingFunctions;
        /// Program symbol of the global behind each handle group id this unit creates or
        /// resolves. Absent when the id does not name a global of this module.
        std::unordered_map<std::string, std::string> handleSymbolsByGroupId;
    };

    /// What one call of this unit to a function another unit defines passes it, as far as the
    /// objects its pointer arguments designate: what that unit needs to tell whether a thread
    /// the function starts may be handed the storage of its own handle (#241). Arguments are
    /// named by position; a pair or an argument no list names is one this unit proved apart.
    struct CallArgumentAliasing
    {
        /// Two arguments a constant number of bytes into one object, and the bytes their types
        /// give them when known.
        struct SharedObject
        {
            unsigned first = 0;
            unsigned second = 0;
            std::int64_t firstOffset = 0;
            std::int64_t secondOffset = 0;
            std::optional<std::uint64_t> firstSize;
            std::optional<std::uint64_t> secondSize;
        };

        /// The function called, by the id the other facts use.
        std::string calleeFunctionId;
        std::vector<SharedObject> sharedObjects;
        /// The other pairs of arguments that may designate one object, smaller position first.
        std::vector<std::pair<unsigned, unsigned>> mayAlias;
        /// Arguments whose object a pointer read from memory or returned by a call may designate.
        std::vector<unsigned> mayBeReadBack;
        /// Arguments that may designate any global, and the globals, by program symbol, each of
        /// the others may designate.
        std::vector<unsigned> mayBeAnyGlobal;
        std::vector<std::pair<unsigned, std::string>> mayBeGlobal;
    };

    struct TUFacts
    {
        std::vector<SpawnFact> spawns;
        std::vector<AccessFact> accesses;
        std::vector<LockOrderFact> lockOrders;
        std::vector<ThreadLifecycleFact> threadLifecycles;
        std::vector<ConditionWaitFact> conditionWaits;
        std::vector<ProcessForkFact> processForks;
        std::vector<ThreadArgumentEscapeFact> threadArgumentEscapes;
        std::vector<ThreadArgumentFreeFact> threadArgumentFrees;
        std::vector<ExpiredThreadLocalFact> expiredThreadLocals;
        std::vector<SignalHandlerFact> signalHandlers;
        std::vector<WeakPublicationFact> weakPublications;
        /// Some part of the program collects its terminated children. Equal to the unit's own
        /// answer when a single unit is under analysis, and wider once the whole program is known.
        bool reapsChildProcesses = false;
        /// Some part of the program starts a thread. Equal to `!spawns.empty()` when a single
        /// unit is under analysis, and wider once the whole program is known.
        bool programCreatesThreads = false;
        std::unordered_map<std::string, EntryConcurrencyInfo> entryConcurrency;
        /// What each function of this unit does to the locks its callers hand it. Published so a
        /// caller in another unit can see a helper defined here.
        LockWrapperSummaries lockWrapperSummaries;
        /// The parameters each function of this unit joins on every normal return, by function
        /// id. Published so a caller in another unit ends the thread it hands a helper defined
        /// here.
        std::unordered_map<std::string, std::vector<JoinedParameter>> joiningHelpers;
        /// Handle group ids naming a global that this unit joins or detaches. A thread created
        /// in one unit and joined in another is resolved, and only the whole program sees it.
        std::unordered_set<std::string> resolvedGlobalHandleIds;
        /// What this unit's calls to functions it only declares pass them, for the units that
        /// define them (#241).
        std::vector<CallArgumentAliasing> callArgumentAliasing;
        /// Functions this unit only declares whose address it uses otherwise than to call them:
        /// it may call them with anything, where no call shows (#241).
        std::unordered_set<std::string> functionsCalledUnseen;
        /// Functions this unit defines, other units may call, whose calls decided whether a
        /// thread they start may replace its own handle: each was judged from the calls this
        /// unit makes, and a call from another unit may change that (#241).
        std::unordered_set<std::string> functionsJudgedFromTheirCalls;
        /// Globals other units may name whose address this unit keeps where it can be read back,
        /// and those it judged no unit keeps the address of, which another unit keeping it makes
        /// this one analyse again, by program symbol (#241).
        std::unordered_set<std::string> globalsWithKeptAddress;
        std::unordered_set<std::string> globalsJudgedNotKept;
        /// What each function this unit defines writes by other ways than the pointers it is
        /// handed, by program symbol, for the units whose threads call it without its body; and
        /// the functions without a body here a thread of this unit calls, which it took for code
        /// that may write anything another unit reaches: a unit defining one makes this one
        /// analysed again (#241).
        std::unordered_map<std::string, WritesAside> writesAsideByFunction;
        std::unordered_set<std::string> functionsTakenForUnknownCode;
        /// Functions another unit may define that this unit's initial thread calls, by function
        /// id, each with the entries that may run at one of those calls, by program symbol. The
        /// unit defining one runs it on the initial thread, among those threads, though it has
        /// no caller there (#241).
        std::unordered_map<std::string, ThreadEntrySet> initialThreadCallsToOtherUnits;
        std::unordered_map<std::string, ThreadEntrySet> reachableThreadEntriesByFunction;
        /// Locks whose runtime type or attributes allow recursive acquisition.
        std::unordered_set<std::string> recursiveLockIds;
        /// Entry pairs separated by a join, hence never concurrent.
        std::unordered_set<EntryPair, EntryPairHash> sequencedEntryPairs;
        /// The unit as the whole-program passes see it, without its IR.
        ProgramSymbolFacts program;
    };
} // namespace ctrace::concurrency::internal::analysis
