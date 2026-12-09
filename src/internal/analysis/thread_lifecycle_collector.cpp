// SPDX-License-Identifier: Apache-2.0
#include "thread_lifecycle_collector.hpp"
#include "thread_completion_analysis.hpp"

#include "concurrency_symbol_classifier.hpp"
#include "held_member_analysis.hpp"
#include "ir_utils.hpp"
#include "llvm_function_analysis_provider.hpp"

#include <llvm/Analysis/LoopInfo.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ctrace::concurrency::internal::analysis
{
    namespace
    {
        struct LifecycleDescriptor
        {
            ThreadHandleKind handleKind = ThreadHandleKind::PThread;
            ThreadLifecycleAction action = ThreadLifecycleAction::Create;
            unsigned operandIndex = 0;
            std::optional<unsigned> sourceOperandIndex;
        };

        std::optional<LifecycleDescriptor> classifyLifecycle(CallKind kind)
        {
            switch (kind)
            {
            case CallKind::PThreadCreate:
                return LifecycleDescriptor{
                    .handleKind = ThreadHandleKind::PThread,
                    .action = ThreadLifecycleAction::Create,
                    .operandIndex = 0,
                };
            case CallKind::PThreadJoin:
                return LifecycleDescriptor{
                    .handleKind = ThreadHandleKind::PThread,
                    .action = ThreadLifecycleAction::Join,
                    .operandIndex = 0,
                };
            case CallKind::PThreadDetach:
                return LifecycleDescriptor{
                    .handleKind = ThreadHandleKind::PThread,
                    .action = ThreadLifecycleAction::Detach,
                    .operandIndex = 0,
                };
            case CallKind::StdThreadCtor:
                return LifecycleDescriptor{
                    .handleKind = ThreadHandleKind::StdThread,
                    .action = ThreadLifecycleAction::Create,
                    .operandIndex = 0,
                };
            case CallKind::StdThreadMove:
                return LifecycleDescriptor{
                    .handleKind = ThreadHandleKind::StdThread,
                    .action = ThreadLifecycleAction::Move,
                    .operandIndex = 0,
                    .sourceOperandIndex = 1,
                };
            case CallKind::StdThreadJoin:
                return LifecycleDescriptor{
                    .handleKind = ThreadHandleKind::StdThread,
                    .action = ThreadLifecycleAction::Join,
                    .operandIndex = 0,
                };
            case CallKind::StdThreadDetach:
                return LifecycleDescriptor{
                    .handleKind = ThreadHandleKind::StdThread,
                    .action = ThreadLifecycleAction::Detach,
                    .operandIndex = 0,
                };
            default:
                return std::nullopt;
            }
        }

        std::string lifecycleKey(const ThreadLifecycleFact& fact)
        {
            return std::to_string(static_cast<int>(fact.handleKind)) + "|" +
                   std::to_string(static_cast<int>(fact.action)) + "|" + fact.handleGroupId + "|" +
                   fact.sourceHandleGroupId.value_or("") + "|" + fact.functionId + "|" +
                   fact.location.file + "|" + std::to_string(fact.location.line) + "|" +
                   std::to_string(fact.location.column);
        }

        bool isRuntimeOwnedLifecycle(const ThreadLifecycleFact& fact,
                                     const SourceLocation& userLocation,
                                     const std::optional<std::filesystem::path>& sourceRoot)
        {
            if (!fact.handleGroupId.starts_with("arg:"))
                return false;

            return !isLikelyUserLocation(userLocation, sourceRoot);
        }

        /// What a call is, and the object it is made on when it is made through a
        /// pointer-to-member: the classifier names a direct call's target, and the held-member
        /// analysis the target of a call through a pair constant where it is made, called on the
        /// object itself. Such a call is classified as the direct call to its target.
        struct ResolvedCall
        {
            CallKind kind = CallKind::Unknown;
            const llvm::Value* object = nullptr;
        };

        ResolvedCall resolveCall(const llvm::CallBase& call,
                                 const ConcurrencySymbolClassifier& classifier,
                                 const HeldMemberAnalysis& held)
        {
            if (const CallKind kind = classifier.classify(call); kind != CallKind::Unknown)
                return ResolvedCall{.kind = kind};
            if (const std::optional<MemberCall> member = held.memberCall(call))
                if (const std::optional<HeldPair> pair = held.pairOf(*member))
                    if (const llvm::Function* called = held.calledWith(*member, *pair))
                        return ResolvedCall{.kind = classifier.classify(*called),
                                            .object = member->object};
            return ResolvedCall{};
        }

        /// The value `call` hands its operand `index`, `this` being the object for a call through a
        /// pointer-to-member.
        const llvm::Value& operandOf(const llvm::CallBase& call, const ResolvedCall& resolved,
                                     unsigned index)
        {
            return index == 0 && resolved.object != nullptr ? *resolved.object
                                                            : *call.getArgOperand(index);
        }

        struct ResolutionSite
        {
            const llvm::Instruction* instruction = nullptr;
            std::string handleGroupId;
        };

        /// True for calls that may take over a thread handle passed by pointer. Lifecycle
        /// operations and `~thread()` keep ownership where it is; anything else — a container
        /// insertion, a user helper storing the handle — may move it beyond reach.
        bool transfersHandleOwnership(const llvm::CallBase& call,
                                      const ConcurrencySymbolClassifier& classifier)
        {
            switch (classifier.classify(call))
            {
            case CallKind::PThreadCreate:
            case CallKind::PThreadJoin:
            case CallKind::PThreadDetach:
            case CallKind::StdThreadCtor:
            case CallKind::StdJThreadCtor:
            case CallKind::StdThreadJoin:
            case CallKind::StdThreadDetach:
            case CallKind::StdThreadDtor:
                return false;
            default:
                break;
            }

            return !llvm::isa<llvm::DbgInfoIntrinsic>(call) && !llvm::isa<llvm::MemIntrinsic>(call);
        }

        /// True when a join or detach of the same handle runs on every normal path out of the
        /// creation. Balanced create/join counts are not enough: a join under an `if` still leaves
        /// a path where the handle is abandoned.
        ///
        /// Post-dominance alone would answer "no" for every C++ handle, because the exceptional
        /// edge out of a constructor bypasses the join. Only paths reaching a normal return are
        /// considered, which is the control flow a missing join is about.
        bool isResolvedOnAllPaths(const llvm::Instruction& createInstruction,
                                  const std::string& handleGroupId,
                                  const std::vector<ResolutionSite>& resolutionSites,
                                  const std::vector<const llvm::BasicBlock*>& returnBlocks,
                                  const llvm::DominatorTree& dominatorTree,
                                  const llvm::LoopInfo& loopInfo)
        {
            const llvm::BasicBlock* createBlock = createInstruction.getParent();

            // The site covers the creation when no return can be reached from it while stepping
            // around the site. Plain dominance would reject two creations on exclusive branches,
            // each resolved by its own join.
            auto coversEveryReturn = [&](const llvm::Instruction& site)
            {
                const llvm::BasicBlock* siteBlock = site.getParent();
                if (siteBlock == createBlock)
                    return createInstruction.comesBefore(&site);

                llvm::SmallPtrSet<llvm::BasicBlock*, 4> detour{
                    const_cast<llvm::BasicBlock*>(siteBlock)};
                return std::none_of(returnBlocks.begin(), returnBlocks.end(),
                                    [&](const llvm::BasicBlock* returnBlock)
                                    {
                                        return returnBlock != siteBlock &&
                                               llvm::isPotentiallyReachable(
                                                   createBlock, returnBlock, &detour,
                                                   &dominatorTree, &loopInfo);
                                    });
            };

            for (const ResolutionSite& site : resolutionSites)
            {
                if (site.handleGroupId == handleGroupId && coversEveryReturn(*site.instruction))
                    return true;
            }

            return false;
        }

        /// A creation inside a loop yields one handle per iteration. Unless the resolution happens
        /// in the same loop, every iteration but the last leaks its handle.
        bool isCreatedInLoopWithoutInnerResolution(
            const llvm::Instruction& createInstruction, const std::string& handleGroupId,
            const std::vector<ResolutionSite>& resolutionSites, const llvm::LoopInfo& loopInfo)
        {
            const llvm::Loop* createLoop = loopInfo.getLoopFor(createInstruction.getParent());
            if (createLoop == nullptr)
                return false;

            return std::none_of(resolutionSites.begin(), resolutionSites.end(),
                                [&](const ResolutionSite& site)
                                {
                                    return site.handleGroupId == handleGroupId &&
                                           createLoop->contains(site.instruction->getParent());
                                });
        }

        /// Storage of `pthread_attr_t` objects configured with a non-default detach state. The
        /// enum values differ per platform, so the constant is resolved from the target triple
        /// rather than assumed.
        std::unordered_set<std::string>
        collectDetachedAttributeGroups(const llvm::Module& module,
                                       const ConcurrencySymbolClassifier& classifier)
        {
            constexpr unsigned kAttrOperandIndex = 0;
            constexpr unsigned kDetachStateOperandIndex = 1;
            constexpr std::int64_t kDarwinCreateDetached = 2;
            constexpr std::int64_t kPosixCreateDetached = 1;

            const bool isDarwin = llvm::StringRef(module.getTargetTriple()).contains("apple") ||
                                  llvm::StringRef(module.getTargetTriple()).contains("darwin");
            const std::int64_t detachedValue =
                isDarwin ? kDarwinCreateDetached : kPosixCreateDetached;

            std::unordered_set<std::string> detachedGroups;
            for (const llvm::Function& function : module)
            {
                if (function.isDeclaration())
                    continue;

                for (const llvm::BasicBlock& block : function)
                {
                    for (const llvm::Instruction& instruction : block)
                    {
                        const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                        if (call == nullptr || call->arg_size() <= kDetachStateOperandIndex)
                        {
                            continue;
                        }

                        const llvm::Function* callee = classifier.directCallee(*call);
                        if (callee == nullptr ||
                            !callee->getName().contains("pthread_attr_setdetachstate"))
                        {
                            continue;
                        }

                        const auto* detachState = llvm::dyn_cast<llvm::ConstantInt>(
                            call->getArgOperand(kDetachStateOperandIndex));
                        if (detachState == nullptr || detachState->getSExtValue() != detachedValue)
                        {
                            continue;
                        }

                        if (const auto attrGroup =
                                canonicalStorageGroupId(*call->getArgOperand(kAttrOperandIndex));
                            attrGroup.has_value())
                        {
                            detachedGroups.insert(*attrGroup);
                        }
                    }
                }
            }

            return detachedGroups;
        }

        bool isDetachedAtCreation(const llvm::CallBase& call,
                                  const std::unordered_set<std::string>& detachedAttributeGroups)
        {
            constexpr unsigned kAttrOperandIndex = 1;
            if (detachedAttributeGroups.empty() || call.arg_size() <= kAttrOperandIndex)
                return false;

            const auto attrGroup = canonicalStorageGroupId(*call.getArgOperand(kAttrOperandIndex));
            return attrGroup.has_value() && detachedAttributeGroups.contains(*attrGroup);
        }

        /// Whether `value` is the identifier of the thread computing it, as `pthread_self` gives
        /// it: that call's result, or a local read back that is given nothing else. Reading the
        /// local before it is given anything is undefined, not a path this answer follows.
        bool isOwnIdentifier(const llvm::Value& value,
                             const ConcurrencySymbolClassifier& classifier)
        {
            const auto identifies = [&classifier](const llvm::Value& candidate)
            {
                const auto* call = llvm::dyn_cast<llvm::CallBase>(&candidate);
                return call != nullptr && classifier.identifiesCallingThread(*call);
            };
            if (identifies(value))
                return true;

            const auto* read = llvm::dyn_cast<llvm::LoadInst>(&value);
            const auto* local = read != nullptr
                                    ? llvm::dyn_cast<llvm::AllocaInst>(read->getPointerOperand())
                                    : nullptr;
            if (local == nullptr)
                return false;

            bool given = false;
            for (const llvm::Use& use : local->uses())
            {
                const llvm::User* user = use.getUser();
                if (llvm::isa<llvm::LoadInst>(user))
                    continue;
                if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                    store != nullptr && use.getOperandNo() == store->getPointerOperandIndex() &&
                    store->getValueOperand()->getType() == read->getType() &&
                    identifies(*store->getValueOperand()))
                {
                    given = true;
                    continue;
                }
                const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(user);
                if (intrinsic == nullptr || !(intrinsic->isLifetimeStartOrEnd() ||
                                              llvm::isa<llvm::DbgInfoIntrinsic>(intrinsic)))
                    return false;
            }
            return given;
        }

        /// Whether every path through `function` from its entry passes a block of `stops`,
        /// whether the path ends or runs forever.
        bool everyPathStops(const llvm::Function& function,
                            const llvm::SmallPtrSetImpl<const llvm::BasicBlock*>& stops)
        {
            // Depth first over the blocks no stop holds: one without a successor ends a path past
            // every stop, and one met again on its own way around loops past them for ever.
            std::unordered_map<const llvm::BasicBlock*, bool> onWay;
            std::vector<std::pair<const llvm::BasicBlock*, unsigned>> way;
            const auto enter = [&](const llvm::BasicBlock& block)
            {
                if (stops.contains(&block))
                    return true;
                const auto [seen, inserted] = onWay.try_emplace(&block, true);
                if (!inserted)
                    return !seen->second;
                if (llvm::succ_empty(&block))
                    return false;
                way.emplace_back(&block, 0);
                return true;
            };

            if (!enter(function.getEntryBlock()))
                return false;
            while (!way.empty())
            {
                const llvm::BasicBlock* block = way.back().first;
                const unsigned next = way.back().second;
                if (next == block->getTerminator()->getNumSuccessors())
                {
                    onWay[block] = false;
                    way.pop_back();
                    continue;
                }
                ++way.back().second;
                if (!enter(*block->getTerminator()->getSuccessor(next)))
                    return false;
            }
            return true;
        }

        /// Whether a thread running `function` detaches itself on every path through it: a
        /// `pthread_detach` of its own identifier, made there or in a function it calls that
        /// does so in turn, lies on every path from the entry, whether the path returns, ends
        /// the thread joinable through a call that does not return, such as `pthread_exit`, or
        /// loops for ever. A body this unit may not run detaches nothing, and a recursive call is
        /// taken to detach nothing while the answer is worked out.
        bool detachesItselfOnEveryPath(const llvm::Function& function,
                                       const ConcurrencySymbolClassifier& classifier,
                                       std::unordered_map<const llvm::Function*, bool>& known)
        {
            if (function.isDeclaration() || function.isInterposable())
                return false;
            if (const auto [answer, inserted] = known.try_emplace(&function, false); !inserted)
                return answer->second;

            llvm::SmallPtrSet<const llvm::BasicBlock*, 4> detaching;
            for (const llvm::BasicBlock& block : function)
            {
                for (const llvm::Instruction& instruction : block)
                {
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    if (call == nullptr)
                        continue;
                    const CallKind kind = classifier.classify(*call);
                    const llvm::Function* callee =
                        kind == CallKind::Unknown ? classifier.directCallee(*call) : nullptr;
                    const bool detaches =
                        kind == CallKind::PThreadDetach
                            ? call->arg_size() != 0 &&
                                  isOwnIdentifier(*call->getArgOperand(0), classifier)
                            : callee != nullptr &&
                                  detachesItselfOnEveryPath(*callee, classifier, known);
                    if (detaches)
                    {
                        detaching.insert(&block);
                        break;
                    }
                }
            }

            // Every path ends or loops, so with no detaching block none stops.
            const bool onEveryPath = everyPathStops(function, detaching);
            known[&function] = onEveryPath;
            return onEveryPath;
        }
    } // namespace

    ThreadLifecycleCollector::ThreadLifecycleCollector(
        const ConcurrencySymbolClassifier& classifier, LlvmFunctionAnalysisProvider& analyses)
        : classifier_(classifier), analyses_(analyses)
    {
    }

    std::vector<ThreadLifecycleFact>
    ThreadLifecycleCollector::collect(const llvm::Module& module,
                                      const ThreadCompletionMap& completions) const
    {
        std::vector<ThreadLifecycleFact> facts;
        std::unordered_set<std::string> factKeys;
        const HeldMemberAnalysis held(module);
        const std::optional<std::filesystem::path> sourceRoot = primarySourceRoot(module);
        const std::unordered_set<std::string> detachedAttributeGroups =
            collectDetachedAttributeGroups(module, classifier_);
        std::unordered_map<const llvm::Function*, bool> selfDetaching;

        for (const llvm::Function& function : module)
        {
            if (function.isDeclaration())
                continue;

            const llvm::DominatorTree& dominatorTree = analyses_.getDominatorTree(function);
            const llvm::LoopInfo& loopInfo = analyses_.getLoopInfo(function);

            std::vector<const llvm::BasicBlock*> returnBlocks;
            for (const llvm::BasicBlock& block : function)
            {
                if (llvm::isa<llvm::ReturnInst>(block.getTerminator()))
                    returnBlocks.push_back(&block);
            }

            // Resolution sites are needed before creates can be classified, so the function is
            // walked once to index them and once to emit facts.
            std::vector<ResolutionSite> resolutionSites;
            std::unordered_set<std::string> escapedGroups;
            for (const llvm::BasicBlock& block : function)
            {
                for (const llvm::Instruction& instruction : block)
                {
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    if (call == nullptr)
                        continue;

                    const ResolvedCall resolved = resolveCall(*call, classifier_, held);
                    const std::optional<LifecycleDescriptor> descriptor =
                        classifyLifecycle(resolved.kind);
                    if (!descriptor.has_value() || descriptor->operandIndex >= call->arg_size())
                        continue;

                    const std::optional<std::string> handleGroupId = canonicalStorageGroupId(
                        operandOf(*call, resolved, descriptor->operandIndex));

                    if (descriptor->action == ThreadLifecycleAction::Move &&
                        descriptor->sourceOperandIndex.has_value() &&
                        *descriptor->sourceOperandIndex < call->arg_size())
                    {
                        // A move whose destination cannot be named puts the handle beyond reach:
                        // its join may well happen through that storage.
                        if (!handleGroupId.has_value())
                        {
                            if (const auto sourceGroup = canonicalStorageGroupId(
                                    *call->getArgOperand(*descriptor->sourceOperandIndex));
                                sourceGroup.has_value())
                            {
                                escapedGroups.insert(*sourceGroup);
                            }
                        }
                        continue;
                    }

                    if (!handleGroupId.has_value())
                        continue;

                    if (descriptor->action == ThreadLifecycleAction::Join ||
                        descriptor->action == ThreadLifecycleAction::Detach)
                    {
                        resolutionSites.push_back(ResolutionSite{
                            .instruction = &instruction,
                            .handleGroupId = *handleGroupId,
                        });
                    }
                }

                // A handle handed to anything other than a lifecycle operation may have its
                // ownership taken over — `v.push_back(std::move(t))` moves it into storage this
                // analysis cannot name, and the join then happens through that storage. A
                // function with no body here may as well join a handle it is given by value:
                // `pthread_t` is a pointer on some platforms and an integer on others, and the
                // answer must not depend on which.
                for (const llvm::Instruction& instruction : block)
                {
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    if (call == nullptr || !transfersHandleOwnership(*call, classifier_))
                        continue;

                    const llvm::Function* callee = call->getCalledFunction();
                    const bool opaque = callee == nullptr || callee->isDeclaration();
                    for (const llvm::Use& argument : call->args())
                    {
                        const llvm::Value* value = argument.get();
                        if (value == nullptr || !(value->getType()->isPointerTy() ||
                                                  (opaque && value->getType()->isIntegerTy())))
                            continue;

                        if (const auto group = canonicalStorageGroupId(*value); group.has_value())
                            escapedGroups.insert(*group);
                    }
                }
            }

            for (const llvm::BasicBlock& block : function)
            {
                for (const llvm::Instruction& instruction : block)
                {
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    if (call == nullptr)
                        continue;

                    const ResolvedCall resolved = resolveCall(*call, classifier_, held);
                    const CallKind kind = resolved.kind;
                    const std::optional<LifecycleDescriptor> descriptor = classifyLifecycle(kind);
                    if (!descriptor.has_value() || descriptor->operandIndex >= call->arg_size())
                        continue;

                    const std::optional<std::string> handleGroupId = canonicalStorageGroupId(
                        operandOf(*call, resolved, descriptor->operandIndex));
                    if (!handleGroupId.has_value())
                        continue;

                    std::optional<std::string> sourceHandleGroupId;
                    if (descriptor->sourceOperandIndex.has_value())
                    {
                        if (*descriptor->sourceOperandIndex >= call->arg_size())
                            continue;

                        sourceHandleGroupId = canonicalStorageGroupId(
                            *call->getArgOperand(*descriptor->sourceOperandIndex));
                        if (!sourceHandleGroupId.has_value())
                            continue;
                    }

                    const ResolvedSourceLocations locations = resolveSourceLocations(instruction);
                    ThreadLifecycleFact fact{
                        .handleKind = descriptor->handleKind,
                        .action = descriptor->action,
                        .handleGroupId = *handleGroupId,
                        .sourceHandleGroupId = std::move(sourceHandleGroupId),
                        .functionId = functionId(function),
                        .location = locations.userLocation,
                    };

                    // A thread created detached, or detaching itself on every path, needs no join
                    // at all, so the creation is resolved where it stands.
                    const llvm::Function* entry =
                        kind == CallKind::PThreadCreate ? entryNamedBy(*call) : nullptr;
                    const bool createdDetached =
                        kind == CallKind::PThreadCreate &&
                        (isDetachedAtCreation(*call, detachedAttributeGroups) ||
                         (entry != nullptr &&
                          detachesItselfOnEveryPath(*entry, classifier_, selfDetaching)));

                    if (descriptor->action == ThreadLifecycleAction::Create)
                    {
                        fact.resolvedOnAllPaths =
                            createdDetached ||
                            isResolvedOnAllPaths(instruction, *handleGroupId, resolutionSites,
                                                 returnBlocks, dominatorTree, loopInfo);
                        fact.insideLoop = !createdDetached && isCreatedInLoopWithoutInnerResolution(
                                                                  instruction, *handleGroupId,
                                                                  resolutionSites, loopInfo);
                        // Every thread the creation starts is joined: a join that fails was still
                        // made, and whether the threads have ended is not this rule's question.
                        if (completions.contains(call))
                        {
                            fact.resolvedOnAllPaths = true;
                            fact.insideLoop = false;
                        }
                        fact.escapedToUntrackedStorage = escapedGroups.contains(*handleGroupId);
                    }

                    if (isRuntimeOwnedLifecycle(fact, locations.userLocation, sourceRoot))
                    {
                        continue;
                    }

                    const std::string key = lifecycleKey(fact);
                    if (!factKeys.insert(key).second)
                        continue;

                    facts.push_back(std::move(fact));

                    if (!createdDetached)
                        continue;

                    // `PTHREAD_CREATE_DETACHED` resolves the handle at creation, exactly like an
                    // explicit `pthread_detach`, and so does an entry detaching itself; for the
                    // thread started there alone.
                    ThreadLifecycleFact detachFact = facts.back();
                    detachFact.action = ThreadLifecycleAction::Detach;
                    detachFact.resolvedOnAllPaths = true;
                    detachFact.insideLoop = false;
                    detachFact.atCreation = true;
                    if (factKeys.insert(lifecycleKey(detachFact)).second)
                        facts.push_back(std::move(detachFact));
                }
            }
        }

        return facts;
    }
} // namespace ctrace::concurrency::internal::analysis
