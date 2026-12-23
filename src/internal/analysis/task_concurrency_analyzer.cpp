// SPDX-License-Identifier: Apache-2.0
#include "task_concurrency_analyzer.hpp"
#include "contained_entry_analysis.hpp"
#include "thread_completion_analysis.hpp"

#include "concurrency_symbol_classifier.hpp"
#include "cross_tu/program_symbol_index.hpp"
#include "interprocedural_bindings.hpp"
#include "ir_utils.hpp"
#include "lock_scope_tracker.hpp"
#include "llvm_function_analysis_provider.hpp"
#include "parameter_footprints.hpp"

#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/CaptureTracking.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>

#include <algorithm>
#include <iterator>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>

namespace ctrace::concurrency::internal::analysis
{
    namespace
    {
        /// Operand carrying the thread handle, for every lifecycle call this analysis inspects.
        constexpr unsigned kHandleOperandIndex = 0;
        /// Operand of a `std::thread` move naming the thread it moves from.
        constexpr unsigned kMoveSourceOperandIndex = 1;
        constexpr unsigned kPThreadEntryOperandIndex = 2;
        constexpr unsigned kStdThreadCallableOperandIndex = 1;

        constexpr std::string_view kProgramEntryFunction = "main";
        constexpr std::string_view kGlobalStoragePrefix = "global:";
        constexpr std::string_view kParameterStoragePrefix = "arg:";
        constexpr std::string_view kUnknownIndex = "[*]";

        /// Beyond this many indexing steps a handle is no longer named: a recursive call that
        /// keeps descending into an object would otherwise name ever longer paths.
        // ponytail: fixed depth; follow recursive structures if deep object graphs need it.
        constexpr std::size_t kMaxHandleSteps = 16;

        /// Bound on the callers followed up from a spawn to settle whether its thread is handed
        /// the storage of its own handle.
        // ponytail: fixed depth; a deeper chain of forwarding callers is taken to alias.
        constexpr unsigned kMaxAliasFrames = 8;

        /// Bound on the locals a value is followed through, each holding a copy of the next.
        // ponytail: fixed depth; unoptimized code keeps a value in one or two locals.
        constexpr unsigned kMaxCopyLocals = 4;

        struct SpawnSite
        {
            const llvm::Instruction* instruction = nullptr;
            /// The handle the thread ends up in: where it was created, or where a move carried it.
            std::string handleGroupId;
            std::string entryFunctionId;
        };

        struct JoinSite
        {
            const llvm::Instruction* instruction = nullptr;
            std::string handleGroupId;
            std::optional<JoinSuccess> success;
        };

        /// A `std::thread` moved into storage from anywhere but a thread the same function started
        /// there: the storage then holds a thread this analysis did not see start.
        struct AdoptionSite
        {
            const llvm::Instruction* instruction = nullptr;
            std::string handleGroupId;
        };

        /// Points past which a thread certainly no longer runs, for one flood.
        struct Kills
        {
            /// The thread runs neither at these instructions nor after them in their block.
            std::vector<const llvm::Instruction*> from;
            std::set<std::pair<const llvm::BasicBlock*, const llvm::BasicBlock*>> edges;

            /// Ended once `instruction` has returned: past a call, along an invoke's normal edge.
            void after(const llvm::Instruction& instruction)
            {
                if (const auto* invoke = llvm::dyn_cast<llvm::InvokeInst>(&instruction))
                    edges.emplace(invoke->getParent(), invoke->getNormalDest());
                else
                    from.push_back(instruction.getNextNode());
            }

            void add(const JoinSuccess& success)
            {
                if (success.after != nullptr)
                    after(*success.after);
                else
                    edges.emplace(success.branch, success.successor);
            }
        };

        /// Where a thread may be running in the function holding it: every point some path from
        /// its start reaches without passing a point that certainly ended it.
        struct Reach
        {
            /// Blocks entered from their top, each with the first instruction the thread no
            /// longer runs at, or null when it runs through the whole block.
            std::unordered_map<const llvm::BasicBlock*, const llvm::Instruction*> fromTop;
            /// The start, or null for a thread already running when the function was called.
            const llvm::Instruction* start = nullptr;
            const llvm::Instruction* startEnd = nullptr;

            [[nodiscard]] static bool before(const llvm::Instruction& point,
                                             const llvm::Instruction* end)
            {
                return end == nullptr || point.comesBefore(end);
            }

            /// Blocks entered from their top, each with whether every path entering it had the
            /// thread still in its handle, and the points that fill that handle again.
            std::unordered_map<const llvm::BasicBlock*, bool> enteredNamed;
            llvm::SmallPtrSet<const llvm::Instruction*, 8> restarts;

            [[nodiscard]] bool fromStart(const llvm::Instruction& point) const
            {
                return start != nullptr && point.getParent() == start->getParent() &&
                       start->comesBefore(&point) && before(point, startEnd);
            }

            [[nodiscard]] bool contains(const llvm::Instruction& point) const
            {
                if (const auto it = fromTop.find(point.getParent());
                    it != fromTop.end() && before(point, it->second))
                    return true;
                return fromStart(point);
            }

            /// Whether the handle still holds the thread at `point` on every path reaching it:
            /// none fills it again between the start and `point`.
            [[nodiscard]] bool namedAt(const llvm::Instruction& point) const
            {
                auto stillNamed = [&](const llvm::Instruction* first, bool named)
                {
                    for (const llvm::Instruction* instruction = first;
                         named && instruction != &point; instruction = instruction->getNextNode())
                        named = !restarts.contains(instruction);
                    return named;
                };

                bool reached = false;
                bool named = true;
                if (fromStart(point))
                {
                    reached = true;
                    named = stillNamed(start->getNextNode(), true);
                }
                if (const auto it = fromTop.find(point.getParent());
                    it != fromTop.end() && before(point, it->second))
                {
                    reached = true;
                    named = named && stillNamed(&point.getParent()->front(),
                                                enteredNamed.at(point.getParent()));
                }
                return reached && named;
            }
        };

        /// What ends a thread along one flood. A join ends the thread its handle holds, so once
        /// the storage receives another thread (`restarts`), `byHandle` no longer applies there.
        struct FloodKills
        {
            Kills byHandle;
            Kills always;
            llvm::SmallPtrSet<const llvm::Instruction*, 8> restarts;
        };

        /// One forward flood over the blocks of `function`, from just after `start` (from the
        /// entry when null), cut where `kills` end the thread.
        Reach flood(const llvm::Function& function, const llvm::Instruction* start,
                    const FloodKills& kills)
        {
            auto contains = [](const std::vector<const llvm::Instruction*>& list,
                               const llvm::Instruction* instruction)
            { return std::find(list.begin(), list.end(), instruction) != list.end(); };

            // Walks one block from `first`; the first instruction it no longer runs at, if any,
            // and whether its handle still names it past the block.
            auto walk = [&](const llvm::Instruction* first, bool named)
            {
                for (const llvm::Instruction* instruction = first; instruction != nullptr;
                     instruction = instruction->getNextNode())
                {
                    if (contains(kills.always.from, instruction) ||
                        (named && contains(kills.byHandle.from, instruction)))
                        return std::pair{instruction, named};
                    if (kills.restarts.contains(instruction))
                        named = false;
                }
                return std::pair<const llvm::Instruction*, bool>{nullptr, named};
            };

            Reach reach;
            reach.start = start;
            reach.restarts = kills.restarts;
            // A block is walked again once reached unnamed: no join ends the thread then, so it
            // runs at least as far.
            std::unordered_map<const llvm::BasicBlock*, bool> reachedNamed;
            std::vector<std::pair<const llvm::BasicBlock*, bool>> pending;
            auto leave = [&](const llvm::BasicBlock* block, bool named)
            {
                for (const llvm::BasicBlock* successor : llvm::successors(block))
                {
                    const std::pair edge{block, successor};
                    if (!kills.always.edges.contains(edge) &&
                        !(named && kills.byHandle.edges.contains(edge)))
                        pending.emplace_back(successor, named);
                }
            };

            if (start == nullptr)
                pending.emplace_back(&function.getEntryBlock(), true);
            else if (const auto* invoke = llvm::dyn_cast<llvm::InvokeInst>(start))
            {
                // A start that throws started nothing.
                pending.emplace_back(invoke->getNormalDest(), true);
            }
            else
            {
                const auto [end, named] = walk(start->getNextNode(), true);
                reach.startEnd = end;
                if (end == nullptr)
                    leave(start->getParent(), named);
            }

            while (!pending.empty())
            {
                const auto [block, named] = pending.back();
                pending.pop_back();
                const auto seen = reachedNamed.find(block);
                if (seen != reachedNamed.end() && (named || !seen->second))
                    continue;
                reachedNamed[block] = named;
                const auto [end, namedAfter] = walk(&block->front(), named);
                reach.fromTop[block] = end;
                reach.enteredNamed[block] = named;
                if (end == nullptr)
                    leave(block, namedAfter);
            }
            return reach;
        }

        struct FunctionLifecycleSites
        {
            std::vector<SpawnSite> spawns;
            std::vector<JoinSite> joins;
            std::vector<AdoptionSite> adoptions;
        };

        bool isSpawnCall(CallKind kind)
        {
            return kind == CallKind::PThreadCreate || kind == CallKind::StdThreadCtor ||
                   kind == CallKind::StdJThreadCtor;
        }

        bool isJoinCall(CallKind kind)
        {
            // A detached thread is never joined, so its lifetime stays open: only joins bound the
            // live range.
            return kind == CallKind::PThreadJoin || kind == CallKind::StdThreadJoin;
        }

        std::optional<unsigned> entryOperandIndex(CallKind kind)
        {
            if (kind == CallKind::PThreadCreate)
                return kPThreadEntryOperandIndex;

            if (kind == CallKind::StdThreadCtor || kind == CallKind::StdJThreadCtor)
                return kStdThreadCallableOperandIndex;

            return std::nullopt;
        }

        /// The entry a thread runs when its spawn takes it from parameter `index` of `function`:
        /// whatever each call passes there, settled at the calls.
        std::string parameterEntryId(const std::string& function, unsigned index)
        {
            return "<entry-parameter " + std::to_string(index) + " of " + function + ">";
        }

        bool isParameterEntry(const std::string& entry)
        {
            return entry.starts_with("<entry-parameter ");
        }

        std::optional<unsigned> parameterEntryIndex(const std::string& entry,
                                                    const std::string& function)
        {
            const std::string prefix = "<entry-parameter ";
            const std::string suffix = " of " + function + ">";
            if (!entry.starts_with(prefix) || !entry.ends_with(suffix))
                return std::nullopt;
            return static_cast<unsigned>(std::stoul(
                entry.substr(prefix.size(), entry.size() - prefix.size() - suffix.size())));
        }

        FunctionLifecycleSites collectLifecycleSites(const llvm::Function& function,
                                                     const ConcurrencySymbolClassifier& classifier,
                                                     bool includeExternalEntries)
        {
            FunctionLifecycleSites sites;
            std::map<std::string, std::vector<AdoptionSite>> movesFrom;

            for (const llvm::BasicBlock& block : function)
            {
                for (const llvm::Instruction& instruction : block)
                {
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    if (call == nullptr || call->arg_size() == 0)
                        continue;

                    const CallKind kind = classifier.classify(*call);
                    const std::optional<std::string> handleGroupId =
                        canonicalStorageGroupId(*call->getArgOperand(kHandleOperandIndex));
                    if (!handleGroupId.has_value())
                        continue;

                    if (isJoinCall(kind))
                    {
                        sites.joins.push_back(JoinSite{
                            .instruction = &instruction,
                            .handleGroupId = *handleGroupId,
                            .success = joinSuccessOf(*call, kind),
                        });
                        continue;
                    }

                    if (kind == CallKind::StdThreadMove)
                    {
                        const AdoptionSite move{
                            .instruction = &instruction,
                            .handleGroupId = *handleGroupId,
                        };
                        const std::optional<std::string> source =
                            call->arg_size() > kMoveSourceOperandIndex
                                ? canonicalStorageGroupId(
                                      *call->getArgOperand(kMoveSourceOperandIndex))
                                : std::nullopt;
                        if (source.has_value())
                            movesFrom[*source].push_back(move);
                        else
                            sites.adoptions.push_back(move);
                        continue;
                    }

                    if (!isSpawnCall(kind))
                        continue;

                    const std::optional<unsigned> entryIndex = entryOperandIndex(kind);
                    if (!entryIndex.has_value() || *entryIndex >= call->arg_size())
                        continue;

                    const std::optional<FunctionBinding> entry =
                        resolveFunctionBinding(*call->getArgOperand(*entryIndex));
                    if (!entry.has_value())
                        continue;
                    std::string entryId;
                    if (entry->function != nullptr)
                    {
                        if (entry->function->isDeclaration() && !includeExternalEntries)
                            continue;
                        entryId = functionId(*entry->function);
                    }
                    else if (entry->argumentIndex.has_value())
                        entryId = parameterEntryId(functionId(function), *entry->argumentIndex);
                    else
                        continue;

                    sites.spawns.push_back(SpawnSite{
                        .instruction = &instruction,
                        .handleGroupId = *handleGroupId,
                        .entryFunctionId = std::move(entryId),
                    });
                }
            }

            // A thread built into a temporary and moved into its owner, as `worker =
            // std::thread(...)` does, is joined through where it was moved to.
            for (SpawnSite& spawn : sites.spawns)
            {
                const auto moves = movesFrom.find(spawn.handleGroupId);
                if (moves != movesFrom.end() && moves->second.size() == 1)
                {
                    spawn.handleGroupId = moves->second.front().handleGroupId;
                    movesFrom.erase(moves);
                }
            }

            // Every other move hands its destination a thread started somewhere else.
            for (const auto& [source, moves] : movesFrom)
                sites.adoptions.insert(sites.adoptions.end(), moves.begin(), moves.end());

            return sites;
        }

        /// The calls that may run `function`: those naming it, and those made through a local
        /// written once with its address and only read to be called. Nothing when its address
        /// goes anywhere else, from where it may be called with anything.
        std::optional<std::vector<const llvm::CallBase*>>
        callsInSight(const llvm::Function& function)
        {
            std::vector<const llvm::CallBase*> calls;
            for (const llvm::Use& use : function.uses())
            {
                const llvm::User* user = use.getUser();
                if (const auto* call = llvm::dyn_cast<llvm::CallBase>(user);
                    call != nullptr && call->isCallee(&use))
                {
                    calls.push_back(call);
                    continue;
                }
                const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                const auto* slot =
                    store != nullptr && store->getValueOperand() == &function
                        ? llvm::dyn_cast<llvm::AllocaInst>(store->getPointerOperand())
                        : nullptr;
                if (slot == nullptr)
                    return std::nullopt;
                for (const llvm::User* reader : slot->users())
                {
                    if (reader == store)
                        continue;
                    const auto* read = llvm::dyn_cast<llvm::LoadInst>(reader);
                    if (read == nullptr)
                        return std::nullopt;
                    for (const llvm::Use& readUse : read->uses())
                    {
                        const auto* call = llvm::dyn_cast<llvm::CallBase>(readUse.getUser());
                        if (call == nullptr || !call->isCallee(&readUse))
                            return std::nullopt;
                        calls.push_back(call);
                    }
                }
            }
            return calls;
        }

        /// A handle a join can be matched on: no index the path leaves unknown, and not so deep
        /// that recursion built it.
        bool isNameableHandle(std::string_view handle)
        {
            return handle.find(kUnknownIndex) == std::string_view::npos &&
                   static_cast<std::size_t>(std::count(handle.begin(), handle.end(), '[')) <=
                       kMaxHandleSteps;
        }

        /// Reads `arg:<function>:<index><path>`, the way `canonicalStorageGroupId` names storage
        /// reached through a parameter of `function`.
        std::optional<std::pair<unsigned, std::string_view>>
        parameterPlaceOf(std::string_view handle, std::string_view function)
        {
            if (!handle.starts_with(kParameterStoragePrefix))
                return std::nullopt;
            handle.remove_prefix(kParameterStoragePrefix.size());
            if (!handle.starts_with(function) || handle.size() <= function.size() ||
                handle[function.size()] != ':')
            {
                return std::nullopt;
            }
            handle.remove_prefix(function.size() + 1);

            const std::size_t digits = handle.find_first_not_of("0123456789");
            const std::string_view index = handle.substr(0, digits);
            const std::string_view path =
                digits == std::string_view::npos ? std::string_view{} : handle.substr(digits);
            if (index.empty() || (!path.empty() && path.front() != '['))
                return std::nullopt;
            return std::pair{static_cast<unsigned>(std::stoul(std::string(index))), path};
        }

        /// A handle the callee names, as the caller names it at `call`: a global stays itself,
        /// storage reached through a parameter becomes what the call passes there.
        std::optional<std::string> handleAtCaller(const std::string& calleeHandle,
                                                  std::string_view calleeFunctionId,
                                                  const llvm::CallBase& call)
        {
            if (calleeHandle.starts_with(kGlobalStoragePrefix))
                return calleeHandle;

            const auto place = parameterPlaceOf(calleeHandle, calleeFunctionId);
            if (!place.has_value() || place->first >= call.arg_size())
                return std::nullopt;

            const std::optional<std::string> argument =
                canonicalStorageGroupId(*call.getArgOperand(place->first));
            if (!argument.has_value())
                return std::nullopt;

            std::string handle = *argument + std::string(place->second);
            if (!isNameableHandle(handle))
                return std::nullopt;
            return handle;
        }

        /// A handle the caller names, as the callee names it: through the parameter the call hands
        /// the storage over on. Nothing when the call hands it over on none.
        std::optional<std::string> handleAtCallee(const std::string& callerHandle,
                                                  const llvm::CallBase& call,
                                                  std::string_view calleeFunctionId)
        {
            if (callerHandle.starts_with(kGlobalStoragePrefix))
                return callerHandle;

            for (unsigned index = 0; index < call.arg_size(); ++index)
            {
                const std::optional<std::string> argument =
                    canonicalStorageGroupId(*call.getArgOperand(index));
                if (!argument.has_value() || !isNameableHandle(*argument) ||
                    !std::string_view(callerHandle).starts_with(*argument))
                {
                    continue;
                }

                const std::string_view path =
                    std::string_view(callerHandle).substr(argument->size());
                if (!path.empty() && path.front() != '[')
                    continue;

                return std::string(kParameterStoragePrefix) + std::string(calleeFunctionId) + ":" +
                       std::to_string(index) + std::string(path);
            }
            return std::nullopt;
        }

        /// Two entries a function runs at once, one started while the other may run, named in
        /// that function's frame: its id, then the two entries.
        using EntryOverlap = std::tuple<std::string, std::string, std::string>;

        /// A running thread as one function sees it: the entry it runs and, when that function
        /// can name it, the handle a join would take there.
        struct ThreadInstance
        {
            std::string entryFunctionId;
            std::optional<std::string> handle;
            /// The storage it was started into, where the function names it, even once that
            /// storage names no single thread, or may hold another one.
            std::optional<std::string> storage = std::nullopt;
            /// Set once a call has started another thread into that storage while this one ran, by
            /// another name of it: no join of the storage waits for this one.
            bool displaced = false;
            /// Set for a thread the function starts itself, when only the objects a call passes
            /// tell whether the thread may replace its own handle: the index of its spawn among
            /// the function's. `handle` is then where the function holds it, and each call
            /// settles whether its caller may name the thread by it.
            std::optional<std::size_t> settledAtCall;
            /// With `settledAtCall`: the function has joined the thread by every return unless
            /// the thread replaced its handle, so only a call that lets it brings it out.
            bool leavesOnlyRewritten = false;
            /// Set when the function returns the identifier of this thread, a copy of its handle
            /// read before anything could replace it: where that value comes from in the function,
            /// the spawn of this precise thread or the call whose result the function returns. A
            /// join of the value a call of the function returns, once it succeeds, ends the thread.
            /// Receiving the value ends nothing.
            const llvm::Instruction* identifierOrigin = nullptr;

            friend bool operator<(const ThreadInstance& lhs, const ThreadInstance& rhs)
            {
                return std::tie(lhs.entryFunctionId, lhs.handle, lhs.storage, lhs.displaced,
                                lhs.settledAtCall, lhs.leavesOnlyRewritten, lhs.identifierOrigin) <
                       std::tie(rhs.entryFunctionId, rhs.handle, rhs.storage, rhs.displaced,
                                rhs.settledAtCall, rhs.leavesOnlyRewritten, rhs.identifierOrigin);
            }

            friend bool operator==(const ThreadInstance& lhs, const ThreadInstance& rhs) = default;
        };

        using ThreadInstances = std::set<ThreadInstance>;

        ThreadEntrySet entriesOf(const ThreadInstances& instances)
        {
            ThreadEntrySet entries;
            for (const ThreadInstance& instance : instances)
                entries.insert(instance.entryFunctionId);
            return entries;
        }

        std::vector<const llvm::Instruction*> normalReturns(const llvm::Function& function,
                                                            const llvm::DominatorTree& dominators)
        {
            std::vector<const llvm::Instruction*> returns;
            for (const llvm::BasicBlock& block : function)
            {
                if (dominators.isReachableFromEntry(&block) &&
                    llvm::isa<llvm::ReturnInst>(block.getTerminator()))
                {
                    returns.push_back(block.getTerminator());
                }
            }
            return returns;
        }

        /// Whether, in a project, another unit's initial thread calls `function`, which this unit
        /// defines and no other: that unit reports the entries running at its calls (#241).
        std::optional<ThreadEntrySet>
        entriesWhereInitialThreadCallsElsewhere(const llvm::Function& function,
                                                const ProgramSymbolIndex* program, std::size_t unit)
        {
            if (program == nullptr || function.isDeclaration() || function.hasLocalLinkage())
                return std::nullopt;
            return program->entriesWhereInitialThreadCallsElsewhere(programSymbol(function), unit);
        }

        /// The functions the initial thread runs: `main`, the functions another unit's initial
        /// thread calls, and every function they call.
        std::unordered_set<std::string>
        collectRootTaskFunctions(const llvm::Module& module,
                                 const std::vector<DirectCallSite>& directCallSites,
                                 const ProgramSymbolIndex* program, std::size_t unit)
        {
            std::unordered_map<std::string, std::vector<std::string>> calleesByFunction;
            for (const DirectCallSite& site : directCallSites)
                calleesByFunction[site.callerFunctionId].push_back(site.calleeFunctionId);

            std::unordered_set<std::string> rootTaskFunctions;
            std::deque<std::string> queue;
            for (const llvm::Function& function : module)
            {
                if (function.isDeclaration() ||
                    (functionId(function) != std::string(kProgramEntryFunction) &&
                     !entriesWhereInitialThreadCallsElsewhere(function, program, unit)))
                    continue;
                if (rootTaskFunctions.insert(functionId(function)).second)
                    queue.push_back(functionId(function));
            }
            while (!queue.empty())
            {
                const std::string current = std::move(queue.front());
                queue.pop_front();

                const auto calleesIt = calleesByFunction.find(current);
                if (calleesIt == calleesByFunction.end())
                    continue;

                for (const std::string& calleeId : calleesIt->second)
                {
                    if (rootTaskFunctions.insert(calleeId).second)
                        queue.push_back(calleeId);
                }
            }

            return rootTaskFunctions;
        }

        /// The threads running in each function: started there, left running by a function it
        /// calls, or already running where its callers call it. Each is carried with its handle,
        /// named in the frame of the function holding it, so that a join anywhere that names the
        /// same storage ends it. A thread whose handle cannot be named stays running, as it did
        /// before handles were followed.
        class RunningThreads
        {
          public:
            RunningThreads(const llvm::Module& module,
                           const std::vector<DirectCallSite>& directCallSites,
                           const ThreadCompletionMap& completions,
                           const ConcurrencySymbolClassifier& classifier,
                           LlvmFunctionAnalysisProvider& analyses,
                           const ProgramSymbolIndex* program, std::size_t unit)
                : directCallSites_(directCallSites), completions_(completions),
                  classifier_(classifier), analyses_(analyses), program_(program), unit_(unit),
                  includeExternalEntries_(program != nullptr),
                  selfContainedConstructors_(selfContainedThreadConstructors(module, classifier)),
                  footprints_(classifier, module.getDataLayout(), {}, /*heldToTheLanguage=*/true)
            {
                if (program_ != nullptr)
                {
                    keptElsewhere_ = program_->globalsKeptElsewhere(unit_);
                    globals_ = GlobalAddressKeeping{
                        .keptElsewhere = &keptElsewhere_,
                        .judgedNotKept = &globalsJudgedNotKept_,
                        .program = program_,
                        .judgedUnknownCode = &takenForUnknownCode_,
                    };
                }
                for (const llvm::Function& function : module)
                {
                    if (function.isDeclaration())
                        continue;
                    if (runsOnce(function))
                        globals_.entryRunningOnce = &function;
                    functionsById_.emplace(functionId(function), &function);
                    FunctionThreads& threads = functions_[&function];
                    threads.sites =
                        collectLifecycleSites(function, classifier, includeExternalEntries_);
                    threads.returns = normalReturns(function, analyses_.getDominatorTree(function));
                }

                for (const DirectCallSite& site : directCallSites_)
                {
                    if (site.call == nullptr)
                        continue;
                    if (const auto it = functions_.find(site.call->getFunction());
                        it != functions_.end() && functionOf(site.calleeFunctionId) != nullptr)
                    {
                        it->second.calls.push_back(&site);
                    }
                }

                summarizeHandles();
            }

            [[nodiscard]] const FunctionLifecycleSites&
            sitesOf(const llvm::Function& function) const
            {
                return functions_.at(&function).sites;
            }

            /// Whether the thread started at `spawn` may still be running at `point`: some path
            /// from the spawn reaches the point without passing a join of its handle, in place or
            /// through a call, or the proven completion of the spawn.
            [[nodiscard]] bool spawnIsLiveAt(const llvm::Function& function, const SpawnSite& spawn,
                                             const llvm::Instruction& point) const
            {
                return spawnReach(function, spawn).contains(point);
            }

            /// Settles what every function leaves running once it returns. Whether a handle is
            /// ambiguous comes from the summaries alone, so what a function leaves running only
            /// grows with what its callees leave running.
            void settleLeaks()
            {
                bool changed = true;
                while (changed)
                {
                    changed = false;
                    for (const auto& [function, data] : functions_)
                    {
                        ThreadInstances leaked = leakedFrom(*function);
                        ThreadInstances& known = leaked_[function];
                        if (leaked != known)
                        {
                            known = std::move(leaked);
                            changed = true;
                        }
                    }
                }
                cacheIntroductions();
            }

            /// Settles what every function receives running from the calls made to it. A function
            /// another unit's initial thread calls receives the threads that unit reports running
            /// at those calls, without a handle this unit could name. Only the entries this unit
            /// defines matter here, where their accesses are: another unit's entry runs code this
            /// one does not hold, even when a static function of this one bears its name.
            void settleInheritance()
            {
                std::unordered_map<std::string, std::string> definedBySymbol;
                for (const auto& [function, data] : functions_)
                    definedBySymbol.emplace(programSymbol(*function), functionId(*function));
                for (const auto& [function, data] : functions_)
                {
                    const std::optional<ThreadEntrySet> entries =
                        entriesWhereInitialThreadCallsElsewhere(*function, program_, unit_);
                    if (!entries.has_value())
                        continue;
                    for (const std::string& symbol : *entries)
                    {
                        if (const auto entry = definedBySymbol.find(symbol);
                            entry != definedBySymbol.end())
                            inherited_[function].insert(
                                ThreadInstance{entry->second, std::nullopt});
                    }
                }
                bool changed = true;
                while (changed)
                {
                    changed = false;
                    for (const DirectCallSite& site : directCallSites_)
                    {
                        if (site.call == nullptr)
                            continue;
                        const llvm::Function* callee = functionOf(site.calleeFunctionId);
                        if (callee == nullptr || !functions_.contains(site.call->getFunction()))
                            continue;

                        for (const ThreadInstance& instance :
                             liveAt(*site.call->getFunction(), *site.call))
                        {
                            ThreadInstance passed{instance.entryFunctionId, std::nullopt};
                            if (instance.handle.has_value())
                                passed.handle = handleAtCallee(*instance.handle, *site.call,
                                                               site.calleeFunctionId);
                            changed =
                                inherited_[callee].insert(std::move(passed)).second || changed;
                        }
                    }
                }
            }

            /// Settles the entries each function starts before it returns, itself or through the
            /// functions it calls, named in its own frame, whether or not they still run then.
            void settleStarts()
            {
                for (const auto& [function, data] : functions_)
                    starts_[function];
                bool changed = true;
                while (changed)
                {
                    changed = false;
                    for (const auto& [function, data] : functions_)
                    {
                        ThreadEntrySet& starts = starts_.at(function);
                        for (const SpawnSite& spawn : data.sites.spawns)
                            changed = starts.insert(spawn.entryFunctionId).second || changed;
                        for (const DirectCallSite* site : data.calls)
                        {
                            const auto callee = starts_.find(functionOf(site->calleeFunctionId));
                            if (callee == starts_.end())
                                continue;
                            for (const std::string& entry :
                                 atCaller(*function, *site, callee->second))
                                changed = starts.insert(entry).second || changed;
                        }
                    }
                }
            }

            /// The entries `point` starts while `instance`, running in `function`, may still run,
            /// named in the frame of `function`: a call starts them before it returns, at points
            /// its callee has not joined that thread by.
            [[nodiscard]] ThreadEntrySet startedWhileRunning(const llvm::Function& function,
                                                             const llvm::Instruction& point,
                                                             const ThreadInstance& instance) const
            {
                for (const DirectCallSite* site : functions_.at(&function).calls)
                {
                    if (site->call != &point)
                        continue;
                    const llvm::Function* callee = functionOf(site->calleeFunctionId);
                    if (callee == nullptr || !functions_.contains(callee))
                        return {};
                    std::optional<std::string> handle;
                    if (instance.handle.has_value())
                        handle =
                            handleAtCallee(*instance.handle, *site->call, site->calleeFunctionId);
                    return atCaller(function, *site, startedWhileHeld(*callee, handle));
                }
                return {};
            }

            /// Every thread running at `point`, named in the frame of `function`.
            [[nodiscard]] ThreadInstances liveAt(const llvm::Function& function,
                                                 const llvm::Instruction& point) const
            {
                ThreadInstances live = startedAt(function, point);
                live.merge(inheritedAt(function, point));
                return live;
            }

            /// Whether `site` makes at most one run in a run of its function, as `blockRuns`
            /// bounds that of its block over the `callsRunning` it.
            [[nodiscard]] bool makesOneRun(const llvm::Instruction& site) const
            {
                const llvm::BasicBlock* block = site.getParent();
                if (const auto known = makesOneRun_.find(block); known != makesOneRun_.end())
                    return known->second;
                const llvm::Function& function = *block->getParent();
                const std::optional<BlockRuns> runs =
                    blockRuns(*block, analyses_.getCycleInfo(function),
                              analyses_.getDominatorTree(function), callsRunning(function));
                return makesOneRun_[block] = runs.has_value() && runs->runs <= 1;
            }

            /// The threads running at `point` that `function` started, itself or through a call
            /// it made: no caller brings them in. None `except` starts, when it is given.
            [[nodiscard]] ThreadInstances startedAt(const llvm::Function& function,
                                                    const llvm::Instruction& point,
                                                    const SpawnSite* except = nullptr) const
            {
                ThreadInstances started;
                for (const SpawnSite& spawn : sitesOf(function).spawns)
                {
                    if (&spawn != except && spawnIsLiveAt(function, spawn, point))
                        started.insert(ThreadInstance{spawn.entryFunctionId,
                                                      spawnHandleAt(function, spawn, point)});
                }

                if (const auto calls = introducedByCalls_.find(&function);
                    calls != introducedByCalls_.end())
                {
                    for (const IntroducedThread& introduced : calls->second)
                    {
                        const Reach& reach =
                            handleReach(function, introduced.call, introduced.storage,
                                        introduced.byResult, introduced.lastRound);
                        if (!reach.contains(point))
                            continue;
                        // Where its storage still holds it on every path, the thread is named by
                        // that storage, even one filled again elsewhere: a callee's join of it
                        // ends it.
                        ThreadInstance instance = introduced.instance;
                        if (!instance.handle.has_value() && introduced.storage.has_value() &&
                            reach.namedAt(point))
                            instance.handle = introduced.storage;
                        started.insert(std::move(instance));
                    }
                }
                return started;
            }

            /// The threads running where `function` was called that are still running at `point`.
            /// One arrives named by the handle its caller holds it in. Past a start into that
            /// handle the storage holds another thread: the handle names this one no longer, here
            /// or in a function handed it, whose join of it would wait for the other.
            [[nodiscard]] ThreadInstances inheritedAt(const llvm::Function& function,
                                                      const llvm::Instruction& point) const
            {
                ThreadInstances live;
                if (const auto inherited = inherited_.find(&function);
                    inherited != inherited_.end())
                {
                    for (const ThreadInstance& instance : inherited->second)
                    {
                        const Reach& reach = handleReach(function, nullptr, instance.handle);
                        if (!reach.contains(point))
                            continue;
                        ThreadInstance held = instance;
                        if (!reach.namedAt(point))
                            held.handle.reset();
                        live.insert(std::move(held));
                    }
                }
                return live;
            }

            /// Whether anything may run beside some instruction of `function`.
            [[nodiscard]] bool mayHoldThreads(const llvm::Function& function) const
            {
                return !sitesOf(function).spawns.empty() ||
                       introducedByCalls_.contains(&function) || inherited_.contains(&function);
            }

            /// What the calls this unit makes to the functions another unit may define hand them,
            /// for the units defining them, and those functions whose address goes where this unit
            /// may call them with anything. Another unit defines the functions this one only
            /// declares, and holds a copy of those this one defines but may share: an inline or a
            /// weak function, or one defined elsewhere whose body this unit only sees. The library
            /// calls the classifier knows start, join or lock what they are handed, which the other
            /// analyses read: they are left out. What the function making a call is handed may
            /// come from another unit too, so that another unit may call it with anything unless it
            /// is local to this one.
            void reportCallsToOtherUnits(const llvm::Module& module,
                                         TaskConcurrencyResult& result) const
            {
                const llvm::DataLayout& layout = module.getDataLayout();
                for (const llvm::Function& callee : module)
                {
                    const bool definedElsewhereToo = callee.isDeclarationForLinker() ||
                                                     callee.hasLinkOnceLinkage() ||
                                                     callee.hasWeakLinkage();
                    if (!definedElsewhereToo || callee.isIntrinsic() || callee.use_empty())
                        continue;
                    const std::optional<std::vector<const llvm::CallBase*>> calls =
                        callsInSight(callee);
                    if (!calls.has_value())
                    {
                        result.functionsCalledUnseen.insert(functionId(callee));
                        continue;
                    }
                    for (const llvm::CallBase* call : *calls)
                    {
                        if (classifier_.classify(*call) != CallKind::Unknown)
                            continue;
                        std::vector<unsigned> pointers;
                        for (unsigned index = 0; index < call->arg_size(); ++index)
                        {
                            if (call->getArgOperand(index)->getType()->isPointerTy())
                                pointers.push_back(index);
                        }
                        if (pointers.empty())
                            continue;
                        const llvm::Function& caller = *call->getFunction();
                        const auto mayDesignateOne =
                            [&](const llvm::Value& first, const llvm::Value* second)
                        {
                            const OwnHandleRewrite verdict = pointersMayDesignateOneObject(
                                first, second, layout, footprints_, globalsFor(/*openWorld=*/true));
                            return verdict.always ||
                                   someCallMakesAlias(caller, verdict.ifCallersAlias, 0,
                                                      /*openWorld=*/true);
                        };
                        CallArgumentAliasing summary{.calleeFunctionId = functionId(callee)};
                        for (std::size_t one = 0; one < pointers.size(); ++one)
                        {
                            const llvm::Value& first = *call->getArgOperand(pointers[one]);
                            for (std::size_t other = one + 1; other < pointers.size(); ++other)
                            {
                                const llvm::Value& second = *call->getArgOperand(pointers[other]);
                                if (const std::optional<PlacesInOneObject> shared =
                                        placesInOneObject(first, second, layout))
                                    summary.sharedObjects.push_back(
                                        {.first = pointers[one],
                                         .second = pointers[other],
                                         .firstOffset = shared->first,
                                         .secondOffset = shared->second,
                                         .firstSize = shared->firstSize,
                                         .secondSize = shared->secondSize});
                                else if (mayDesignateOne(first, &second))
                                    summary.mayAlias.emplace_back(pointers[one], pointers[other]);
                            }
                            if (mayDesignateOne(first, nullptr))
                                summary.mayBeReadBack.push_back(pointers[one]);
                            if (const std::optional<std::vector<const llvm::GlobalVariable*>>
                                    globals = globalsDesignatedBy(first, layout))
                            {
                                for (const llvm::GlobalVariable* global : *globals)
                                    summary.mayBeGlobal.emplace_back(pointers[one],
                                                                     programSymbol(*global));
                            }
                            else
                                summary.mayBeAnyGlobal.push_back(pointers[one]);
                        }
                        result.callArgumentAliasing.push_back(std::move(summary));
                    }
                }
            }

            /// The globals other units may name whose address this unit keeps where it can be
            /// read back, for those units.
            void reportGlobalsKept(const llvm::Module& module, TaskConcurrencyResult& result) const
            {
                for (const llvm::GlobalVariable& global : module.globals())
                {
                    if (!global.hasLocalLinkage() && !global.use_empty() &&
                        globalAddressKept(global, classifier_))
                        result.globalsWithKeptAddress.insert(global.getGlobalIdentifier());
                }
            }

            /// The globals other units may name that this unit judged no unit keeps the address
            /// of.
            [[nodiscard]] const std::unordered_set<std::string>& globalsJudgedNotKept() const
            {
                return globalsJudgedNotKept_;
            }

            /// What each function this unit defines writes by other ways than the pointers it is
            /// handed, for the units whose threads call it without its body.
            void reportWritesAside(const llvm::Module& module, TaskConcurrencyResult& result) const
            {
                for (const llvm::Function& function : module)
                {
                    if (!function.isDeclaration())
                        result.writesAsideByFunction.emplace(function.getGlobalIdentifier(),
                                                             ownWritesAside(function, footprints_));
                }
            }

            /// The functions without a body here this unit's threads call, which it took for
            /// code that may write anything another unit reaches, for want of a unit telling.
            [[nodiscard]] const std::unordered_set<std::string>& takenForUnknownCode() const
            {
                return takenForUnknownCode_;
            }

            /// The functions other units may call whose threads were judged from this unit's
            /// calls alone.
            [[nodiscard]] const std::unordered_set<const llvm::Function*>&
            judgedFromTheirCalls() const
            {
                return judgedFromTheirCalls_;
            }

            [[nodiscard]] const std::unordered_map<const llvm::Function*, ThreadInstances>&
            leaked() const
            {
                return leaked_;
            }

            /// Once leaks are settled, what each function returning the identifier of a thread it
            /// leaves running returns, and each join of such a value a call returns, with that
            /// call: the joins `handleReach` ends the thread at.
            void reportReturnedIdentifiers(TaskConcurrencyResult& result) const
            {
                for (const auto& [function, instances] : leaked_)
                    for (const ThreadInstance& instance : instances)
                        if (instance.identifierOrigin != nullptr)
                            result.returnedIdentifierOrigins.emplace(function,
                                                                     instance.identifierOrigin);
                for (const auto& [function, data] : functions_)
                    for (const llvm::Instruction& instruction : llvm::instructions(*function))
                    {
                        const auto* join = llvm::dyn_cast<llvm::CallBase>(&instruction);
                        if (join == nullptr || join->arg_empty() ||
                            classifier_.classify(*join) != CallKind::PThreadJoin)
                            continue;
                        const auto* call = llvm::dyn_cast_or_null<llvm::CallBase>(
                            keptInLocals(*join->getArgOperand(0)));
                        if (call == nullptr || call->getFunction() != function)
                            continue;
                        const auto introduced = introducedByCalls_.find(function);
                        if (introduced == introducedByCalls_.end())
                            continue;
                        if (std::any_of(introduced->second.begin(), introduced->second.end(),
                                        [&](const IntroducedThread& thread)
                                        { return thread.call == call && thread.byResult; }))
                            result.joinsOfReturnedIdentifiers.emplace_back(join, call);
                    }
            }

          private:
            /// What a function does to the handles it names, in place or through the calls it
            /// makes.
            struct HandleSummary
            {
                /// Handles it may start a thread into, whether or not that thread outlives it.
                std::set<std::string> started;
                /// Handles it joins on every path to a normal return.
                std::set<std::string> joined;
                /// Handles it joins, returning that join's status as its own: a call to it is then
                /// a join whose status is the call's result.
                std::set<std::string> reported;
            };

            struct FunctionThreads
            {
                FunctionLifecycleSites sites;
                std::vector<const DirectCallSite*> calls;
                std::vector<const llvm::Instruction*> returns;
                HandleSummary summary;
            };

            [[nodiscard]] const HandleSummary& summaryOf(const DirectCallSite& site) const
            {
                return functions_.at(functionOf(site.calleeFunctionId)).summary;
            }

            [[nodiscard]] const llvm::Function* functionOf(const std::string& id) const
            {
                const auto it = functionsById_.find(id);
                return it != functionsById_.end() ? it->second : nullptr;
            }

            /// Summarizes every function, iterated to a fixed point. No set depends on what
            /// functions leave running, and each only grows.
            void summarizeHandles()
            {
                bool changed = true;
                while (changed)
                {
                    changed = false;
                    for (auto& [function, data] : functions_)
                    {
                        const llvm::DominatorTree& dominators =
                            analyses_.getDominatorTree(*function);
                        auto onEveryPath = [&](const JoinSuccess& success)
                        {
                            for (const llvm::Instruction* exit : data.returns)
                            {
                                if (!success.covers(*exit, dominators))
                                    return false;
                            }
                            return true;
                        };
                        HandleSummary& summary = data.summary;
                        for (const SpawnSite& spawn : data.sites.spawns)
                            changed = summary.started.insert(spawn.handleGroupId).second || changed;
                        for (const AdoptionSite& adoption : data.sites.adoptions)
                            changed =
                                summary.started.insert(adoption.handleGroupId).second || changed;

                        for (const JoinSite& join : data.sites.joins)
                        {
                            if (!isNameableHandle(join.handleGroupId))
                                continue;
                            if (returnsResultOf(*join.instruction))
                                changed =
                                    summary.reported.insert(join.handleGroupId).second || changed;
                            if (join.success.has_value() && onEveryPath(*join.success))
                                changed =
                                    summary.joined.insert(join.handleGroupId).second || changed;
                        }

                        for (const DirectCallSite* site : data.calls)
                        {
                            // A copy: a recursive call reads the summary being extended.
                            const HandleSummary callee = summaryOf(*site);
                            for (const std::string& calleeHandle : callee.started)
                            {
                                if (std::optional<std::string> handle = handleAtCaller(
                                        calleeHandle, site->calleeFunctionId, *site->call))
                                {
                                    changed = summary.started.insert(std::move(*handle)).second ||
                                              changed;
                                }
                            }

                            // The call is the join it reports, so its result is that join's status.
                            const std::optional<JoinSuccess> reportedSuccess =
                                callee.reported.empty()
                                    ? std::nullopt
                                    : joinSuccessOf(*site->call, CallKind::PThreadJoin);
                            for (const std::string& calleeHandle : callee.reported)
                            {
                                const std::optional<std::string> handle = handleAtCaller(
                                    calleeHandle, site->calleeFunctionId, *site->call);
                                if (!handle.has_value())
                                    continue;
                                if (returnsResultOf(*site->call))
                                    changed = summary.reported.insert(*handle).second || changed;
                                if (reportedSuccess.has_value() && onEveryPath(*reportedSuccess))
                                    changed = summary.joined.insert(*handle).second || changed;
                            }

                            if (!onEveryPath(JoinSuccess{.after = site->call}))
                                continue;
                            for (const std::string& calleeHandle : callee.joined)
                            {
                                if (std::optional<std::string> handle = handleAtCaller(
                                        calleeHandle, site->calleeFunctionId, *site->call))
                                {
                                    changed =
                                        summary.joined.insert(std::move(*handle)).second || changed;
                                }
                            }
                        }
                    }
                }
            }

            /// Calls in `function` that join `handle`, with where they have: after a call to a
            /// function that joins what it is passed on every path out, and where the caller finds
            /// the status a call reports successful.
            [[nodiscard]] const std::vector<std::pair<const llvm::Instruction*, JoinSuccess>>&
            joiningCalls(const llvm::Function& function, const std::string& handle) const
            {
                const auto key = std::pair{&function, handle};
                if (const auto cached = joiningCalls_.find(key); cached != joiningCalls_.end())
                    return cached->second;

                std::vector<std::pair<const llvm::Instruction*, JoinSuccess>> calls;
                for (const DirectCallSite* site : functions_.at(&function).calls)
                {
                    auto passes = [&](const std::set<std::string>& calleeHandles)
                    {
                        for (const std::string& calleeHandle : calleeHandles)
                        {
                            if (handleAtCaller(calleeHandle, site->calleeFunctionId, *site->call) ==
                                handle)
                                return true;
                        }
                        return false;
                    };
                    if (passes(summaryOf(*site).joined))
                        calls.emplace_back(site->call, JoinSuccess{.after = site->call});
                    else if (passes(summaryOf(*site).reported))
                    {
                        if (std::optional<JoinSuccess> success =
                                joinSuccessOf(*site->call, CallKind::PThreadJoin))
                            calls.emplace_back(site->call, *success);
                    }
                }
                return joiningCalls_.emplace(key, std::move(calls)).first->second;
            }

            /// Edges a thread started at `start` never takes: the branches that led to the start
            /// compare invariant values, and a later branch comparing the same ones goes the same way.
            void cutCorrelatedEdges(const llvm::Function& function, const llvm::Instruction& start,
                                    Kills& kills) const
            {
                const llvm::DominatorTree& dominators = analyses_.getDominatorTree(function);
                const llvm::CycleInfo& cycles = analyses_.getCycleInfo(function);
                using Condition = InvariantCondition;
                std::vector<std::pair<Condition, unsigned>> known;
                std::vector<std::pair<const llvm::BranchInst*, Condition>> branches;
                for (const llvm::BasicBlock& block : function)
                {
                    const auto* branch = llvm::dyn_cast<llvm::BranchInst>(block.getTerminator());
                    if (branch == nullptr)
                        continue;
                    const auto condition = invariantCondition(*branch, dominators, cycles);
                    if (!condition.has_value())
                        continue;
                    branches.emplace_back(branch, *condition);
                    for (unsigned taken = 0; taken < 2; ++taken)
                    {
                        const llvm::BasicBlockEdge edge(&block, branch->getSuccessor(taken));
                        if (branch->getSuccessor(0) != branch->getSuccessor(1) &&
                            dominators.dominates(edge, start.getParent()))
                            known.emplace_back(*condition, taken);
                    }
                }
                for (const auto& [branch, condition] : branches)
                {
                    for (const auto& [value, taken] : known)
                    {
                        if (value == condition)
                            kills.edges.emplace(branch->getParent(),
                                                branch->getSuccessor(1 - taken));
                    }
                }
            }

            /// Joins of `handle` in `function`, in place or through a call. For a thread
            /// `introducedBy` leaves running at its return, that call's own joins are left out:
            /// the callee joined the handle, if at all, before starting what it leaves running.
            [[nodiscard]] Kills joinsOf(const llvm::Function& function, const std::string& handle,
                                        const llvm::Instruction* introducedBy = nullptr) const
            {
                Kills kills;
                for (const JoinSite& join : sitesOf(function).joins)
                {
                    if (join.handleGroupId == handle && join.success.has_value())
                        kills.add(*join.success);
                }
                for (const auto& [call, success] : joiningCalls(function, handle))
                {
                    if (call != introducedBy)
                        kills.add(success);
                }
                return kills;
            }

            /// Where the thread `spawn` starts may still run. With `handleKept`, taking for
            /// granted that the thread leaves its handle alone, as a call that hands it no
            /// pointer into the handle's storage lets the caller do: the joins of the storage
            /// then end it.
            [[nodiscard]] const Reach& spawnReach(const llvm::Function& function,
                                                  const SpawnSite& spawn,
                                                  bool handleKept = false) const
            {
                // No handle is named this way, so the key meets no other reach.
                const auto key =
                    std::tuple{spawn.instruction, true, std::string(handleKept ? "\nkept" : "")};
                if (const auto cached = reaches_.find(key); cached != reaches_.end())
                    return cached->second;

                FloodKills kills;
                const std::optional<std::string> handle =
                    handleKept ? std::optional(spawn.handleGroupId) : spawnHandle(function, spawn);
                if (handle.has_value())
                    kills.byHandle = joinsOf(function, *handle);
                else if (!mayReplaceHandle(spawn) || keepsHandleWithinRun(spawn))
                {
                    // In place, a join ends the thread as long as its storage holds no other, or
                    // reads, in every run, the storage the creation fills, which only the
                    // creation writes then.
                    for (const JoinSite& join : sitesOf(function).joins)
                    {
                        if (join.handleGroupId == spawn.handleGroupId && join.success.has_value())
                            kills.byHandle.add(*join.success);
                    }
                }
                else if (isNameableHandle(spawn.handleGroupId) &&
                         !ambiguousIn(function, spawn.handleGroupId))
                {
                    // The thread may replace its handle: a join ends it only through a copy read
                    // before it can.
                    for (const JoinSite& join : sitesOf(function).joins)
                    {
                        if (join.handleGroupId == spawn.handleGroupId && join.success.has_value() &&
                            waitsForCopyReadBeforeTheThreadWrites(function, spawn, join))
                            kills.byHandle.add(*join.success);
                    }
                }
                for (const llvm::Instruction* restart : startSites(function, spawn.handleGroupId))
                    kills.restarts.insert(restart);
                if (const auto* call = llvm::dyn_cast<llvm::CallBase>(spawn.instruction))
                {
                    if (const auto completion = completions_.find(call);
                        completion != completions_.end() && completion->second.ended.has_value())
                        kills.always.add(*completion->second.ended);
                }
                cutCorrelatedEdges(function, *spawn.instruction, kills.always);
                return reaches_.emplace(key, flood(function, spawn.instruction, kills))
                    .first->second;
            }

            /// Where a thread `start` leaves running, or one already running on entry when
            /// `start` is null, may still run: a join of its handle ends it and, `byResult`, a join
            /// of the identifier the call `start` returns does once it succeeds. `lastRound`, the
            /// call `start` brings it out in the last run the cycle repeating it makes: it reaches
            /// no other.
            [[nodiscard]] const Reach& handleReach(const llvm::Function& function,
                                                   const llvm::Instruction* start,
                                                   const std::optional<std::string>& handle,
                                                   bool byResult = false,
                                                   bool lastRound = false) const
            {
                // No handle is named with a line break, so the marks meet no other reach.
                const auto key = std::tuple{
                    start != nullptr ? start : &*function.getEntryBlock().begin(), start == nullptr,
                    handle.value_or("\n") + std::string(byResult ? "\nresult" : "") +
                        std::string(lastRound ? "\nlast" : "")};
                if (const auto cached = reaches_.find(key); cached != reaches_.end())
                    return cached->second;
                FloodKills kills;
                if (handle.has_value())
                {
                    kills.byHandle = joinsOf(function, *handle, start);
                    for (const llvm::Instruction* restart : startSites(function, *handle))
                        kills.restarts.insert(restart);
                }
                if (byResult && start != nullptr)
                {
                    for (const llvm::Instruction& instruction : llvm::instructions(function))
                    {
                        const auto* join = llvm::dyn_cast<llvm::CallBase>(&instruction);
                        if (join == nullptr || join->arg_empty() ||
                            classifier_.classify(*join) != CallKind::PThreadJoin ||
                            keptInLocals(*join->getArgOperand(0)) != start)
                            continue;
                        if (const std::optional<JoinSuccess> success =
                                joinSuccessOf(*join, CallKind::PThreadJoin))
                            kills.always.add(*success);
                    }
                }
                // A call proven to leave its threads in a vector this function joins ends them
                // there, as a start proven so does.
                if (const auto* call = llvm::dyn_cast_or_null<llvm::CallBase>(start);
                    call != nullptr && completionCovers(function, *call, handle))
                {
                    if (const auto completion = completions_.find(call);
                        completion != completions_.end() && completion->second.ended.has_value())
                        kills.always.add(*completion->second.ended);
                }
                if (start != nullptr)
                    cutCorrelatedEdges(function, *start, kills.always);
                if (lastRound && start != nullptr)
                {
                    // Past the last run, no test of the cycles repeating the call stays in its
                    // cycle any more.
                    const std::optional<BlockRuns> runs =
                        blockRuns(*start->getParent(), analyses_.getCycleInfo(function),
                                  analyses_.getDominatorTree(function), callsRunning(function));
                    if (runs.has_value())
                        for (const auto& [test, cycle] : runs->tests)
                            for (const llvm::BasicBlock* next : llvm::successors(test))
                                if (cycle->contains(next))
                                    kills.always.edges.emplace(test, next);
                }
                return reaches_.emplace(key, flood(function, start, kills)).first->second;
            }

            /// Whether the proven completion of `call` ends a thread it leaves running in
            /// `function`, held at `handle` there. A call that creates no thread is proven to leave
            /// no thread but those its completion ends. A creation's completion ends the thread it
            /// creates, held in the object it constructs: the caller names where a callee holds a
            /// thread only through the parameter that thread was started into, so storage in that
            /// object, or in a member such as the one holding libc++'s native handle, comes from
            /// a start handed the object, the constructor's own. A thread the copy of an argument
            /// starts is handed no such parameter: it is held elsewhere, or nowhere this function
            /// can name, and may still run.
            [[nodiscard]] bool completionCovers(const llvm::Function& function,
                                                const llvm::CallBase& call,
                                                const std::optional<std::string>& handle) const
            {
                const CallKind kind = classifier_.classify(call);
                if (kind != CallKind::StdThreadCtor && kind != CallKind::PThreadCreate)
                    return true;
                if (!handle.has_value() || call.arg_empty())
                    return false;
                const std::optional<std::string> object =
                    canonicalStorageGroupId(*call.getArgOperand(0));
                return object.has_value() &&
                       (*handle == *object || handle->starts_with(*object + "["));
            }

            /// What `value` is through the locals unoptimized code keeps it in: the value the one
            /// store into such a local leaves there, for a local only that store writes and whose
            /// address goes nowhere else. Null when a local is written otherwise.
            [[nodiscard]] static const llvm::Value* keptInLocals(const llvm::Value& value)
            {
                const llvm::Value* current = &value;
                for (unsigned step = 0; step < kMaxCopyLocals; ++step)
                {
                    const auto* load = llvm::dyn_cast<llvm::LoadInst>(current);
                    if (load == nullptr || !llvm::isa<llvm::AllocaInst>(load->getPointerOperand()))
                        return current;
                    current = copiedFrom(*load);
                    if (current == nullptr)
                        return nullptr;
                }
                return nullptr;
            }

            /// What a read of a local gives when one store writes that local and its address goes
            /// nowhere else: the value stored. Null for any other read.
            [[nodiscard]] static const llvm::Value* copiedFrom(const llvm::Value& value)
            {
                const auto* load = llvm::dyn_cast<llvm::LoadInst>(&value);
                const auto* slot = load != nullptr
                                       ? llvm::dyn_cast<llvm::AllocaInst>(load->getPointerOperand())
                                       : nullptr;
                if (slot == nullptr)
                    return nullptr;
                const llvm::StoreInst* only = nullptr;
                for (const llvm::User* user : slot->users())
                {
                    if (llvm::isa<llvm::LoadInst>(user))
                        continue;
                    if (const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(user);
                        intrinsic != nullptr && (intrinsic->isLifetimeStartOrEnd() ||
                                                 llvm::isa<llvm::DbgInfoIntrinsic>(intrinsic)))
                        continue;
                    const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                    if (store == nullptr || store->getPointerOperand() != slot || only != nullptr)
                        return nullptr;
                    only = store;
                }
                return only != nullptr ? only->getValueOperand() : nullptr;
            }

            /// Whether the thread running `entry` writes through the pointer it is handed only while
            /// holding one of `locks`. The pointers followed are the one it is handed, those formed
            /// from it, those read through them, which may designate the same object, and the
            /// locals only that pointer is stored into: each store, atomic update or exchange
            /// through them must hold one of the locks, and none of them may be handed to a call,
            /// copied byte by byte, returned, or stored as a value anywhere but where such a pointer
            /// is read back.
            [[nodiscard]] bool
            writesThroughArgumentOnlyUnder(const llvm::Function& entry,
                                           const std::set<std::string>& locks) const
            {
                const llvm::DataLayout& layout = entry.getParent()->getDataLayout();
                llvm::SmallPtrSet<const llvm::Value*, 16> based;
                std::vector<const llvm::Value*> pending{entry.getArg(0)};
                while (!pending.empty())
                {
                    const llvm::Value* pointer = pending.back();
                    pending.pop_back();
                    if (!based.insert(pointer).second)
                        continue;
                    for (const llvm::User* user : pointer->users())
                    {
                        if (llvm::isa<llvm::GEPOperator, llvm::BitCastOperator, llvm::PHINode,
                                      llvm::SelectInst>(user))
                            pending.push_back(user);
                        else if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(user);
                                 load != nullptr && load->getType()->isPointerTy())
                            pending.push_back(load);
                        else if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                                 store != nullptr && store->getValueOperand() == pointer)
                        {
                            const auto* slot =
                                llvm::dyn_cast<llvm::AllocaInst>(store->getPointerOperand());
                            if (slot != nullptr)
                                for (const llvm::User* reader : slot->users())
                                    if (llvm::isa<llvm::LoadInst>(reader))
                                        pending.push_back(reader);
                        }
                    }
                }
                std::unordered_set<const llvm::Instruction*> writes;
                for (const llvm::Value* pointer : based)
                {
                    for (const llvm::Use& use : pointer->uses())
                    {
                        const llvm::User* user = use.getUser();
                        if (llvm::isa<llvm::GEPOperator, llvm::BitCastOperator, llvm::PHINode,
                                      llvm::SelectInst, llvm::LoadInst, llvm::ICmpInst>(user))
                            continue;
                        if (const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(user);
                            intrinsic != nullptr && (intrinsic->isLifetimeStartOrEnd() ||
                                                     llvm::isa<llvm::DbgInfoIntrinsic>(intrinsic)))
                            continue;
                        // An atomic update or exchange through such a pointer writes there; with
                        // the pointer as its value, it keeps it where nothing follows it.
                        if (const auto* update = llvm::dyn_cast<llvm::AtomicRMWInst>(user))
                        {
                            if (use.getOperandNo() != update->getPointerOperandIndex())
                                return false;
                            writes.insert(update);
                            continue;
                        }
                        if (const auto* exchange = llvm::dyn_cast<llvm::AtomicCmpXchgInst>(user))
                        {
                            if (use.getOperandNo() != exchange->getPointerOperandIndex())
                                return false;
                            writes.insert(exchange);
                            continue;
                        }
                        const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                        if (store == nullptr)
                            return false;
                        if (use.getOperandNo() == store->getPointerOperandIndex())
                        {
                            writes.insert(store);
                            continue;
                        }
                        // Stored as a value: only where a pointer read back is followed too.
                        const auto into =
                            constantOffsetFrom(*store->getPointerOperand(), 0, layout);
                        const bool readBack =
                            into.has_value() &&
                            (based.contains(into->first) ||
                             (llvm::isa<llvm::AllocaInst>(into->first) && into->second == 0));
                        if (!readBack)
                            return false;
                    }
                }
                if (writes.empty())
                    return true;
                const auto held =
                    LockScopeTracker(classifier_, analyses_).collectHeldLocks(entry, writes);
                for (const llvm::Instruction* write : writes)
                {
                    const auto found = held.find(write);
                    if (found == held.end() ||
                        std::none_of(found->second.begin(), found->second.end(),
                                     [&](const std::string& lock) { return locks.contains(lock); }))
                        return false;
                }
                return true;
            }

            /// Whether `first` and `second` are two plain reads of one place, around `creation` in
            /// its block: the one forming the handle's address before it, the one the copy goes
            /// through after it, with nothing between them that may write memory but `creation`
            /// itself and stores into the function's own locals. Another thread writing the place
            /// between them would race.
            [[nodiscard]] static bool sameReadAround(const llvm::Value& first,
                                                     const llvm::Value& second,
                                                     const llvm::Instruction& creation)
            {
                const auto* before = llvm::dyn_cast<llvm::LoadInst>(&first);
                const auto* after = llvm::dyn_cast<llvm::LoadInst>(&second);
                if (before == nullptr || after == nullptr || !before->isSimple() ||
                    !after->isSimple() ||
                    before->getPointerOperand() != after->getPointerOperand() ||
                    before->getParent() != creation.getParent() ||
                    after->getParent() != creation.getParent() || !before->comesBefore(&creation) ||
                    !creation.comesBefore(after))
                    return false;
                for (const llvm::Instruction* between = before->getNextNode(); between != after;
                     between = between->getNextNode())
                {
                    const auto* store = llvm::dyn_cast<llvm::StoreInst>(between);
                    if (between != &creation && between->mayWriteToMemory() &&
                        (store == nullptr || !llvm::isa<llvm::AllocaInst>(llvm::getUnderlyingObject(
                                                 store->getPointerOperand()))))
                        return false;
                }
                return true;
            }

            /// Whether the code `entry` runs, its own and that of the functions it calls, writes
            /// memory only while holding one of `locks`, or where the handle `creation` fills
            /// cannot lie. Both places are followed up to objects every frame names, the entry's
            /// parameter to what `startedBy`, the creation starting its thread, hands it: the
            /// bytes written must miss the handle's. Where a place cannot be followed so, the
            /// proof of aliasing tells it apart from the handle in the spawning function, asked
            /// of its callers when the answer rests on them, and a local of the function writing
            /// is apart while its address goes nowhere. A lock operation writes its own lock only,
            /// and a call for the thread's own identifier, or comparing two, nothing.
            /// A call to a function this unit does not define, or one another definition may
            /// replace, through a pointer, or to a thread API other than the locks, may write
            /// anywhere.
            [[nodiscard]] bool writesElsewhereOnlyUnder(const llvm::Function& entry,
                                                        const std::set<std::string>& locks,
                                                        const llvm::CallBase& creation,
                                                        const llvm::CallBase* startedBy) const
            {
                const llvm::DataLayout& layout = creation.getModule()->getDataLayout();
                const auto into =
                    [&](const llvm::Function& function) -> std::optional<std::vector<CallInto>>
                {
                    if (startedBy != nullptr && &function == &entry)
                        return std::vector{CallInto{.call = startedBy, .startsThread = true}};
                    return callsIntoInSight(function);
                };
                const auto handleRoots = rootedPlaces(
                    *creation.getArgOperand(0), 0, [this](const llvm::Function& function)
                    { return callsIntoInSight(function); }, layout);
                const std::optional<std::uint64_t> handleSize =
                    handleBytes(*creation.getArgOperand(0), layout);
                const auto apart = [&](const llvm::Value& target,
                                       std::optional<std::uint64_t> bytes,
                                       const llvm::Function& function)
                {
                    const auto targetRoots = handleRoots.has_value()
                                                 ? rootedPlaces(target, 0, into, layout)
                                                 : std::nullopt;
                    if (targetRoots.has_value())
                        return std::none_of(handleRoots->begin(), handleRoots->end(),
                                            [&](const RootedPlace& handle)
                                            {
                                                return std::any_of(
                                                    targetRoots->begin(), targetRoots->end(),
                                                    [&](const RootedPlace& written)
                                                    {
                                                        return rootedPlacesMayOverlap(
                                                            handle, handleSize, written, bytes,
                                                            classifier_, globalsFor(false));
                                                    });
                                            });
                    const auto* local =
                        llvm::dyn_cast<llvm::AllocaInst>(llvm::getUnderlyingObject(&target));
                    if (local != nullptr && local->getFunction() == &function &&
                        !llvm::PointerMayBeCaptured(local, /*ReturnCaptures=*/true,
                                                    /*StoreCaptures=*/true))
                        return true;
                    const OwnHandleRewrite verdict =
                        pointersMayDesignateOneObject(*creation.getArgOperand(0), &target, layout,
                                                      footprints_, globalsFor(/*openWorld=*/false));
                    return !verdict.always &&
                           !someCallMakesAlias(*creation.getFunction(), verdict.ifCallersAlias, 0);
                };
                const auto bytesOf =
                    [&layout](const llvm::Type& type) -> std::optional<std::uint64_t>
                {
                    const llvm::TypeSize size =
                        layout.getTypeStoreSize(const_cast<llvm::Type*>(&type));
                    if (size.isScalable())
                        return std::nullopt;
                    return size.getFixedValue();
                };
                std::vector<const llvm::Function*> pending{&entry};
                std::set<const llvm::Function*> seen;
                while (!pending.empty())
                {
                    const llvm::Function* function = pending.back();
                    pending.pop_back();
                    if (!seen.insert(function).second)
                        continue;
                    struct Written
                    {
                        const llvm::Value* target = nullptr;
                        std::optional<std::uint64_t> bytes;
                    };
                    std::unordered_map<const llvm::Instruction*, Written> writes;
                    for (const llvm::Instruction& instruction : llvm::instructions(*function))
                    {
                        if (!instruction.mayWriteToMemory() ||
                            llvm::isa<llvm::FenceInst>(instruction))
                            continue;
                        if (const auto* intrinsic =
                                llvm::dyn_cast<llvm::IntrinsicInst>(&instruction);
                            intrinsic != nullptr && (intrinsic->isLifetimeStartOrEnd() ||
                                                     llvm::isa<llvm::DbgInfoIntrinsic>(intrinsic)))
                            continue;
                        if (const auto* transfer = llvm::dyn_cast<llvm::MemIntrinsic>(&instruction))
                        {
                            const auto* length =
                                llvm::dyn_cast<llvm::ConstantInt>(transfer->getLength());
                            writes.emplace(
                                &instruction,
                                Written{.target = transfer->getRawDest(),
                                        .bytes = length != nullptr
                                                     ? std::optional(length->getZExtValue())
                                                     : std::nullopt});
                        }
                        else if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction))
                            writes.emplace(
                                &instruction,
                                Written{.target = store->getPointerOperand(),
                                        .bytes = bytesOf(*store->getValueOperand()->getType())});
                        else if (const auto* update =
                                     llvm::dyn_cast<llvm::AtomicRMWInst>(&instruction))
                            writes.emplace(
                                &instruction,
                                Written{.target = update->getPointerOperand(),
                                        .bytes = bytesOf(*update->getValOperand()->getType())});
                        else if (const auto* exchange =
                                     llvm::dyn_cast<llvm::AtomicCmpXchgInst>(&instruction))
                            writes.emplace(&instruction,
                                           Written{.target = exchange->getPointerOperand(),
                                                   .bytes = bytesOf(
                                                       *exchange->getNewValOperand()->getType())});
                        else if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction))
                        {
                            switch (classifier_.classify(*call))
                            {
                            case CallKind::PThreadMutexLock:
                            case CallKind::PThreadMutexUnlock:
                            case CallKind::PThreadMutexTryLock:
                            case CallKind::PThreadRwLockAcquire:
                            case CallKind::PThreadRwLockTryAcquire:
                            case CallKind::PThreadRwLockUnlock:
                            case CallKind::PThreadSpinLock:
                            case CallKind::PThreadSpinUnlock:
                            case CallKind::PThreadSpinTryLock:
                                continue;
                            case CallKind::Unknown:
                                break;
                            default:
                                return false;
                            }
                            // Asking for its own identifier, or comparing two, writes nothing.
                            if (classifier_.identifiesCallingThread(*call) ||
                                classifier_.comparesThreadIdentifiers(*call))
                                continue;
                            const llvm::Function* callee = classifier_.directCallee(*call);
                            if (callee == nullptr || callee->isDeclaration() ||
                                callee->isInterposable())
                                return false;
                            pending.push_back(callee);
                        }
                        else
                            return false;
                    }
                    std::unordered_set<const llvm::Instruction*> sites;
                    for (const auto& [write, written] : writes)
                        sites.insert(write);
                    const auto held =
                        LockScopeTracker(classifier_, analyses_).collectHeldLocks(*function, sites);
                    for (const auto& [write, written] : writes)
                    {
                        const auto found = held.find(write);
                        if (found != held.end() &&
                            std::any_of(found->second.begin(), found->second.end(),
                                        [&](const std::string& lock)
                                        { return locks.contains(lock); }))
                            continue;
                        if (!apart(*written.target, written.bytes, *function))
                            return false;
                    }
                }
                return true;
            }

            /// Whether `join` waits for the thread `spawn` starts through a copy of the handle,
            /// although the thread may replace its handle: whether the identifier it is given is
            /// one `identifiesThread` proves.
            [[nodiscard]] bool waitsForCopyReadBeforeTheThreadWrites(const llvm::Function& function,
                                                                     const SpawnSite& spawn,
                                                                     const JoinSite& join) const
            {
                const auto* waits = llvm::dyn_cast<llvm::CallBase>(join.instruction);
                return waits != nullptr && waits->arg_size() != 0 &&
                       classifier_.classify(*waits) == CallKind::PThreadJoin &&
                       identifiesThread(function, spawn, *waits->getArgOperand(0));
            }

            /// Whether `identifier`, through the locals it is kept in, is the identifier of the
            /// thread `spawn` starts, although that thread may replace its handle. It is a copy of
            /// the handle read in the block of the spawn, after it, with nothing between them that
            /// may write memory but the function's own locals, while a lock held at the spawn is
            /// still held; the thread runs an entry this unit defines and no other definition
            /// replaces, and writes through the pointer it is handed only while holding that lock;
            /// it, and every other thread this unit starts, writes anywhere else only under that
            /// lock or where the handle cannot lie. Whatever writes the handle does so once the
            /// spawning function has released the lock, after the copy: the copy holds the
            /// identifier the spawn stored. Within a project, a thread another unit starts may
            /// write the handle unseen: the proof is refused there unless `outOfOtherUnitsReach`.
            [[nodiscard]] bool identifiesThread(const llvm::Function& function,
                                                const SpawnSite& spawn,
                                                const llvm::Value& identifier) const
            {
                constexpr unsigned kThreadArgumentOperand = 3;
                const auto* creation = llvm::dyn_cast<llvm::CallBase>(spawn.instruction);
                if (creation == nullptr || creation->arg_size() <= kThreadArgumentOperand ||
                    classifier_.classify(*creation) != CallKind::PThreadCreate ||
                    (program_ != nullptr && !outOfOtherUnitsReach(*creation)))
                    return false;
                const std::optional<std::vector<const llvm::Function*>> entries =
                    entriesRunBy(function, spawn);
                if (!entries.has_value() || entries->empty() ||
                    std::any_of(entries->begin(), entries->end(),
                                [](const llvm::Function* entry)
                                {
                                    return entry == nullptr || entry->isDeclaration() ||
                                           entry->isInterposable() || entry->isVarArg() ||
                                           entry->arg_empty();
                                }))
                    return false;
                const llvm::Value* waited = keptInLocals(identifier);
                const auto* copy = llvm::dyn_cast_or_null<llvm::LoadInst>(waited);
                if (copy == nullptr || !copy->isSimple() ||
                    copy->getParent() != creation->getParent() || !creation->comesBefore(copy))
                    return false;
                const llvm::DataLayout& layout = function.getParent()->getDataLayout();
                const auto handle = constantOffsetFrom(*creation->getArgOperand(0), 0, layout);
                const auto read = constantOffsetFrom(*copy->getPointerOperand(), 0, layout);
                if (!handle.has_value() || !read.has_value() || handle->second != read->second ||
                    (handle->first != read->first &&
                     !sameReadAround(*handle->first, *read->first, *creation)))
                    return false;
                // Between the spawn and the copy, only stores into other locals than the one the
                // handle may lie in.
                const llvm::Value* storage = llvm::getUnderlyingObject(handle->first);
                for (const llvm::Instruction* between = creation->getNextNode(); between != copy;
                     between = between->getNextNode())
                {
                    const auto* store = llvm::dyn_cast<llvm::StoreInst>(between);
                    const llvm::Value* written =
                        store != nullptr ? llvm::getUnderlyingObject(store->getPointerOperand())
                                         : nullptr;
                    if (between->mayWriteToMemory() &&
                        (written == nullptr || !llvm::isa<llvm::AllocaInst>(written) ||
                         written == storage))
                        return false;
                }
                const auto held = LockScopeTracker(classifier_, analyses_)
                                      .collectHeldLocks(function, {creation, copy});
                const auto atCreation = held.find(creation);
                const auto atCopy = held.find(copy);
                if (atCreation == held.end() || atCopy == held.end())
                    return false;
                std::set<std::string> locks;
                std::set_intersection(atCreation->second.begin(), atCreation->second.end(),
                                      atCopy->second.begin(), atCopy->second.end(),
                                      std::inserter(locks, locks.end()));
                if (locks.empty())
                    return false;
                for (const llvm::Function* entry : *entries)
                {
                    if (!writesThroughArgumentOnlyUnder(*entry, locks) ||
                        !writesElsewhereOnlyUnder(*entry, locks, *creation, creation))
                        return false;
                }
                // Any other thread this unit starts may write the handle before the copy, as
                // another instance of this one may.
                for (const auto& [starting, data] : functions_)
                {
                    for (const SpawnSite& other : sitesOf(*starting).spawns)
                    {
                        if (other.instruction == spawn.instruction)
                            continue;
                        const std::optional<std::vector<const llvm::Function*>> runs =
                            entriesRunBy(*starting, other);
                        const auto* starts = llvm::dyn_cast<llvm::CallBase>(other.instruction);
                        if (!runs.has_value() ||
                            std::any_of(runs->begin(), runs->end(),
                                        [&](const llvm::Function* entry)
                                        {
                                            return entry == nullptr || entry->isDeclaration() ||
                                                   entry->isInterposable() ||
                                                   !writesElsewhereOnlyUnder(*entry, locks,
                                                                             *creation, starts);
                                        }))
                            return false;
                    }
                }
                // Where the spawning function may run in a thread started here, the initial thread
                // runs beside it, and may write the handle too.
                if (mayRunInStartedThread(function))
                {
                    const llvm::Function* initial = functionOf(std::string(kProgramEntryFunction));
                    if (initial == nullptr || initial->isDeclaration() ||
                        !writesElsewhereOnlyUnder(*initial, locks, *creation, nullptr))
                        return false;
                }
                return true;
            }

            /// Whether no other unit can reach the handle `creation` fills: whatever call runs the
            /// function lies in this unit, and the handle in a local whose address goes nowhere it
            /// may be read back from.
            [[nodiscard]] bool outOfOtherUnitsReach(const llvm::CallBase& creation) const
            {
                const llvm::DataLayout& layout = creation.getModule()->getDataLayout();
                const llvm::Value& handle = *creation.getArgOperand(0);
                const auto roots = rootedPlaces(
                    handle, 0, [this](const llvm::Function& called)
                    { return calledOnlyHere(called) ? callsIntoInSight(called) : std::nullopt; },
                    layout);
                return roots.has_value() &&
                       std::all_of(
                           roots->begin(), roots->end(),
                           [&](const RootedPlace& root)
                           {
                               return llvm::isa_and_nonnull<llvm::AllocaInst>(root.object) &&
                                      !rootedPlacesMayOverlap(root, handleBytes(handle, layout),
                                                              RootedPlace{}, std::nullopt,
                                                              classifier_, globalsFor(false));
                           });
            }

            /// The calls that may run `function`: those naming it, those made through a local
            /// written once with its address and only read to be called, and the creations starting
            /// it as a thread's entry. Nothing when its address goes anywhere else.
            [[nodiscard]] std::optional<std::vector<CallInto>>
            callsIntoInSight(const llvm::Function& function) const
            {
                constexpr unsigned kRoutineOperand = 2;
                std::vector<CallInto> calls;
                for (const llvm::Use& use : function.uses())
                {
                    const llvm::User* user = use.getUser();
                    if (const auto* call = llvm::dyn_cast<llvm::CallBase>(user))
                    {
                        if (call->isCallee(&use))
                            calls.push_back(CallInto{.call = call});
                        else if (call->isArgOperand(&use) &&
                                 call->getArgOperandNo(&use) == kRoutineOperand &&
                                 classifier_.classify(*call) == CallKind::PThreadCreate)
                            calls.push_back(CallInto{.call = call, .startsThread = true});
                        else
                            return std::nullopt;
                        continue;
                    }
                    const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                    const auto* slot =
                        store != nullptr && store->getValueOperand() == &function
                            ? llvm::dyn_cast<llvm::AllocaInst>(store->getPointerOperand())
                            : nullptr;
                    if (slot == nullptr)
                        return std::nullopt;
                    for (const llvm::User* reader : slot->users())
                    {
                        if (reader == store)
                            continue;
                        const auto* read = llvm::dyn_cast<llvm::LoadInst>(reader);
                        if (read == nullptr)
                            return std::nullopt;
                        for (const llvm::Use& readUse : read->uses())
                        {
                            const auto* call = llvm::dyn_cast<llvm::CallBase>(readUse.getUser());
                            if (call == nullptr || !call->isCallee(&readUse))
                                return std::nullopt;
                            calls.push_back(CallInto{.call = call});
                        }
                    }
                }
                return calls;
            }

            /// Whether `function` may run in a thread a creation of this unit starts: some chain of
            /// calls leads to it from such an entry, or from a caller this unit does not show.
            [[nodiscard]] bool mayRunInStartedThread(const llvm::Function& function) const
            {
                std::vector<const llvm::Function*> pending{&function};
                std::set<const llvm::Function*> seen;
                while (!pending.empty())
                {
                    const llvm::Function* current = pending.back();
                    pending.pop_back();
                    if (!seen.insert(current).second)
                        continue;
                    const std::optional<std::vector<CallInto>> calls = callsIntoInSight(*current);
                    if (!calls.has_value())
                        return true;
                    if (calls->empty() && functionId(*current) != kProgramEntryFunction)
                        return true;
                    for (const CallInto& into : *calls)
                    {
                        if (into.startsThread)
                            return true;
                        pending.push_back(into.call->getFunction());
                    }
                }
                return false;
            }

            /// The entries the thread `spawn` starts in `function` may run: the one it names, or
            /// those `settledEntries` finds for an entry the function is handed. Nothing when
            /// they are not all known.
            [[nodiscard]] std::optional<std::vector<const llvm::Function*>>
            entriesRunBy(const llvm::Function& function, const SpawnSite& spawn) const
            {
                if (isParameterEntry(spawn.entryFunctionId))
                    return settledEntries(spawn.entryFunctionId, functionId(function));
                const llvm::Function* entry = functionOf(spawn.entryFunctionId);
                if (entry == nullptr)
                    return std::nullopt;
                return std::vector{entry};
            }

            /// The handle a thread started in `function` can be matched on there: none when the
            /// path to it is not nameable, or when the same storage receives more than one thread,
            /// since a join then ends only the last.
            [[nodiscard]] std::optional<std::string> spawnHandle(const llvm::Function& function,
                                                                 const SpawnSite& spawn) const
            {
                if (!isNameableHandle(spawn.handleGroupId) ||
                    ambiguousIn(function, spawn.handleGroupId) || mayReplaceHandle(spawn))
                {
                    return std::nullopt;
                }
                return spawn.handleGroupId;
            }

            /// The handle the thread `spawn` starts is matched on at `point`: the one every point
            /// names it by or, for storage that receives other threads too, that storage at the
            /// one call its completion is proven to rest on. The proof says the storage still
            /// holds this thread when that call is made, and that the function called changes it
            /// before none of its joins: a join of the handle it is handed waits for this thread.
            /// No other point is told so. The join must have ended the thread on every path to a
            /// return, no start this analysis counts into the storage may lie between the spawn
            /// and the call, and the thread must not be one that may write its own handle.
            [[nodiscard]] std::optional<std::string>
            spawnHandleAt(const llvm::Function& function, const SpawnSite& spawn,
                          const llvm::Instruction& point) const
            {
                if (std::optional<std::string> handle = spawnHandle(function, spawn))
                    return handle;
                if (!isNameableHandle(spawn.handleGroupId) || mayReplaceHandle(spawn))
                    return std::nullopt;
                const auto* creation = llvm::dyn_cast<llvm::CallBase>(spawn.instruction);
                const auto completion =
                    creation != nullptr ? completions_.find(creation) : completions_.end();
                if (completion == completions_.end() || !completion->second.ended.has_value() ||
                    completion->second.joinedBy != &point ||
                    !spawnReach(function, spawn).namedAt(point))
                    return std::nullopt;
                return spawn.handleGroupId;
            }

            /// Whether the thread `spawn` starts is handed the storage of its own handle and may
            /// write that handle, on some call of the function starting it: a join of the handle
            /// may then wait for another thread, so none ends it, in place or through a call, and
            /// no frame names it by the handle. The completion analysis refuses such a thread's
            /// completion on the same grounds, except for a local storage the creating function
            /// joins directly and hands nothing else: that join ends the thread whatever the
            /// thread writes, so a thread replacing its handle there is missed (#210). The answer
            /// holds for the spawn whichever call runs it, so a call handing objects that keep
            /// the thread from its handle loses the function's own joins too when another call
            /// hands it some that do not (#240); what such a call brings out to its caller is
            /// settled there, by `mayRewriteOwnHandleAt`. A function every call runs first, as
            /// `runsOnlyFirst` holds, has no run but its first, which `firstRunRewriteOf` judges.
            [[nodiscard]] bool mayRewriteOwnHandle(const SpawnSite& spawn) const
            {
                const auto* creation = llvm::dyn_cast<llvm::CallBase>(spawn.instruction);
                if (creation == nullptr)
                    return false;
                if (const auto known = rewritesOwnHandle_.find(creation);
                    known != rewritesOwnHandle_.end())
                    return known->second;
                const OwnHandleRewrite& rewrite = runsOnlyFirst(*creation->getFunction())
                                                      ? firstRunRewriteOf(spawn)
                                                      : ownHandleRewriteOf(spawn);
                const bool may = rewrite.always || someCallMakesAlias(*creation->getFunction(),
                                                                      rewrite.ifCallersAlias, 0);
                rewritesOwnHandle_.emplace(creation, may);
                return may;
            }

            /// The same for the thread the call `site` makes `spawn` start: what that call
            /// passes answers the questions the starting function leaves to its callers, and
            /// what is left to the callers of the function making the call is asked of all of
            /// them. A call running that function first is answered for that run, as
            /// `firstRunRewriteOf` judges it.
            [[nodiscard]] bool mayRewriteOwnHandleAt(const SpawnSite& spawn,
                                                     const DirectCallSite& site) const
            {
                const llvm::Function* callee = functionOf(site.calleeFunctionId);
                return rewritesAt(site, site.call != nullptr &&
                                                callee == spawn.instruction->getFunction() &&
                                                runsFirst(*site.call, *callee)
                                            ? firstRunRewriteOf(spawn)
                                            : ownHandleRewriteOf(spawn));
            }

            /// Whether the thread a start in the callee of `site` makes may replace its own handle
            /// on that call, as `rewrite` decides it for the callee: what the call passes answers
            /// the questions the callee leaves to its callers.
            [[nodiscard]] bool rewritesAt(const DirectCallSite& site,
                                          const OwnHandleRewrite& rewrite) const
            {
                const llvm::Function* callee = functionOf(site.calleeFunctionId);
                return rewrite.always || site.call == nullptr || callee == nullptr ||
                       callMakesAlias(*site.call, *callee, rewrite.ifCallersAlias, 0);
            }

            /// What decides whether the thread `spawn` starts may replace its own handle. An
            /// entry the spawn takes from a parameter is each one the calls settle there: the
            /// thread may write its handle when one of them may, and an entry that cannot be
            /// named may write anywhere.
            [[nodiscard]] const OwnHandleRewrite& ownHandleRewriteOf(const SpawnSite& spawn) const
            {
                static const OwnHandleRewrite kNever;
                const auto* creation = llvm::dyn_cast<llvm::CallBase>(spawn.instruction);
                if (creation == nullptr)
                    return kNever;
                if (const auto known = ownHandleRewrites_.find(creation);
                    known != ownHandleRewrites_.end())
                    return known->second;
                return ownHandleRewrites_
                    .emplace(creation, rewriteOf(spawn, *creation, globalsFor(/*openWorld=*/false)))
                    .first->second;
            }

            /// The same in the first run of the function making `spawn`, which a call `runsFirst`
            /// holds of starts: no earlier run of that function left anything in a static global,
            /// so that its run follows its own order there, as the program's entry does (#241).
            [[nodiscard]] const OwnHandleRewrite& firstRunRewriteOf(const SpawnSite& spawn) const
            {
                static const OwnHandleRewrite kNever;
                const auto* creation = llvm::dyn_cast<llvm::CallBase>(spawn.instruction);
                if (creation == nullptr)
                    return kNever;
                if (const auto known = firstRunRewrites_.find(creation);
                    known != firstRunRewrites_.end())
                    return known->second;
                GlobalAddressKeeping firstRun = globals_;
                firstRun.firstRunOf = creation->getFunction();
                return firstRunRewrites_.emplace(creation, rewriteOf(spawn, *creation, &firstRun))
                    .first->second;
            }

            /// What `ownHandleRewriteOf` answers, with what `globals` tells of static globals.
            [[nodiscard]] OwnHandleRewrite rewriteOf(const SpawnSite& spawn,
                                                     const llvm::CallBase& creation,
                                                     const GlobalAddressKeeping* globals) const
            {
                const CallKind kind = classifier_.classify(creation);
                const auto with = [&](const llvm::Function* entry)
                { return ownHandleRewriteBy(creation, kind, entry, footprints_, globals); };
                OwnHandleRewrite rewrite;
                if (!isParameterEntry(spawn.entryFunctionId))
                    rewrite = with(entryNamedBy(creation));
                else
                {
                    // Whatever entry the calls settle, the thread reaches its handle only through
                    // a pointer the creation hands it that may point into the handle's storage.
                    rewrite = with(nullptr);
                    const std::optional<std::vector<const llvm::Function*>> entries =
                        rewrite.always || !rewrite.ifCallersAlias.empty()
                            ? settledEntries(spawn.entryFunctionId,
                                             functionId(*creation.getFunction()))
                            : std::nullopt;
                    if (entries.has_value())
                    {
                        rewrite = {};
                        for (const llvm::Function* entry : *entries)
                        {
                            OwnHandleRewrite settled = with(entry);
                            rewrite.always = rewrite.always || settled.always;
                            rewrite.ifCallersAlias.insert(rewrite.ifCallersAlias.end(),
                                                          settled.ifCallersAlias.begin(),
                                                          settled.ifCallersAlias.end());
                        }
                        if (rewrite.always)
                            rewrite.ifCallersAlias.clear();
                    }
                }
                return rewrite;
            }

            /// Whether the handle `spawn` fills may hold another thread when one of its joins
            /// runs: the thread it starts may replace it, or, once that thread publishes a pointer
            /// in the object it is handed, another thread may, as `othersMayReplaceHandle` tells.
            [[nodiscard]] bool mayReplaceHandle(const SpawnSite& spawn) const
            {
                return mayRewriteOwnHandle(spawn) || othersMayReplaceHandle(spawn);
            }

            /// Whether every join of the handle `spawn` fills, in the function starting it, waits
            /// for the thread it starts, though that thread may replace its handle in some run:
            /// the function reaches the handle through a pointer it reads from a static global's
            /// field and rewrites from one run to the next (#241). Its runs follow one another, as
            /// `runsOneAtATime` holds, and each read the handle's address and the joins' copies go
            /// through settles there for the rest of the run, as `fieldRead` judges it: no write
            /// of the field follows any of them, so all find the same pointer, and each copy,
            /// which the creation comes before, reads the storage the creation fills. Neither the
            /// thread, in any of the objects the field may lead to, as `ownHandleRewriteBy` judges
            /// them all, nor another thread, as `othersMayReplaceHandle` tells, may write that
            /// storage, nor another start, as the function makes none, in place or through a
            /// call. A store of something else than a thread into the storage goes unjudged, as
            /// for any handle.
            [[nodiscard]] bool keepsHandleWithinRun(const SpawnSite& spawn) const
            {
                const auto* creation = llvm::dyn_cast<llvm::CallBase>(spawn.instruction);
                if (creation == nullptr || creation->arg_empty() ||
                    classifier_.classify(*creation) != CallKind::PThreadCreate ||
                    !isNameableHandle(spawn.handleGroupId))
                    return false;
                const llvm::Function& function = *creation->getFunction();
                if (!runsOneAtATime(function) || !startsOnly(function, spawn) ||
                    othersMayReplaceHandle(spawn))
                    return false;
                GlobalAddressKeeping withinRun = globals_;
                withinRun.runningOneAtATime = &function;
                const llvm::DataLayout& layout = function.getParent()->getDataLayout();
                // The field a handle's address is read from, with the distance past the pointer
                // read, when that read settles for the rest of the run.
                const auto settledPlace = [&](const llvm::Value& address)
                    -> std::optional<std::tuple<const llvm::Value*, std::int64_t, std::int64_t>>
                {
                    const auto handle = constantOffsetFrom(address, 0, layout);
                    const auto* read = handle.has_value()
                                           ? llvm::dyn_cast<llvm::LoadInst>(handle->first)
                                           : nullptr;
                    if (read == nullptr || !read->isSimple())
                        return std::nullopt;
                    const auto field = constantOffsetFrom(*read->getPointerOperand(), 0, layout);
                    const auto* global = field.has_value()
                                             ? llvm::dyn_cast<llvm::GlobalVariable>(field->first)
                                             : nullptr;
                    if (global == nullptr ||
                        !fieldRead(*global, field->second, layout.getTypeStoreSize(read->getType()),
                                   *read, footprints_, &withinRun)
                             .settled.has_value())
                        return std::nullopt;
                    return std::tuple{field->first, field->second, handle->second};
                };
                const auto filled = settledPlace(*creation->getArgOperand(0));
                if (!filled.has_value())
                    return false;
                const llvm::DominatorTree& dominators = analyses_.getDominatorTree(function);
                for (const JoinSite& join : sitesOf(function).joins)
                {
                    if (join.handleGroupId != spawn.handleGroupId || !join.success.has_value())
                        continue;
                    const auto* waits = llvm::dyn_cast<llvm::CallBase>(join.instruction);
                    const auto* copy = waits != nullptr && waits->arg_size() != 0 &&
                                               classifier_.classify(*waits) == CallKind::PThreadJoin
                                           ? llvm::dyn_cast_or_null<llvm::LoadInst>(
                                                 keptInLocals(*waits->getArgOperand(0)))
                                           : nullptr;
                    if (copy == nullptr || !copy->isSimple() ||
                        !dominators.dominates(creation, copy) ||
                        settledPlace(*copy->getPointerOperand()) != filled)
                        return false;
                }
                const OwnHandleRewrite rewrite = rewriteOf(spawn, *creation, &withinRun);
                return !rewrite.always && !someCallMakesAlias(function, rewrite.ifCallersAlias, 0);
            }

            /// Whether a thread other than those `spawn` starts may write the bytes of their
            /// handle, once the thread `spawn` starts publishes a pointer in the object it is
            /// handed, as `ParameterFootprint::publishes` tells: whoever follows that copy may
            /// replace the handle, and a join of it then waits for whatever thread is installed
            /// there. Another thread this unit starts may, as `mayRewriteOwnHandle` judges a
            /// thread's own handle: through what its creation hands it, the places it writes
            /// aside or code without a body here. A creation in the function making `spawn` is
            /// judged in that frame; one elsewhere, through the objects both pointers lead to.
            /// Which thread runs first is not asked. A thread that publishes nothing is judged on
            /// its own, as before, and the threads code this unit does not see starts are not
            /// judged, alone or in a project.
            [[nodiscard]] bool othersMayReplaceHandle(const SpawnSite& spawn) const
            {
                const auto* creation = llvm::dyn_cast<llvm::CallBase>(spawn.instruction);
                if (creation == nullptr || creation->arg_empty())
                    return false;
                if (const auto known = othersReplaceHandle_.find(creation);
                    known != othersReplaceHandle_.end())
                    return known->second;
                bool may = false;
                if (!publishes(spawn))
                {
                    othersReplaceHandle_.emplace(creation, may);
                    return may;
                }
                for (const auto& [starting, data] : functions_)
                {
                    for (const SpawnSite& other : sitesOf(*starting).spawns)
                    {
                        if (other.instruction != spawn.instruction &&
                            otherMayWriteHandle(*creation, *starting, other))
                            may = true;
                    }
                }
                // So may the function making the creation and the ones running it, which run on
                // beside the thread: what they write past a pointer read out of the thread's
                // object may be the handle the copy leads to.
                const llvm::Function& function = *creation->getFunction();
                if (!may)
                {
                    const auto callsInto = [this](const llvm::Function& called)
                    { return callsIntoInSight(called); };
                    const auto writtenBeforeStart = [this, creation](const llvm::Instruction& write)
                    { return runsOnlyBefore(write, *creation); };
                    const OwnHandleRewrite verdict = writesPastReadOut(
                        *creation, runsBeside(function), callsInto, writtenBeforeStart, footprints_,
                        globalsFor(/*openWorld=*/false));
                    may = verdict.always || someCallMakesAlias(function, verdict.ifCallersAlias, 0);
                }
                othersReplaceHandle_.emplace(creation, may);
                return may;
            }

            /// Whether `instruction` runs only before `creation`: both lie in a function that
            /// `runsAtMostOnce`, and `runsOnlyBeforeCreation` holds of them in its run.
            [[nodiscard]] bool runsOnlyBefore(const llvm::Instruction& instruction,
                                              const llvm::CallBase& creation) const
            {
                const llvm::Function& function = *creation.getFunction();
                if (instruction.getFunction() != &function || !runsAtMostOnce(function))
                    return false;
                return runsOnlyBeforeCreation(instruction, creation,
                                              analyses_.getDominatorTree(function),
                                              analyses_.getLoopInfo(function));
            }

            /// Whether `function` runs once: it is the program's entry, no call shows here and no
            /// other unit of a project names it. Run alone, a unit takes its entry for the
            /// program's, as everywhere else.
            [[nodiscard]] bool runsOnce(const llvm::Function& function) const
            {
                if (functionId(function) != kProgramEntryFunction)
                    return false;
                const std::optional<std::vector<CallInto>> calls = callsIntoInSight(function);
                if (!calls.has_value() || !calls->empty() ||
                    (program_ != nullptr &&
                     program_->appearsInSeveralUnits(programSymbol(function))))
                    return false;
                // Taken from this unit alone: a unit of the project not yet known may call it.
                judgedFromTheirCalls_.insert(&function);
                return true;
            }

            /// Whether every call that may run `function` lies in this unit: it is local to the
            /// unit, or, in a project, no other unit names it. Run alone, a unit leaves a function
            /// other units may call to them.
            [[nodiscard]] bool calledOnlyHere(const llvm::Function& function) const
            {
                if (function.hasLocalLinkage())
                    return true;
                if (program_ == nullptr || program_->appearsInSeveralUnits(programSymbol(function)))
                    return false;
                // Taken from the units known so far: one not yet known may call it.
                judgedFromTheirCalls_.insert(&function);
                return true;
            }

            /// Every call that may run `function`, as `blockRuns` takes them: none when some may
            /// not show or `calledOnlyHere` fails, and a null one for a creation starting it as a
            /// thread's entry, whose values none tells.
            [[nodiscard]] std::vector<const llvm::CallBase*>
            callsRunning(const llvm::Function& function) const
            {
                if (!calledOnlyHere(function))
                    return {};
                const std::optional<std::vector<CallInto>> calls = callsIntoInSight(function);
                if (!calls.has_value())
                    return {};
                std::vector<const llvm::CallBase*> running;
                for (const CallInto& into : *calls)
                    running.push_back(into.startsThread ? nullptr : into.call);
                return running;
            }

            /// Whether no run of `function` may overlap another: every chain of calls running it
            /// starts at the program's entry, which runs once, through functions `calledOnlyHere`,
            /// none started as a thread nor called otherwise than in sight, and none passes through
            /// `function` itself. Its runs then follow one another in the entry's thread, none
            /// within another (#241).
            [[nodiscard]] bool runsOneAtATime(const llvm::Function& function) const
            {
                std::vector<const llvm::Function*> pending{&function};
                std::set<const llvm::Function*> seen{&function};
                while (!pending.empty())
                {
                    const llvm::Function* current = pending.back();
                    pending.pop_back();
                    if (current != &function && runsOnce(*current))
                        continue;
                    const std::optional<std::vector<CallInto>> calls =
                        calledOnlyHere(*current) ? callsIntoInSight(*current) : std::nullopt;
                    if (!calls.has_value() || calls->empty())
                        return false;
                    for (const CallInto& into : *calls)
                    {
                        const llvm::Function* caller = into.call->getFunction();
                        if (into.startsThread || caller == &function)
                            return false;
                        if (seen.insert(caller).second)
                            pending.push_back(caller);
                    }
                }
                return true;
            }

            /// The runs `call` makes of `callee` when its first run is the first in the program,
            /// with no other run of it before or beside: one for a call no cycle repeats, two for
            /// one a cycle of its caller repeats twice, as `blockRuns` bounds it, whose second and
            /// last run is the callee's second. The caller `runsAtMostOnce` and calls nothing
            /// returning twice; the callee is `calledOnlyHere`, and every call that may run it
            /// lies in that caller too, none a thread's start, from none of which but `call`
            /// itself a path leads to `call` (#241). Nothing otherwise.
            [[nodiscard]] std::optional<unsigned> firstRunRounds(const llvm::CallBase& call,
                                                                 const llvm::Function& callee) const
            {
                const llvm::Function& caller = *call.getFunction();
                if (!calledOnlyHere(callee) || caller.callsFunctionThatReturnsTwice() ||
                    !runsAtMostOnce(caller))
                    return std::nullopt;
                const llvm::LoopInfo& loops = analyses_.getLoopInfo(caller);
                const llvm::DominatorTree& dominators = analyses_.getDominatorTree(caller);
                const std::optional<BlockRuns> runs =
                    blockRuns(*call.getParent(), analyses_.getCycleInfo(caller), dominators,
                              callsRunning(caller));
                if (!runs.has_value() || runs->runs > 2)
                    return std::nullopt;
                const unsigned rounds = std::max(runs->runs, 1u);
                const std::optional<std::vector<CallInto>> calls = callsIntoInSight(callee);
                if (!calls.has_value() ||
                    std::none_of(calls->begin(), calls->end(),
                                 [&](const CallInto& into) { return into.call == &call; }))
                    return std::nullopt;
                const bool first =
                    std::all_of(calls->begin(), calls->end(),
                                [&](const CallInto& into)
                                {
                                    return !into.startsThread &&
                                           into.call->getFunction() == &caller &&
                                           (into.call == &call ||
                                            !llvm::isPotentiallyReachable(into.call, &call, nullptr,
                                                                          &dominators, &loops));
                                });
                return first ? std::optional<unsigned>{rounds} : std::nullopt;
            }

            /// Whether `call` runs `callee` for the first time in the program and only then, as
            /// `firstRunRounds` holds of a single run.
            [[nodiscard]] bool runsFirst(const llvm::CallBase& call,
                                         const llvm::Function& callee) const
            {
                return firstRunRounds(call, callee) == 1u;
            }

            /// Whether every call running `function` runs it first, as `runsFirst` holds, none of
            /// them a thread's start: no two of them lie on one path, so the function runs at
            /// most once in the program.
            [[nodiscard]] bool runsOnlyFirst(const llvm::Function& function) const
            {
                // Taken for no while it is asked of the function's callers: one that the function
                // runs in turn may run it again.
                const auto [known, unasked] = runsOnlyFirst_.emplace(&function, false);
                if (!unasked)
                    return known->second;
                const std::optional<std::vector<CallInto>> calls = callsIntoInSight(function);
                const bool only =
                    calls.has_value() && !calls->empty() &&
                    std::all_of(calls->begin(), calls->end(), [&](const CallInto& into)
                                { return runsFirst(*into.call, function); });
                return runsOnlyFirst_[&function] = only;
            }

            /// Whether `function` runs at most once in the program: it is the entry, which
            /// `runsOnce`, or every call running it does so first, as `runsOnlyFirst` holds.
            [[nodiscard]] bool runsAtMostOnce(const llvm::Function& function) const
            {
                return runsOnce(function) || runsOnlyFirst(function);
            }

            /// Whether some call runs `function` first, as `firstRunRounds` holds.
            [[nodiscard]] bool runsFirstSomewhere(const llvm::Function& function) const
            {
                if (const auto known = runsFirstSomewhere_.find(&function);
                    known != runsFirstSomewhere_.end())
                    return known->second;
                const std::optional<std::vector<CallInto>> calls = callsIntoInSight(function);
                const bool somewhere =
                    calls.has_value() &&
                    std::any_of(calls->begin(), calls->end(),
                                [&](const CallInto& into)
                                {
                                    return !into.startsThread &&
                                           firstRunRounds(*into.call, function).has_value();
                                });
                runsFirstSomewhere_.emplace(&function, somewhere);
                return somewhere;
            }

            /// Whether the thread `instance` stands for, which the callee of `site` leaves
            /// running, stays inside the first of two rounds of the loop `site` lies in, as
            /// `firstRunRounds` holds of the call: that round runs the callee first and the thread
            /// cannot replace its handle there, so what the call brings out comes from its second
            /// and last round, and meets no later round of the call (#241).
            [[nodiscard]] bool staysInFirstRound(const ThreadInstance& instance,
                                                 const DirectCallSite& site) const
            {
                const llvm::Function* callee = functionOf(site.calleeFunctionId);
                if (site.call == nullptr || callee == nullptr || !functions_.contains(callee) ||
                    !instance.settledAtCall.has_value() || !instance.leavesOnlyRewritten ||
                    firstRunRounds(*site.call, *callee) != 2u)
                    return false;
                const SpawnSite& spawn =
                    functions_.at(callee).sites.spawns[*instance.settledAtCall];
                return !othersMayReplaceHandle(spawn) &&
                       !rewritesAt(site, firstRunRewriteOf(spawn));
            }

            /// Whether the thread `spawn`, which `function` starts, may replace its own handle in
            /// some run of that function but not in the first, which some call makes: what that
            /// call brings out is then settled there.
            [[nodiscard]] bool keptInFirstRun(const llvm::Function& function,
                                              const SpawnSite& spawn) const
            {
                return ownHandleRewriteOf(spawn).always && runsFirstSomewhere(function) &&
                       !firstRunRewriteOf(spawn).always;
            }

            /// `function` and the functions of this unit that may run it, through a call or as a
            /// thread's entry: the code running on beside a thread `function` starts.
            [[nodiscard]] std::vector<const llvm::Function*>
            runsBeside(const llvm::Function& function) const
            {
                std::vector<const llvm::Function*> runners{&function};
                std::set<const llvm::Function*> seen{&function};
                for (std::size_t index = 0; index < runners.size(); ++index)
                {
                    const std::optional<std::vector<CallInto>> calls =
                        callsIntoInSight(*runners[index]);
                    if (!calls.has_value())
                        continue;
                    for (const CallInto& into : *calls)
                    {
                        if (seen.insert(into.call->getFunction()).second)
                            runners.push_back(into.call->getFunction());
                    }
                }
                return runners;
            }

            /// Whether the thread `spawn` starts, on some entry it may run, publishes a pointer in
            /// the object a pthread_create hands it.
            [[nodiscard]] bool publishes(const SpawnSite& spawn) const
            {
                const auto* creation = llvm::dyn_cast<llvm::CallBase>(spawn.instruction);
                if (creation == nullptr ||
                    classifier_.classify(*creation) != CallKind::PThreadCreate)
                    return false;
                std::vector<const llvm::Function*> entries{entryNamedBy(*creation)};
                if (isParameterEntry(spawn.entryFunctionId))
                {
                    const std::optional<std::vector<const llvm::Function*>> settled =
                        settledEntries(spawn.entryFunctionId, functionId(*creation->getFunction()));
                    entries = settled.value_or(std::vector<const llvm::Function*>{});
                }
                for (const llvm::Function* entry : entries)
                {
                    if (entry != nullptr && !entry->isDeclaration() && !entry->arg_empty() &&
                        footprints_.of(*entry, 0).publishes())
                        return true;
                }
                return false;
            }

            /// Whether the thread `other` starts in `starting` may write the bytes of the handle
            /// `creation` fills, for each entry it may run, an unknown one running code without a
            /// body here.
            [[nodiscard]] bool otherMayWriteHandle(const llvm::CallBase& creation,
                                                   const llvm::Function& starting,
                                                   const SpawnSite& other) const
            {
                const auto* starts = llvm::dyn_cast<llvm::CallBase>(other.instruction);
                if (starts == nullptr)
                    return true;
                const CallKind kind = classifier_.classify(*starts);
                std::vector<const llvm::Function*> entries{nullptr};
                if (!isParameterEntry(other.entryFunctionId))
                    entries = {entryNamedBy(*starts)};
                else if (const std::optional<std::vector<const llvm::Function*>> settled =
                             settledEntries(other.entryFunctionId, functionId(starting));
                         settled.has_value() && !settled->empty())
                    entries = *settled;
                const llvm::Function& function = *creation.getFunction();
                const bool inFrame = &starting == &function;
                for (const llvm::Function* entry : entries)
                {
                    const OwnHandleRewrite verdict =
                        handleRewriteBy(*creation.getArgOperand(0), *starts, kind, entry, inFrame,
                                        footprints_, globalsFor(/*openWorld=*/false));
                    if (verdict.always || someCallMakesAlias(function, verdict.ifCallersAlias, 0) ||
                        (!inFrame && handsPointerReachingHandle(creation, *starts, kind, entry)))
                        return true;
                }
                return false;
            }

            /// Whether `starts`, in another function than `creation`, hands the thread it starts
            /// on `entry` a pointer that may lead to the bytes of the handle `creation` fills, and
            /// the thread may write through it: both pointers are followed to the objects every
            /// frame names, a place unknown on either side counting as one that may.
            [[nodiscard]] bool handsPointerReachingHandle(const llvm::CallBase& creation,
                                                          const llvm::CallBase& starts,
                                                          CallKind kind,
                                                          const llvm::Function* entry) const
            {
                constexpr unsigned kRoutineOperand = 2;
                constexpr unsigned kThreadArgumentOperand = 3;
                const llvm::DataLayout& layout = creation.getModule()->getDataLayout();
                const auto callsInto = [this](const llvm::Function& function)
                { return callsIntoInSight(function); };
                const llvm::Value& handle = *creation.getArgOperand(0);
                const auto handleRoots = rootedPlaces(handle, 0, callsInto, layout);
                const std::optional<std::uint64_t> size = handleBytes(handle, layout);
                for (const llvm::Use& argument : starts.args())
                {
                    const unsigned operand = starts.getArgOperandNo(&argument);
                    if (operand == 0 || !argument.get()->getType()->isPointerTy() ||
                        isThreadAttributes(kind, operand) ||
                        (kind == CallKind::PThreadCreate && operand == kRoutineOperand))
                        continue;
                    const bool known = kind == CallKind::PThreadCreate &&
                                       operand == kThreadArgumentOperand && entry != nullptr &&
                                       !entry->isDeclaration() && !entry->isInterposable();
                    if (known && !writesThroughParameter(*entry))
                        continue;
                    const auto handedRoots = rootedPlaces(*argument.get(), 0, callsInto, layout);
                    if (!handleRoots.has_value() || !handedRoots.has_value())
                        return true;
                    for (const RootedPlace& place : *handleRoots)
                    {
                        for (const RootedPlace& handed : *handedRoots)
                        {
                            if (!rootedPlacesMayOverlap(place, size, handed, std::nullopt,
                                                        classifier_, globalsFor(false)))
                                continue;
                            // In one object at known places, what the thread writes past the
                            // pointer it is handed tells whether it reaches the handle's bytes.
                            if (known && place.object != nullptr && place.object == handed.object &&
                                place.offset.has_value() && handed.offset.has_value() &&
                                size.has_value() &&
                                !writesBytes(footprints_.of(*entry, 0),
                                             *place.offset - *handed.offset, *size))
                                continue;
                            return true;
                        }
                    }
                }
                return false;
            }

            /// Whether a thread whose entry does `footprint` through the pointer it is handed may
            /// write some of the `size` bytes `offset` bytes past that pointer.
            [[nodiscard]] static bool writesBytes(const ParameterFootprint& footprint,
                                                  std::int64_t offset, std::uint64_t size)
            {
                if (footprint.all.writesWholeObject || footprint.handedOn ||
                    footprint.locks.wholeObject)
                    return true;
                const std::int64_t end = offset + static_cast<std::int64_t>(size);
                for (const auto* written : {&footprint.all.writes, &footprint.locks.ranges})
                {
                    for (const ParameterFootprint::Range& range : *written)
                    {
                        if (range.begin < end && offset < range.end)
                            return true;
                    }
                }
                return false;
            }

            /// Whether the thread running `entry` writes anything through the pointer it is
            /// handed: a write its footprint places or not, a lock it takes there, or the object
            /// handed on to something that may write it.
            [[nodiscard]] bool writesThroughParameter(const llvm::Function& entry) const
            {
                if (entry.arg_empty())
                    return true;
                const ParameterFootprint footprint = footprints_.of(entry, 0);
                return footprint.all.writesAnything() || footprint.handedOn ||
                       footprint.locks.wholeObject || !footprint.locks.ranges.empty();
            }

            /// Whether some call of `function` the runs this analysis follows make answers yes to
            /// one of `questions`. A call the unit cannot see that runs here, through an address
            /// gone where it may be called with anything, answers yes, and so does a chain of
            /// callers deeper than the bound, as a recursion makes. Another unit may call a
            /// function whose linkage lets it, or run its own copy of it, as an inline function's
            /// callers do: the copies are one code, not one set of callers. Those calls run where
            /// a unit analysed alone does not follow: what the calls it sees prove holds for its
            /// own runs, and nothing is concluded of the others. With `openWorld`, the question is
            /// what may hold for them, and it answers yes. In a project, the calls other units make
            /// are read from what they report, and a function judged from this unit's calls alone
            /// is recorded, so that the unit is analysed again once others are known to call it.
            [[nodiscard]] bool someCallMakesAlias(const llvm::Function& function,
                                                  const std::vector<HandleAliasQuestion>& asked,
                                                  unsigned depth, bool openWorld = false) const
            {
                // A question asked again of a function while it is being answered there, as
                // through a recursion, adds nothing: the frame asking it first goes through every
                // call that could answer yes.
                std::vector<HandleAliasQuestion> questions;
                std::vector<AskedQuestion> keys;
                for (const HandleAliasQuestion& question : asked)
                {
                    AskedQuestion key = askedQuestion(function, question, openWorld);
                    if (asking_.contains(key))
                        continue;
                    questions.push_back(question);
                    keys.push_back(std::move(key));
                }
                if (questions.empty())
                    return false;
                if (depth >= kMaxAliasFrames)
                    return true;
                const std::optional<std::vector<const llvm::CallBase*>> calls =
                    callsInSight(function);
                if (!calls.has_value() ||
                    (calls->empty() &&
                     llvm::any_of(questions, [](const HandleAliasQuestion& question)
                                  { return question.keptHere; })))
                    return true;
                if (!function.hasLocalLinkage())
                {
                    if (openWorld ||
                        (program_ != nullptr && callsElsewhereMakeAlias(function, questions)))
                        return true;
                    judgedFromTheirCalls_.insert(&function);
                }
                asking_.insert(keys.begin(), keys.end());
                const bool alias = std::any_of(
                    calls->begin(), calls->end(), [&](const llvm::CallBase* call)
                    { return callMakesAlias(*call, function, questions, depth, openWorld); });
                for (const AskedQuestion& key : keys)
                    asking_.erase(key);
                return alias;
            }

            /// A question as asked of a function, to tell it asked again there.
            using AskedPlace = std::tuple<const llvm::Value*, std::optional<std::int64_t>,
                                          std::optional<std::int64_t>>;
            using AskedQuestion =
                std::tuple<const llvm::Function*, AskedPlace, std::optional<std::uint64_t>,
                           AskedPlace, const llvm::Function*, std::optional<std::uint64_t>,
                           std::uint64_t, std::uint64_t, bool, bool, bool>;

            [[nodiscard]] static AskedQuestion askedQuestion(const llvm::Function& function,
                                                             const HandleAliasQuestion& question,
                                                             bool openWorld)
            {
                const auto place = [](const PlacedPointer& pointer)
                {
                    return AskedPlace{pointer.base != nullptr ? pointer.base : pointer.given,
                                      pointer.offset, pointer.readAt};
                };
                return AskedQuestion{&function,        place(question.handle),
                                     question.size,    place(question.handed),
                                     question.entry,   question.written,
                                     question.every,   question.times,
                                     question.leadsOn, question.byUnknownCode,
                                     openWorld};
            }

            /// What the judgment of an object's address knows of other units: nothing when the
            /// unit is analysed alone, which takes its own code for the whole program, but whether
            /// its entry runs once; what the program tells in a project; and, with `openWorld`,
            /// that another unit may keep the address of any global it may name.
            [[nodiscard]] const GlobalAddressKeeping* globalsFor(bool openWorld) const
            {
                static constexpr GlobalAddressKeeping kAnyKept{.assumeKept = true};
                if (openWorld)
                    return &kAnyKept;
                return &globals_;
            }

            /// Whether `call`, running `callee`, answers yes to one of `questions`, asked of the
            /// callee, itself or through what it leaves to the callers of the function making it.
            [[nodiscard]] bool callMakesAlias(const llvm::CallBase& call,
                                              const llvm::Function& callee,
                                              const std::vector<HandleAliasQuestion>& questions,
                                              unsigned depth, bool openWorld = false) const
            {
                const llvm::Function& caller = *call.getFunction();
                const llvm::DominatorTree& dominators = analyses_.getDominatorTree(caller);
                for (const HandleAliasQuestion& question : questions)
                {
                    const OwnHandleRewrite answer = answerAtCall(
                        call, callee, question, dominators, footprints_, globalsFor(openWorld));
                    if (answer.always ||
                        someCallMakesAlias(caller, answer.ifCallersAlias, depth + 1, openWorld))
                        return true;
                }
                return false;
            }

            /// Whether a call another unit makes to `function` answers yes to one of `questions`,
            /// or one may be made where no call shows.
            [[nodiscard]] bool
            callsElsewhereMakeAlias(const llvm::Function& function,
                                    const std::vector<HandleAliasQuestion>& questions) const
            {
                const std::string symbol = programSymbol(function);
                if (program_->calledUnseenElsewhere(symbol, unit_))
                    return true;
                for (const CallArgumentAliasing* call : program_->callsElsewhere(symbol, unit_))
                {
                    for (const HandleAliasQuestion& question : questions)
                    {
                        if (callElsewhereMakesAlias(*call, question, function))
                            return true;
                    }
                }
                return false;
            }

            /// Whether `call`, made by another unit to `function`, answers yes to `question`, from
            /// what that unit reports of the objects it hands, which it names by position only.
            /// The handle and the pointer handed one object apart are compared in it; a position
            /// against a global, by what the other unit knows of the argument there; a position
            /// against a pointer the function reads in what it is handed, or one it cannot name,
            /// by whether the argument's address goes where it can be read back. Anything else,
            /// two such pointers or such a pointer against a global, may be one.
            [[nodiscard]] bool callElsewhereMakesAlias(const CallArgumentAliasing& call,
                                                       const HandleAliasQuestion& question,
                                                       const llvm::Function& function) const
            {
                const auto position = [&function](const PlacedPointer& place)
                {
                    const auto* parameter = llvm::dyn_cast_or_null<llvm::Argument>(place.base);
                    return parameter != nullptr && parameter->getParent() == &function &&
                                   !place.readAt.has_value()
                               ? std::optional<unsigned>(parameter->getArgNo())
                               : std::nullopt;
                };
                const auto globalOf = [](const PlacedPointer& place)
                {
                    return place.readAt.has_value()
                               ? nullptr
                               : llvm::dyn_cast_or_null<llvm::GlobalVariable>(place.base);
                };
                const auto contains = [](const auto& list, const auto& value)
                { return std::find(list.begin(), list.end(), value) != list.end(); };
                const auto mayBeGlobal = [&](unsigned index, const llvm::GlobalVariable& global)
                {
                    return contains(call.mayBeAnyGlobal, index) ||
                           contains(call.mayBeGlobal,
                                    std::pair<unsigned, std::string>{index, programSymbol(global)});
                };

                const std::optional<unsigned> handle = position(question.handle);
                const std::optional<unsigned> handed = position(question.handed);
                if (handle.has_value() && handed.has_value())
                {
                    if (*handle == *handed)
                        return true;
                    for (const CallArgumentAliasing::SharedObject& shared : call.sharedObjects)
                    {
                        if (shared.first == *handle && shared.second == *handed)
                            return rewritesHandleInOneObject(question, shared.firstOffset,
                                                             shared.secondOffset, shared.firstSize,
                                                             footprints_);
                        if (shared.first == *handed && shared.second == *handle)
                            return rewritesHandleInOneObject(question, shared.secondOffset,
                                                             shared.firstOffset, shared.secondSize,
                                                             footprints_);
                    }
                    return contains(call.mayAlias,
                                    std::pair<unsigned, unsigned>{std::min(*handle, *handed),
                                                                  std::max(*handle, *handed)});
                }
                if (handle.has_value() && question.byUnknownCode)
                {
                    // Code without a body may write any global or reachable object passed there.
                    return contains(call.mayBeReadBack, *handle) ||
                           contains(call.mayBeAnyGlobal, *handle) ||
                           std::any_of(call.mayBeGlobal.begin(), call.mayBeGlobal.end(),
                                       [&](const auto& entry) { return entry.first == *handle; });
                }
                if (handle.has_value())
                {
                    if (const llvm::GlobalVariable* global = globalOf(question.handed))
                        return mayBeGlobal(*handle, *global);
                    return contains(call.mayBeReadBack, *handle);
                }
                if (handed.has_value())
                {
                    if (const llvm::GlobalVariable* global = globalOf(question.handle))
                        return mayBeGlobal(*handed, *global);
                    return contains(call.mayBeReadBack, *handed);
                }
                return true;
            }

            /// The entries a spawn taking parameter entry `entry` of `function` may run: each one
            /// the calls pass there, an entry a call takes from its own parameter settled a frame
            /// up. Nothing when a call passes something no entry is known for, or when a function
            /// along the way may be called where no call site shows: from another unit, or
            /// through its address.
            [[nodiscard]] std::optional<std::vector<const llvm::Function*>>
            settledEntries(const std::string& entry, const std::string& function) const
            {
                std::vector<const llvm::Function*> settled;
                std::vector<std::pair<std::string, std::string>> pending{{entry, function}};
                std::unordered_set<std::string> seen;
                while (!pending.empty())
                {
                    const auto [current, owner] = std::move(pending.back());
                    pending.pop_back();
                    if (!seen.insert(current).second)
                        continue;
                    if (!isParameterEntry(current))
                    {
                        settled.push_back(functionOf(current));
                        continue;
                    }
                    const llvm::Function* ownerFunction = functionOf(owner);
                    if (ownerFunction == nullptr || !ownerFunction->hasLocalLinkage() ||
                        ownerFunction->hasAddressTaken())
                        return std::nullopt;
                    for (const DirectCallSite& site : directCallSites_)
                    {
                        if (site.calleeFunctionId != owner)
                            continue;
                        if (site.call == nullptr)
                            return std::nullopt;
                        const std::optional<std::string> passed =
                            entryAtCaller(ThreadInstance{current, std::nullopt}, site);
                        if (!passed.has_value())
                            return std::nullopt;
                        pending.emplace_back(*passed, site.callerFunctionId);
                    }
                }
                return settled;
            }

            /// Where `function` starts or moves a thread into `handle`, in place or through calls.
            [[nodiscard]] std::vector<const llvm::Instruction*>
            startSites(const llvm::Function& function, const std::string& handle) const
            {
                std::vector<const llvm::Instruction*> sites;
                for (const SpawnSite& spawn : sitesOf(function).spawns)
                {
                    if (spawn.handleGroupId == handle)
                        sites.push_back(spawn.instruction);
                }
                for (const AdoptionSite& adoption : sitesOf(function).adoptions)
                {
                    if (adoption.handleGroupId == handle)
                        sites.push_back(adoption.instruction);
                }
                for (const DirectCallSite* site : functions_.at(&function).calls)
                {
                    // A spawn's own body starts the thread the spawn already counts.
                    if (isSpawn(function, *site->call))
                        continue;
                    for (const std::string& calleeHandle : summaryOf(*site).started)
                    {
                        if (handleAtCaller(calleeHandle, site->calleeFunctionId, *site->call) ==
                            handle)
                        {
                            sites.push_back(site->call);
                            break;
                        }
                    }
                }
                return sites;
            }

            /// Whether `spawn` is the only start `function` makes, in place or through a call, and
            /// the function moves no thread into storage: no other thread comes to fill a handle
            /// while it runs.
            [[nodiscard]] bool startsOnly(const llvm::Function& function,
                                          const SpawnSite& spawn) const
            {
                const FunctionLifecycleSites& sites = sitesOf(function);
                if (sites.spawns.size() != 1 ||
                    sites.spawns.front().instruction != spawn.instruction ||
                    !sites.adoptions.empty())
                    return false;
                const std::vector<const DirectCallSite*>& calls = functions_.at(&function).calls;
                return std::none_of(calls.begin(), calls.end(),
                                    [&](const DirectCallSite* site)
                                    {
                                        return !isSpawn(function, *site->call) &&
                                               !summaryOf(*site).started.empty();
                                    });
            }

            /// Whether `handle` may be filled more than once in a run of `function`, in place or
            /// through calls: by a start not known to make one run, as `makesOneRun` tells, or by
            /// two starts one of which may follow the other. Starts on paths that exclude each
            /// other fill it once, as the branches of a recursion that either recurses or starts
            /// the thread do.
            [[nodiscard]] bool ambiguousIn(const llvm::Function& function,
                                           const std::string& handle) const
            {
                const std::vector<const llvm::Instruction*> sites = startSites(function, handle);
                const llvm::LoopInfo& loops = analyses_.getLoopInfo(function);
                const llvm::DominatorTree& dominators = analyses_.getDominatorTree(function);
                for (const llvm::Instruction* site : sites)
                {
                    if (!makesOneRun(*site))
                        return true;
                    for (const llvm::Instruction* other : sites)
                    {
                        if (other != site &&
                            llvm::isPotentiallyReachable(site, other, nullptr, &dominators, &loops))
                            return true;
                    }
                }
                return false;
            }

            /// Whether `call` is itself one of `function`'s spawns, such as a `std::thread`
            /// constructor: the thread its body starts is the one the spawn already counts.
            [[nodiscard]] bool isSpawn(const llvm::Function& function,
                                       const llvm::CallBase& call) const
            {
                for (const SpawnSite& spawn : sitesOf(function).spawns)
                {
                    if (spawn.instruction == &call)
                        return true;
                }
                return false;
            }

            /// Whether every thread the callee of `site` starts is the one the call counts as a
            /// spawn of `function`: the callee is a `std::thread` constructor starting no other. A
            /// constructor that may, as the copy of an argument may, has all its threads counted,
            /// the spawn's own twice.
            [[nodiscard]] bool countedBySpawn(const llvm::Function& function,
                                              const DirectCallSite& site) const
            {
                return isSpawn(function, *site.call) &&
                       selfContainedConstructors_.contains(functionOf(site.calleeFunctionId));
            }

            /// Whether the call `site` makes starts no thread and leaves none running: with what
            /// the call passes, each branch of its callee whose condition `constantInCall` folds
            /// goes one way, and no start nor call of a function of this unit lies on the paths
            /// left. Only such starts and calls bring threads out of a callee (#241).
            [[nodiscard]] bool startsNothingAt(const DirectCallSite& site) const
            {
                const llvm::Function* callee = functionOf(site.calleeFunctionId);
                if (site.call == nullptr || callee == nullptr || !functions_.contains(callee))
                    return false;
                if (const auto known = startsNothing_.find(site.call);
                    known != startsNothing_.end())
                    return known->second;
                const llvm::DominatorTree& dominators = analyses_.getDominatorTree(*callee);
                const llvm::DataLayout& layout = callee->getDataLayout();
                llvm::SmallPtrSet<const llvm::BasicBlock*, 32> reached;
                std::vector<const llvm::BasicBlock*> pending{&callee->getEntryBlock()};
                while (!pending.empty())
                {
                    const llvm::BasicBlock* block = pending.back();
                    pending.pop_back();
                    if (!reached.insert(block).second)
                        continue;
                    const auto* branch = llvm::dyn_cast<llvm::BranchInst>(block->getTerminator());
                    const auto* taken =
                        branch != nullptr && branch->isConditional()
                            ? llvm::dyn_cast_or_null<llvm::ConstantInt>(constantInCall(
                                  *branch->getCondition(), site.call, dominators, layout))
                            : nullptr;
                    if (taken != nullptr)
                    {
                        pending.push_back(branch->getSuccessor(taken->isZero() ? 1 : 0));
                        continue;
                    }
                    pending.insert(pending.end(), llvm::succ_begin(block), llvm::succ_end(block));
                }
                const FunctionThreads& data = functions_.at(callee);
                const bool nothing =
                    std::none_of(data.sites.spawns.begin(), data.sites.spawns.end(),
                                 [&](const SpawnSite& spawn)
                                 { return reached.contains(spawn.instruction->getParent()); }) &&
                    std::none_of(data.calls.begin(), data.calls.end(),
                                 [&](const DirectCallSite* call)
                                 { return reached.contains(call->call->getParent()); });
                startsNothing_.emplace(site.call, nothing);
                return nothing;
            }

            /// `entries`, which the callee of `site` starts, named in the frame of `function`;
            /// none when the call counts them as a spawn.
            [[nodiscard]] ThreadEntrySet atCaller(const llvm::Function& function,
                                                  const DirectCallSite& site,
                                                  const ThreadEntrySet& entries) const
            {
                ThreadEntrySet named;
                if (countedBySpawn(function, site))
                    return named;
                for (const std::string& entry : entries)
                {
                    if (const std::optional<std::string> atCaller =
                            entryAtCaller(ThreadInstance{entry, std::nullopt}, site))
                        named.insert(*atCaller);
                }
                return named;
            }

            /// The entries `function` starts, itself or through its calls, while a thread it was
            /// entered with, held at `handle`, may still run: where it has not joined it yet.
            /// A recursion falls back on every entry the function starts.
            [[nodiscard]] ThreadEntrySet
            startedWhileHeld(const llvm::Function& function,
                             const std::optional<std::string>& handle) const
            {
                const auto key = std::pair{&function, handle.value_or("\n")};
                if (const auto known = startedWhileHeld_.find(key);
                    known != startedWhileHeld_.end())
                    return known->second;
                startedWhileHeld_.emplace(key, starts_.at(&function));
                ThreadEntrySet started;
                const Reach& reach = handleReach(function, nullptr, handle);
                const FunctionThreads& data = functions_.at(&function);
                for (const SpawnSite& spawn : data.sites.spawns)
                {
                    if (reach.contains(*spawn.instruction))
                        started.insert(spawn.entryFunctionId);
                }
                for (const DirectCallSite* site : data.calls)
                {
                    const llvm::Function* callee = functionOf(site->calleeFunctionId);
                    if (callee == nullptr || !functions_.contains(callee) ||
                        !reach.contains(*site->call))
                        continue;
                    // Past a start into the handle, a join the callee makes of it waits for
                    // another thread: the callee holds this one under no handle.
                    std::optional<std::string> calleeHandle;
                    if (handle.has_value() && reach.namedAt(*site->call))
                        calleeHandle = handleAtCallee(*handle, *site->call, site->calleeFunctionId);
                    started.merge(
                        atCaller(function, *site, startedWhileHeld(*callee, calleeHandle)));
                }
                startedWhileHeld_[key] = started;
                return started;
            }

            /// The entry a thread a callee leaves running runs, as the caller names it: a named
            /// entry stays itself; an entry the callee took from a parameter is what `site`
            /// passes there, itself a parameter of the caller or a function. Nothing when the call
            /// passes something else.
            [[nodiscard]] std::optional<std::string> entryAtCaller(const ThreadInstance& instance,
                                                                   const DirectCallSite& site) const
            {
                const std::optional<unsigned> index =
                    parameterEntryIndex(instance.entryFunctionId, site.calleeFunctionId);
                if (!index.has_value())
                    return instance.entryFunctionId;
                if (*index >= site.call->arg_size())
                    return std::nullopt;
                const std::optional<FunctionBinding> passed =
                    resolveFunctionBinding(*site.call->getArgOperand(*index));
                if (!passed.has_value())
                    return std::nullopt;
                if (passed->function != nullptr)
                {
                    if (passed->function->isDeclaration() && !includeExternalEntries_)
                        return std::nullopt;
                    return functionId(*passed->function);
                }
                if (passed->argumentIndex.has_value())
                    return parameterEntryId(site.callerFunctionId, *passed->argumentIndex);
                return std::nullopt;
            }

          public:
            /// The entries `entries` may stand for: a function's parameter entry is every entry
            /// the calls to it pass there.
            [[nodiscard]] ThreadEntrySet concreteEntries(const ThreadEntrySet& entries) const
            {
                ThreadEntrySet concrete;
                std::vector<std::string> pending(entries.begin(), entries.end());
                std::unordered_set<std::string> seen;
                while (!pending.empty())
                {
                    const std::string entry = std::move(pending.back());
                    pending.pop_back();
                    if (!seen.insert(entry).second)
                        continue;
                    if (!entry.starts_with("<entry-parameter "))
                    {
                        concrete.insert(entry);
                        continue;
                    }
                    for (const DirectCallSite& site : directCallSites_)
                    {
                        if (site.call == nullptr)
                            continue;
                        if (const std::optional<std::string> passed =
                                entryAtCaller(ThreadInstance{entry, std::nullopt}, site);
                            passed.has_value() && *passed != entry)
                            pending.push_back(*passed);
                    }
                }
                return concrete;
            }

            /// The entries running twice at once in some context, from `overlaps`: pairs of
            /// entries a function runs together, one started while the other may run. A pair
            /// naming a parameter's entry is followed through each call to the function, which
            /// substitutes what it passes into both: it may overlap before the function returns.
            [[nodiscard]] ThreadEntrySet
            overlappingAtCallers(const std::set<EntryOverlap>& overlaps) const
            {
                ThreadEntrySet overlapping;
                std::vector<EntryOverlap> pending(overlaps.begin(), overlaps.end());
                std::set<EntryOverlap> seen(overlaps.begin(), overlaps.end());
                while (!pending.empty())
                {
                    const auto [function, first, second] = std::move(pending.back());
                    pending.pop_back();
                    if (!isParameterEntry(first) && !isParameterEntry(second))
                    {
                        if (first == second)
                            overlapping.insert(first);
                        continue;
                    }
                    for (const DirectCallSite& site : directCallSites_)
                    {
                        if (site.call == nullptr || site.calleeFunctionId != function)
                            continue;
                        const std::optional<std::string> firstAtCaller =
                            entryAtCaller(ThreadInstance{first, std::nullopt}, site);
                        const std::optional<std::string> secondAtCaller =
                            entryAtCaller(ThreadInstance{second, std::nullopt}, site);
                        if (!firstAtCaller.has_value() || !secondAtCaller.has_value())
                            continue;
                        EntryOverlap atCaller{site.callerFunctionId, *firstAtCaller,
                                              *secondAtCaller};
                        if (seen.insert(atCaller).second)
                            pending.push_back(std::move(atCaller));
                    }
                }
                return overlapping;
            }

          private:
            /// What `function` leaves running when it returns, named in its own frame. A thread it
            /// starts leaves with it when some return still has it running. A thread a call leaves
            /// running does when a return it reaches has not joined it; one without a handle to
            /// follow is taken for joined where the function `mayJoinUnnamedPast` the call.
            [[nodiscard]] ThreadInstances leakedFrom(const llvm::Function& function) const
            {
                ThreadInstances leaked;
                const FunctionThreads& data = functions_.at(&function);
                for (std::size_t index = 0; index < data.sites.spawns.size(); ++index)
                {
                    const SpawnSite& spawn = data.sites.spawns[index];
                    if (!reachesReturn(spawnReach(function, spawn), data.returns))
                        continue;
                    ThreadInstance instance{spawn.entryFunctionId, spawnHandle(function, spawn)};
                    if (isNameableHandle(spawn.handleGroupId))
                        instance.storage = spawn.handleGroupId;
                    if (returnsIdentifierOf(function, spawn))
                        instance.identifierOrigin = spawn.instruction;
                    // A handle only the objects some call passes take away stays for the calls
                    // passing others, and one only a run after the first takes away stays for the
                    // call making the first.
                    const OwnHandleRewrite& rewrite = ownHandleRewriteOf(spawn);
                    const bool settledByCalls =
                        (!rewrite.always && !rewrite.ifCallersAlias.empty()) ||
                        keptInFirstRun(function, spawn);
                    if (!instance.handle.has_value() && settledByCalls &&
                        isNameableHandle(spawn.handleGroupId) &&
                        !ambiguousIn(function, spawn.handleGroupId))
                    {
                        instance.handle = spawn.handleGroupId;
                        instance.settledAtCall = index;
                        instance.leavesOnlyRewritten = !reachesReturn(
                            spawnReach(function, spawn, /*handleKept=*/true), data.returns);
                    }
                    leaked.insert(std::move(instance));
                }

                for (const DirectCallSite* site : data.calls)
                {
                    const auto calleeLeaks = leaked_.find(functionOf(site->calleeFunctionId));
                    if (calleeLeaks == leaked_.end() || countedBySpawn(function, *site))
                        continue;

                    for (const ThreadInstance& instance : calleeLeaks->second)
                    {
                        std::optional<ThreadInstance> brought = broughtOut(instance, *site);
                        if (!brought.has_value())
                            continue;
                        std::optional<std::string>& handle = brought->handle;
                        const bool byResult = brought->identifierOrigin != nullptr;
                        const Reach& reach = handleReach(function, site->call, handle, byResult,
                                                         staysInFirstRound(instance, *site));
                        if (!reachesReturn(reach, data.returns) ||
                            (!handle.has_value() &&
                             mayJoinUnnamedPast(function, *site->call, *brought)))
                            continue;
                        // A storage filled again before the function returns names another thread
                        // there, which a join past it waits for.
                        if (std::any_of(data.returns.begin(), data.returns.end(),
                                        [&](const llvm::Instruction* exit)
                                        { return reach.contains(*exit) && !reach.namedAt(*exit); }))
                            handle.reset();
                        // The function hands the identifier on when it returns what the call does.
                        if (!byResult || !returnsResultOf(*site->call))
                            brought->identifierOrigin = nullptr;
                        leaked.insert(std::move(*brought));
                    }
                }
                return leaked;
            }

            /// Whether `function` may join, past `call`, `thread`, which the call leaves running
            /// and the function cannot name: some join it makes there is of the storage the thread
            /// was started into or, where it does not name that either, waits for none it started
            /// and names itself. A thread `displaced` from its storage may be joined through a copy
            /// of its identifier only: by a join of a storage nothing here starts a thread into.
            /// Nothing proves such a join ends the thread: it is taken to, as before handles were
            /// followed.
            [[nodiscard]] bool mayJoinUnnamedPast(const llvm::Function& function,
                                                  const llvm::CallBase& call,
                                                  const ThreadInstance& thread) const
            {
                const FunctionLifecycleSites& sites = sitesOf(function);
                const auto mayWait = [&](const std::string& joined)
                {
                    if (thread.displaced)
                        return startSites(function, joined).empty();
                    if (thread.storage.has_value())
                        return joined == thread.storage;
                    return std::none_of(sites.spawns.begin(), sites.spawns.end(),
                                        [&](const SpawnSite& spawn)
                                        { return spawnHandle(function, spawn) == joined; });
                };
                return std::any_of(sites.joins.begin(), sites.joins.end(),
                                   [&](const JoinSite& join)
                                   {
                                       return llvm::isPotentiallyReachable(
                                                  &call, join.instruction, nullptr,
                                                  &analyses_.getDominatorTree(function),
                                                  &analyses_.getLoopInfo(function)) &&
                                              mayWait(join.handleGroupId);
                                   });
            }

            /// A question `startsPast` answers: a function, and two handles it names.
            using StartOrder = std::tuple<const llvm::Function*, std::string, std::string>;

            /// Whether `function` may start a thread into `second` while one it started into
            /// `first` runs, itself or through a call it makes. `asked` holds the questions met
            /// so far: one met again, through a recursion, has nothing to add.
            [[nodiscard]] bool startsPast(const llvm::Function& function, const std::string& first,
                                          const std::string& second,
                                          std::set<StartOrder>& asked) const
            {
                if (!asked.emplace(&function, first, second).second)
                    return false;
                const std::vector<const llvm::Instruction*> later = startSites(function, second);
                for (const llvm::Instruction* start : startSites(function, first))
                {
                    const Reach& running = handleReach(function, start, first);
                    if (std::any_of(later.begin(), later.end(), [&](const llvm::Instruction* other)
                                    { return running.contains(*other); }))
                        return true;
                    // One call may start both: its callee tells which comes first.
                    for (const DirectCallSite* site : functions_.at(&function).calls)
                    {
                        if (site->call != start)
                            continue;
                        for (const std::string& one : namesOf(*site, first))
                            for (const std::string& other : namesOf(*site, second))
                                if (startsPast(*functionOf(site->calleeFunctionId), one, other,
                                               asked))
                                    return true;
                    }
                }
                return false;
            }

            /// The handles the callee of `site` starts threads into that are `storage` where it is
            /// called, as the callee names them.
            [[nodiscard]] std::vector<std::string> namesOf(const DirectCallSite& site,
                                                           const std::string& storage) const
            {
                std::vector<std::string> names;
                for (const std::string& handle : summaryOf(site).started)
                    if (handleAtCaller(handle, site.calleeFunctionId, *site.call) == storage)
                        names.push_back(handle);
                return names;
            }

            /// A thread the callee of `site` leaves running, as the function making the call
            /// holds it: its entry there, and its handle when the caller can name it. Nothing
            /// when no entry is known for it, or when this call does not bring it out: a call
            /// that starts nothing brings nothing out, a thread its starting function joins
            /// unless it replaced its handle stays inside on a call that keeps it from that
            /// handle, and one such a call lets out comes without a name.
            [[nodiscard]] std::optional<ThreadInstance> broughtOut(const ThreadInstance& instance,
                                                                   const DirectCallSite& site) const
            {
                if (startsNothingAt(site))
                    return std::nullopt;
                std::optional<std::string> entry = entryAtCaller(instance, site);
                if (!entry.has_value())
                    return std::nullopt;
                const llvm::Function& callee = *functionOf(site.calleeFunctionId);
                const std::optional<std::string> filled =
                    instance.handle.has_value()
                        ? handleAtCaller(*instance.handle, site.calleeFunctionId, *site.call)
                        : std::nullopt;
                // Another name the callee has of that storage may have it started into again since:
                // a join of the storage then waits for the other thread.
                const std::vector<std::string> names =
                    filled.has_value() ? namesOf(site, *filled) : std::vector<std::string>{};
                std::set<StartOrder> asked;
                const bool refilled =
                    std::any_of(names.begin(), names.end(),
                                [&](const std::string& other)
                                {
                                    return other != *instance.handle &&
                                           startsPast(callee, *instance.handle, other, asked);
                                });
                bool named = instance.handle.has_value() && !refilled;
                if (named && instance.settledAtCall.has_value())
                {
                    const SpawnSite& spawn =
                        functions_.at(&callee).sites.spawns[*instance.settledAtCall];
                    named = !othersMayReplaceHandle(spawn) && !mayRewriteOwnHandleAt(spawn, site);
                    if (named && instance.leavesOnlyRewritten)
                        return std::nullopt;
                }
                ThreadInstance brought{std::move(*entry), std::nullopt};
                brought.displaced = instance.displaced || refilled;
                if (instance.storage.has_value())
                    brought.storage =
                        handleAtCaller(*instance.storage, site.calleeFunctionId, *site.call);
                if (named)
                    brought.handle = filled;
                // What the call returns names the thread of its last run only: of its one run in
                // a run of the caller when it `makesOneRun`.
                if (instance.identifierOrigin != nullptr && makesOneRun(*site.call))
                    brought.identifierOrigin = site.call;
                return brought;
            }

            /// Whether every return of `function` gives back the identifier of the thread `spawn`
            /// starts, as `identifiesThread` proves it: of the one thread a run of the function
            /// starts there, which `makesOneRun`.
            [[nodiscard]] bool returnsIdentifierOf(const llvm::Function& function,
                                                   const SpawnSite& spawn) const
            {
                const std::vector<const llvm::Instruction*>& returns =
                    functions_.at(&function).returns;
                if (returns.empty() || !makesOneRun(*spawn.instruction))
                    return false;
                return std::all_of(returns.begin(), returns.end(),
                                   [&](const llvm::Instruction* exit)
                                   {
                                       const llvm::Value* value =
                                           llvm::cast<llvm::ReturnInst>(exit)->getReturnValue();
                                       return value != nullptr &&
                                              (identifiesThread(function, spawn, *value) ||
                                               copiesPrivateHandle(function, spawn, *value));
                                   });
            }

            /// Whether `identifier`, through the locals it is copied into, reads the handle `spawn`
            /// fills in a local of `function` that nothing else can write: in the block of the
            /// spawn, after it, with nothing between them that may write memory but other locals.
            /// The local's address goes to the spawn as its handle and nowhere else, its thread
            /// included; only reads and the function's own stores into it use it otherwise.
            [[nodiscard]] bool copiesPrivateHandle(const llvm::Function& function,
                                                   const SpawnSite& spawn,
                                                   const llvm::Value& identifier) const
            {
                const auto* creation = llvm::dyn_cast<llvm::CallBase>(spawn.instruction);
                if (creation == nullptr || creation->arg_empty() ||
                    classifier_.classify(*creation) != CallKind::PThreadCreate)
                    return false;
                // Through the locals holding copies, to the read of the one written otherwise.
                const llvm::Value* read = &identifier;
                for (unsigned step = 0; step < kMaxCopyLocals; ++step)
                {
                    const llvm::Value* copied = copiedFrom(*read);
                    if (copied == nullptr)
                        break;
                    read = copied;
                }
                const auto* copy = llvm::dyn_cast<llvm::LoadInst>(read);
                const auto* local = llvm::dyn_cast<llvm::AllocaInst>(
                    creation->getArgOperand(0)->stripPointerCasts());
                if (copy == nullptr || local == nullptr || !copy->isSimple() ||
                    copy->getPointerOperand()->stripPointerCasts() != local ||
                    copy->getParent() != creation->getParent() || !creation->comesBefore(copy))
                    return false;
                for (const llvm::Instruction* between = creation->getNextNode(); between != copy;
                     between = between->getNextNode())
                {
                    const auto* store = llvm::dyn_cast<llvm::StoreInst>(between);
                    const llvm::Value* written =
                        store != nullptr ? llvm::getUnderlyingObject(store->getPointerOperand())
                                         : nullptr;
                    if (between->mayWriteToMemory() &&
                        (written == nullptr || !llvm::isa<llvm::AllocaInst>(written) ||
                         written == local))
                        return false;
                }
                for (const llvm::Use& use : local->uses())
                {
                    const llvm::User* user = use.getUser();
                    if (user == creation)
                    {
                        if (creation->getArgOperandNo(&use) != 0)
                            return false;
                        continue;
                    }
                    if (llvm::isa<llvm::LoadInst>(user))
                        continue;
                    if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                        store != nullptr && store->getPointerOperand() == local)
                        continue;
                    if (const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(user);
                        intrinsic != nullptr && (intrinsic->isLifetimeStartOrEnd() ||
                                                 llvm::isa<llvm::DbgInfoIntrinsic>(intrinsic)))
                        continue;
                    return false;
                }
                return true;
            }

            [[nodiscard]] static bool
            reachesReturn(const Reach& reach, const std::vector<const llvm::Instruction*>& returns)
            {
                for (const llvm::Instruction* exit : returns)
                {
                    if (reach.contains(*exit))
                        return true;
                }
                return false;
            }

            /// Once what functions leave running is settled, the threads each call starts in its
            /// caller, named in the caller's frame.
            void cacheIntroductions()
            {
                introducedByCalls_.clear();
                for (const auto& [function, data] : functions_)
                {
                    for (const DirectCallSite* site : data.calls)
                    {
                        const auto calleeLeaks = leaked_.find(functionOf(site->calleeFunctionId));
                        if (calleeLeaks == leaked_.end() || countedBySpawn(*function, *site))
                            continue;
                        for (const ThreadInstance& instance : calleeLeaks->second)
                        {
                            std::optional<ThreadInstance> brought = broughtOut(instance, *site);
                            if (!brought.has_value())
                                continue;
                            IntroducedThread introduced{
                                .call = site->call,
                                .instance = {brought->entryFunctionId, std::nullopt},
                                .byResult = brought->identifierOrigin != nullptr,
                                .lastRound = staysInFirstRound(instance, *site),
                            };
                            introduced.storage = std::move(brought->handle);
                            // Storage filled more than once names no single thread, but a join
                            // of it still ends the thread it holds until it is filled again,
                            // as for a thread started there in place.
                            if (introduced.storage.has_value() &&
                                !ambiguousIn(*function, *introduced.storage))
                                introduced.instance.handle = introduced.storage;
                            introducedByCalls_[function].push_back(std::move(introduced));
                        }
                    }
                }
            }

            const std::vector<DirectCallSite>& directCallSites_;
            const ThreadCompletionMap& completions_;
            const ConcurrencySymbolClassifier& classifier_;
            LlvmFunctionAnalysisProvider& analyses_;
            /// The whole-program view of a project-wide run, null for a unit analysed alone, and
            /// the place of this unit in it.
            const ProgramSymbolIndex* program_ = nullptr;
            std::size_t unit_ = 0;
            bool includeExternalEntries_ = false;
            std::unordered_set<const llvm::Function*> selfContainedConstructors_;
            /// What the unit's functions do to the objects they are handed, for a thread started
            /// on the storage holding its own handle.
            mutable ParameterFootprints footprints_;
            mutable std::unordered_map<const llvm::Instruction*, bool> rewritesOwnHandle_;
            mutable std::unordered_map<const llvm::Instruction*, OwnHandleRewrite>
                ownHandleRewrites_;
            mutable std::unordered_map<const llvm::Instruction*, bool> othersReplaceHandle_;
            mutable std::unordered_map<const llvm::CallBase*, bool> startsNothing_;
            mutable std::unordered_map<const llvm::Instruction*, OwnHandleRewrite>
                firstRunRewrites_;
            mutable std::unordered_map<const llvm::BasicBlock*, bool> makesOneRun_;
            mutable std::unordered_map<const llvm::Function*, bool> runsFirstSomewhere_;
            mutable std::unordered_map<const llvm::Function*, bool> runsOnlyFirst_;
            mutable std::unordered_set<const llvm::Function*> judgedFromTheirCalls_;
            /// The questions `someCallMakesAlias` is answering, each with the function asked.
            mutable std::set<AskedQuestion> asking_;
            /// In a project, what the other units do with the addresses of the globals this one
            /// names, and the globals this one judged no unit keeps the address of.
            GlobalAddressKeeping globals_;
            std::unordered_set<std::string> keptElsewhere_;
            mutable std::unordered_set<std::string> globalsJudgedNotKept_;
            mutable std::unordered_set<std::string> takenForUnknownCode_;
            std::unordered_map<std::string, const llvm::Function*> functionsById_;
            std::unordered_map<const llvm::Function*, FunctionThreads> functions_;
            std::unordered_map<const llvm::Function*, ThreadInstances> leaked_;
            std::unordered_map<const llvm::Function*, ThreadInstances> inherited_;
            std::unordered_map<const llvm::Function*, ThreadEntrySet> starts_;
            mutable std::map<std::pair<const llvm::Function*, std::string>, ThreadEntrySet>
                startedWhileHeld_;
            /// A thread a call leaves running in its caller: the instance as the caller names it,
            /// and the storage holding it there, which a join ends it through even when that
            /// storage receives more than one thread and so names none of them. `byResult`, the
            /// call returns its identifier, which a join ends it through too.
            struct IntroducedThread
            {
                const llvm::Instruction* call = nullptr;
                ThreadInstance instance;
                bool byResult = false;
                std::optional<std::string> storage;
                /// The call's loop runs two rounds and the first keeps the thread inside, as
                /// `staysInFirstRound` holds: the thread comes from the last round, past which
                /// the loop runs no other.
                bool lastRound = false;
            };
            std::unordered_map<const llvm::Function*, std::vector<IntroducedThread>>
                introducedByCalls_;
            mutable std::map<std::pair<const llvm::Function*, std::string>,
                             std::vector<std::pair<const llvm::Instruction*, JoinSuccess>>>
                joiningCalls_;
            /// Keyed by the start (the entry's first instruction for a thread already running),
            /// whether it is that entry, and the handle a join ends it through.
            mutable std::map<std::tuple<const llvm::Instruction*, bool, std::string>, Reach>
                reaches_;
        };
    } // namespace

    TaskConcurrencyAnalyzer::TaskConcurrencyAnalyzer(const ConcurrencySymbolClassifier& classifier,
                                                     LlvmFunctionAnalysisProvider& analyses)
        : classifier_(classifier), analyses_(analyses)
    {
    }

    void TaskConcurrencyAnalyzer::reportInitialThreadCalls(const llvm::Module& module,
                                                           TaskConcurrencyResult& result) const
    {
        // Entries are named by program symbol: two units' static functions of one name are two
        // entries, which their function ids do not tell apart.
        std::unordered_map<std::string, std::string> symbolsById;
        for (const llvm::Function& function : module)
            symbolsById.emplace(functionId(function), programSymbol(function));
        for (const llvm::Function& function : module)
        {
            if (function.isDeclaration() ||
                !result.rootTaskFunctions.contains(functionId(function)))
                continue;
            for (const llvm::Instruction& instruction : llvm::instructions(function))
            {
                const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                const llvm::Function* callee =
                    call != nullptr ? classifier_.directCallee(*call) : nullptr;
                if (callee == nullptr || !callee->isDeclaration() || callee->isIntrinsic() ||
                    classifier_.classify(*call) != CallKind::Unknown)
                    continue;
                ThreadEntrySet& entries =
                    result.initialThreadCallsToOtherUnits[functionId(*callee)];
                if (const auto live = result.liveEntriesAtInstruction.find(call);
                    live != result.liveEntriesAtInstruction.end())
                {
                    for (const std::string& entry : live->second)
                    {
                        const auto symbol = symbolsById.find(entry);
                        entries.insert(symbol != symbolsById.end() ? symbol->second : entry);
                    }
                }
            }
        }
    }

    TaskConcurrencyResult
    TaskConcurrencyAnalyzer::analyze(const llvm::Module& module,
                                     const std::vector<DirectCallSite>& directCallSites,
                                     const ThreadCompletionMap& completions,
                                     const ProgramSymbolIndex* program, std::size_t unit) const
    {
        TaskConcurrencyResult result;
        result.rootTaskFunctions = collectRootTaskFunctions(module, directCallSites, program, unit);
        // Two spawns ordered in one function say nothing of the entries' other instances: only a
        // proof over every occurrence of both orders them (#224).
        result.sequencedEntryPairs = collectContainedEntryPairs(
            module, directCallSites, completions, classifier_, analyses_);

        RunningThreads running(module, directCallSites, completions, classifier_, analyses_,
                               program, unit);
        running.settleLeaks();
        running.reportReturnedIdentifiers(result);
        for (const auto& [function, leaked] : running.leaked())
        {
            if (leaked.empty())
                continue;
            ThreadEntrySet& entries = result.entriesLeftRunningByFunction[functionId(*function)];
            for (const std::string& entry : running.concreteEntries(entriesOf(leaked)))
                entries.insert(entry);
        }

        running.settleInheritance();
        running.settleStarts();
        std::set<EntryOverlap> overlaps;
        for (const llvm::Function& function : module)
        {
            if (function.isDeclaration() || !running.mayHoldThreads(function))
                continue;

            // Two instances of an entry overlap when one is started while another may still run:
            // started earlier in the function or in a previous round of its loop, left running by
            // a call, or running in a caller, as when a helper that starts the thread is called
            // twice or in a loop. Counting spawn sites instead would take mutually exclusive
            // branches, or a start and a join repeated in sequence, as concurrent, and a helper
            // called several times as one instance.
            std::unordered_map<const llvm::Instruction*, const SpawnSite*> spawnSites;
            for (const SpawnSite& spawn : running.sitesOf(function).spawns)
                spawnSites.emplace(spawn.instruction, &spawn);

            const llvm::DominatorTree& dominatorTree = analyses_.getDominatorTree(function);
            for (const llvm::BasicBlock& block : function)
            {
                if (!dominatorTree.isReachableFromEntry(&block))
                    continue;

                for (const llvm::Instruction& instruction : block)
                {
                    // A spawn making at most one run in a run of the function finds none of its own
                    // threads running as it starts: one an earlier run of the function left comes
                    // from the caller.
                    const auto spawned = spawnSites.find(&instruction);
                    const SpawnSite* once =
                        spawned != spawnSites.end() &&
                                running.makesOneRun(*spawned->second->instruction)
                            ? spawned->second
                            : nullptr;
                    const ThreadInstances started = running.startedAt(function, instruction, once);
                    ThreadInstances live = running.inheritedAt(function, instruction);
                    live.insert(started.begin(), started.end());
                    const ThreadEntrySet liveEntries = running.concreteEntries(entriesOf(live));
                    // An entry a spawn takes from a parameter is the one each call passes: the
                    // check is made at the calls, where it is known. A thread this function
                    // starts, itself or through a call, while another it started may run is
                    // paired with it in this frame, whether or not either outlasts the function,
                    // and each call to it substitutes what it passes into both. Threads running in
                    // a caller meet the call there, through what it starts before joining them.
                    if (spawned != spawnSites.end() &&
                        !isParameterEntry(spawned->second->entryFunctionId) &&
                        liveEntries.contains(spawned->second->entryFunctionId))
                        result.overlappingSpawnEntries.insert(spawned->second->entryFunctionId);
                    for (const ThreadInstance& instance : started)
                    {
                        ThreadEntrySet starting =
                            running.startedWhileRunning(function, instruction, instance);
                        if (spawned != spawnSites.end())
                            starting.insert(spawned->second->entryFunctionId);
                        for (const std::string& entry : starting)
                            overlaps.emplace(functionId(function), entry, instance.entryFunctionId);
                    }
                    if (!started.empty())
                        result.startedEntriesAtInstruction.emplace(
                            &instruction, running.concreteEntries(entriesOf(started)));
                    if (!liveEntries.empty())
                        result.liveEntriesAtInstruction.emplace(&instruction, liveEntries);
                }
            }
        }

        const ThreadEntrySet overlapping = running.overlappingAtCallers(overlaps);
        result.overlappingSpawnEntries.insert(overlapping.begin(), overlapping.end());

        // Once every question this unit asks is answered: what other units need of it.
        if (program != nullptr)
        {
            running.reportCallsToOtherUnits(module, result);
            running.reportGlobalsKept(module, result);
            running.reportWritesAside(module, result);
            reportInitialThreadCalls(module, result);
        }
        for (const llvm::Function* function : running.judgedFromTheirCalls())
            result.functionsJudgedFromTheirCalls.insert(functionId(*function));
        result.globalsJudgedNotKept = running.globalsJudgedNotKept();
        result.functionsTakenForUnknownCode = running.takenForUnknownCode();
        return result;
    }
} // namespace ctrace::concurrency::internal::analysis
