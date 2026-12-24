// SPDX-License-Identifier: Apache-2.0
#include "thread_completion_analysis.hpp"

#include "concurrency_symbol_classifier.hpp"
#include "cross_tu/program_symbol_index.hpp"
#include "held_member_analysis.hpp"
#include "ir_utils.hpp"
#include "llvm_function_analysis_provider.hpp"
#include "parameter_footprints.hpp"
#include "synchronization_effects.hpp"

#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/STLFunctionalExtras.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/Analysis/AliasAnalysis.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/CaptureTracking.h>
#include <llvm/Analysis/ConstantFolding.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/BinaryFormat/Dwarf.h>
#include <llvm/Demangle/Demangle.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/GetElementPtrTypeIterator.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>
#include <llvm/Support/CheckedArithmetic.h>
#include <llvm/TargetParser/Triple.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace ctrace::concurrency::internal::analysis
{
    namespace
    {
        std::optional<std::uint64_t> handleSize(const llvm::Value& address,
                                                const llvm::DataLayout& layout);
        bool parameterMayWrite(const llvm::Function& function, unsigned parameter,
                               std::int64_t offset, const ParameterFootprint::Range& bytes,
                               ParameterFootprints& footprints);

        const llvm::Value* stripIntegerCasts(const llvm::Value* value)
        {
            while (const auto* cast = llvm::dyn_cast<llvm::CastInst>(value))
            {
                if (cast->getOpcode() != llvm::Instruction::SExt &&
                    cast->getOpcode() != llvm::Instruction::ZExt)
                    break;
                value = cast->getOperand(0);
            }
            return value;
        }

        const llvm::StoreInst* uniqueStore(const llvm::Value* slot)
        {
            const llvm::StoreInst* result = nullptr;
            for (const llvm::User* user : slot->users())
            {
                if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                {
                    if (store->getPointerOperand() != slot || result != nullptr)
                        return nullptr;
                    result = store;
                }
                else if (!llvm::isa<llvm::LoadInst>(user) &&
                         !llvm::isa<llvm::DbgInfoIntrinsic>(user))
                    return nullptr;
            }
            return result;
        }

        /// The values stored in `local`, when all that uses it otherwise reads it: what the local
        /// holds is one of them. The C++ library reads what it takes a const reference to, or
        /// copies, and may keep the value. Nothing when the local may be written otherwise.
        std::optional<std::vector<const llvm::Value*>> valuesStoredIn(const llvm::AllocaInst& local)
        {
            std::vector<const llvm::Value*> values;
            for (const llvm::Use& use : local.uses())
            {
                const llvm::User* user = use.getUser();
                if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                {
                    if (store->getPointerOperand() != &local)
                        return std::nullopt;
                    values.push_back(store->getValueOperand());
                    continue;
                }
                const auto* call = llvm::dyn_cast<llvm::CallBase>(user);
                if (!llvm::isa<llvm::LoadInst, llvm::DbgInfoIntrinsic>(user) &&
                    (call == nullptr || !call->isArgOperand(&use) ||
                     !ConcurrencySymbolClassifier::copiesFrom(*call, call->getArgOperandNo(&use))))
                    return std::nullopt;
            }
            return values;
        }

        bool isZero(const llvm::Value* value)
        {
            const auto* constant = llvm::dyn_cast<llvm::ConstantInt>(value);
            return constant != nullptr && constant->isZero();
        }

        /// Where `user` finds that the join succeeded, when it compares `result` with zero for a
        /// branch and nothing else.
        std::optional<JoinSuccess> successTestedBy(const llvm::User& user,
                                                   const llvm::Value& result)
        {
            const auto* compare = llvm::dyn_cast<llvm::ICmpInst>(&user);
            if (compare == nullptr || !compare->isEquality() || !compare->hasOneUse())
                return std::nullopt;

            const llvm::Value* other =
                compare->getOperand(0) == &result ? compare->getOperand(1) : compare->getOperand(0);
            const auto* branch = llvm::dyn_cast<llvm::BranchInst>(*compare->user_begin());
            if (!isZero(other) || branch == nullptr || !branch->isConditional())
                return std::nullopt;

            const bool successWhenTrue = compare->getPredicate() == llvm::CmpInst::ICMP_EQ;
            return JoinSuccess{
                .branch = branch->getParent(),
                .successor = branch->getSuccessor(successWhenTrue ? 0 : 1),
            };
        }

        /// The local `store` writes to, when that store is its only write and nothing takes its
        /// address.
        const llvm::AllocaInst* localWrittenOnlyBy(const llvm::StoreInst& store)
        {
            const auto* local = llvm::dyn_cast<llvm::AllocaInst>(store.getPointerOperand());
            if (local == nullptr)
                return nullptr;
            for (const llvm::User* user : local->users())
            {
                if (user != &store && !llvm::isa<llvm::LoadInst>(user))
                    return nullptr;
            }
            return local;
        }

        /// Whether `local` is only read and written, whole: nothing takes its address.
        bool onlyReadAndWritten(const llvm::AllocaInst& local)
        {
            return llvm::all_of(local.users(),
                                [&](const llvm::User* user)
                                {
                                    const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                                    return store != nullptr
                                               ? store->getPointerOperand() == &local
                                               : llvm::isa<llvm::LoadInst, llvm::DbgInfoIntrinsic>(
                                                     user);
                                });
        }

        /// Whether `value` reads `result` back from a local only the store of `result` writes. A
        /// defined program reads such a local only once that store has run.
        bool readsBack(const llvm::Value* value, const llvm::Value& result)
        {
            const auto* load = llvm::dyn_cast_or_null<llvm::LoadInst>(value);
            if (load == nullptr)
                return false;
            for (const llvm::User* user : result.users())
            {
                const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                if (store != nullptr && store->getValueOperand() == &result &&
                    store->getPointerOperand() == load->getPointerOperand() &&
                    localWrittenOnlyBy(*store) != nullptr)
                    return true;
            }
            return false;
        }

        /// Only immutable local copies are forwarded. Reaching through a mutable bound
        /// would incorrectly equate a complete join loop with a shortened one.
        const llvm::Value* invariantValue(const llvm::Value* value)
        {
            llvm::SmallPtrSet<const llvm::Value*, 8> visited;
            while (visited.insert(value).second)
            {
                value = stripIntegerCasts(value);
                const auto* load = llvm::dyn_cast<llvm::LoadInst>(value);
                const auto* local =
                    load != nullptr ? llvm::dyn_cast<llvm::AllocaInst>(load->getPointerOperand())
                                    : nullptr;
                if (local == nullptr)
                    return value;
                const auto values = valuesStoredIn(*local);
                if (!values.has_value() || values->size() != 1)
                    return value;
                value = values->front();
            }
            return nullptr;
        }

        /// Whether `instruction` may write memory other than its function's own locals, which no
        /// caller's object can be.
        bool writesOutsideLocals(const llvm::Instruction& instruction)
        {
            if (!instruction.mayWriteToMemory())
                return false;
            const llvm::Value* written = nullptr;
            if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction))
                written = store->getPointerOperand();
            else if (const auto* transfer = llvm::dyn_cast<llvm::MemIntrinsic>(&instruction))
                written = transfer->getRawDest();
            else if (const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(&instruction);
                     intrinsic != nullptr && (intrinsic->isLifetimeStartOrEnd() ||
                                              llvm::isa<llvm::DbgInfoIntrinsic>(intrinsic)))
                return false;
            return written == nullptr ||
                   !llvm::isa<llvm::AllocaInst>(llvm::getUnderlyingObject(written));
        }

        /// Whether `call`, handed an object `at` bytes into it through `use`, may write any of the
        /// `size` bytes at `offset` in it, itself or through the thread it starts, at any time
        /// from the call on: what the footprint of the entry it starts, or of the function it
        /// runs, places, when this unit holds the code that runs. Anything else may write
        /// anywhere.
        bool callMayWriteBytes(const llvm::CallBase& call, const llvm::Use& use,
                               std::optional<std::int64_t> at, std::int64_t offset,
                               std::uint64_t size, ParameterFootprints& footprints)
        {
            constexpr unsigned kThreadArgumentOperand = 3;
            if (!at.has_value() || !call.isArgOperand(&use))
                return true;
            const ConcurrencySymbolClassifier& classifier = footprints.classifier();
            const CallKind kind = classifier.classify(call);
            const unsigned operand = call.getArgOperandNo(&use);
            const llvm::Function* runs = nullptr;
            unsigned parameter = operand;
            if (kind == CallKind::PThreadCreate && operand == kThreadArgumentOperand)
            {
                runs = entryNamedBy(call);
                parameter = 0;
            }
            else if (kind == CallKind::Unknown)
                runs = classifier.directCallee(call);
            if (runs == nullptr || runs->isDeclaration() || runs->isInterposable() ||
                parameter >= runs->arg_size())
                return true;
            return parameterMayWrite(
                *runs, parameter, *at,
                ParameterFootprint::Range{.begin = offset,
                                          .end = offset + static_cast<std::int64_t>(size),
                                          .isAtomic = false},
                footprints);
        }

        /// The instruction that last wrote the `size` bytes at `offset` of `object` before `call`,
        /// on every path to it: a store of exactly those bytes, or a creation filling a handle
        /// there. Nothing when another write of them may come between, when the call repeats in
        /// a loop, or when the object's address reaches anything that may write them or keep the
        /// address: its address kept anywhere but in itself, or handed to a call other than `call`
        /// that may write those bytes, itself or through a thread it starts. What it keeps in
        /// itself must not be read out.
        const llvm::Instruction*
        lastWriteBefore(const llvm::AllocaInst& object, std::int64_t offset, std::uint64_t size,
                        const llvm::CallBase& call, const llvm::DataLayout& layout,
                        const llvm::DominatorTree& dominators, ParameterFootprints& footprints)
        {
            struct Bytes
            {
                const llvm::Instruction* instruction = nullptr;
                std::optional<std::int64_t> begin;
                std::uint64_t size = 0;
            };
            constexpr std::uint64_t kUnbounded = std::numeric_limits<std::uint64_t>::max();
            const auto overlaps = [](const Bytes& bytes, std::int64_t begin, std::uint64_t size)
            {
                if (!bytes.begin || *bytes.begin < 0 || bytes.size == kUnbounded)
                    return true;
                const auto start = static_cast<std::uint64_t>(*bytes.begin);
                return start < static_cast<std::uint64_t>(begin) + size &&
                       static_cast<std::uint64_t>(begin) < start + bytes.size;
            };

            std::vector<Bytes> writes;
            std::vector<Bytes> reads;
            std::vector<std::int64_t> ownAddressAt;
            std::vector<std::pair<const llvm::Value*, std::optional<std::int64_t>>> pending{
                {&object, 0}};
            llvm::SmallPtrSet<const llvm::Value*, 32> seen;
            while (!pending.empty())
            {
                const auto [pointer, at] = pending.back();
                pending.pop_back();
                if (!seen.insert(pointer).second)
                    continue;
                for (const llvm::Use& use : pointer->uses())
                {
                    const llvm::User* user = use.getUser();
                    if (const auto* gep = llvm::dyn_cast<llvm::GEPOperator>(user))
                    {
                        llvm::APInt step(layout.getIndexTypeSizeInBits(gep->getType()), 0);
                        const bool constant = at && gep->getPointerOperand() == pointer &&
                                              gep->accumulateConstantOffset(layout, step) &&
                                              step.getSignificantBits() <= 64;
                        const std::optional<std::int64_t> next =
                            constant ? llvm::checkedAdd(*at, step.getSExtValue()) : std::nullopt;
                        pending.emplace_back(gep, next);
                        continue;
                    }
                    if (llvm::isa<llvm::BitCastOperator, llvm::AddrSpaceCastInst>(user))
                    {
                        pending.emplace_back(user, at);
                        continue;
                    }
                    if (llvm::isa<llvm::ICmpInst>(user))
                        continue;
                    if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(user))
                    {
                        reads.push_back(Bytes{load, at, layout.getTypeStoreSize(load->getType())});
                        continue;
                    }
                    if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                    {
                        const std::uint64_t stored =
                            layout.getTypeStoreSize(store->getValueOperand()->getType());
                        if (use.getOperandNo() == store->getPointerOperandIndex())
                        {
                            writes.push_back(Bytes{store, at, stored});
                            continue;
                        }
                        // The address kept in the local itself reaches no one the local does not.
                        const auto into =
                            constantOffsetFrom(*store->getPointerOperand(), 0, layout);
                        if (!into || into->first != &object)
                            return nullptr;
                        ownAddressAt.push_back(into->second);
                        continue;
                    }
                    const auto* other = llvm::dyn_cast<llvm::CallBase>(user);
                    if (other == nullptr || !other->isArgOperand(&use))
                        return nullptr;
                    if (other == &call)
                        continue;
                    if (const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(other);
                        intrinsic != nullptr && (intrinsic->isLifetimeStartOrEnd() ||
                                                 llvm::isa<llvm::DbgInfoIntrinsic>(intrinsic)))
                        continue;
                    if (const auto* transfer = llvm::dyn_cast<llvm::MemIntrinsic>(other))
                    {
                        const auto* length =
                            llvm::dyn_cast<llvm::ConstantInt>(transfer->getLength());
                        const Bytes bytes{transfer, at,
                                          length != nullptr ? length->getZExtValue() : kUnbounded};
                        (other->getArgOperandNo(&use) == 0 ? writes : reads).push_back(bytes);
                        continue;
                    }
                    const CallKind kind = footprints.classifier().classify(*other);
                    const unsigned operand = other->getArgOperandNo(&use);
                    if (isThreadAttributes(kind, operand))
                        continue;
                    if (kind == CallKind::PThreadCreate && operand == 0)
                    {
                        writes.push_back(
                            Bytes{other, at, handleSize(*use.get(), layout).value_or(kUnbounded)});
                        continue;
                    }
                    if (callMayWriteBytes(*other, use, at, offset, size, footprints))
                        return nullptr;
                    // Whatever it reads, the address the object may keep in itself among it.
                    reads.push_back(Bytes{other, at, kUnbounded});
                }
            }

            for (const Bytes& read : reads)
                for (const std::int64_t kept : ownAddressAt)
                    if (overlaps(read, kept, layout.getPointerSize()))
                        return nullptr;
            const llvm::BasicBlock* home = call.getParent();
            for (const llvm::BasicBlock* next : llvm::successors(home))
                if (llvm::isPotentiallyReachable(next, home, nullptr, &dominators))
                    return nullptr;

            const llvm::Instruction* last = nullptr;
            for (const Bytes& write : writes)
            {
                if (llvm::isa<llvm::MemIntrinsic>(write.instruction) || write.begin != offset ||
                    write.size != size || !dominators.dominates(write.instruction, &call))
                    continue;
                bool followed = false;
                for (const Bytes& other : writes)
                    followed =
                        followed ||
                        (other.instruction != write.instruction && overlaps(other, offset, size) &&
                         llvm::isPotentiallyReachable(write.instruction, other.instruction, nullptr,
                                                      &dominators) &&
                         llvm::isPotentiallyReachable(other.instruction, &call, nullptr,
                                                      &dominators));
                if (!followed)
                    last = write.instruction;
            }
            return last;
        }

        /// Whether a value of `type` may hold an address: plain numbers lead nowhere.
        bool mayCarryAddress(const llvm::Type& type)
        {
            return !type.isVoidTy() && !type.isIntegerTy() && !type.isFloatingPointTy();
        }

        /// The pointers a function or the entry of a thread its call `call` starts, handed `at`
        /// bytes into an object through `use`, may put back in that object, read out of what it
        /// leads to: the ranges, `anywhere` for a place unknown.
        struct Published
        {
            std::vector<ParameterFootprint::Range> ranges;
            bool anywhere = false;
        };

        Published publishedBy(const llvm::CallBase& call, const llvm::Use& use, std::int64_t at,
                              ParameterFootprints& footprints)
        {
            constexpr unsigned kThreadArgumentOperand = 3;
            const ConcurrencySymbolClassifier& classifier = footprints.classifier();
            const CallKind kind = classifier.classify(call);
            const unsigned operand = call.getArgOperandNo(&use);
            const llvm::Function* runs = nullptr;
            unsigned parameter = operand;
            if (kind == CallKind::PThreadCreate && operand == kThreadArgumentOperand)
            {
                runs = entryNamedBy(call);
                parameter = 0;
            }
            else if (kind == CallKind::Unknown)
                runs = classifier.directCallee(call);
            Published published;
            if (runs == nullptr || runs->isDeclaration() || parameter >= runs->arg_size())
            {
                published.anywhere = true;
                return published;
            }
            const ParameterFootprint footprint = footprints.of(*runs, parameter);
            published.anywhere = footprint.publishedAnywhere;
            for (const ParameterFootprint::Range& range : footprint.publishedAt)
                published.ranges.push_back({range.begin + at, range.end + at, false});
            return published;
        }

        /// Where the `size` bytes `slot` bytes into `object`, a local of the function `read` is
        /// in or a global, hold the object's own address, from a store of it ahead of `read` on
        /// every path to the end of the run: the offset of that address into the object. Every
        /// write of those bytes after such a store is another one of the same address, whoever
        /// makes it; for a global, which every function and thread may reach, every write of them
        /// anywhere is one, and only a global this unit alone names, one per program, has every
        /// write in sight. The
        /// object's address goes nowhere but into its own bytes and to calls that write none of
        /// those bytes and hand nothing on, themselves or through the thread they start: a call
        /// this unit does not hold the code of may write anything. A store keeps the address only
        /// when both the address and where it goes are computed from the object; one through or
        /// of a pointer read back, merged or returned by a call may write or keep something else,
        /// and leaves those bytes unknown. What the object keeps of its own
        /// address in itself is followed as the object wherever the function reads it back, and
        /// so is any pointer a call puts back in the object, read out of what it leads to,
        /// wherever the function reads those bytes, or one a call it hands the object returns, and
        /// any copy kept in a local slot whose address goes nowhere, wherever the slot is read
        /// back: a write through any of them is a write of the object. A local being the run's own, a
        /// read no store of its address there, nor such a call, may run before reads something
        /// else, unless the function calls one returning twice; a global outlives the run, and
        /// such a store or call in an earlier run of the function, in another function or in
        /// another thread may come before any read. Nothing otherwise.
        std::optional<std::int64_t> ownAddressHeldAt(
            const llvm::Value& object, std::int64_t slot, std::uint64_t size,
            const llvm::Instruction& read, const llvm::DataLayout& layout,
            const llvm::DominatorTree& dominators, ParameterFootprints& footprints,
            const GlobalAddressKeeping* globals,
            std::optional<std::vector<std::pair<const llvm::Value*, std::int64_t>>>* settled =
                nullptr)
        {
            constexpr std::uint64_t kUnbounded = std::numeric_limits<std::uint64_t>::max();
            const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(&object);
            if (global != nullptr && (!global->hasLocalLinkage() || global->isThreadLocal()))
                return std::nullopt;
            const auto overlaps = [](std::optional<std::int64_t> begin, std::uint64_t bytes,
                                     std::int64_t at, std::uint64_t length)
            {
                if (!begin.has_value() || bytes == kUnbounded)
                    return true;
                return *begin < at + static_cast<std::int64_t>(length) &&
                       at < *begin + static_cast<std::int64_t>(bytes);
            };
            // The pointers that may be the object, each with how many bytes into it they lie when
            // they are, when known.
            std::unordered_map<const llvm::Value*, std::optional<std::int64_t>> alias;
            std::vector<const llvm::Value*> pending{&object};
            alias.emplace(&object, 0);
            // Among them, those computed from the object's own address, a constant distance past
            // it. Any other may be something else when used: read back from memory, merged with
            // another pointer or returned by a call.
            std::unordered_set<const llvm::Value*> computed{&object};
            // Where the object keeps its own address in itself: each place, with the offset of the
            // address it holds, unknown once two differ, and the stores keeping it there.
            std::map<std::int64_t, std::optional<std::int64_t>> ownAt;
            std::map<std::int64_t, std::vector<const llvm::StoreInst*>> keptBy;
            std::vector<const llvm::StoreInst*> ownStores;
            std::vector<const llvm::Instruction*> otherWrites;
            // Every write of the bytes at `slot`, with the pointer it leaves there when known: an
            // object and an offset into it, the object null for a null pointer.
            using Left = std::optional<std::pair<const llvm::Value*, std::int64_t>>;
            std::vector<std::pair<const llvm::Instruction*, Left>> slotWrites;
            std::vector<std::pair<const llvm::LoadInst*, std::optional<std::int64_t>>> loads;
            std::vector<
                std::tuple<const llvm::Instruction*, std::optional<std::int64_t>, std::uint64_t>>
                copiedOut;
            // What each call handed the object may put back in it.
            std::vector<std::pair<const llvm::CallBase*, Published>> published;
            // A local is this run's own: until a store keeps its address at `place`, or a call
            // puts a pointer back in it, those bytes hold something else, unless a call returning
            // twice runs earlier code again. A global keeps what an earlier run of the function,
            // another function or another thread left there, whatever comes first in this run;
            // only the program's entry, when it runs once, has no earlier run, nor the first run
            // of a function its caller proves first, and their own code follows the order of
            // that run as a local's does.
            const llvm::Function& home = *read.getFunction();
            const bool returnsTwice = home.callsFunctionThatReturnsTwice();
            const bool runsOnce =
                global != nullptr && globals != nullptr &&
                (globals->entryRunningOnce == &home || globals->firstRunOf == &home);
            const auto mayRunBefore =
                [&](const llvm::Instruction& earlier, const llvm::Instruction& at)
            {
                return returnsTwice || (global != nullptr && !runsOnce) ||
                       earlier.getFunction() != &home || at.getFunction() != &home ||
                       llvm::isPotentiallyReachable(&earlier, &at, nullptr, &dominators);
            };
            const auto keptBefore = [&](std::int64_t place, const llvm::Instruction& at)
            {
                return llvm::any_of(keptBy[place], [&](const llvm::StoreInst* store)
                                    { return mayRunBefore(*store, at); });
            };
            const auto publishedBefore = [&](const llvm::Instruction& at)
            {
                Published before;
                for (const auto& [call, by] : published)
                {
                    if (!mayRunBefore(*call, at))
                        continue;
                    before.anywhere = before.anywhere || by.anywhere;
                    before.ranges.insert(before.ranges.end(), by.ranges.begin(), by.ranges.end());
                }
                return before;
            };
            const auto follow = [&](const llvm::Value& value, std::optional<std::int64_t> at)
            {
                const auto [known, inserted] = alias.emplace(&value, at);
                if (inserted)
                {
                    pending.push_back(&value);
                    return;
                }
                if (known->second != at && known->second.has_value())
                {
                    known->second.reset();
                    pending.push_back(&value);
                }
            };
            // Where a pointer formed from one the walk knows lies in the object.
            const auto placeOf = [&](const llvm::Value& pointer) -> std::optional<std::int64_t>
            {
                const auto place = constantOffsetFrom(pointer, 0, layout);
                if (!place.has_value())
                    return std::nullopt;
                const auto known = alias.find(place->first);
                if (known == alias.end() || !known->second.has_value())
                    return std::nullopt;
                return *known->second + place->second;
            };
            // Whether such a pointer is computed from the object's own address.
            const auto computedPlace = [&](const llvm::Value& pointer)
            {
                const auto place = constantOffsetFrom(pointer, 0, layout);
                return place.has_value() && computed.contains(place->first);
            };
            // The loads of a local slot whose address goes nowhere: only they can give back what is
            // stored there. Nothing when anything else reaches the slot, or reads it as other than
            // a pointer.
            const auto privateSlotLoads =
                [](const llvm::Value& pointer) -> std::optional<std::vector<const llvm::LoadInst*>>
            {
                const auto* slot = llvm::dyn_cast<llvm::AllocaInst>(&pointer);
                if (slot == nullptr)
                    return std::nullopt;
                std::vector<const llvm::LoadInst*> readers;
                for (const llvm::Use& use : slot->uses())
                {
                    const llvm::User* user = use.getUser();
                    if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(user))
                    {
                        if (!load->getType()->isPointerTy())
                            return std::nullopt;
                        readers.push_back(load);
                        continue;
                    }
                    if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                        store != nullptr && use.getOperandNo() == store->getPointerOperandIndex())
                        continue;
                    if (const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(user);
                        intrinsic != nullptr && intrinsic->isLifetimeStartOrEnd())
                        continue;
                    return std::nullopt;
                }
                return readers;
            };
            const auto written = [&](const llvm::Instruction& by, std::optional<std::int64_t> at,
                                     std::uint64_t bytes, Left left = std::nullopt)
            {
                if (!overlaps(at, bytes, slot, size))
                    return;
                otherWrites.push_back(&by);
                slotWrites.emplace_back(&by, left);
            };
            // The pointer `value` is, when it is a null one, or lies a constant distance into the
            // object, a global or a local.
            const auto identified = [&](const llvm::Value& value) -> Left
            {
                if (llvm::isa<llvm::ConstantPointerNull>(value))
                    return std::pair<const llvm::Value*, std::int64_t>{nullptr, 0};
                const auto place = constantOffsetFrom(value, 0, layout);
                if (!place.has_value() ||
                    (place->first != &object &&
                     !llvm::isa<llvm::GlobalVariable, llvm::AllocaInst>(place->first)))
                    return std::nullopt;
                return std::pair<const llvm::Value*, std::int64_t>{place->first, place->second};
            };
            const auto exactly = [&](std::optional<std::int64_t> at, std::uint64_t bytes)
            { return at.has_value() && *at == slot && bytes == size; };
            bool grew = true;
            while (grew)
            {
                grew = false;
                while (!pending.empty())
                {
                    const llvm::Value* pointer = pending.back();
                    pending.pop_back();
                    const std::optional<std::int64_t> at = alias.at(pointer);
                    for (const llvm::Use& use : pointer->uses())
                    {
                        const llvm::User* user = use.getUser();
                        if (const auto* gep = llvm::dyn_cast<llvm::GEPOperator>(user))
                        {
                            if (gep->getPointerOperand() != pointer)
                                return std::nullopt;
                            llvm::APInt step(layout.getIndexTypeSizeInBits(gep->getType()), 0);
                            const bool constant = at.has_value() &&
                                                  gep->accumulateConstantOffset(layout, step) &&
                                                  step.getSignificantBits() <= 64;
                            if (constant && computed.contains(pointer))
                                computed.insert(gep);
                            follow(*gep, constant ? llvm::checkedAdd(*at, step.getSExtValue())
                                                  : std::nullopt);
                            continue;
                        }
                        if (llvm::isa<llvm::BitCastOperator, llvm::AddrSpaceCastInst>(user))
                        {
                            if (computed.contains(pointer))
                                computed.insert(user);
                            follow(*user, at);
                            continue;
                        }
                        if (llvm::isa<llvm::PHINode, llvm::SelectInst>(user))
                        {
                            follow(*user, std::nullopt);
                            continue;
                        }
                        if (llvm::isa<llvm::ICmpInst>(user))
                            continue;
                        if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(user))
                        {
                            loads.emplace_back(load, at);
                            continue;
                        }
                        if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                        {
                            const std::uint64_t bytes =
                                layout.getTypeStoreSize(store->getValueOperand()->getType());
                            if (use.getOperandNo() == store->getPointerOperandIndex())
                            {
                                // A store of the object's own address is judged where it lands.
                                if (store->getValueOperand() != pointer &&
                                    !alias.contains(store->getValueOperand()))
                                    written(*store, at, bytes,
                                            exactly(at, bytes)
                                                ? identified(*store->getValueOperand())
                                                : std::nullopt);
                                continue;
                            }
                            // The object's address kept in itself reaches no one it does not. It is
                            // known to be kept at a place only when computed from the object and
                            // stored through a pointer computed from it: any other store there may
                            // keep something else, or write another object, and leaves what the
                            // place holds unknown.
                            const std::optional<std::int64_t> into =
                                placeOf(*store->getPointerOperand());
                            if (!into.has_value())
                            {
                                // Kept in a local slot whose address goes nowhere, it reaches only
                                // what reads the slot back: each read may be the object in turn,
                                // whatever else the slot holds by then, and is followed as such.
                                const auto readers = privateSlotLoads(*store->getPointerOperand());
                                if (!readers.has_value())
                                    return std::nullopt;
                                for (const llvm::LoadInst* reader : *readers)
                                    follow(*reader, at);
                                continue;
                            }
                            const std::optional<std::int64_t> kept =
                                computed.contains(pointer) &&
                                        computedPlace(*store->getPointerOperand())
                                    ? at
                                    : std::nullopt;
                            const auto [held, inserted] = ownAt.emplace(*into, kept);
                            if (!inserted && held->second != kept)
                                held->second.reset();
                            keptBy[*into].push_back(store);
                            if (*into == slot && bytes == size && kept.has_value())
                            {
                                ownStores.push_back(store);
                                slotWrites.emplace_back(
                                    store,
                                    std::pair<const llvm::Value*, std::int64_t>{&object, *kept});
                            }
                            else
                                written(*store, into, bytes,
                                        computed.contains(pointer) && at.has_value() &&
                                                exactly(into, bytes)
                                            ? Left{{&object, *at}}
                                            : std::nullopt);
                            grew = true;
                            continue;
                        }
                        if (const auto* update = llvm::dyn_cast<llvm::AtomicRMWInst>(user))
                        {
                            if (use.getOperandNo() != update->getPointerOperandIndex())
                                return std::nullopt;
                            written(*update, at,
                                    layout.getTypeStoreSize(update->getValOperand()->getType()));
                            continue;
                        }
                        if (const auto* exchange = llvm::dyn_cast<llvm::AtomicCmpXchgInst>(user))
                        {
                            if (use.getOperandNo() != exchange->getPointerOperandIndex())
                                return std::nullopt;
                            written(
                                *exchange, at,
                                layout.getTypeStoreSize(exchange->getNewValOperand()->getType()));
                            continue;
                        }
                        const auto* call = llvm::dyn_cast<llvm::CallBase>(user);
                        if (call == nullptr || !call->isArgOperand(&use))
                            return std::nullopt;
                        if (const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(call);
                            intrinsic != nullptr && (intrinsic->isLifetimeStartOrEnd() ||
                                                     llvm::isa<llvm::DbgInfoIntrinsic>(intrinsic)))
                            continue;
                        if (const auto* transfer = llvm::dyn_cast<llvm::MemIntrinsic>(call))
                        {
                            const auto* length =
                                llvm::dyn_cast<llvm::ConstantInt>(transfer->getLength());
                            const std::uint64_t bytes =
                                length != nullptr ? length->getZExtValue() : kUnbounded;
                            if (call->getArgOperandNo(&use) == 0)
                            {
                                // Zeros filling the bytes whole leave a null pointer there.
                                const auto* fill = llvm::dyn_cast<llvm::MemSetInst>(transfer);
                                const auto* zero =
                                    fill != nullptr
                                        ? llvm::dyn_cast<llvm::ConstantInt>(fill->getValue())
                                        : nullptr;
                                const bool covers = at.has_value() && bytes != kUnbounded &&
                                                    *at <= slot &&
                                                    slot + static_cast<std::int64_t>(size) <=
                                                        *at + static_cast<std::int64_t>(bytes);
                                written(*transfer, at, bytes,
                                        zero != nullptr && zero->isZero() && covers
                                            ? Left{{nullptr, 0}}
                                            : std::nullopt);
                                continue;
                            }
                            copiedOut.emplace_back(transfer, at, bytes);
                            continue;
                        }
                        const CallKind kind = footprints.classifier().classify(*call);
                        const unsigned operand = call->getArgOperandNo(&use);
                        if (isThreadAttributes(kind, operand))
                            continue;
                        if (kind == CallKind::PThreadCreate && operand == 0)
                        {
                            written(*call, at, handleSize(*use.get(), layout).value_or(kUnbounded));
                            continue;
                        }
                        if (!at.has_value() ||
                            callMayWriteBytes(*call, use, at, slot, size, footprints))
                            return std::nullopt;
                        const Published by = publishedBy(*call, use, *at, footprints);
                        if (by.anywhere || !by.ranges.empty())
                        {
                            published.emplace_back(call, by);
                            grew = true;
                        }
                        // What a call handed the object returns may be the object.
                        if (call->getType()->isPointerTy())
                            follow(*call, std::nullopt);
                    }
                }
                // What the function reads back from where the object may keep its own address, or a
                // pointer a call put back in it, is the object in turn.
                for (const auto& [load, at] : loads)
                {
                    if (!mayCarryAddress(*load->getType()) || alias.contains(load))
                        continue;
                    const std::uint64_t bytes = layout.getTypeStoreSize(load->getType());
                    std::optional<std::optional<std::int64_t>> is;
                    if (at.has_value())
                        if (const auto own = ownAt.find(*at); own != ownAt.end() &&
                                                              bytes == layout.getPointerSize() &&
                                                              keptBefore(own->first, *load))
                            is = own->second;
                    for (const auto& [place, held] : ownAt)
                        if (!is.has_value() &&
                            overlaps(at, bytes, place, layout.getPointerSize()) &&
                            keptBefore(place, *load))
                            is = std::optional<std::int64_t>{};
                    const Published before = publishedBefore(*load);
                    if (before.anywhere)
                        is = is.value_or(std::nullopt);
                    for (const ParameterFootprint::Range& range : before.ranges)
                        if (overlaps(at, bytes, range.begin,
                                     static_cast<std::uint64_t>(range.end - range.begin)))
                            is = is.value_or(std::nullopt);
                    if (is.has_value())
                    {
                        // An address read along with other bytes is beyond the walk.
                        if (!load->getType()->isPointerTy())
                            return std::nullopt;
                        follow(*load, *is);
                        grew = true;
                    }
                }
            }
            // Bytes copied out of the object may take its own address along, or a pointer a call
            // put back in it; a place may come to light only in a later round, so the copies are
            // weighed once every place is known.
            for (const auto& [copy, at, bytes] : copiedOut)
            {
                const Published before = publishedBefore(*copy);
                if (before.anywhere)
                    return std::nullopt;
                for (const auto& [place, held] : ownAt)
                    if (overlaps(at, bytes, place, layout.getPointerSize()) &&
                        keptBefore(place, *copy))
                        return std::nullopt;
                for (const ParameterFootprint::Range& range : before.ranges)
                    if (overlaps(at, bytes, range.begin,
                                 static_cast<std::uint64_t>(range.end - range.begin)))
                        return std::nullopt;
            }
            // What the bytes may hold at the read, whatever holds the object's own address: the
            // pointers every write leaves there, when each is known, one write comes ahead of the
            // read on every path, and none may follow it in this run nor come from another
            // function, thread or earlier run, so that every later read finds the same.
            if (settled != nullptr && !slotWrites.empty() && !returnsTwice &&
                (global == nullptr || runsOnce))
            {
                std::vector<std::pair<const llvm::Value*, std::int64_t>> values;
                bool known = true;
                bool ahead = false;
                for (const auto& [by, left] : slotWrites)
                {
                    if (!left.has_value() || by->getFunction() != &home ||
                        llvm::isPotentiallyReachable(&read, by, nullptr, &dominators))
                    {
                        known = false;
                        break;
                    }
                    ahead = ahead || dominators.dominates(by, &read);
                    if (left->first != nullptr && llvm::find(values, *left) == values.end())
                        values.push_back(*left);
                }
                if (known && ahead && !values.empty())
                    *settled = std::move(values);
            }
            // A function whose runs follow one another and that alone writes a global's bytes,
            // each write leaving a pointer to a global, or none, and none able to follow the read,
            // finds at the read what one of its runs left there last, or the initializer, and
            // keeps it for the rest of the run. A local's address would be an earlier run's.
            const auto* pointerRead = llvm::dyn_cast<llvm::LoadInst>(&read);
            if (settled != nullptr && !settled->has_value() && global != nullptr && !runsOnce &&
                globals != nullptr && globals->runningOneAtATime == &home && !returnsTwice &&
                pointerRead != nullptr && pointerRead->getType()->isPointerTy() &&
                global->hasDefinitiveInitializer())
            {
                std::vector<std::pair<const llvm::Value*, std::int64_t>> values;
                bool known = true;
                for (const auto& [by, left] : slotWrites)
                {
                    if (!left.has_value() || llvm::isa_and_nonnull<llvm::AllocaInst>(left->first) ||
                        by->getFunction() != &home ||
                        llvm::isPotentiallyReachable(&read, by, nullptr, &dominators))
                    {
                        known = false;
                        break;
                    }
                    if (left->first != nullptr && llvm::find(values, *left) == values.end())
                        values.push_back(*left);
                }
                const llvm::APInt at(layout.getIndexTypeSizeInBits(global->getType()),
                                     static_cast<std::uint64_t>(slot), /*isSigned=*/true);
                const llvm::Constant* initial =
                    known ? llvm::ConstantFoldLoadFromConst(
                                const_cast<llvm::Constant*>(global->getInitializer()),
                                pointerRead->getType(), at, layout)
                          : nullptr;
                const Left initially = initial != nullptr ? identified(*initial) : std::nullopt;
                if (initially.has_value() && initially->first != nullptr &&
                    llvm::find(values, *initially) == values.end())
                    values.push_back(*initially);
                if (initially.has_value() && !values.empty())
                    *settled = std::move(values);
            }
            const auto held = ownAt.find(slot);
            if (held == ownAt.end() || !held->second.has_value() || ownStores.empty())
                return std::nullopt;
            // A global's bytes written by another function, or by any function that may run
            // again, may change at any time; only the entry running once orders its own writes.
            if (global != nullptr && !otherWrites.empty() &&
                (!runsOnce || llvm::any_of(otherWrites, [&](const llvm::Instruction* other)
                                           { return other->getFunction() != &home; })))
                return std::nullopt;
            // Whatever else writes those bytes comes before every store of the address the
            // function makes, and one such store comes ahead of the read on every path. A store
            // of the address elsewhere, by another function or thread, writes the same address.
            for (const llvm::StoreInst* store : ownStores)
                for (const llvm::Instruction* other : otherWrites)
                    if (store->getFunction() == &home &&
                        llvm::isPotentiallyReachable(store, other, nullptr, &dominators))
                        return std::nullopt;
            if (std::none_of(ownStores.begin(), ownStores.end(),
                             [&](const llvm::StoreInst* store)
                             {
                                 return store->getFunction() == &home &&
                                        dominators.dominates(store, &read);
                             }))
                return std::nullopt;
            return held->second;
        }

        /// Whether `test` holds of an instruction that may run before `at` in its function: in a
        /// block a path leads from to `at`, or before `at` in its own block.
        bool holdsBefore(const llvm::Instruction& at,
                         llvm::function_ref<bool(const llvm::Instruction&)> test)
        {
            const llvm::BasicBlock* home = at.getParent();
            llvm::SmallPtrSet<const llvm::BasicBlock*, 32> earlier;
            std::vector<const llvm::BasicBlock*> pending(llvm::pred_begin(home),
                                                         llvm::pred_end(home));
            while (!pending.empty())
            {
                const llvm::BasicBlock* block = pending.back();
                pending.pop_back();
                if (earlier.insert(block).second)
                    pending.insert(pending.end(), llvm::pred_begin(block), llvm::pred_end(block));
            }
            for (const llvm::BasicBlock* block : earlier)
                for (const llvm::Instruction& instruction : *block)
                    if (test(instruction))
                        return true;
            for (const llvm::Instruction& instruction : *home)
            {
                if (&instruction == &at)
                    return false;
                if (test(instruction))
                    return true;
            }
            return false;
        }
    } // namespace

    bool mayWriteOutsideLocalsBefore(const llvm::Instruction& at)
    {
        return holdsBefore(at, writesOutsideLocals);
    }

    std::optional<std::int64_t> ownAddressRead(const llvm::Value& object, std::int64_t slot,
                                               std::uint64_t size, const llvm::Instruction& read,
                                               ParameterFootprints& footprints,
                                               const GlobalAddressKeeping* globals)
    {
        const llvm::DominatorTree dominators(const_cast<llvm::Function&>(*read.getFunction()));
        return ownAddressHeldAt(object, slot, size, read, read.getModule()->getDataLayout(),
                                dominators, footprints, globals);
    }

    FieldRead fieldRead(const llvm::Value& object, std::int64_t slot, std::uint64_t size,
                        const llvm::Instruction& read, ParameterFootprints& footprints,
                        const GlobalAddressKeeping* globals)
    {
        const llvm::DominatorTree dominators(const_cast<llvm::Function&>(*read.getFunction()));
        FieldRead field;
        field.ownOffset =
            ownAddressHeldAt(object, slot, size, read, read.getModule()->getDataLayout(),
                             dominators, footprints, globals, &field.settled);
        return field;
    }

    std::optional<std::vector<JoinBefore>>
    joinsBefore(const llvm::Instruction& at, const ConcurrencySymbolClassifier& classifier,
                const llvm::DataLayout& layout)
    {
        std::vector<JoinBefore> joins;
        // A write other than a join of a handle read from a parameter's object settles nothing.
        const auto allowed = [&](const llvm::Instruction& instruction)
        {
            if (!writesOutsideLocals(instruction))
                return true;
            const auto* join = llvm::dyn_cast<llvm::CallBase>(&instruction);
            if (join == nullptr || classifier.classify(*join) != CallKind::PThreadJoin ||
                join->arg_size() < 2 ||
                !llvm::isa<llvm::ConstantPointerNull>(join->getArgOperand(1)))
                return false;
            const auto* handle = llvm::dyn_cast<llvm::LoadInst>(join->getArgOperand(0));
            if (handle == nullptr || !handle->isSimple())
                return false;
            const auto place = constantOffsetFrom(*handle->getPointerOperand(), 0, layout);
            const auto* parameter =
                place.has_value() ? llvm::dyn_cast<llvm::Argument>(place->first) : nullptr;
            if (parameter == nullptr)
                return false;
            joins.push_back(JoinBefore{.parameter = parameter->getArgNo(),
                                       .offset = place->second,
                                       .size = layout.getTypeStoreSize(handle->getType())});
            return true;
        };
        const llvm::BasicBlock* home = at.getParent();
        llvm::SmallPtrSet<const llvm::BasicBlock*, 32> earlier;
        std::vector<const llvm::BasicBlock*> pending(llvm::pred_begin(home), llvm::pred_end(home));
        while (!pending.empty())
        {
            const llvm::BasicBlock* block = pending.back();
            pending.pop_back();
            if (earlier.insert(block).second)
                pending.insert(pending.end(), llvm::pred_begin(block), llvm::pred_end(block));
        }
        for (const llvm::BasicBlock* block : earlier)
            for (const llvm::Instruction& instruction : *block)
                if (!allowed(instruction))
                    return std::nullopt;
        for (const llvm::Instruction& instruction : *home)
        {
            if (&instruction == &at)
                break;
            if (!allowed(instruction))
                return std::nullopt;
        }
        return joins;
    }

    const llvm::Value* storedBefore(const llvm::AllocaInst& object, std::int64_t offset,
                                    std::uint64_t size, const llvm::CallBase& call,
                                    const llvm::DataLayout& layout,
                                    const llvm::DominatorTree& dominators,
                                    ParameterFootprints& footprints)
    {
        const auto* store = llvm::dyn_cast_or_null<llvm::StoreInst>(
            lastWriteBefore(object, offset, size, call, layout, dominators, footprints));
        return store != nullptr ? store->getValueOperand()->stripPointerCasts() : nullptr;
    }

    const llvm::CallBase* creationBefore(const llvm::AllocaInst& object, std::int64_t offset,
                                         std::uint64_t size, const llvm::CallBase& call,
                                         const llvm::DataLayout& layout,
                                         const llvm::DominatorTree& dominators,
                                         ParameterFootprints& footprints)
    {
        const auto* creation = llvm::dyn_cast_or_null<llvm::CallBase>(
            lastWriteBefore(object, offset, size, call, layout, dominators, footprints));
        return creation != nullptr &&
                       footprints.classifier().classify(*creation) == CallKind::PThreadCreate
                   ? creation
                   : nullptr;
    }

    std::optional<std::pair<const llvm::Value*, std::int64_t>>
    constantOffsetFrom(const llvm::Value& address, std::int64_t extra,
                       const llvm::DataLayout& layout)
    {
        if (!address.getType()->isPointerTy())
            return std::nullopt;
        llvm::APInt offset(layout.getIndexTypeSizeInBits(address.getType()),
                           static_cast<std::uint64_t>(extra), /*isSigned=*/true);
        const llvm::Value* value = &address;
        llvm::SmallPtrSet<const llvm::Value*, 8> visited;
        while (true)
        {
            if (!visited.insert(value).second)
                return std::nullopt;
            const llvm::Value* forwarded = invariantValue(value);
            if (forwarded == nullptr || !forwarded->getType()->isPointerTy())
                return std::nullopt;
            llvm::APInt step(offset.getBitWidth(), 0);
            // The offsets clang computes into a global are constant, and not marked in bounds.
            const llvm::Value* base = forwarded->stripAndAccumulateConstantOffsets(
                layout, step, /*AllowNonInbounds=*/llvm::isa<llvm::Constant>(forwarded));
            bool overflow = false;
            offset = offset.sadd_ov(step, overflow);
            if (overflow)
                return std::nullopt;
            if (base == value)
                break;
            value = base;
        }
        const std::optional<std::int64_t> bytes = offset.trySExtValue();
        if (!bytes)
            return std::nullopt;
        return std::pair{value, *bytes};
    }

    namespace
    {
        /// Finds the places `placesPointed` gives.
        class PointedPlaces
        {
          public:
            explicit PointedPlaces(const llvm::DataLayout& layout) : layout_(layout) {}

            /// Adds to `places` those of `pointer`, through which an object of `width` bytes is
            /// reached. False when one is not found.
            [[nodiscard]] bool add(const llvm::Value& pointer, std::uint64_t width,
                                   std::vector<PointedPlace>& places)
            {
                // ponytail: bounded steps; past them the pointer may lie anywhere.
                constexpr unsigned kMaxSteps = 256;
                const auto exact = constantOffsetFrom(pointer, 0, layout_);
                if (!exact.has_value() || ++steps_ > kMaxSteps)
                    return false;
                const auto& [value, offset] = *exact;
                const auto [widest, fields] = stepsBetween(pointer, *value);
                width = std::max(width, widest);
                std::vector<PointedPlace> found;
                if (const auto* step = llvm::dyn_cast<llvm::GEPOperator>(value))
                {
                    if (!addIndexed(*step, width, found))
                        return false;
                }
                else if (const std::vector<const llvm::Value*> sides = sidesOf(*value);
                         !sides.empty())
                {
                    if (!addSides(*value, sides, width, found))
                        return false;
                }
                else
                    found.push_back({.base = value});
                // Past an element of an array, at another one or inside it.
                for (PointedPlace& place : found)
                {
                    if (place.array == 0)
                        place.offset += offset;
                    for (const auto& [distance, unit] : fields)
                        if (place.array != 0 && unit != place.element)
                            place.within += distance;
                    places.push_back(place);
                }
                return true;
            }

          private:
            [[nodiscard]] std::uint64_t sizeOf(const llvm::Type& type) const
            {
                return layout_.getTypeAllocSize(const_cast<llvm::Type*>(&type)).getKnownMinValue();
            }

            /// The constant steps from `pointer` to `value`: how far each goes, with the size of
            /// what it moves by when it moves the pointer itself, zero when it picks a place in
            /// what the pointer leads to; and the size of the largest record a field is picked in.
            [[nodiscard]] std::pair<std::uint64_t,
                                    std::vector<std::pair<std::int64_t, std::uint64_t>>>
            stepsBetween(const llvm::Value& pointer, const llvm::Value& value) const
            {
                std::uint64_t widest = 0;
                std::vector<std::pair<std::int64_t, std::uint64_t>> steps;
                const llvm::Value* at = invariantValue(&pointer);
                while (at != nullptr && at != &value)
                {
                    const auto* step = llvm::dyn_cast<llvm::GEPOperator>(at);
                    if (step != nullptr)
                    {
                        const std::uint64_t unit = sizeOf(*step->getSourceElementType());
                        llvm::APInt distance(layout_.getIndexTypeSizeInBits(step->getType()), 0);
                        step->accumulateConstantOffset(layout_, distance);
                        steps.emplace_back(distance.getSExtValue(),
                                           step->getNumIndices() == 1 ? unit : 0);
                        if (step->getSourceElementType()->isStructTy())
                            widest = std::max(widest, unit);
                    }
                    const llvm::Value* from =
                        step != nullptr ? step->getPointerOperand() : at->stripPointerCasts();
                    at = from != at ? invariantValue(from) : nullptr;
                }
                return {widest, std::move(steps)};
            }

            /// The values `value` may be: each side of a choice, or each value a local variable
            /// takes that is only read and written; none for any other value.
            [[nodiscard]] static std::vector<const llvm::Value*> sidesOf(const llvm::Value& value)
            {
                std::vector<const llvm::Value*> sides;
                if (const auto* merge = llvm::dyn_cast<llvm::PHINode>(&value))
                    sides.assign(merge->value_op_begin(), merge->value_op_end());
                else if (const auto* select = llvm::dyn_cast<llvm::SelectInst>(&value))
                    sides = {select->getTrueValue(), select->getFalseValue()};
                else if (const auto* read = llvm::dyn_cast<llvm::LoadInst>(&value))
                    if (const auto* local =
                            llvm::dyn_cast<llvm::AllocaInst>(read->getPointerOperand()))
                        sides = valuesStoredIn(*local).value_or(sides);
                return sides;
            }

            /// Adds the places of a pointer that may be any of `sides`. One of them computed from
            /// the pointer itself moves it along the arrays the others start in.
            [[nodiscard]] bool addSides(const llvm::Value& value,
                                        const std::vector<const llvm::Value*>& sides,
                                        std::uint64_t width, std::vector<PointedPlace>& places)
            {
                const auto* read = llvm::dyn_cast<llvm::LoadInst>(&value);
                const llvm::Value* choice = read != nullptr ? read->getPointerOperand() : &value;
                if (const auto [known, first] = moved_.try_emplace(choice, false); !first)
                {
                    known->second = true;
                    return true;
                }
                std::vector<std::pair<const llvm::Value*, std::vector<PointedPlace>>> found;
                for (const llvm::Value* side : sides)
                    if (!add(*side, width,
                             found.emplace_back(side, std::vector<PointedPlace>{}).second))
                        return false;
                const bool moved = moved_.at(choice);
                moved_.erase(choice);
                // The side moving the pointer gives no place, and tells by which elements.
                std::uint64_t element = 0;
                for (const auto& [side, starts] : found)
                    if (const auto* step = llvm::dyn_cast<llvm::GEPOperator>(side);
                        step != nullptr && starts.empty())
                        element = sizeOf(*step->getSourceElementType());
                for (const auto& [side, starts] : found)
                    for (const PointedPlace& start : starts)
                        if (!moved)
                            places.push_back(start);
                        else if (!addAround(start, *side, width, element, places))
                            return false;
                return true;
            }

            /// Adds the places of `step`, an indexing step that is not constant.
            [[nodiscard]] bool addIndexed(const llvm::GEPOperator& step, std::uint64_t width,
                                          std::vector<PointedPlace>& places)
            {
                const llvm::Value& start = *step.getPointerOperand();
                std::vector<PointedPlace> starts;
                const std::uint64_t stepped =
                    step.getSourceElementType()->isStructTy()
                        ? std::max(width, sizeOf(*step.getSourceElementType()))
                        : width;
                if (!add(start, stepped, starts))
                    return false;
                // The array the first variable index picks an element of, unless that index moves
                // the pointer itself, then what is reached in that element.
                PointedPlace picked;
                bool found = false;
                const llvm::Type* indexed = nullptr;
                for (auto index = llvm::gep_type_begin(step); index != llvm::gep_type_end(step);
                     ++index)
                {
                    std::int64_t& reached = found ? picked.within : picked.offset;
                    const auto* constant = llvm::dyn_cast<llvm::ConstantInt>(index.getOperand());
                    if (llvm::StructType* record = index.getStructTypeOrNull())
                        reached += static_cast<std::int64_t>(
                            layout_.getStructLayout(record)->getElementOffset(
                                static_cast<unsigned>(constant->getZExtValue())));
                    else if (const std::uint64_t element =
                                 index.getSequentialElementStride(layout_).getKnownMinValue();
                             constant != nullptr)
                        reached += constant->getSExtValue() * static_cast<std::int64_t>(element);
                    else if (found)
                    {
                        picked.span = sizeOf(*indexed);
                        break;
                    }
                    else
                    {
                        found = true;
                        picked.array = indexed != nullptr ? sizeOf(*indexed) : 0;
                        picked.element = element;
                    }
                    indexed = index.getIndexedType();
                }
                for (PointedPlace place : starts)
                {
                    if (picked.array == 0)
                    {
                        if (!addAround(place, start, stepped, picked.element, places))
                            return false;
                        if (places.back().span == 0)
                        {
                            places.back().within += picked.within;
                            places.back().span = picked.span;
                        }
                        continue;
                    }
                    if (width > picked.array)
                        return false;
                    if (place.array == 0)
                    {
                        picked.base = place.base;
                        places.push_back(picked);
                        places.back().offset += place.offset;
                        continue;
                    }
                    // An array inside an element of the one the pointer lies in.
                    if (place.span == 0)
                    {
                        place.within += picked.offset;
                        place.span = picked.array;
                    }
                    places.push_back(place);
                }
                return true;
            }

            /// Adds the array `pointer`, which lies at `place`, points into. False when what is
            /// reached is larger than that array, or than an `element` of one of unknown bounds:
            /// the pointer went from an element back to what holds it.
            [[nodiscard]] bool addAround(const PointedPlace& place, const llvm::Value& pointer,
                                         std::uint64_t width, std::uint64_t element,
                                         std::vector<PointedPlace>& places) const
            {
                const std::optional<DesignatedObject> array = designatedObject(pointer, layout_);
                PointedPlace around = place;
                if (place.array == 0)
                {
                    if (width > (array.has_value() ? array->bytes : element))
                        return false;
                    around.offset += array.has_value() ? array->begin : 0;
                    around.array = array.has_value() ? array->bytes : PointedPlace::kUnbounded;
                    around.element = element;
                }
                // In an element of another array already: an array of that element, or anywhere.
                else if (place.span == 0 && array.has_value())
                {
                    around.within += array->begin;
                    around.span = array->bytes;
                }
                else if (place.span == 0)
                    around.element = 0;
                places.push_back(around);
                return true;
            }

            const llvm::DataLayout& layout_;
            /// The choices being followed, and whether a side of each leads back to it.
            std::map<const llvm::Value*, bool> moved_;
            unsigned steps_ = 0;
        };
    } // namespace

    WrittenBytes PointedPlace::written(std::optional<std::uint64_t> bytes) const
    {
        if (array == 0)
            return {.offset = offset, .bytes = bytes};
        if (array == kUnbounded)
            return {.offset = offset};
        // Before an element, in what is no other one: out of the array.
        if (within < 0)
            return {.offset = offset};
        const std::uint64_t reached = span != 0 ? span : bytes.value_or(element);
        if (element == 0 || within + reached > element || array % element != 0)
            return {.offset = offset, .bytes = array};
        return {.offset = offset + within,
                .bytes = reached,
                .every = element,
                .times = array / element};
    }

    std::optional<std::vector<PointedPlace>>
    placesPointed(const llvm::Value& pointer, std::uint64_t width, const llvm::DataLayout& layout)
    {
        std::vector<PointedPlace> places;
        if (!PointedPlaces(layout).add(pointer, width, places))
            return std::nullopt;
        return places;
    }

    namespace
    {
        /// A call that waits for the thread whose handle is one of its operands: a join, or a
        /// call to a helper that joins that parameter on every normal return.
        struct JoinSite
        {
            const llvm::CallBase* call = nullptr;
            unsigned operand = 0;
            /// A `pthread_t` travels by value, loaded from the storage its creation wrote; a
            /// `std::thread` is handed over by address.
            bool byValue = false;
            /// The call's result is the join's status: a `pthread_join`, or a helper reporting one.
            bool reportsStatus = false;
            /// Where the join has certainly waited, when its result proves it anywhere. The call
            /// joins the thread either way.
            std::optional<JoinSuccess> success;
            /// The thread, when it is not the operand itself: a call through a pointer-to-member is
            /// handed the object adjusted by the pair, the adjustment being proven nil.
            const llvm::Value* object = nullptr;
            /// Bytes past `handle()` where the handle joined lies, when the call joins a member of
            /// the object it is handed. Sites with a nonzero offset are listed only to the analyses
            /// asking for them: every other one reads `handle()` as the handle itself.
            std::int64_t offset = 0;

            [[nodiscard]] const llvm::Value& handle() const
            {
                return object != nullptr ? *object : *call->getArgOperand(operand);
            }
        };

        struct CountedLoop
        {
            const llvm::Value* induction = nullptr;
            const llvm::Value* begin = nullptr;
            const llvm::Value* end = nullptr;
            llvm::CmpInst::Predicate predicate = llvm::CmpInst::BAD_ICMP_PREDICATE;
            /// The store raising the counter by one, once a round.
            const llvm::StoreInst* increment = nullptr;
        };

        /// A bound of a slot range: a known index, or a value that only equals itself.
        struct SlotBound
        {
            std::optional<std::int64_t> index;
            const llvm::Value* value = nullptr;
        };

        /// The slots of one handle array that a spawn fills or a join loop visits: the handles
        /// `stride` bytes apart from `origin`, the byte offset of index 0 in `array`, for the
        /// indices in `[begin, end)` as a loop comparing with `predicate` runs over them.
        struct SlotRange
        {
            const llvm::Value* array = nullptr;
            std::int64_t origin = 0;
            std::int64_t stride = 0;
            SlotBound begin;
            SlotBound end;
            llvm::CmpInst::Predicate predicate = llvm::CmpInst::BAD_ICMP_PREDICATE;
        };

        /// The slots each spawn of a function fills, where its handle address names them, by the
        /// call storing the handle: the creation, or the move of a thread started into a local.
        using SpawnFills = std::unordered_map<const llvm::CallBase*, SlotRange>;

        bool atMost(const SlotBound& lower, const SlotBound& upper)
        {
            if (lower.index.has_value() && upper.index.has_value())
                return *lower.index <= *upper.index;
            return lower.value != nullptr && lower.value == upper.value;
        }

        /// Whether every slot `filled` names is one `visited` names.
        bool covers(const SlotRange& visited, const SlotRange& filled)
        {
            // A single slot (stride 0) is covered when the loop's grid of known bounds passes it.
            if (filled.stride == 0)
            {
                const auto shift = llvm::checkedSub(filled.origin, visited.origin);
                if (visited.array != filled.array || visited.stride <= 0 || !shift ||
                    *shift % visited.stride != 0 || !visited.begin.index || !visited.end.index)
                    return false;
                const std::int64_t slot = *shift / visited.stride;
                return *visited.begin.index <= slot && slot < *visited.end.index;
            }
            // Two loops bounded by one value run alike only when they compare with it alike: a
            // negative `n` stops a signed loop at once and sends an unsigned one far past it. A
            // count, filled by no comparison, holds only indices its spawn stored at.
            const bool known =
                visited.begin.index && visited.end.index && filled.begin.index && filled.end.index;
            const bool alike = known || visited.predicate == filled.predicate ||
                               filled.predicate == llvm::CmpInst::BAD_ICMP_PREDICATE;
            return visited.array == filled.array && visited.origin == filled.origin &&
                   visited.stride == filled.stride && alike &&
                   atMost(visited.begin, filled.begin) && atMost(filled.end, visited.end);
        }

        /// The byte offsets of the first and the last handle `range` names, when its bounds are
        /// known and it names any.
        std::optional<std::pair<std::int64_t, std::int64_t>> knownSpan(const SlotRange& range)
        {
            if (!range.begin.index || !range.end.index || *range.begin.index >= *range.end.index)
                return std::nullopt;
            const auto first = llvm::checkedMulAdd(range.stride, *range.begin.index, range.origin);
            const auto last = llvm::checkedMulAdd(range.stride, *range.end.index - 1, range.origin);
            if (!first || !last)
                return std::nullopt;
            return std::pair{*first, *last};
        }

        /// Whether two ranges of known bounds name no slot in common. Laid out on one grid, two
        /// handles meet only where they start together.
        bool disjoint(const SlotRange& first, const SlotRange& second)
        {
            const auto a = knownSpan(first);
            const auto b = knownSpan(second);
            // Handles of one array start apart unless they are the same handle.
            if (first.stride == 0 || second.stride == 0)
                return first.array == second.array && a && b &&
                       (a->second < b->first || b->second < a->first);
            const auto shift = llvm::checkedSub(first.origin, second.origin);
            return first.array == second.array && first.stride > 0 &&
                   first.stride == second.stride && shift && *shift % first.stride == 0 && a && b &&
                   (a->second < b->first || b->second < a->first);
        }

        /// Whether `other` stores its handle only into slots `writer` never fills.
        bool fillsApart(const llvm::CallBase& writer, const llvm::CallBase& other,
                        const SpawnFills* fills)
        {
            if (fills == nullptr)
                return false;
            const auto mine = fills->find(&writer);
            const auto theirs = fills->find(&other);
            return mine != fills->end() && theirs != fills->end() &&
                   disjoint(mine->second, theirs->second);
        }

        bool reachesNormalReturn(const llvm::BasicBlock* start)
        {
            llvm::SmallPtrSet<const llvm::BasicBlock*, 32> visited;
            std::vector<const llvm::BasicBlock*> pending{start};
            while (!pending.empty())
            {
                const auto* block = pending.back();
                pending.pop_back();
                if (!visited.insert(block).second)
                    continue;
                if (llvm::isa<llvm::ReturnInst>(block->getTerminator()))
                    return true;
                for (const auto* successor : llvm::successors(block))
                    pending.push_back(successor);
            }
            return false;
        }

        bool noEarlyNormalExit(const llvm::Loop& loop)
        {
            for (const auto* block : loop.blocks())
                if (block != loop.getHeader())
                    for (const auto* successor : llvm::successors(block))
                        if (!loop.contains(successor) && reachesNormalReturn(successor))
                            return false;
            return true;
        }

        /// Blocks from which a normal return is reachable. The others only unwind, and a proof
        /// about normal returns says nothing about them (see `completionCoversReturns`).
        llvm::SmallPtrSet<const llvm::BasicBlock*, 32>
        blocksReachingNormalReturn(const llvm::Function& function)
        {
            llvm::SmallPtrSet<const llvm::BasicBlock*, 32> reaching;
            std::vector<const llvm::BasicBlock*> pending;
            for (const auto& block : function)
                if (llvm::isa<llvm::ReturnInst>(block.getTerminator()))
                    pending.push_back(&block);
            while (!pending.empty())
            {
                const auto* block = pending.back();
                pending.pop_back();
                if (!reaching.insert(block).second)
                    continue;
                for (const auto* predecessor : llvm::predecessors(block))
                    pending.push_back(predecessor);
            }
            return reaching;
        }

        /// A local only ever loaded from and stored into: whatever it holds, nothing but its own
        /// loads hands on.
        bool isPointerLocal(const llvm::Value& value)
        {
            if (!llvm::isa<llvm::AllocaInst>(value))
                return false;
            for (const llvm::User* user : value.users())
            {
                const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                if (store != nullptr ? store->getPointerOperand() != &value
                                     : !llvm::isa<llvm::LoadInst>(user) &&
                                           !llvm::isa<llvm::DbgInfoIntrinsic>(user) &&
                                           !llvm::isa<llvm::LifetimeIntrinsic>(user))
                    return false;
            }
            return true;
        }

        /// Whether a demangled scope is the standard class `name`, whatever its template
        /// arguments, in `std` or in an inline namespace of it such as libc++'s `std::__1`.
        bool isStdClass(std::string_view scope, std::string_view name)
        {
            if (!scope.starts_with("std::"))
                return false;
            scope.remove_prefix(std::string_view("std::").size());
            if (scope.starts_with("__"))
            {
                const std::size_t inner = scope.find("::");
                if (inner == std::string_view::npos)
                    return false;
                scope.remove_prefix(inner + 2);
            }
            return scope.starts_with(name) &&
                   (scope.size() == name.size() || scope[name.size()] == '<');
        }

        /// Whether `call` builds an empty `std::thread`: its default constructor, the only one
        /// taking nothing but the object. It starts no thread and keeps no pointer to the object.
        bool buildsEmptyThread(const llvm::CallBase& call)
        {
            const llvm::Function* callee = call.getCalledFunction();
            if (callee == nullptr || call.arg_size() != 1 || !callee->getName().contains("thread"))
                return false;
            const std::optional<DemangledName> name = demangleFunction(callee->getName());
            return name.has_value() && name->base == "thread" &&
                   isStdClass(name->context, "thread");
        }

        /// A join a function makes through a pointer-to-member it is handed: `pair`, in the terms of
        /// the function, names the member `call` invokes on the thread. Whether that joins the
        /// thread depends on each caller's pair.
        struct MemberCondition
        {
            HeldPair pair;
            MemberCall call;

            friend bool operator==(const MemberCondition&, const MemberCondition&) = default;
        };

        /// The parameter a function invokes a member on, on every normal return, through a
        /// pointer-to-member it is handed or names itself. Whether that joins the parameter is told
        /// where the pair is resolved, at each call.
        struct MemberJoin
        {
            unsigned object = 0;
            MemberCondition member;

            friend bool operator==(const MemberJoin&, const MemberJoin&) = default;
        };

        /// The members each function of the unit invokes on a parameter through a pointer-to-member.
        /// They stay in the unit: unlike `JoiningHelpers`, what they join may depend on the caller,
        /// and no other unit is told about them.
        struct MemberJoins
        {
            const HeldMemberAnalysis& held;
            const JoiningHelpers& helpers;
            /// The functions not established to start no thread. A member among them joins nothing
            /// a caller can rely on: the analyses that follow a call do not follow one through a
            /// pointer-to-member, so a thread it starts would go unseen once its join is known.
            const std::unordered_set<const llvm::Function*>& possibleStarters;
            /// What the unit's functions do to the objects they are handed, for a thread started
            /// on a storage that holds its own handle.
            ParameterFootprints& footprints;
            std::unordered_map<const llvm::Function*, std::vector<MemberJoin>> byFunction;
        };

        bool overlapsAt(const ParameterFootprint::Range& range, std::int64_t offset,
                        const ParameterFootprint::Range& handle)
        {
            return range.begin + offset < handle.end && handle.begin < range.end + offset;
        }

        bool parameterMayWrite(const llvm::Function& function, unsigned parameter,
                               std::int64_t offset, const ParameterFootprint::Range& bytes,
                               ParameterFootprints& footprints)
        {
            if (parameter >= function.arg_size())
                return true;
            const ParameterFootprint footprint = footprints.of(function, parameter);
            if (footprint.all.writesWholeObject || footprint.handedOn ||
                footprint.locks.wholeObject)
                return true;
            for (const auto* written : {&footprint.all.writes, &footprint.locks.ranges})
            {
                for (const ParameterFootprint::Range& range : *written)
                {
                    if (overlapsAt(range, offset, bytes))
                        return true;
                }
            }
            return false;
        }

        /// Whether a thread started on `entry`, handed a pointer `offset` bytes into an object,
        /// may write some of `handle`'s bytes there, itself or through the functions it calls.
        /// Whatever its footprint does not place counts as a write anywhere: an escape, the object
        /// handed on to a function that may keep its address, to a synchronization call, or to a
        /// thread it starts, which may outlive it and write the handle later. The locks it takes
        /// are written where their type places them, and anywhere when it takes the pointer it is
        /// handed as a lock.
        bool threadMayWrite(const llvm::Function& entry, std::int64_t offset,
                            const ParameterFootprint::Range& handle,
                            ParameterFootprints& footprints)
        {
            return parameterMayWrite(entry, 0, offset, handle, footprints);
        }

        /// Whether some of the bytes `written` lie between `begin` and `end`.
        bool reaches(const WrittenBytes& written, std::int64_t begin, std::int64_t end)
        {
            if (!written.bytes.has_value())
                return true;
            // Of those that come again, the ones around `begin`: the last to start before it, and
            // the next.
            const auto every = static_cast<std::int64_t>(written.every);
            const std::int64_t near =
                every == 0 ? 0 : std::max<std::int64_t>((begin - written.offset) / every, 0);
            for (std::int64_t round = near;
                 round <= near + 1 && round < static_cast<std::int64_t>(written.times); ++round)
            {
                const std::int64_t start = written.offset + round * every;
                if (start < end && begin < start + static_cast<std::int64_t>(*written.bytes))
                    return true;
            }
            return false;
        }

        /// Whether the thread `question` is about may write some of `handle`'s bytes through the
        /// pointer it asks of, lying `offset` bytes into their object: by what its entry writes
        /// past it, by the bytes it writes there directly, or anywhere when neither is known.
        bool questionMayWrite(const HandleAliasQuestion& question, std::int64_t offset,
                              const ParameterFootprint::Range& handle,
                              ParameterFootprints& footprints)
        {
            if (question.entry != nullptr)
                return threadMayWrite(*question.entry, offset, handle, footprints);
            if (!question.written.has_value())
                return true;
            return reaches({.offset = offset,
                            .bytes = question.written,
                            .every = question.every,
                            .times = question.times},
                           handle.begin, handle.end);
        }

        /// Whether the thread `creation` starts writes the handle it fills through the pointer it
        /// is handed, at a place its code gives: a join of that handle may wait for another. Its
        /// own identifier, stored there by the thread, leaves the handle as it is.
        bool threadWritesOwnHandle(const llvm::CallBase& creation,
                                   const ConcurrencySymbolClassifier& classifier,
                                   ParameterFootprints& footprints)
        {
            constexpr unsigned kThreadArgumentOperand = 3;
            const llvm::Function* entry = entryNamedBy(creation);
            if (classifier.classify(creation) != CallKind::PThreadCreate || entry == nullptr ||
                entry->isDeclaration() || entry->arg_empty())
                return false;
            const llvm::DataLayout& layout = creation.getModule()->getDataLayout();
            const auto handed =
                constantOffsetFrom(*creation.getArgOperand(kThreadArgumentOperand), 0, layout);
            const auto handle = constantOffsetFrom(*creation.getArgOperand(0), 0, layout);
            const auto size = handleSize(*creation.getArgOperand(0), layout);
            if (!handed.has_value() || !handle.has_value() || !size.has_value() ||
                handed->first != handle->first)
                return false;
            const ParameterFootprint::Range bytes{.begin = handle->second,
                                                  .end = handle->second +
                                                         static_cast<std::int64_t>(*size),
                                                  .isAtomic = false};
            const auto writesHandle = [&](ParameterFootprints& read)
            {
                return llvm::any_of(
                    read.of(*entry, 0).all.writes, [&](const ParameterFootprint::Range& written)
                    { return !written.isPicked && overlapsAt(written, handed->second, bytes); });
            };
            ParameterFootprints others(
                classifier, layout,
                [&](const llvm::StoreInst& store)
                {
                    const auto* stored = llvm::dyn_cast_or_null<llvm::CallBase>(
                        invariantValue(store.getValueOperand()));
                    return stored != nullptr && classifier.identifiesCallingThread(*stored);
                },
                /*heldToTheLanguage=*/true);
            return writesHandle(footprints) && writesHandle(others);
        }

        /// Whether a thread started on `entry` writes anything through the pointer it is handed,
        /// wherever that pointer lies in an object: a write its footprint places or not, a lock
        /// it takes there, or the object handed on to something that may write it.
        bool threadMayWriteAnywhere(const llvm::Function& entry, ParameterFootprints& footprints)
        {
            if (entry.arg_empty())
                return true;
            const ParameterFootprint footprint = footprints.of(entry, 0);
            return footprint.all.writesAnything() || footprint.handedOn ||
                   footprint.locks.wholeObject || !footprint.locks.ranges.empty();
        }

        std::optional<llvm::LibFunc> libraryFunctionOf(const llvm::Function& function);

        /// Whether `function` is the runtime's giving the exception a handler catches.
        bool catchesException(const llvm::Function& function)
        {
            return function.getName() == "__cxa_begin_catch";
        }

        /// Whether `holds` of the name of each type the handlers of `function` catch, empty for one
        /// catching anything.
        bool eachCaughtType(const llvm::Function& function,
                            llvm::function_ref<bool(llvm::StringRef)> holds)
        {
            for (const llvm::Instruction& instruction : llvm::instructions(function))
                if (const auto* pad = llvm::dyn_cast<llvm::LandingPadInst>(&instruction))
                    for (unsigned clause = 0; clause < pad->getNumClauses(); ++clause)
                        if (pad->isCatch(clause) && !holds(pad->getClause(clause)->getName()))
                            return false;
            return true;
        }

        /// Whether `value` is the address of an exception: what a landing pad is given, or what a
        /// handler catches, unless one there may catch a pointer, which it finds itself.
        bool isException(const llvm::Value* value)
        {
            if (const auto* part = llvm::dyn_cast_or_null<llvm::ExtractValueInst>(value))
                return llvm::isa<llvm::LandingPadInst>(part->getAggregateOperand());
            const auto* call = llvm::dyn_cast_or_null<llvm::CallBase>(value);
            const llvm::Function* callee = call != nullptr ? call->getCalledFunction() : nullptr;
            return callee != nullptr && catchesException(*callee) &&
                   eachCaughtType(*call->getFunction(),
                                  [](llvm::StringRef type) { return !type.starts_with("_ZTIP"); });
        }

        /// Whether `value` is the address of a fresh object: what a call declared to alias nothing
        /// returns, or malloc and the like, which some headers do not declare so, or an exception.
        bool isAllocation(const llvm::Value* value)
        {
            if (isException(value))
                return true;
            const auto* call = llvm::dyn_cast_or_null<llvm::CallBase>(value);
            if (call == nullptr || llvm::isNoAliasCall(call))
                return call != nullptr;
            const llvm::Function* callee = call->getCalledFunction();
            const llvm::LibFunc made =
                callee != nullptr && callee->isDeclaration()
                    ? libraryFunctionOf(*callee).value_or(llvm::LibFunc::NumLibFuncs)
                    : llvm::LibFunc::NumLibFuncs;
            return made == llvm::LibFunc_malloc || made == llvm::LibFunc_calloc ||
                   made == llvm::LibFunc_aligned_alloc ||
                   (callee != nullptr && callee->getName() == "__cxa_allocate_exception");
        }

        /// Whether `call` has the runtime call its first operand, a destructor, on its second once
        /// the program exits.
        bool registersDestructor(const llvm::CallBase& call)
        {
            const llvm::Function* callee = call.getCalledFunction();
            return callee != nullptr && callee->getName() == "__cxa_atexit" && call.arg_size() == 3;
        }

        /// Whether `function` is declared to return one of its parameters, as constructors and
        /// destructors are on some targets: each call finds there what it passes, and no more.
        bool returnsWhatItIsHanded(const llvm::Function& function)
        {
            return llvm::any_of(function.args(), [](const llvm::Argument& parameter)
                                { return parameter.hasReturnedAttr(); });
        }

        /// Whether `call` names a function of the C++ library.
        bool callsStandardLibrary(const llvm::CallBase& call,
                                  const ConcurrencySymbolClassifier& classifier)
        {
            const llvm::Function* callee = classifier.directCallee(call);
            return callee != nullptr && ConcurrencySymbolClassifier::isStandardLibrary(*callee);
        }

        /// The function of the C++ library whose code, held here, `call` runs; null for any other
        /// call. It may run the program's in turn even in a call the analyses understand, as a wait
        /// does the condition it checks.
        const llvm::Function* libraryCodeRunBy(const llvm::CallBase& call,
                                               const ConcurrencySymbolClassifier& classifier)
        {
            const llvm::Function* callee = classifier.directCallee(call);
            return callsStandardLibrary(call, classifier) && !callee->isDeclaration() ? callee
                                                                                      : nullptr;
        }

        /// Whether `function` calls what a std::function holds, or goes on with a coroutine, which
        /// any unit may have put there; but in the one libstdc++ sets a future by.
        bool callsAnyFunction(const llvm::Function& function)
        {
            const llvm::StringRef name = function.getName();
            if (name.contains("coroutine_handleI"))
                return name.contains("6resume") || name.contains("7destroy") ||
                       name.contains("Ecl");
            return name.contains("EEcl") && !name.contains("__future_base") &&
                   (name.contains("functionI") || name.contains("__value_funcI"));
        }

        /// `type` without the names given to it, nor its qualifiers.
        const llvm::DIType* withoutNames(const llvm::DIType* type)
        {
            const auto* named = llvm::dyn_cast_or_null<llvm::DIDerivedType>(type);
            const unsigned tag = named != nullptr ? named->getTag() : 0;
            return tag == llvm::dwarf::DW_TAG_typedef || tag == llvm::dwarf::DW_TAG_const_type ||
                           tag == llvm::dwarf::DW_TAG_volatile_type ||
                           tag == llvm::dwarf::DW_TAG_restrict_type
                       ? withoutNames(named->getBaseType())
                       : type;
        }

        /// The types of what `function`, one whose code is held here, gives back then takes, as its
        /// declaration tells; none when it does not.
        llvm::DITypeRefArray declaredTypes(const llvm::Function& function)
        {
            const llvm::DISubprogram* definition = function.getSubprogram();
            return definition != nullptr ? definition->getType()->getTypeArray()
                                         : llvm::DITypeRefArray{};
        }

        /// The type of what `function` gives back; null when nothing tells it.
        const llvm::DIType* typeGivenBack(const llvm::Function& function)
        {
            const llvm::DITypeRefArray types = declaredTypes(function);
            return types && types.size() > 0 ? withoutNames(types[0]) : nullptr;
        }

        /// The type of `parameter`; null when nothing tells it, as for a record handed in parts.
        const llvm::DIType* typeOf(const llvm::Argument& parameter)
        {
            const llvm::Function& function = *parameter.getParent();
            const unsigned first = function.hasStructRetAttr() ? 1 : 0;
            const llvm::DITypeRefArray types = declaredTypes(function);
            return types && types.size() + first == function.arg_size() + 1 &&
                           parameter.getArgNo() >= first
                       ? withoutNames(types[parameter.getArgNo() - first + 1])
                       : nullptr;
        }

        /// Whether `function`, one of the C++ library, gives a number back, and not the bytes of
        /// what it is handed.
        bool givesNumber(const llvm::Function& function)
        {
            return !function.getName().contains("bit_cast") &&
                   llvm::isa_and_nonnull<llvm::DIBasicType>(typeGivenBack(function));
        }

        /// What a pointer or a reference leads to, as far as its type tells: its size, or 0, and the
        /// names, without scope nor template arguments, of the classes laid out from its start: its
        /// own, its bases and the one of its first field.
        struct LedTo
        {
            std::uint64_t bytes = 0;
            std::vector<llvm::StringRef> names;
        };

        /// Adds to `names` those of the classes laid out from the start of `type`, that of a `field`
        /// or not: an empty one, which may be any, for a class only declared, or whose name a
        /// typedef gives. LLVM calls "anon" a field's that has none.
        void addNames(const llvm::DIType* type, std::vector<llvm::StringRef>& names,
                      bool field = false)
        {
            const auto* record = llvm::dyn_cast_or_null<llvm::DICompositeType>(withoutNames(type));
            if (record == nullptr)
                return;
            const bool unnamed = field && record == type && record->getName().empty();
            names.push_back(unnamed                   ? "anon"
                            : record->isForwardDecl() ? ""
                                                      : record->getName().split('<').first);
            for (const llvm::DINode* element : record->getElements())
                if (const auto* part = llvm::dyn_cast<llvm::DIDerivedType>(element);
                    part != nullptr && !part->isStaticMember() &&
                    (part->getTag() == llvm::dwarf::DW_TAG_inheritance ||
                     (part->getTag() == llvm::dwarf::DW_TAG_member &&
                      part->getOffsetInBits() == 0)))
                    addNames(part->getBaseType(), names, /*field=*/true);
        }

        /// What a value of the type `given`, null when nothing tells it, leads to.
        LedTo ledToBy(const llvm::DIType* given)
        {
            const auto* pointer = llvm::dyn_cast_or_null<llvm::DIDerivedType>(given);
            const unsigned tag = pointer != nullptr ? pointer->getTag() : 0;
            const llvm::DIType* type = tag == llvm::dwarf::DW_TAG_pointer_type ||
                                               tag == llvm::dwarf::DW_TAG_reference_type ||
                                               tag == llvm::dwarf::DW_TAG_rvalue_reference_type
                                           ? withoutNames(pointer->getBaseType())
                                           : nullptr;
            LedTo led{.bytes = type != nullptr ? type->getSizeInBits() / 8 : 0};
            addNames(type, led.names);
            return led;
        }

        /// What becomes of a pointer handed to a call: the call may keep it, this unit goes on with
        /// it as `parameter`, or neither. The call may also give it back as its result.
        struct HandedPointer
        {
            bool mayBeKept = true;
            const llvm::Argument* parameter = nullptr;
            bool mayComeBack = false;
        };

        /// What `call` does with the pointer it takes at `use`. It keeps nothing when it only fills
        /// or reads the object: a creation filling the handle there or reading its attributes
        /// there, a `std::thread` member working on the thread object, a copy or a fill of bytes,
        /// or one that `keepsNoPointer`. A function this unit defines and no other replaces goes on
        /// with it, as the entry of a thread it starts does, or the destructor registered for the
        /// object. A function without a body here, or one called through a pointer, may keep it.
        HandedPointer handedAt(const llvm::CallBase& call, const llvm::Use& use,
                               const ConcurrencySymbolClassifier& classifier)
        {
            if (const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(&call))
                return {.mayBeKept =
                            !llvm::isa<llvm::DbgInfoIntrinsic, llvm::MemIntrinsic>(intrinsic) &&
                            !intrinsic->isLifetimeStartOrEnd() &&
                            // One that touches no memory only tells of the pointer, as its size.
                            (!intrinsic->doesNotAccessMemory() || call.getType()->isPointerTy())};
            if (!call.isArgOperand(&use))
                return {};
            constexpr unsigned kThreadArgumentOperand = 3;
            const unsigned operand = call.getArgOperandNo(&use);
            const CallKind kind = classifier.classify(call);
            const bool threadObject =
                kind == CallKind::StdThreadCtor || kind == CallKind::StdThreadJoin ||
                kind == CallKind::StdThreadDetach || kind == CallKind::StdThreadDtor;
            if ((operand == 0 && (kind == CallKind::PThreadCreate || threadObject)) ||
                isThreadAttributes(kind, operand) || classifier.keepsNoPointer(call, operand))
                return {.mayBeKept = false,
                        .mayComeBack = call.getType()->isPointerTy() &&
                                       !classifier.returnsApart(call, operand)};
            const llvm::Function* runs = classifier.directCallee(call);
            unsigned parameter = operand;
            if (kind == CallKind::PThreadCreate && operand == kThreadArgumentOperand)
            {
                runs = entryNamedBy(call);
                parameter = 0;
            }
            else if (registersDestructor(call) && operand == 1)
            {
                runs = llvm::dyn_cast<llvm::Function>(call.getArgOperand(0)->stripPointerCasts());
                parameter = 0;
                // The C++ library keeps nothing of what it destroys.
                if (runs != nullptr && ConcurrencySymbolClassifier::isStandardLibrary(*runs))
                    return {.mayBeKept = false};
            }
            if (runs == nullptr || runs->isDeclaration() || runs->isInterposable())
                return {};
            // What a variadic function is handed past its parameters, only `va_start` reaches.
            if (parameter >= runs->arg_size())
                return {.mayBeKept = !runs->isVarArg() ||
                                     llvm::any_of(llvm::instructions(*runs),
                                                  [](const llvm::Instruction& each)
                                                  { return llvm::isa<llvm::VAStartInst>(each); })};
            const llvm::Argument* given = runs->getArg(parameter);
            return {
                .mayBeKept = false, .parameter = given, .mayComeBack = given->hasReturnedAttr()};
        }

        /// Whether another unit may keep the address of `global`, as `globals` tells. One held not
        /// to is noted, for this unit to be analysed again once one turns out to.
        bool keptElsewhere(const llvm::GlobalVariable& global, const GlobalAddressKeeping* globals)
        {
            if (global.hasLocalLinkage() || globals == nullptr)
                return false;
            const std::string symbol = global.getGlobalIdentifier();
            if (globals->assumeKept ||
                (globals->keptElsewhere != nullptr && globals->keptElsewhere->contains(symbol)))
                return true;
            if (globals->judgedNotKept != nullptr)
                globals->judgedNotKept->insert(symbol);
            return false;
        }

        /// Whether the address of an object is kept where it can be read back from memory or
        /// returned by a call. The object is a local, a fresh allocation, a parameter's or a
        /// global, followed through the pointers formed from it and, for a pointer handed to a
        /// function the unit defines or to the entry of a thread a pthread_create starts on it,
        /// through that function's parameter.
        ///
        /// The address is kept once it is stored as a value, anywhere but in a local written by
        /// that store alone and only read otherwise, whose reads are the same pointer; once it
        /// is handed to a call that may keep it, as `handedAt` tells; or once anything but an
        /// access through it uses it, a return included. An atomic update or exchange through it
        /// is such an access. A parameter reached again while it is being followed, as through a
        /// recursion, keeps what the frame following it finds. A global is judged on what this
        /// unit does with its address and, within a project, on what `globals` tells of the other
        /// units naming it.
        class KeptAddresses
        {
          public:
            /// What counts as keeping an address: anything; anything but what the C++ library does;
            /// or anything but a return of one of its functions to another, which is followed.
            enum class Counted
            {
                All,
                BesideLibrary,
                BesideReturns,
            };

            explicit KeptAddresses(const ConcurrencySymbolClassifier& classifier,
                                   const GlobalAddressKeeping* globals = nullptr,
                                   Counted counted = Counted::All)
                : classifier_(classifier), globals_(globals), counted_(counted)
            {
            }

            [[nodiscard]] const ConcurrencySymbolClassifier& classifier() const
            {
                return classifier_;
            }

            /// For a unit of a project, a global another unit names may also have its address
            /// kept there, as `globals_` tells.
            [[nodiscard]] bool keeps(const llvm::Value& root)
            {
                const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(&root);
                return keptHere(root) || (global != nullptr && keptElsewhere(*global, globals_));
            }

          private:
            /// A parameter reached again while it is being followed, as through a recursion, keeps
            /// nothing more than what the frame following it finds: every use is followed there.
            /// A result reached meanwhile is final once it says kept, or once nothing it met was
            /// still being followed; otherwise it rests on frames not done yet, and is found again
            /// when asked once they are.
            [[nodiscard]] bool keptHere(const llvm::Value& root)
            {
                if (const auto known = known_.find(&root); known != known_.end())
                    return known->second;
                if (!following_.insert(&root).second)
                {
                    metFollowed_ = true;
                    return false;
                }
                const bool outer = std::exchange(metFollowed_, false);
                const bool kept = follows(root);
                following_.erase(&root);
                const bool met = metFollowed_;
                if (kept || !met || following_.empty())
                    known_.emplace(&root, kept);
                metFollowed_ = !following_.empty() && (outer || met);
                return kept;
            }

            [[nodiscard]] bool follows(const llvm::Value& root)
            {
                llvm::SmallPtrSet<const llvm::Value*, 16> seen;
                std::vector<const llvm::Value*> pending{&root};
                while (!pending.empty())
                {
                    const llvm::Value* pointer = pending.back();
                    pending.pop_back();
                    if (!seen.insert(pointer).second)
                        continue;
                    for (const llvm::Use& use : pointer->uses())
                    {
                        const llvm::User* user = use.getUser();
                        if (llvm::isa<llvm::GEPOperator>(user) ||
                            llvm::isa<llvm::BitCastOperator>(user) ||
                            llvm::isa<llvm::PHINode>(user) || llvm::isa<llvm::SelectInst>(user))
                            pending.push_back(user);
                        else if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                        {
                            if (store->getValueOperand() != pointer)
                                continue;
                            const llvm::Value* slot = store->getPointerOperand();
                            if (!llvm::isa<llvm::AllocaInst>(slot) || uniqueStore(slot) != store)
                                return true;
                            for (const llvm::User* reader : slot->users())
                                if (llvm::isa<llvm::LoadInst>(reader))
                                    pending.push_back(reader);
                        }
                        else if (const auto* call = llvm::dyn_cast<llvm::CallBase>(user))
                        {
                            if (callMayKeep(*call, use, root))
                                return true;
                        }
                        else if (const auto* update = llvm::dyn_cast<llvm::AtomicRMWInst>(user))
                        {
                            // An update through the address; the address as the value written
                            // is kept.
                            if (use.getOperandNo() != update->getPointerOperandIndex())
                                return true;
                        }
                        else if (const auto* exchange =
                                     llvm::dyn_cast<llvm::AtomicCmpXchgInst>(user))
                        {
                            // An exchange through the address; the address as the value compared
                            // comes back as the old one on success, and as the new one is kept.
                            if (use.getOperandNo() != exchange->getPointerOperandIndex())
                                return true;
                        }
                        else if (const auto* exit = llvm::dyn_cast<llvm::ReturnInst>(user))
                        {
                            const llvm::Function& gives = *exit->getFunction();
                            if (returnsWhatItIsHanded(gives))
                                continue;
                            if (counted_ != Counted::BesideReturns ||
                                !ConcurrencySymbolClassifier::isStandardLibrary(gives))
                                return true;
                            givenBack_.insert(&root);
                        }
                        else if (!llvm::isa<llvm::LoadInst>(user) &&
                                 !llvm::isa<llvm::ICmpInst>(user))
                            return true;
                    }
                }
                return false;
            }

            [[nodiscard]] bool callMayKeep(const llvm::CallBase& call, const llvm::Use& use,
                                           const llvm::Value& root)
            {
                if (counted_ == Counted::BesideLibrary && callsStandardLibrary(call, classifier_))
                    return false;
                const HandedPointer handed = handedAt(call, use, classifier_);
                // Reached again, a parameter still followed may turn out to be given back.
                const bool again =
                    counted_ == Counted::BesideReturns && handed.parameter != nullptr &&
                    following_.contains(handed.parameter) &&
                    ConcurrencySymbolClassifier::isStandardLibrary(*handed.parameter->getParent());
                if (handed.mayBeKept ||
                    (handed.parameter != nullptr && keptHere(*handed.parameter)))
                    return true;
                const bool back = again || givenBack_.contains(handed.parameter);
                if (!back && !handed.mayComeBack)
                    return false;
                if (keptHere(call))
                    return true;
                if (givenBack_.contains(&call))
                    givenBack_.insert(&root);
                return false;
            }

            const ConcurrencySymbolClassifier& classifier_;
            const GlobalAddressKeeping* globals_ = nullptr;
            const Counted counted_;
            std::unordered_map<const llvm::Value*, bool> known_;
            llvm::SmallPtrSet<const llvm::Value*, 8> following_;
            /// The values a function of the C++ library gives back.
            llvm::SmallPtrSet<const llvm::Value*, 8> givenBack_;
            /// Whether the frames followed since the innermost one started met a value still
            /// being followed.
            bool metFollowed_ = false;
        };

        enum class Alias
        {
            No,
            Yes,
            /// It depends on the objects the callers of the function pass.
            AskCallers,
        };

        /// An object a pointer may be based on, and how far past it the pointer lies when that
        /// is known; no object for a pointer nothing names. With `readAt`, the object is a
        /// parameter, and the pointer is based on the one read that far into what it designates,
        /// read where nothing has yet written memory the function does not own. With `readFrom`,
        /// the pointer, which no object names, is based on one read `readFromAt` bytes into that
        /// global, at any time.
        struct PointerRoot
        {
            const llvm::Value* object = nullptr;
            std::optional<std::int64_t> offset;
            std::optional<std::int64_t> readAt;
            const llvm::GlobalVariable* readFrom = nullptr;
            std::int64_t readFromAt = 0;
            /// The value of a pointer nothing names, when another frame asks about it.
            const llvm::Value* given = nullptr;
        };

        /// Whether `global` lies under no pointer but where the code names it: no other unit names
        /// it, and every use of its address, past constant distances, is the place of a read, a
        /// write or an atomic access. Handed to a call, stored, returned, compared or selected,
        /// the address may reach a parameter or memory.
        bool addressOnlyAccessed(const llvm::GlobalVariable& global)
        {
            if (!global.hasLocalLinkage())
                return false;
            std::vector<const llvm::Value*> pending{&global};
            while (!pending.empty())
            {
                const llvm::Value* address = pending.back();
                pending.pop_back();
                for (const llvm::Use& use : address->uses())
                {
                    const llvm::User* user = use.getUser();
                    if (llvm::isa<llvm::GEPOperator>(user) ||
                        llvm::isa<llvm::BitCastOperator>(user))
                        pending.push_back(user);
                    else if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                    {
                        if (use.getOperandNo() != store->getPointerOperandIndex())
                            return false;
                    }
                    else if (const auto* update = llvm::dyn_cast<llvm::AtomicRMWInst>(user))
                    {
                        if (use.getOperandNo() != update->getPointerOperandIndex())
                            return false;
                    }
                    else if (const auto* exchange = llvm::dyn_cast<llvm::AtomicCmpXchgInst>(user))
                    {
                        if (use.getOperandNo() != exchange->getPointerOperandIndex())
                            return false;
                    }
                    else if (!llvm::isa<llvm::LoadInst>(user))
                        return false;
                }
            }
            return true;
        }

        /// Whether two objects, each the root of a pointer and known not to be the same value,
        /// may be one or overlap; a root with no object stands for a pointer read from memory or
        /// returned by a call. They are distinct only on proof. A function, a null or an
        /// undefined pointer is no object. A local or a fresh allocation is neither another one,
        /// nor a global, nor what a parameter designates, which existed before the call; two
        /// globals are two objects. A pointer nothing names designates a local, a global or a
        /// parameter's object only once the address of that object is kept where it can be read
        /// back: by the function itself, or, for a parameter, by a caller, which is asked. What a
        /// parameter designates is another parameter's object or a global when a caller makes it
        /// so, which is asked too. A pointer read from a parameter's object before the function
        /// writes memory it does not own is what the caller left there: no local or allocation of
        /// the function, and anything else the caller may tell.
        Alias aliasOf(const PointerRoot& firstRoot, const PointerRoot& secondRoot,
                      KeptAddresses& kept)
        {
            enum class Named
            {
                Nothing,
                Fresh,
                Parameter,
                Global,
                /// A pointer read from a parameter's object: what the caller left there.
                ReadInParameter,
                Unnamed,
            };
            const auto named = [](const PointerRoot& root)
            {
                const llvm::Value* object = root.object;
                if (object == nullptr)
                    return Named::Unnamed;
                if (root.readAt.has_value())
                    return Named::ReadInParameter;
                if (llvm::isa<llvm::Function>(object) ||
                    llvm::isa<llvm::ConstantPointerNull>(object) ||
                    llvm::isa<llvm::UndefValue>(object))
                    return Named::Nothing;
                if (llvm::isa<llvm::AllocaInst>(object) || llvm::isNoAliasCall(object))
                    return Named::Fresh;
                if (llvm::isa<llvm::Argument>(object))
                    return Named::Parameter;
                if (llvm::isa<llvm::GlobalVariable>(object))
                    return Named::Global;
                return Named::Unnamed;
            };
            Named one = named(firstRoot);
            Named other = named(secondRoot);
            const llvm::Value* first = firstRoot.object;
            const PointerRoot* unnamed = &secondRoot;
            if (one == Named::Nothing || other == Named::Nothing)
                return Alias::No;
            // The side nothing names, then the read, when there is one, is `other`.
            if (one > other)
            {
                std::swap(one, other);
                first = secondRoot.object;
                unnamed = &firstRoot;
            }
            if (one == Named::Unnamed)
                return Alias::Yes;
            if (other == Named::Unnamed)
            {
                // What a caller left in a parameter's object is the caller's to name.
                if (one == Named::ReadInParameter)
                    return Alias::AskCallers;
                if (kept.keeps(*first))
                    return Alias::Yes;
                return one == Named::Parameter ? Alias::AskCallers : Alias::No;
            }
            // A global whose address the unit forms only to access it is neither what a caller
            // hands nor what it leaves in memory.
            for (const llvm::Value* object : {first, unnamed->object})
                if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(object);
                    global != nullptr && addressOnlyAccessed(*global))
                    return Alias::No;
            // Nothing before the read wrote memory the function does not own: the pointer read
            // cannot be the address of one of its locals or allocations, which no caller had.
            if (other == Named::ReadInParameter)
                return one == Named::Fresh ? Alias::No : Alias::AskCallers;
            if (one == Named::Fresh || other == Named::Fresh ||
                (one == Named::Global && other == Named::Global))
                return Alias::No;
            return Alias::AskCallers;
        }

        /// Whether `write` stores where no read through `read` can look: into an identified object,
        /// a local or a global, other than the one the read is based on when that one is
        /// identified too; or, for a read through a pointer read from memory, into a local whose
        /// address nothing captures, which no such pointer can designate.
        bool writesElsewhere(const llvm::Instruction& write, const llvm::Value& read)
        {
            const llvm::Value* target = nullptr;
            if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(&write))
                target = store->getPointerOperand();
            else if (const auto* transfer = llvm::dyn_cast<llvm::MemIntrinsic>(&write))
                target = transfer->getRawDest();
            if (target == nullptr)
                return false;
            const llvm::Value* written = llvm::getUnderlyingObject(target);
            const llvm::Value* readFrom = llvm::getUnderlyingObject(&read);
            if (written == readFrom || !llvm::isIdentifiedObject(written))
                return false;
            if (llvm::isIdentifiedObject(readFrom))
                return true;
            const auto* local = llvm::dyn_cast<llvm::AllocaInst>(written);
            return local != nullptr && !llvm::PointerMayBeCaptured(local, true, true);
        }

        /// Whether two pointers read from memory are one value: two plain reads of the same place,
        /// in one block, with nothing between them that may write that place, as the operands of
        /// one call are read. Another thread writing the place between them would race. Two
        /// atomic or volatile reads may give two values with no race: another thread may store
        /// between them. The place is the same when it is the same address, or the same distance
        /// past one value, itself possibly read twice so.
        bool readSameValue(const llvm::Value* first, const llvm::Value* second,
                           const llvm::DataLayout& layout, unsigned depth = 0)
        {
            constexpr unsigned kMaxNestedReads = 4;
            const auto* one = llvm::dyn_cast_or_null<llvm::LoadInst>(first);
            const auto* other = llvm::dyn_cast_or_null<llvm::LoadInst>(second);
            if (one == nullptr || other == nullptr || one == other || !one->isSimple() ||
                !other->isSimple() || one->getParent() != other->getParent() ||
                depth > kMaxNestedReads)
                return false;
            if (one->getPointerOperand() != other->getPointerOperand())
            {
                const auto place = constantOffsetFrom(*one->getPointerOperand(), 0, layout);
                const auto same = constantOffsetFrom(*other->getPointerOperand(), 0, layout);
                if (!place.has_value() || !same.has_value() || place->second != same->second ||
                    (place->first != same->first &&
                     !readSameValue(place->first, same->first, layout, depth + 1)))
                    return false;
            }
            if (!one->comesBefore(other))
                std::swap(one, other);
            for (const llvm::Instruction* between = one->getNextNode(); between != other;
                 between = between->getNextNode())
            {
                if (between->mayWriteToMemory() &&
                    !writesElsewhere(*between, *one->getPointerOperand()))
                    return false;
            }
            return true;
        }

        /// Whether something that may run before `at` in its function may write any of the
        /// `bytes` at `offset` into what `parameter` designates, so that a read of them there may
        /// not give what the caller left: a write whose place, followed through the calls in
        /// sight, may reach them, a place past a pointer read from memory reaching an object
        /// whose address may be kept, for a global other units may name as `globals` tells; a
        /// lock operation on a lock that may lie there, as a lock operation writes its lock alone;
        /// any other call that may write memory outside the function's locals. Where the
        /// parameter cannot be followed, any such write may.
        bool mayWriteParameterBefore(const llvm::Instruction& at, const llvm::Argument& parameter,
                                     std::int64_t offset, std::uint64_t bytes,
                                     const ConcurrencySymbolClassifier& classifier,
                                     const GlobalAddressKeeping* globals,
                                     const llvm::DataLayout& layout)
        {
            const auto into = [&classifier](const llvm::Function& function)
            { return callsIntoLocal(function, classifier); };
            const std::optional<std::vector<RootedPlace>> read =
                rootedPlaces(parameter, offset, into, layout);
            if (!read.has_value())
                return mayWriteOutsideLocalsBefore(at);
            const auto reaches = [&](const llvm::Value& target, std::optional<std::uint64_t> size)
            {
                const std::optional<std::vector<RootedPlace>> written =
                    rootedPlaces(target, 0, into, layout);
                if (!written.has_value())
                    return true;
                for (const RootedPlace& place : *written)
                    for (const RootedPlace& readPlace : *read)
                        if (rootedPlacesMayOverlap(place, size, readPlace, bytes, classifier,
                                                   globals))
                            return true;
                return false;
            };
            const auto sizeOf = [&layout](const llvm::Type& type) -> std::optional<std::uint64_t>
            {
                const llvm::TypeSize size = layout.getTypeStoreSize(const_cast<llvm::Type*>(&type));
                if (size.isScalable())
                    return std::nullopt;
                return size.getFixedValue();
            };
            return holdsBefore(
                at,
                [&](const llvm::Instruction& instruction)
                {
                    if (!writesOutsideLocals(instruction))
                        return false;
                    if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction))
                        return reaches(*store->getPointerOperand(),
                                       sizeOf(*store->getValueOperand()->getType()));
                    if (const auto* update = llvm::dyn_cast<llvm::AtomicRMWInst>(&instruction))
                        return reaches(*update->getPointerOperand(),
                                       sizeOf(*update->getValOperand()->getType()));
                    if (const auto* exchange =
                            llvm::dyn_cast<llvm::AtomicCmpXchgInst>(&instruction))
                        return reaches(*exchange->getPointerOperand(),
                                       sizeOf(*exchange->getNewValOperand()->getType()));
                    if (const auto* transfer = llvm::dyn_cast<llvm::MemIntrinsic>(&instruction))
                    {
                        const auto* length =
                            llvm::dyn_cast<llvm::ConstantInt>(transfer->getLength());
                        return reaches(*transfer->getRawDest(),
                                       length != nullptr ? std::optional(length->getZExtValue())
                                                         : std::nullopt);
                    }
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    if (call != nullptr &&
                        plainLockEffect(classifier.classify(*call)).has_value() &&
                        call->arg_size() > kLockOperandIndex)
                        return reaches(*call->getArgOperand(kLockOperandIndex), std::nullopt);
                    return true;
                });
        }

        /// The objects `pointer` may be based on: the one it lies a constant distance past, or
        /// any it may come from, through selections and the pointers local slots hold.
        std::vector<PointerRoot> rootsOf(const PlacedPointer& pointer,
                                         const llvm::DataLayout& layout,
                                         const ConcurrencySymbolClassifier* classifier = nullptr,
                                         const GlobalAddressKeeping* globals = nullptr,
                                         ParameterFootprints* footprints = nullptr)
        {
            if (pointer.base == nullptr)
                return {PointerRoot{.offset = pointer.offset, .given = pointer.given}};
            if (pointer.readAt.has_value())
            {
                if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(pointer.base))
                    return {PointerRoot{.offset = pointer.offset,
                                        .readFrom = global,
                                        .readFromAt = *pointer.readAt}};
                if (!llvm::isa<llvm::Argument>(pointer.base))
                    return {PointerRoot{}};
                return {PointerRoot{
                    .object = pointer.base, .offset = pointer.offset, .readAt = pointer.readAt}};
            }
            // A pointer read from a parameter's object, where nothing has yet written the bytes
            // read, is the one the caller left there. One read from a global is named by that
            // place, and one read back from where a local of the function keeps its own address
            // for the rest of the run is that local.
            const auto readIn = [&layout, classifier, globals,
                                 footprints](PointerRoot root) -> std::vector<PointerRoot>
            {
                const auto* read = llvm::dyn_cast_or_null<llvm::LoadInst>(root.object);
                if (read == nullptr || !read->getType()->isPointerTy())
                    return {root};
                const auto place = constantOffsetFrom(*read->getPointerOperand(), 0, layout);
                const auto* global = place.has_value()
                                         ? llvm::dyn_cast<llvm::GlobalVariable>(place->first)
                                         : nullptr;
                const auto* local =
                    place.has_value() ? llvm::dyn_cast<llvm::AllocaInst>(place->first) : nullptr;
                if (footprints != nullptr &&
                    (global != nullptr ||
                     (local != nullptr && local->getFunction() == read->getFunction())))
                {
                    // One read back from a field whose every write is known and none follows it
                    // is any of the pointers they leave there.
                    const FieldRead field = fieldRead(*place->first, place->second,
                                                      layout.getTypeStoreSize(read->getType()),
                                                      *read, *footprints, globals);
                    const auto at = [&root](std::int64_t offset)
                    {
                        return root.offset.has_value() ? std::optional(*root.offset + offset)
                                                       : std::nullopt;
                    };
                    if (field.ownOffset.has_value())
                        return {
                            PointerRoot{.object = place->first, .offset = at(*field.ownOffset)}};
                    if (field.settled.has_value())
                    {
                        std::vector<PointerRoot> roots;
                        for (const auto& [object, offset] : *field.settled)
                            roots.push_back(PointerRoot{.object = object, .offset = at(offset)});
                        return roots;
                    }
                }
                if (global != nullptr)
                {
                    root.readFrom = global;
                    root.readFromAt = place->second;
                    return {root};
                }
                const auto* parameter =
                    place.has_value() ? llvm::dyn_cast<llvm::Argument>(place->first) : nullptr;
                if (parameter == nullptr ||
                    (classifier != nullptr
                         ? mayWriteParameterBefore(*read, *parameter, place->second,
                                                   layout.getPointerSize(), *classifier, globals,
                                                   layout)
                         : mayWriteOutsideLocalsBefore(*read)))
                    return {root};
                return {PointerRoot{
                    .object = place->first, .offset = root.offset, .readAt = place->second}};
            };
            // Past a variable index the objects are found below, the distances unknown. A choice is
            // each of its sides.
            std::vector<PointerRoot> roots;
            const auto place = pointer.offset.has_value()
                                   ? constantOffsetFrom(*pointer.base, *pointer.offset, layout)
                                   : std::nullopt;
            if (place.has_value() && llvm::isa<llvm::PHINode, llvm::SelectInst>(place->first))
            {
                const auto sides = placesPointed(*place->first, /*width=*/0, layout);
                if (sides.has_value() &&
                    llvm::all_of(*sides, [](const PointedPlace& side) { return side.array == 0; }))
                {
                    for (const PointedPlace& side : *sides)
                        for (const PointerRoot& found : readIn(PointerRoot{
                                 .object = side.base, .offset = place->second + side.offset}))
                            roots.push_back(found);
                    return roots;
                }
            }
            else if (place.has_value() && !llvm::isa<llvm::GEPOperator>(place->first))
                return readIn(PointerRoot{.object = place->first, .offset = place->second});
            llvm::SmallPtrSet<const llvm::Value*, 8> seen;
            std::vector<const llvm::Value*> pending{pointer.base};
            while (!pending.empty())
            {
                const llvm::Value* value = pending.back();
                pending.pop_back();
                if (!seen.insert(value).second)
                    continue;
                llvm::SmallVector<const llvm::Value*, 4> objects;
                llvm::getUnderlyingObjects(value, objects);
                for (const llvm::Value* object : objects)
                {
                    // A pointer read back from a local slot is the one the slot holds.
                    const auto place = constantOffsetFrom(*object, 0, layout);
                    if (place.has_value() && place->first != object)
                        pending.push_back(place->first);
                    else
                        for (const PointerRoot& found : readIn(PointerRoot{.object = object}))
                            roots.push_back(found);
                }
            }
            return roots;
        }

        /// A root as a question names it for the callers: a parameter or a global, at the place
        /// known, or a pointer read from a global, by that place; anything else is a pointer
        /// nothing names.
        PlacedPointer askedOf(const PointerRoot& root)
        {
            if (root.object != nullptr && (llvm::isa<llvm::Argument>(root.object) ||
                                           llvm::isa<llvm::GlobalVariable>(root.object)))
                return PlacedPointer{
                    .base = root.object, .offset = root.offset, .readAt = root.readAt};
            if (root.readFrom != nullptr)
                return PlacedPointer{
                    .base = root.readFrom, .offset = root.offset, .readAt = root.readFromAt};
            return PlacedPointer{.offset = root.offset,
                                 .given = root.object != nullptr ? root.object : root.given};
        }

        /// Whether what `question` writes past the pointer `handed`, `distance` bytes into the
        /// object `storage` lies in, reaches the handle's bytes there; it may when a place or the
        /// handle's size is unknown.
        bool reachesHandle(const HandleAliasQuestion& question, const PointerRoot& storage,
                           const PointerRoot& handed, std::int64_t distance,
                           ParameterFootprints& footprints)
        {
            if (!storage.offset.has_value() || !handed.offset.has_value() ||
                !question.size.has_value())
                return true;
            const ParameterFootprint::Range bytes{.begin = *storage.offset,
                                                  .end = *storage.offset +
                                                         static_cast<std::int64_t>(*question.size),
                                                  .isAtomic = false};
            return questionMayWrite(question, distance + *handed.offset, bytes, footprints);
        }

        /// The bytes the handle at `address` occupies, from the type the address is formed with:
        /// a field's type, the first field's included, or the whole local when the address is the
        /// local itself. The address of a global's first field, or element, is lowered to the
        /// global's own, whose type says nothing of the handle's: a `pthread_t`, and the
        /// `std::thread` holding only one, is there as wide as a pointer on Linux and Darwin.
        std::optional<std::uint64_t> handleSize(const llvm::Value& address,
                                                const llvm::DataLayout& layout)
        {
            const llvm::Value* place = invariantValue(&address);
            if (place == nullptr)
                return std::nullopt;
            place = stripCastsKeepingIndexing(place);
            if (const auto* field = llvm::dyn_cast<llvm::GEPOperator>(place))
                return layout.getTypeStoreSize(field->getResultElementType()).getFixedValue();
            if (const auto* local = llvm::dyn_cast<llvm::AllocaInst>(place))
            {
                if (const std::optional<llvm::TypeSize> size = local->getAllocationSize(layout))
                    return size->getFixedValue();
            }
            if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(place))
            {
                const llvm::Triple triple(global->getParent()->getTargetTriple());
                if (triple.isOSLinux() || triple.isOSDarwin())
                    return layout.getPointerSize();
            }
            return std::nullopt;
        }

        bool isLibraryFunction(const llvm::Function& function);
        bool worksOnText(const llvm::Function& function);
        std::vector<const llvm::Function*> functionsLedTo(const llvm::Value& pointer,
                                                          CallsInto callsInto,
                                                          const llvm::DataLayout& layout);
        std::vector<const llvm::Function*> functionsCalledBack(const llvm::CallBase& call,
                                                               CallsInto callsInto);

        /// The bytes of an object a question is about.
        struct BytesAsked
        {
            std::int64_t begin = 0;
            std::int64_t end = 0;

            friend bool operator<(const BytesAsked& lhs, const BytesAsked& rhs)
            {
                return std::tie(lhs.begin, lhs.end) < std::tie(rhs.begin, rhs.end);
            }
        };

        BytesAsked bytesAskedAt(std::int64_t begin, std::uint64_t bytes)
        {
            return {.begin = begin, .end = begin + static_cast<std::int64_t>(bytes)};
        }

        /// The calls that may hand `function` what leads to an object of this unit, or nothing when
        /// some may not show. Other units may call an inline function of C++ too, but it names no
        /// object local to a unit: it reaches this one only through what a call of this unit
        /// passes.
        std::optional<std::vector<CallInto>>
        callsHanding(const llvm::Function& function, const ConcurrencySymbolClassifier& classifier)
        {
            return function.hasLinkOnceODRLinkage() || function.hasWeakODRLinkage()
                       ? callsHere(function, classifier)
                       : callsIntoLocal(function, classifier);
        }

        /// Whether the C++ library may call `function`, one of the program's: it does by name, or
        /// the function's address goes elsewhere than to a call of it.
        bool mayBeCalledByLibrary(const llvm::Function& function,
                                  const ConcurrencySymbolClassifier& classifier)
        {
            const auto calls = callsHere(function, classifier);
            return !calls.has_value() ||
                   llvm::any_of(*calls,
                                [](const CallInto& into)
                                {
                                    return ConcurrencySymbolClassifier::isStandardLibrary(
                                        *into.call->getFunction());
                                });
        }

        /// Whether `call` may run code of another unit that it is handed.
        bool runsCodeElsewhere(const llvm::CallBase& call,
                               const ConcurrencySymbolClassifier& classifier)
        {
            const llvm::Function* callee = call.getCalledFunction();
            const auto into = [&classifier](const llvm::Function& function)
            { return callsHanding(function, classifier); };
            return (callee != nullptr && callsAnyFunction(*callee)) ||
                   llvm::any_of(functionsCalledBack(call, into),
                                [](const llvm::Function* runs)
                                {
                                    return runs == nullptr || runs->isDeclaration() ||
                                           runs->isInterposable();
                                });
        }

        /// Where what the C++ library makes of pointers leads, as an iterator, a view or a smart
        /// pointer: to the container it comes from, which stands for the memory it owns, or
        /// wherever all it was made from leads.
        class LibraryLeads
        {
          public:
            /// The objects of the unit something may lead to; nothing when some of what it was made
            /// from does not show: what a function without a body here gives, or what lies in a
            /// container or in an object whose address is kept.
            using Objects = std::optional<std::set<const llvm::Value*>>;

            LibraryLeads(const llvm::Module& module, const ConcurrencySymbolClassifier& classifier)
                : module_(module), classifier_(classifier), layout_(module.getDataLayout())
            {
            }

            /// Where `made` leads, which is such a thing, or a pointer.
            [[nodiscard]] const Objects& of(const llvm::Value& made)
            {
                return found(&made, [&] { lead(made); });
            }

            /// Where what `call` takes as `operand` leads.
            [[nodiscard]] const Objects& of(const llvm::CallBase& call, unsigned operand)
            {
                return found(&call.getArgOperandUse(operand), [&] { leadOperand(call, operand); });
            }

          private:
            const Objects& found(const void* asked, llvm::function_ref<void()> find)
            {
                const auto [known, first] = known_.try_emplace(asked);
                if (first)
                {
                    objects_.emplace();
                    seen_.clear();
                    filled_.clear();
                    find();
                    known->second = std::exchange(objects_, std::nullopt);
                }
                return known->second;
            }

            void lead(const llvm::Value& made)
            {
                if (!objects_.has_value() || !seen_.insert(&made).second)
                    return;
                if (llvm::isa<llvm::GlobalVariable, llvm::AllocaInst>(made) || isAllocation(&made))
                    objects_->insert(&made);
                else if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&made))
                {
                    const llvm::Function* callee = classifier_.directCallee(*call);
                    if (callsStandardLibrary(*call, classifier_))
                        leadMadeFrom(*call, std::nullopt);
                    else if (callee == nullptr || callee->isDeclaration() ||
                             callee->isInterposable())
                        objects_.reset();
                    else
                        leadReturned(*callee);
                }
                else if (const auto* read = llvm::dyn_cast<llvm::LoadInst>(&made))
                    leadContent(*read->getPointerOperand(), /*itself=*/false);
                else if (const auto* parameter = llvm::dyn_cast<llvm::Argument>(&made))
                {
                    const auto calls = callsHanding(*parameter->getParent(), classifier_);
                    if (!calls.has_value() || calls->empty() ||
                        llvm::any_of(*calls,
                                     [&](const CallInto& into)
                                     {
                                         return into.startsThread || into.destroysAtExit ||
                                                parameter->getArgNo() >= into.call->arg_size();
                                     }))
                        objects_.reset();
                    else
                        for (const CallInto& into : *calls)
                            lead(*into.call->getArgOperand(parameter->getArgNo()));
                }
                else if (llvm::isa<llvm::Constant, llvm::CastInst, llvm::GetElementPtrInst,
                                   llvm::PHINode, llvm::SelectInst, llvm::FreezeInst,
                                   llvm::ExtractValueInst, llvm::InsertValueInst,
                                   llvm::BinaryOperator>(made))
                {
                    if (!llvm::isa<llvm::Function>(made))
                        for (const llvm::Use& part : llvm::cast<llvm::User>(made).operands())
                            lead(*part);
                }
                else
                    objects_.reset();
            }

            /// Where what `function`, one of the program's, returns leads.
            void leadReturned(const llvm::Function& function)
            {
                for (const llvm::BasicBlock& block : function)
                    if (const auto* exit = llvm::dyn_cast<llvm::ReturnInst>(block.getTerminator()))
                        lead(*exit->getReturnValue());
            }

            /// Where what the C++ library makes with `call` leads, but for what the call takes as
            /// `apart`. The library may give on what a function of the program returned to it.
            void leadMadeFrom(const llvm::CallBase& call, std::optional<unsigned> apart)
            {
                const unsigned object = call.hasStructRetAttr() ? 1 : 0;
                const bool ofContainer =
                    ConcurrencySymbolClassifier::isContainerMember(*classifier_.directCallee(call));
                for (unsigned operand = 0; operand < call.arg_size(); ++operand)
                    if (operand != apart && (!ofContainer || operand == object))
                        leadOperand(call, operand);
                if (ofContainer)
                    return;
                if (runsCodeElsewhere(call, classifier_))
                {
                    objects_.reset();
                    return;
                }
                if (!returningToLibrary_.has_value())
                {
                    returningToLibrary_.emplace();
                    for (const llvm::Function& function : module_)
                        if (const llvm::Type& given = *function.getReturnType();
                            !function.isDeclaration() &&
                            (given.isPointerTy() || given.isAggregateType() ||
                             given.isIntegerTy(layout_.getPointerSizeInBits())) &&
                            !returnsWhatItIsHanded(function) &&
                            !ConcurrencySymbolClassifier::isStandardLibrary(function) &&
                            mayBeCalledByLibrary(function, classifier_))
                            returningToLibrary_->push_back(&function);
                }
                for (const llvm::Function* function : *returningToLibrary_)
                    leadReturned(*function);
            }

            /// Where what `call` takes as `operand` leads: a pointer, a record in a register, or what
            /// lies where the operand points.
            void leadOperand(const llvm::CallBase& call, unsigned operand)
            {
                const llvm::Value& part = *call.getArgOperand(operand);
                const bool pointer = part.getType()->isPointerTy();
                const bool inRegister =
                    ConcurrencySymbolClassifier::takesRecord(call, operand, /*ifNotTold=*/true) &&
                    !(pointer && llvm::isa<llvm::AllocaInst>(llvm::getUnderlyingObject(&part)));
                if (inRegister || ConcurrencySymbolClassifier::takesPointer(call, operand))
                    lead(part);
                else if (pointer)
                    leadContent(part, ConcurrencySymbolClassifier::leadsThere(call, operand));
            }

            /// Where what lies in the object `place` leads to leads, that object included, which
            /// may be what was handed: there alone for `itself`, a container.
            void leadContent(const llvm::Value& place, bool itself)
            {
                const auto into = [this](const llvm::Function& function)
                { return callsHanding(function, classifier_); };
                const std::optional<std::vector<RootedPlace>> places =
                    rootedPlaces(place, 0, into, layout_);
                if (!places.has_value())
                    objects_.reset();
                for (const RootedPlace& each : places.value_or(std::vector<RootedPlace>{}))
                {
                    const auto* giving = llvm::dyn_cast_or_null<llvm::CallBase>(each.through);
                    if (!objects_.has_value())
                        return;
                    // A container in another lies in what that one owns.
                    if (itself && giving != nullptr && callsStandardLibrary(*giving, classifier_))
                        lead(*giving);
                    else if (each.object == nullptr)
                        objects_.reset();
                    else
                    {
                        // Nothing is put in a constant, which may lead on.
                        const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(each.object);
                        if (global == nullptr || !global->isConstant())
                            objects_->insert(each.object);
                        if (!itself && filled_.insert(each.object).second)
                            leadPutIn(*each.object);
                    }
                }
            }

            /// Where every value put in `object` leads. One put in through an address of the object
            /// kept elsewhere does not show.
            void leadPutIn(const llvm::Value& object)
            {
                if (KeptAddresses(classifier_, nullptr, KeptAddresses::Counted::BesideReturns)
                        .keeps(object))
                {
                    objects_.reset();
                    return;
                }
                if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(&object);
                    global != nullptr && global->hasInitializer())
                    lead(*global->getInitializer());
                llvm::SmallPtrSet<const llvm::Value*, 8> seen;
                std::vector<const llvm::Value*> pending{&object};
                while (!pending.empty() && objects_.has_value())
                {
                    const llvm::Value* pointer = pending.back();
                    pending.pop_back();
                    if (!seen.insert(pointer).second)
                        continue;
                    for (const llvm::Use& use : pointer->uses())
                    {
                        const llvm::User* user = use.getUser();
                        if (llvm::isa<llvm::GEPOperator, llvm::BitCastOperator, llvm::PHINode,
                                      llvm::SelectInst>(user))
                            pending.push_back(user);
                        else if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                        {
                            if (use.getOperandNo() == store->getPointerOperandIndex())
                                lead(*store->getValueOperand());
                            else if (llvm::isa<llvm::AllocaInst>(store->getPointerOperand()))
                                llvm::append_range(pending, store->getPointerOperand()->users());
                        }
                        else if (const auto* copy = llvm::dyn_cast<llvm::MemTransferInst>(user))
                        {
                            if (use.getOperandNo() == 0)
                                leadContent(*copy->getRawSource(), /*itself=*/false);
                        }
                        else if (const auto* call = llvm::dyn_cast<llvm::CallBase>(user))
                        {
                            const HandedPointer handed = handedAt(*call, use, classifier_);
                            if (call->isArgOperand(&use) &&
                                callsStandardLibrary(*call, classifier_))
                            {
                                if (!classifier_.onlyReads(*call, call->getArgOperandNo(&use)))
                                    leadMadeFrom(*call, call->getArgOperandNo(&use));
                            }
                            else if (handed.parameter != nullptr)
                                pending.push_back(handed.parameter);
                            else if (!llvm::isa<llvm::DbgInfoIntrinsic, llvm::LifetimeIntrinsic,
                                                llvm::MemSetInst>(call) &&
                                     !registersDestructor(*call) &&
                                     !(call->isArgOperand(&use) &&
                                       classifier_.onlyReads(*call, call->getArgOperandNo(&use))))
                                objects_.reset();
                        }
                        else if (llvm::isa<llvm::AtomicRMWInst, llvm::AtomicCmpXchgInst>(user))
                            objects_.reset();
                        if (!objects_.has_value())
                            return;
                    }
                }
            }

            const llvm::Module& module_;
            const ConcurrencySymbolClassifier& classifier_;
            const llvm::DataLayout& layout_;
            std::unordered_map<const void*, Objects> known_;
            /// The functions of the program the library calls that return a pointer, or a record of
            /// some, but those that return what it hands them.
            std::optional<std::vector<const llvm::Function*>> returningToLibrary_;
            /// What the search under way found, the values it went through, and the objects.
            Objects objects_;
            llvm::SmallPtrSet<const llvm::Value*, 32> seen_;
            llvm::SmallPtrSet<const llvm::Value*, 32> filled_;
        };

        class FollowedObjects;

        /// Where the address of an object may be read back: the places it is stored at, through the
        /// values derived from it and those read back from such a place, as rooted places, with how
        /// far into the object the address stored lies. A read gives the address back only where it
        /// may overlap one of these places; the object itself is only read through a value followed
        /// here. The address goes where it is no longer followed, and anything may give it back,
        /// once it reaches a function without a body here or one another unit may replace, goes
        /// back to a caller that may not show, is stored where no root names, is used other than to
        /// be accessed through, compared, copied into a local or handed on to a call, or is read in
        /// parts where it is stored. It is taken not to be read in parts through a pointer no
        /// object names.
        ///
        /// With `asked`, the only bytes of the object that matter, a part of it that misses them
        /// may go to the C++ library, which leads back from it to no other. The code of that
        /// library the unit holds is not read, but for what it does of an address it is handed
        /// otherwise. Once it stores that one, it may keep it in whatever the call hands it and may
        /// write, where `LibraryLeads` tells what is among that leads, or where nothing names. It may give
        /// it back as the result of any call handed such a place, and to the program's functions
        /// it calls: the very address, or where `ledTo` has the library go from there. What works
        /// on plain data finds none where nothing names.
        class AddressHolders
        {
          public:
            AddressHolders(const llvm::Value& object, const ConcurrencySymbolClassifier& classifier,
                           const llvm::Module& module, std::optional<BytesAsked> asked,
                           FollowedObjects& others, LibraryLeads& leads)
                : object_(object), classifier_(classifier), module_(module),
                  layout_(module.getDataLayout()), asked_(asked), others_(others), leads_(leads)
            {
                follow(object, 0);
                spread();
            }

            /// Whether the address went where it is no longer followed.
            [[nodiscard]] bool unknown() const
            {
                return unknown_;
            }

            /// Whether the C++ library keeps the address, and may read or write through it unseen.
            [[nodiscard]] bool keptByLibrary() const
            {
                return !library_.empty();
            }

            /// The reads that give the address back from where it is stored.
            [[nodiscard]] const std::vector<const llvm::Instruction*>& readsBack() const
            {
                return readsBack_;
            }

            /// Where in the object `value`, a pointer read from memory or returned by a call, may
            /// lead: at the distances given, none when it is not its address, or anywhere when
            /// nothing is returned.
            /// For a function, any address the library may hand it.
            [[nodiscard]] std::optional<std::set<std::int64_t>>
            distancesOf(const llvm::Value& value) const
            {
                if (llvm::isa<llvm::Function>(value))
                    return given(library_);
                const auto known = followed_.find(&value);
                return known == followed_.end() ? given({}) : given(known->second);
            }

            /// Whether `bytes` read at `place` may give the object's address back.
            [[nodiscard]] bool mayRead(const RootedPlace& place, std::uint64_t bytes) const
            {
                return unknown_ || keptByLibrary() || !addressesAt(place, bytes).empty();
            }

            /// The same of a pointer read at `place`.
            [[nodiscard]] std::optional<std::set<std::int64_t>>
            distancesAt(const RootedPlace& place) const
            {
                return given(addressesAt(place, pointerBytes()));
            }

          private:
            /// How far into the object something lies, when that is known.
            using Distance = std::optional<std::int64_t>;

            /// `distances` as they are told: nothing once one is unknown, or the address lost.
            [[nodiscard]] std::optional<std::set<std::int64_t>>
            given(const std::set<Distance>& distances) const
            {
                if (unknown_ || distances.contains(std::nullopt))
                    return std::nullopt;
                std::set<std::int64_t> known;
                for (const Distance at : distances)
                    known.insert(*at);
                return known;
            }

            /// Whether the pointer `call` takes as `operand`, `at` bytes into the object, hands the
            /// C++ library a part of it that misses the bytes asked about, whichever element an
            /// index picks.
            [[nodiscard]] bool handsPartApart(const llvm::CallBase& call, unsigned operand,
                                              Distance at) const
            {
                if (!asked_.has_value() || !callsStandardLibrary(call, classifier_))
                    return false;
                const std::optional<DesignatedObject> part = partHanded(call, operand, layout_);
                if (!part.has_value())
                    return false;
                const auto misses = [&](const WrittenBytes& bytes)
                { return !reaches(bytes, asked_->begin, asked_->end); };
                if (at.has_value())
                    return misses({.offset = *at + part->begin, .bytes = part->bytes});
                const auto places =
                    placesPointed(*call.getArgOperand(operand), part->bytes, layout_);
                return places.has_value() &&
                       llvm::all_of(
                           *places,
                           [&](PointedPlace place)
                           {
                               (place.array == 0 ? place.offset : place.within) += part->begin;
                               return place.base == &object_ && misses(place.written(part->bytes));
                           });
            }

            /// How bytes are read: as they are, as a pointer, or by the C++ library, which takes
            /// each pointer among them whole.
            enum class Read
            {
                Bytes,
                Pointer,
                Library,
            };

            struct Holder
            {
                RootedPlace place;
                std::optional<std::uint64_t> bytes;
                /// Where the address kept there leads.
                Distance at;
                /// The C++ library put it there: every pointer read there may be it, whole.
                bool inLibrary = false;
            };

            [[nodiscard]] std::optional<std::vector<CallInto>>
            callsInto(const llvm::Function& function) const
            {
                return callsHanding(function, classifier_);
            }

            /// Follows the values derived from the address, `distance` bytes into the object when
            /// known, through registers, locals only read and written, and parameters. One reached
            /// at several distances is followed at each.
            void follow(const llvm::Value& start, Distance distance)
            {
                std::vector<std::pair<const llvm::Value*, Distance>> pending{{&start, distance}};
                while (!pending.empty() && !unknown_)
                {
                    auto [value, at] = pending.back();
                    pending.pop_back();
                    // Before the object, or past its end, no pointer leads into it.
                    if (at.has_value() && size_.has_value() && (*at < 0 || *at > *size_))
                        continue;
                    std::set<Distance>& reached = followed_[value];
                    if (reached.size() == kMaxDistances)
                        at.reset();
                    if (reached.contains(std::nullopt) || !reached.insert(at).second)
                        continue;
                    grew_ = true;
                    for (const llvm::Use& use : value->uses())
                    {
                        const llvm::User* user = use.getUser();
                        if (const auto* step = llvm::dyn_cast<llvm::GEPOperator>(user))
                        {
                            llvm::APInt delta(layout_.getIndexTypeSizeInBits(step->getType()), 0);
                            if (!at.has_value() || step->accumulateConstantOffset(layout_, delta))
                                pending.emplace_back(
                                    user, at.has_value() ? Distance(*at + delta.getSExtValue())
                                                         : std::nullopt);
                            else
                                for (const Distance picked : elementsPicked(*step))
                                    pending.emplace_back(user, picked);
                        }
                        else if (llvm::isa<llvm::BitCastOperator, llvm::PHINode, llvm::SelectInst,
                                           llvm::ExtractValueInst, llvm::InsertValueInst,
                                           llvm::PtrToIntOperator, llvm::IntToPtrInst>(user))
                        {
                            // The number next to an iterator in a pair is no address.
                            if (layout_.getTypeStoreSize(user->getType()) >= pointerBytes())
                                pending.emplace_back(user, at);
                            else if (!llvm::isa<llvm::ExtractValueInst>(user))
                                unknown_ = true;
                        }
                        else if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                        {
                            if (use.getOperandNo() == store->getPointerOperandIndex())
                                continue;
                            const auto* slot =
                                llvm::dyn_cast<llvm::AllocaInst>(store->getPointerOperand());
                            if (slot != nullptr && onlyReadAndWritten(*slot))
                            {
                                for (const llvm::User* reader : slot->users())
                                    if (llvm::isa<llvm::LoadInst>(reader))
                                        pending.emplace_back(reader, at);
                                continue;
                            }
                            // The library may give back a number of the program's as one, which is
                            // not followed.
                            if (value->getType()->isIntegerTy() &&
                                !holdsPointer(*store->getPointerOperand()))
                                unknown_ = true;
                            else if (ConcurrencySymbolClassifier::isStandardLibrary(
                                         *store->getFunction()))
                            {
                                keepUnnamed(at);
                                keepIn(leads_.of(*store->getPointerOperand()), at);
                            }
                            else
                                hold(*store->getPointerOperand(), *value, at);
                        }
                        else if (const auto* update = llvm::dyn_cast<llvm::AtomicRMWInst>(user))
                        {
                            if (use.getOperandNo() != update->getPointerOperandIndex())
                                hold(*update->getPointerOperand(), *value, at);
                        }
                        else if (const auto* exchange =
                                     llvm::dyn_cast<llvm::AtomicCmpXchgInst>(user))
                        {
                            // Stored as the new value; what it is compared with is read there.
                            constexpr unsigned kNewValueOperand = 2;
                            if (use.getOperandNo() == kNewValueOperand)
                                hold(*exchange->getPointerOperand(), *value, at);
                        }
                        else if (const auto* call = llvm::dyn_cast<llvm::CallBase>(user))
                        {
                            // The C++ library takes a record of a pointer in a register, as an
                            // iterator; it may turn any other number into one that is not followed.
                            if (value->getType()->isIntegerTy() && call->isArgOperand(&use) &&
                                callsStandardLibrary(*call, classifier_) &&
                                !ConcurrencySymbolClassifier::takesRecord(
                                    *call, call->getArgOperandNo(&use), /*ifNotTold=*/true))
                                unknown_ = true;
                            else
                                handOn(*call, use, at, pending);
                        }
                        else if (llvm::isa<llvm::GlobalVariable, llvm::ConstantAggregate>(user))
                            holdInitially(use, 0, at);
                        else if (const auto* exit = llvm::dyn_cast<llvm::ReturnInst>(user))
                            giveBack(*exit->getFunction(), at, pending);
                        else if (!llvm::isa<llvm::LoadInst, llvm::ICmpInst>(user))
                            unknown_ = true;
                    }
                }
            }

            /// The distances into the object of the elements `step`, an indexing step that is not
            /// constant, may pick: an unknown one where they are too many, or not found.
            [[nodiscard]] std::vector<Distance> elementsPicked(const llvm::GEPOperator& step) const
            {
                std::vector<Distance> picked;
                const auto places = placesPointed(step, /*width=*/0, layout_);
                for (const PointedPlace& place : places.value_or(std::vector<PointedPlace>{{}}))
                {
                    const WrittenBytes first = place.written(1);
                    if (place.base != &object_ || first.bytes != 1 || first.times > kMaxDistances)
                        return {std::nullopt};
                    for (std::uint64_t round = 0; round < first.times; ++round)
                        picked.emplace_back(first.offset +
                                            static_cast<std::int64_t>(round * first.every));
                }
                return picked;
            }

            /// A call handed the address, as `handedAt` tells.
            void handOn(const llvm::CallBase& call, const llvm::Use& use, Distance at,
                        std::vector<std::pair<const llvm::Value*, Distance>>& pending)
            {
                const HandedPointer handed = handedAt(call, use, classifier_);
                if (call.isArgOperand(&use) && callsStandardLibrary(call, classifier_))
                {
                    const unsigned operand = call.getArgOperandNo(&use);
                    if (handsPartApart(call, operand, at) ||
                        ConcurrencySymbolClassifier::takesBraces(call, operand) ||
                        // A stream keeps nothing of what it prints or reads.
                        classifier_.returnsApart(call, operand))
                        return;
                    // Handed on to code of another unit, the address is lost.
                    unknown_ = unknown_ || runsCodeElsewhere(call, classifier_);
                    if (handed.mayBeKept ||
                        (handed.parameter != nullptr &&
                         KeptAddresses(classifier_, nullptr, KeptAddresses::Counted::BesideReturns)
                             .keeps(*handed.parameter)))
                    {
                        for (const Distance kept : keepInLibrary(call, operand, at))
                        {
                            // Without a body here nor anything else to hold it, the function may
                            // keep it in memory of the library's own; one into that memory, as a
                            // text in a list, is only written through.
                            unknown_ = unknown_ ||
                                       (handed.mayBeKept && !keepInOperands(call, operand, kept) &&
                                        !isGivenByLibrary());
                            if (!givesNumber(*classifier_.directCallee(call)))
                                pending.emplace_back(&call, kept);
                        }
                        return;
                    }
                }
                if (handed.mayBeKept)
                    unknown_ = true;
                // What a function of this unit returns, `giveBack` follows; one of the library may
                // give back a place further in the object.
                else if (handed.parameter != nullptr)
                {
                    pending.emplace_back(handed.parameter, at);
                    if (handed.mayComeBack)
                        pending.emplace_back(&call, at);
                }
                else if (handed.mayComeBack)
                    pending.emplace_back(&call, std::nullopt);
            }

            /// Whether `type` holds a record that bears no name, as clang lays out a variable whose
            /// class has a base or whose initial value takes one member of a union.
            [[nodiscard]] static bool hasUnnamedRecord(const llvm::Type& type)
            {
                if (type.isArrayTy())
                    return hasUnnamedRecord(*type.getArrayElementType());
                const auto* record = llvm::dyn_cast<llvm::StructType>(&type);
                return record != nullptr &&
                       (!record->hasName() ||
                        llvm::any_of(record->elements(), [](const llvm::Type* field)
                                     { return hasUnnamedRecord(*field); }));
            }

            /// Adds to `starts` where each field of `record` starts, `start` bytes further, and each
            /// one of the records in it.
            void addStarts(llvm::StructType& record, std::uint64_t start,
                           std::set<std::uint64_t>& starts) const
            {
                const llvm::StructLayout& layout = *layout_.getStructLayout(&record);
                for (unsigned field = 0; field < record.getNumElements(); ++field)
                {
                    const std::uint64_t at = start + layout.getElementOffset(field).getFixedValue();
                    starts.insert(at);
                    if (auto* inner =
                            llvm::dyn_cast<llvm::StructType>(record.getElementType(field)))
                        addStarts(*inner, at, starts);
                }
            }

            /// The one class the program takes fields of whose fields, or those of the classes in it,
            /// start where those of `record` do, a record with no name, but for the bytes that pad
            /// it; null when there is none, or several.
            [[nodiscard]] llvm::StructType* classLaidOutAs(llvm::StructType& record) const
            {
                // Whether each field of `one` starts where some of `other` does, but the bytes that
                // may pad it: in a class, those too few to hold an address.
                const auto startIn = [&](llvm::StructType& one, llvm::StructType& other)
                {
                    std::set<std::uint64_t> starts;
                    addStarts(other, 0, starts);
                    const llvm::StructLayout& layout = *layout_.getStructLayout(&one);
                    for (unsigned field = 0; field < one.getNumElements(); ++field)
                    {
                        llvm::Type& lies = *one.getElementType(field);
                        const bool pads =
                            lies.isArrayTy() && lies.getArrayElementType()->isIntegerTy(8) &&
                            (&one == &record || layout_.getTypeAllocSize(&lies) < pointerBytes());
                        if (!pads && !starts.contains(layout.getElementOffset(field)))
                            return false;
                    }
                    return true;
                };
                const auto isAlike = [&](llvm::StructType& type)
                {
                    return startIn(record, type) && startIn(type, record) &&
                           layout_.getTypeAllocSize(&type) == layout_.getTypeAllocSize(&record);
                };
                llvm::StructType* alike = nullptr;
                for (const llvm::Function& function : module_)
                    for (const llvm::Instruction& instruction : llvm::instructions(function))
                    {
                        const auto* step = llvm::dyn_cast<llvm::GetElementPtrInst>(&instruction);
                        auto* type =
                            step != nullptr
                                ? llvm::dyn_cast<llvm::StructType>(step->getSourceElementType())
                                : nullptr;
                        if (type == nullptr || type == alike || classOf(*type).empty() ||
                            hasUnnamedRecord(*type) || !type->isSized() || !isAlike(*type))
                            continue;
                        if (alike != nullptr)
                            return nullptr;
                        alike = type;
                    }
                return alike;
            }

            /// The type of the object: the one it is declared with or, for an allocation and for a
            /// variable whose own type does not name its classes, the one the code takes it as,
            /// when that has the same size, or that is alone to be laid out so. Null when neither
            /// tells.
            [[nodiscard]] llvm::Type* typeOfObject() const
            {
                const auto takenAs = [&](const llvm::User& user, std::uint64_t size) -> llvm::Type*
                {
                    const auto* step = llvm::dyn_cast<llvm::GEPOperator>(&user);
                    llvm::Type* type = step != nullptr ? step->getSourceElementType() : nullptr;
                    return type != nullptr && (type->isStructTy() || type->isArrayTy()) &&
                                   !hasUnnamedRecord(*type) &&
                                   layout_.getTypeAllocSize(type) == size &&
                                   invariantValue(step->getPointerOperand()) == &object_
                               ? type
                               : nullptr;
                };
                if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(&object_))
                {
                    llvm::Type* declared = global->getValueType();
                    if (!hasUnnamedRecord(*declared))
                        return declared;
                    for (const llvm::User* user : global->users())
                        if (llvm::Type* type =
                                takenAs(*user, layout_.getTypeAllocSize(declared).getFixedValue()))
                            return type;
                    auto* record = llvm::dyn_cast<llvm::StructType>(declared);
                    return record != nullptr ? classLaidOutAs(*record) : nullptr;
                }
                if (const auto* local = llvm::dyn_cast<llvm::AllocaInst>(&object_))
                    return local->isArrayAllocation() ? nullptr : local->getAllocatedType();
                const auto* made = llvm::dyn_cast<llvm::CallBase>(&object_);
                const auto* bytes = made != nullptr && made->arg_size() == 1
                                        ? llvm::dyn_cast<llvm::ConstantInt>(made->getArgOperand(0))
                                        : nullptr;
                if (bytes == nullptr)
                    return nullptr;
                for (const llvm::Instruction& each : llvm::instructions(*made->getFunction()))
                    if (llvm::Type* type = takenAs(each, bytes->getZExtValue()))
                        return type;
                return nullptr;
            }

            /// The types of what lies `at` bytes into the object, from the outermost, with where
            /// each starts; nothing when the type of the object does not tell, as in a union.
            [[nodiscard]] std::vector<std::pair<llvm::Type*, std::int64_t>>
            typesAt(std::int64_t at) const
            {
                std::vector<std::pair<llvm::Type*, std::int64_t>> types;
                std::int64_t start = 0;
                for (llvm::Type* type = type_; type != nullptr;)
                {
                    const auto size =
                        static_cast<std::int64_t>(layout_.getTypeAllocSize(type).getFixedValue());
                    if (at < start || at >= start + size)
                        break;
                    types.emplace_back(type, start);
                    auto* record = llvm::dyn_cast<llvm::StructType>(type);
                    if (record != nullptr && record->hasName() &&
                        record->getName().starts_with("union."))
                        return {};
                    if (record != nullptr && record->getNumElements() != 0)
                    {
                        const llvm::StructLayout& fields = *layout_.getStructLayout(record);
                        const unsigned field = fields.getElementContainingOffset(
                            static_cast<std::uint64_t>(at - start));
                        start += static_cast<std::int64_t>(fields.getElementOffset(field));
                        type = record->getElementType(field);
                    }
                    else if (type->isArrayTy())
                    {
                        type = type->getArrayElementType();
                        const auto each = static_cast<std::int64_t>(
                            layout_.getTypeAllocSize(type).getFixedValue());
                        start += each != 0 ? (at - start) / each * each : 0;
                    }
                    else
                        break;
                }
                return types;
            }

            /// Whether a pointer `at` bytes into the object may be moved to the bytes asked about,
            /// which lie in one array of it with that place.
            [[nodiscard]] bool movesOverAsked(std::int64_t at) const
            {
                const auto types = typesAt(at);
                return types.empty() || !asked_.has_value() ||
                       llvm::any_of(
                           types,
                           [&](const auto& typed)
                           {
                               const auto& [type, start] = typed;
                               return type->isArrayTy() && start <= asked_->begin &&
                                      asked_->end <=
                                          start +
                                              static_cast<std::int64_t>(
                                                  layout_.getTypeAllocSize(type).getFixedValue());
                           });
            }

            /// The class of the program `type` is the layout of, as C++ writes it; empty for any other
            /// type. A dot and a number, or `.base`, may follow it, where layouts of one name differ.
            [[nodiscard]] static llvm::StringRef classOf(const llvm::Type& type)
            {
                const auto* record = llvm::dyn_cast<llvm::StructType>(&type);
                llvm::StringRef name =
                    record != nullptr && record->hasName() ? record->getName() : "";
                if (!name.consume_front("struct.") && !name.consume_front("class."))
                    return {};
                if (const llvm::StringRef numbered = name.rtrim("0123456789");
                    numbered.ends_with("."))
                    name = numbered.drop_back();
                name.consume_back(".base");
                return name.starts_with("std::") || name.starts_with("__gnu_cxx::")
                           ? llvm::StringRef{}
                           : name;
            }

            /// Tells `visit` of each record in `type`, itself included, which starts `start` bytes
            /// into the object: with where it starts, unknown in an array.
            static void eachRecord(llvm::Type& type, Distance start, const llvm::DataLayout& layout,
                                   llvm::function_ref<void(llvm::StructType&, Distance)> visit)
            {
                if (type.isArrayTy())
                    return eachRecord(*type.getArrayElementType(), std::nullopt, layout, visit);
                auto* record = llvm::dyn_cast<llvm::StructType>(&type);
                if (record == nullptr)
                    return;
                visit(*record, start);
                const llvm::StructLayout& fields = *layout.getStructLayout(record);
                for (unsigned field = 0; field < record->getNumElements(); ++field)
                {
                    const auto within = static_cast<std::int64_t>(fields.getElementOffset(field));
                    eachRecord(*record->getElementType(field),
                               start.has_value() ? Distance(*start + within) : std::nullopt, layout,
                               visit);
                }
            }

            /// How far into the object the C++ library may lead once `call` hands it the address,
            /// `at` bytes into it, as `operand` when that is told: there; where a base of the class
            /// that lies there starts, or a class derived from it, when its name tells of one, as
            /// the library converts pointers; anywhere through a pointer to a member, through one
            /// to bytes that no array of them holds, or in one array with the bytes asked about.
            [[nodiscard]] std::set<Distance>
            ledTo(const llvm::CallBase& call, std::optional<unsigned> operand, Distance at) const
            {
                const llvm::Function& callee = *classifier_.directCallee(call);
                if (!at.has_value() || movesOverAsked(*at) ||
                    ConcurrencySymbolClassifier::takesMember(callee))
                    return {std::nullopt};
                const auto types = typesAt(*at);
                if (operand.has_value() &&
                    ConcurrencySymbolClassifier::takesBytes(call, *operand) &&
                    llvm::none_of(types,
                                  [](const auto& typed)
                                  {
                                      return typed.first->isArrayTy() &&
                                             typed.first->getArrayElementType()->isIntegerTy(8);
                                  }))
                    return {std::nullopt};
                std::set<Distance> led{at};
                for (const auto& [type, start] : types)
                {
                    const auto add = [&](const llvm::Type& lying, Distance where)
                    {
                        const llvm::StringRef name = classOf(lying);
                        if (!name.empty() && ConcurrencySymbolClassifier::namesClass(callee, name))
                            led.insert(where);
                    };
                    if (start == *at)
                    {
                        eachRecord(*type, start, layout_, add);
                        break;
                    }
                    add(*type, start);
                }
                return led;
            }

            /// Whether a pointer the C++ library gives to `object` may lead `at` bytes into this one:
            /// a class laid out as that one starts there or, where one of them is no class of the
            /// program, something of that size, but for the bytes that only pad a record; or bytes
            /// that may hold anything.
            [[nodiscard]] bool mayLeadThere(const LedTo& object, Distance at) const
            {
                const auto& [bytes, names] = object;
                const auto types = at.has_value() ? typesAt(*at) : decltype(typesAt(0)){};
                return bytes <= 1 || types.empty() ||
                       llvm::any_of(
                           types,
                           [&](const auto& typed)
                           {
                               const auto& [type, start] = typed;
                               const std::uint64_t size =
                                   layout_.getTypeAllocSize(type).getFixedValue();
                               const std::uint64_t padding =
                                   type->isStructTy() ? pointerBytes() : 1;
                               const llvm::StringRef lies = classOf(*type);
                               return (start == *at &&
                                       (names.empty() || lies.empty()
                                            ? std::max(size, bytes) - std::min(size, bytes) <
                                                  padding
                                            : llvm::any_of(names, [lies](llvm::StringRef name)
                                                           { return lies.ends_with(name); }))) ||
                                      (type->isArrayTy() &&
                                       type->getArrayElementType()->isIntegerTy(8));
                           });
            }

            /// The address goes back to every call running `function`, which returns it, but where
            /// each has handed it, as to a destructor.
            void giveBack(const llvm::Function& function, Distance at,
                          std::vector<std::pair<const llvm::Value*, Distance>>& pending)
            {
                if (returnsWhatItIsHanded(function))
                    return;
                const std::optional<std::vector<CallInto>> calls = callsInto(function);
                unknown_ = unknown_ || !calls.has_value();
                for (const CallInto& into : calls.value_or(std::vector<CallInto>{}))
                {
                    // Whoever joins a thread finds what its entry returned.
                    unknown_ = unknown_ || into.startsThread;
                    // The library may hand on what it asked the program for.
                    if (ConcurrencySymbolClassifier::isStandardLibrary(*into.call->getFunction()))
                        keepUnnamed(at);
                    pending.emplace_back(into.call, at);
                }
            }

            /// Records that `address`, which leads `at` bytes into the object, is stored at
            /// `target`: in the object itself when both are computed from one pointer, and in what
            /// the C++ library keeps where one of its calls gives the place.
            void hold(const llvm::Value& target, const llvm::Value& address, Distance at)
            {
                const std::uint64_t bytes = layout_.getTypeStoreSize(address.getType());
                if (!holdsPointer(target))
                    grew_ = !std::exchange(inBytes_, true) || grew_;
                if (const auto itself = placesInOneObject(target, address, layout_))
                {
                    keep({.object = &object_,
                          .offset = at.has_value() ? Distance(*at + itself->first - itself->second)
                                                   : std::nullopt},
                         bytes, at);
                    return;
                }
                const auto into = [this](const llvm::Function& function)
                { return callsInto(function); };
                const std::optional<std::vector<RootedPlace>> places =
                    rootedPlaces(target, 0, into, layout_);
                if (!places.has_value())
                {
                    unknown_ = true;
                    return;
                }
                for (const RootedPlace& place : *places)
                    keep(place, bytes, at);
            }

            /// Records the globals whose initial value holds the address, through `part`, the use
            /// a constant makes of it or of one holding it, `within` bytes into that one. A
            /// constant an instruction uses is not followed.
            void holdInitially(const llvm::Use& part, std::int64_t within, Distance at)
            {
                const auto* user = llvm::dyn_cast<llvm::Constant>(part.getUser());
                if (const auto* global = llvm::dyn_cast_or_null<llvm::GlobalVariable>(user))
                {
                    keep({.object = global, .offset = within}, pointerBytes(), at);
                    return;
                }
                if (!llvm::isa_and_nonnull<llvm::ConstantStruct, llvm::ConstantArray>(user))
                {
                    unknown_ = true;
                    return;
                }
                const auto element = static_cast<unsigned>(part.getOperandNo());
                if (auto* record = llvm::dyn_cast<llvm::StructType>(user->getType()))
                    within += static_cast<std::int64_t>(
                        layout_.getStructLayout(record)->getElementOffset(element));
                else
                    within += static_cast<std::int64_t>(
                        element * layout_.getTypeAllocSize(user->getType()->getArrayElementType()));
                for (const llvm::Use& use : user->uses())
                    holdInitially(use, within, at);
            }

            /// Whether the address of `object` may be read back from memory, or, with
            /// `inLibrary`, by other code than the C++ library's. What a function of that library
            /// gives back of it is followed.
            [[nodiscard]] bool isKept(const llvm::Value& object, bool inLibrary) const
            {
                const auto [known, first] = kept_.try_emplace({&object, inLibrary});
                if (first)
                    known->second = KeptAddresses(classifier_, nullptr,
                                                  inLibrary ? KeptAddresses::Counted::BesideLibrary
                                                            : KeptAddresses::Counted::BesideReturns)
                                        .keeps(object);
                return known->second;
            }

            /// Whether `pointer`, one the C++ library gives, may reach code this unit does not hold.
            [[nodiscard]] bool goesElsewhere(const llvm::Value& pointer) const;

            /// What following the address of the object `place` lies in, which holds this one there,
            /// finds; null when that one is lost.
            [[nodiscard]] const AddressHolders* beyond(const RootedPlace& place) const;

            /// Whether code this unit does not hold may read an address back, at any time, from
            /// `place`: in a global another unit names, past a pointer nothing names, or in an
            /// object whose address may come back and is lost, but from the C++ library when it put
            /// the address there. This object gives its own to no one who has not got it already.
            [[nodiscard]] bool readElsewhere(const RootedPlace& place, bool inLibrary) const
            {
                const auto* global = llvm::dyn_cast_or_null<llvm::GlobalVariable>(place.object);
                return place.object == nullptr ||
                       (place.object != &object_ &&
                        ((global != nullptr && !global->hasLocalLinkage()) ||
                         (isKept(*place.object, inLibrary) && beyond(place) == nullptr)));
            }

            /// Records a holder: in what the C++ library keeps past what one of its calls gives. The
            /// address is lost once code this unit does not hold may read it back from there.
            void keep(const RootedPlace& place, std::optional<std::uint64_t> bytes, Distance at,
                      bool inLibrary = false)
            {
                if (const auto* giving = llvm::dyn_cast_or_null<llvm::CallBase>(place.through);
                    giving != nullptr && callsStandardLibrary(*giving, classifier_))
                {
                    keepInLibrary(*giving, std::nullopt, at);
                    return;
                }
                unknown_ = unknown_ || readElsewhere(place, inLibrary);
                record({.place = place, .bytes = bytes, .at = at, .inLibrary = inLibrary});
            }

            /// Records that the C++ library keeps the address, `at` bytes into the object, where
            /// nothing names. Gives how far into the object the library may then lead.
            Distance keepUnnamed(Distance at)
            {
                const Distance kept = at.has_value() && !movesOverAsked(*at) ? at : std::nullopt;
                grew_ = library_.insert(kept).second || grew_;
                record({.place = {}, .bytes = pointerBytes(), .at = kept, .inLibrary = true});
                return kept;
            }

            void record(const Holder& holder)
            {
                const auto same = [&holder](const Holder& other)
                {
                    const auto parts = [](const Holder& each)
                    {
                        return std::tie(each.place.object, each.place.offset, each.place.through,
                                        each.bytes, each.at, each.inLibrary);
                    };
                    return parts(holder) == parts(other);
                };
                if (llvm::any_of(holders_, same))
                    return;
                holders_.push_back(holder);
                grew_ = true;
            }

            /// Records that the C++ library keeps the address, `at` bytes into the object, which
            /// `call` hands it past `operand`, or which is stored where that call leads: where
            /// nothing names, and in whatever else the call hands it and it may write. Gives how
            /// far into the object the library may then lead.
            std::set<Distance> keepInLibrary(const llvm::CallBase& call,
                                             std::optional<unsigned> operand, Distance at)
            {
                const std::set<Distance> led = ledTo(call, operand, at);
                // The object may hold a note of the shared_ptr that owns it, for shared_from_this.
                const auto note = [&](const llvm::StructType& record, Distance where)
                {
                    if (record.hasName() && record.getName().contains("enable_shared_from_this"))
                        this->record({.place = {.object = &object_, .offset = where},
                                      .at = at,
                                      .inLibrary = true});
                };
                if (ConcurrencySymbolClassifier::namesClass(*classifier_.directCallee(call),
                                                            "shared_ptr"))
                {
                    if (type_ != nullptr)
                        eachRecord(*type_, 0, layout_, note);
                    else
                        record({.place = {.object = &object_}, .inLibrary = true});
                }
                for (const Distance kept : led)
                {
                    keepUnnamed(kept);
                    if (operand.has_value())
                        keepInOperands(call, *operand, kept);
                    else
                        keepIn(leads_.of(call), kept);
                }
                return led;
            }

            /// Records that the C++ library may put the address, `at` bytes into the object, in
            /// whatever `call` hands it past another operand than `apart` and it may write. The
            /// address is lost once code this unit does not hold may read it there. False when
            /// there is no such thing.
            bool keepInOperands(const llvm::CallBase& call, unsigned apart, Distance at)
            {
                const auto into = [this](const llvm::Function& function)
                { return callsInto(function); };
                bool any = false;
                for (const llvm::Use& other : call.args())
                {
                    const unsigned number = call.getArgOperandNo(&other);
                    if (number != apart && ConcurrencySymbolClassifier::takesView(call, number))
                    {
                        any = true;
                        // Where nothing names, characters and numbers are no address.
                        const LibraryLeads::Objects& objects = leads_.of(call, number);
                        if (objects.has_value() || !ConcurrencySymbolClassifier::viewsNumbers(
                                                       call, number, /*orPointers=*/false))
                            keepIn(objects, at);
                        continue;
                    }
                    // A record handed by value, as an iterator in a register, holds nothing after
                    // it.
                    if (number == apart || !other->getType()->isPointerTy() ||
                        llvm::isa<llvm::Function, llvm::ConstantPointerNull>(other) ||
                        classifier_.onlyReads(call, number) ||
                        ConcurrencySymbolClassifier::takesRecord(call, number, /*ifNotTold=*/false))
                        continue;
                    any = true;

                    const std::optional<DesignatedObject> part = partHanded(call, number, layout_);
                    const std::optional<std::vector<RootedPlace>> places =
                        rootedPlaces(*other, part.has_value() ? part->begin : 0, into, layout_);
                    bool named = places.has_value();
                    for (const RootedPlace& place : places.value_or(std::vector<RootedPlace>{}))
                        if (place.object == nullptr &&
                            !llvm::isa_and_nonnull<llvm::CallBase>(place.through))
                            named = false;
                        else
                            keep(place,
                                 part.has_value() ? std::optional(part->bytes) : std::nullopt, at,
                                 /*inLibrary=*/true);
                    if (!named)
                        keepIn(leads_.of(*other), at);
                }
                return any;
            }

            /// Records that the C++ library may put the address, `at` bytes into the object, in any
            /// of `objects`, where something it is handed leads. The address is lost when that does
            /// not show.
            void keepIn(const LibraryLeads::Objects& objects, Distance at)
            {
                unknown_ = unknown_ || !objects.has_value();
                for (const llvm::Value* object : objects.value_or(std::set<const llvm::Value*>{}))
                    keep({.object = object}, std::nullopt, at, /*inLibrary=*/true);
            }

            /// Until nothing new holds the address: every read that may overlap a holder gives the
            /// address back, and every copy of bytes from one fills its destination with it.
            void spread()
            {
                // ponytail: bounded rounds; past them the address may be anywhere.
                constexpr unsigned kMaxRounds = 8;
                for (unsigned round = 0;
                     !unknown_ && !holders_.empty() && std::exchange(grew_, false); ++round)
                {
                    if (round == kMaxRounds)
                    {
                        unknown_ = true;
                        return;
                    }
                    for (const llvm::Function& function : module_)
                    {
                        if (ConcurrencySymbolClassifier::isStandardLibrary(function))
                            continue;
                        if (keptByLibrary() && mayBeCalledByLibrary(function, classifier_))
                            for (const llvm::Argument& parameter : function.args())
                                for (const Distance at : std::set<Distance>(library_))
                                    if (parameter.getType()->isPointerTy())
                                        take(parameter, ledToBy(typeOf(parameter)), at);
                        for (const llvm::Instruction& instruction : llvm::instructions(function))
                        {
                            if (unknown_)
                                return;
                            const llvm::Value* place = nullptr;
                            std::uint64_t bytes = 0;
                            if (const auto* read = llvm::dyn_cast<llvm::LoadInst>(&instruction))
                            {
                                place = read->getPointerOperand();
                                bytes = layout_.getTypeStoreSize(read->getType()).getFixedValue();
                            }
                            else if (const auto* update =
                                         llvm::dyn_cast<llvm::AtomicRMWInst>(&instruction))
                            {
                                place = update->getPointerOperand();
                                bytes = layout_.getTypeStoreSize(update->getType()).getFixedValue();
                                // What an update computes of the address stays there.
                                if (update->getOperation() != llvm::AtomicRMWInst::Xchg &&
                                    !addressesRead(*place, bytes, Read::Library).empty())
                                    unknown_ = true;
                            }
                            else if (const auto* exchange =
                                         llvm::dyn_cast<llvm::AtomicCmpXchgInst>(&instruction))
                            {
                                place = exchange->getPointerOperand();
                                bytes =
                                    layout_
                                        .getTypeStoreSize(exchange->getNewValOperand()->getType())
                                        .getFixedValue();
                            }
                            else if (const auto* call =
                                         llvm::dyn_cast<llvm::CallBase>(&instruction);
                                     call != nullptr &&
                                     !llvm::isa<llvm::MemIntrinsic, llvm::DbgInfoIntrinsic,
                                                llvm::LifetimeIntrinsic>(call))
                            {
                                if (callsStandardLibrary(*call, classifier_))
                                    passThroughLibrary(*call);
                                // The library may throw what it keeps, as an exception_ptr.
                                else if (const llvm::Function* callee = call->getCalledFunction();
                                         callee != nullptr && catchesException(*callee) &&
                                         !isException(call))
                                    for (const Distance at : std::set<Distance>(library_))
                                        follow(*call, at);
                                if (runsCodeHoldersMayReach(*call))
                                    unknown_ = true;
                                continue;
                            }
                            else if (const auto* copy =
                                         llvm::dyn_cast<llvm::MemTransferInst>(&instruction);
                                     copy != nullptr)
                            {
                                const auto* length =
                                    llvm::dyn_cast<llvm::ConstantInt>(copy->getLength());
                                const std::optional<std::uint64_t> moved =
                                    length != nullptr ? std::optional(length->getZExtValue())
                                                      : std::nullopt;
                                const llvm::Value& source = *copy->getRawSource();
                                const llvm::Value& target = *copy->getRawDest();
                                // Each pointer among them stays whole, and is read as one unless it
                                // is copied into a number.
                                const auto* number = llvm::dyn_cast<llvm::AllocaInst>(&target);
                                const bool asNumber =
                                    number != nullptr && number->getAllocatedType()->isIntegerTy();
                                const std::set<Distance> own = addressesRead(source, moved);
                                for (const Distance at : own)
                                    holdCopy(target, moved, at, /*inLibrary=*/false);
                                for (const Distance at :
                                     addressesRead(source, moved, Read::Library))
                                    if (!own.contains(at))
                                        holdCopy(target, moved, at, /*inLibrary=*/!asNumber);
                                continue;
                            }
                            if (place == nullptr)
                                continue;
                            for (const Distance at :
                                 addressesRead(*place, bytes, howIsRead(instruction, *place)))
                            {
                                if (bytes < pointerBytes())
                                {
                                    unknown_ = true;
                                    return;
                                }
                                if (!followed_.contains(&instruction))
                                    readsBack_.push_back(&instruction);
                                follow(instruction, at);
                            }
                        }
                    }
                }
            }

            /// Whether the object is what a pointer the C++ library gives leads to, which nothing
            /// names.
            [[nodiscard]] bool isGivenByLibrary() const
            {
                return llvm::isa<llvm::Argument>(object_) ||
                       (llvm::isa<llvm::CallBase>(object_) && !isAllocation(&object_));
            }

            /// The type of what `place` names: a variable, or an element or a field of one; null
            /// for a pointer read from memory or handed.
            [[nodiscard]] static llvm::Type* typeNamedAt(const llvm::Value& place)
            {
                if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(&place))
                    return global->getValueType();
                if (const auto* local = llvm::dyn_cast<llvm::AllocaInst>(&place))
                    return local->getAllocatedType();
                const auto* step = llvm::dyn_cast<llvm::GEPOperator>(&place);
                return step != nullptr ? step->getResultElementType() : nullptr;
            }

            /// Whether `place` holds a pointer: a number read or written there is that pointer in a
            /// register, as an object handed by value or an atomic is.
            [[nodiscard]] static bool holdsPointer(const llvm::Value& place)
            {
                const llvm::Type* type = typeNamedAt(place);
                return type != nullptr && type->isPointerTy();
            }

            /// The type of the record of which the `bytes` at `place` are a number: a field of it, or
            /// an element of an array that is one, unless it may hold the bytes of the address; null
            /// for anything else.
            [[nodiscard]] llvm::Type* recordOfNumberAt(const llvm::Value& place,
                                                       std::uint64_t bytes) const
            {
                const auto isNumber = [&](llvm::Type& type)
                {
                    return bytes < pointerBytes() && type.isSingleValueType() &&
                           layout_.getTypeStoreSize(&type) == bytes;
                };
                const llvm::Value* at = &place;
                llvm::Type* array = nullptr;
                while (const auto* step = llvm::dyn_cast<llvm::GEPOperator>(at))
                {
                    llvm::Type* from = step->getSourceElementType();
                    if (array != nullptr ? step->getResultElementType() != array
                                         : !isNumber(*step->getResultElementType()))
                        return nullptr;
                    if (from->isStructTy())
                        return from;
                    if (inBytes_ || !from->isArrayTy())
                        return nullptr;
                    array = from;
                    at = step->getPointerOperand();
                }
                // The first field of a variable lies where it does.
                llvm::Type* record = nullptr;
                llvm::Type* type = typeNamedAt(*at);
                while (type != nullptr && type->isStructTy() && type->getStructNumElements() != 0)
                {
                    record = type;
                    type = type->getStructElementType(0);
                }
                return record != nullptr && (array != nullptr ? type == array : isNumber(*type))
                           ? record
                           : nullptr;
            }

            /// Whether `type` has a record of type `record` in it, but in a union, where another
            /// member may lie over that one.
            [[nodiscard]] static bool laysOut(const llvm::Type& type, const llvm::Type& record)
            {
                const auto* own = llvm::dyn_cast<llvm::StructType>(&type);
                return &type == &record ||
                       (type.isArrayTy() && laysOut(*type.getArrayElementType(), record)) ||
                       (own != nullptr &&
                        !(own->hasName() && own->getName().starts_with("union.")) &&
                        llvm::any_of(own->elements(), [&](const llvm::Type* field)
                                     { return laysOut(*field, record); }));
            }

            /// Whether the `bytes` read through `pointer` in `object`, a variable, are a number in a
            /// record of it: whichever record an index picks, no part of a pointer beside it.
            [[nodiscard]] bool readsNumber(const llvm::Value& pointer,
                                           std::optional<std::uint64_t> bytes,
                                           const llvm::Value& object) const
            {
                const llvm::Type* type = typeNamedAt(object);
                const llvm::Type* record = type != nullptr && bytes.has_value()
                                               ? recordOfNumberAt(pointer, *bytes)
                                               : nullptr;
                return record != nullptr && laysOut(*type, *record);
            }

            /// How `read` takes what lies at `place`: as a pointer when it is one, or a record.
            [[nodiscard]] static Read howIsRead(const llvm::Instruction& read,
                                                const llvm::Value& place)
            {
                return (!read.getType()->isIntegerTy() && !read.getType()->isFloatingPointTy()) ||
                               holdsPointer(place)
                           ? Read::Pointer
                           : Read::Bytes;
            }

            /// A call of the C++ library may read the address where it is handed a place holding
            /// it, keep it in turn, and give it back.
            void passThroughLibrary(const llvm::CallBase& call)
            {
                // A stream keeps nothing of what it prints or reads, and is given back.
                if (classifier_.returnsApart(call, /*operand=*/1))
                    return;
                const llvm::Function& callee = *classifier_.directCallee(call);
                std::set<Distance> given;

                for (const llvm::Use& argument : call.args())
                {
                    const unsigned operand = call.getArgOperandNo(&argument);
                    if (classifier_.usedByRuntimeOnly(call, operand) ||
                        ConcurrencySymbolClassifier::makesObjectAt(call, operand))
                        continue;
                    // An iterator in a register may lead to what holds the address.
                    if (!argument->getType()->isPointerTy())
                    {
                        for (const Distance at :
                             addressesReadBeyond(*argument, std::nullopt, Read::Library))
                            given.merge(keepInLibrary(call, operand, at));
                        continue;
                    }
                    const std::optional<DesignatedObject> part = partHanded(call, operand, layout_);
                    const std::optional<std::uint64_t> bytes = part.has_value() && part->begin == 0
                                                                   ? std::optional(part->bytes)
                                                                   : std::nullopt;

                    // What a part of the object keeps of its own places, as a string where its text
                    // is, tells the library nothing.
                    for (const Distance at :
                         bytes.has_value() && keepsOnlyItsOwn(*argument, *bytes)
                             ? addressesReadBeside(*argument, bytes, Read::Library)
                             : addressesRead(*argument, bytes, Read::Library))
                        given.merge(keepInLibrary(call, operand, at));
                }
                // Handed to code of another unit, the address is lost.
                unknown_ = unknown_ || (!given.empty() && runsCodeElsewhere(call, classifier_));
                for (const Distance at : given)
                    if (givesNumber(callee))
                        followed_[&call].insert(at);
                    else
                        take(call, ledToBy(typeGivenBack(callee)), at);
            }

            /// The program takes `pointer` from the C++ library, which may give it the address, `at`
            /// bytes into the object, or a pointer to where it keeps that address: this one shows it
            /// to whoever gets it.
            void take(const llvm::Value& pointer, const LedTo& object, Distance at)
            {
                if (mayLeadThere(object, at))
                    follow(pointer, at);
                else
                    unknown_ = unknown_ || goesElsewhere(pointer);
            }

            /// Whether `call` runs code without a body here that may copy the address on. Such code
            /// may when it is handed a pointer that may reach a holder: a library function reaches
            /// the object the pointer designates only, any other all around it. One that is not the
            /// library's may too when it may name a holder another unit can reach, which the object
            /// itself is not as long as its address is not lost; so may code without a body here
            /// that a library function, or a call the analyses understand, runs back. The code this
            /// unit holds is read instead.
            [[nodiscard]] bool runsCodeHoldersMayReach(const llvm::CallBase& call)
            {
                const llvm::Function* callee = classifier_.directCallee(call);
                const auto* destroys = registersDestructor(call)
                                           ? llvm::dyn_cast<llvm::Function>(call.getArgOperand(0))
                                           : nullptr;
                const bool standard = callsStandardLibrary(call, classifier_) ||
                                      (destroys != nullptr &&
                                       ConcurrencySymbolClassifier::isStandardLibrary(*destroys));
                if ((callee != nullptr && !callee->isDeclaration() && !callee->isInterposable() &&
                     !standard) ||
                    classifier_.releasesMemory(call) || call.doesNotAccessMemory())
                    return false;
                const bool backHere = !runsCodeElsewhere(call, classifier_);
                if (backHere && classifier_.classify(call) != CallKind::Unknown)
                    return false;
                const bool library = standard || (callee != nullptr && !callee->isInterposable() &&
                                                  isLibraryFunction(*callee));
                // A text holds no address.
                if (library && !standard && backHere && worksOnText(*callee))
                    return false;
                constexpr unsigned kDestroyedOperand = 1;
                for (const llvm::Use& argument : call.args())
                {
                    // What the C++ library reads is followed. A registered destructor runs on its
                    // object only.
                    if (standard || !argument->getType()->isPointerTy() ||
                        (registersDestructor(call) &&
                         call.getArgOperandNo(&argument) != kDestroyedOperand) ||
                        classifier_.usedByRuntimeOnly(call, call.getArgOperandNo(&argument)) ||
                        handedAt(call, argument, classifier_).parameter != nullptr)
                        continue;
                    const std::optional<DesignatedObject> part =
                        library ? partHanded(call, call.getArgOperandNo(&argument), layout_)
                                : std::nullopt;
                    const std::optional<std::uint64_t> bytes = part.has_value() && part->begin == 0
                                                                   ? std::optional(part->bytes)
                                                                   : std::nullopt;
                    if (!addressesRead(*argument, bytes, Read::Library).empty())
                        return true;
                }
                if (library && backHere)
                    return false;
                // What the library keeps where nothing names is reached through what it was handed.
                return std::any_of(holders_.begin(), holders_.end(),
                                   [this](const Holder& holder)
                                   {
                                       return !(holder.inLibrary &&
                                                holder.place.object == nullptr) &&
                                              readElsewhere(holder.place, holder.inLibrary);
                                   });
            }

            /// Whether the addresses kept in the `bytes` at `place`, a value followed here, all
            /// lead back into them, as where a string keeps that its text is, and none was put
            /// there by the C++ library.
            [[nodiscard]] bool keepsOnlyItsOwn(const llvm::Value& place, std::uint64_t bytes) const
            {
                const auto starts = followed_.find(&place);
                return starts != followed_.end() &&
                       llvm::all_of(
                           starts->second,
                           [&](Distance start)
                           {
                               const RootedPlace own{.object = &object_, .offset = start};
                               const auto leadsBack = [&](const Holder& holder)
                               {
                                   return !holder.inLibrary && holder.at.has_value() &&
                                          *start <= *holder.at &&
                                          *holder.at < *start + static_cast<std::int64_t>(bytes);
                               };
                               return start.has_value() &&
                                      llvm::all_of(holders_,
                                                   [&](const Holder& holder)
                                                   {
                                                       return leadsBack(holder) ||
                                                              !mayOverlap(own, bytes, holder.place,
                                                                          holder.bytes,
                                                                          holder.inLibrary);
                                                   });
                           });
            }

            /// A copy of bytes holding the address, `at` bytes into the object when that is known,
            /// leaves it anywhere in its destination.
            void holdCopy(const llvm::Value& target, std::optional<std::uint64_t> bytes,
                          Distance at, bool inLibrary)
            {
                grew_ = !std::exchange(inBytes_, true) || grew_;
                const auto into = [this](const llvm::Function& function)
                { return callsInto(function); };
                const std::optional<std::vector<RootedPlace>> places =
                    rootedPlaces(target, 0, into, layout_);
                unknown_ = unknown_ || !places.has_value();
                for (const RootedPlace& place : places.value_or(std::vector<RootedPlace>{}))
                    keep(place, bytes, at, inLibrary);
            }

            /// Where the addresses `bytes` read at `place` may give back lead, for each holder the
            /// read may overlap, but for the object itself without `own`: what is read is that
            /// address, or no address at all.
            [[nodiscard]] std::set<Distance> addressesAt(const RootedPlace& place,
                                                         std::optional<std::uint64_t> bytes,
                                                         Read how = Read::Pointer,
                                                         bool own = true) const
            {
                std::set<Distance> addresses;
                for (const Holder& holder : holders_)
                {
                    if ((!own && holder.place.object == &object_) ||
                        (holder.inLibrary && how == Read::Bytes) ||

                        !mayOverlap(place, bytes, holder.place, holder.bytes, holder.inLibrary))
                        continue;
                    addresses.insert(holder.at);
                }
                return addresses;
            }

            /// The same of `bytes` read through `pointer`. The object's own bytes are read through
            /// a value followed here only, those of any other wherever `pointer` may lead.
            [[nodiscard]] std::set<Distance> addressesRead(const llvm::Value& pointer,
                                                           std::optional<std::uint64_t> bytes,
                                                           Read how = Read::Bytes) const
            {
                std::set<Distance> addresses;
                if (const auto known = followed_.find(&pointer);
                    known != followed_.end() && !readsNumber(pointer, bytes, object_))
                    for (const Distance at : known->second)
                        addresses.merge(
                            addressesAt({.object = &object_, .offset = at}, bytes, how));
                addresses.merge(addressesReadBeside(pointer, bytes, how));
                return addresses;
            }

            /// The same, through `value` when it leads to an object that holds the address and is
            /// led to in turn or, for the C++ library, to a place such a pointer is kept at. No
            /// address is read there in parts.
            [[nodiscard]] std::set<Distance> addressesReadBeyond(const llvm::Value& value,
                                                                 std::optional<std::uint64_t> bytes,
                                                                 Read how) const
            {
                std::set<Distance> addresses;
                if (bytes.has_value() && *bytes < pointerBytes())
                    return addresses;
                for (const auto& [holding, found] : beyond_)
                {
                    const llvm::Value* object = holding.first;
                    if (found == nullptr)
                        continue;
                    if (const auto known = found->followed_.find(&value);
                        known != found->followed_.end())
                        for (const Distance at : known->second)
                            addresses.merge(
                                addressesAt({.object = object, .offset = at}, bytes, how));
                    if (how == Read::Library && value.getType()->isPointerTy() &&
                        !found->addressesRead(value, bytes, how).empty())
                        addresses.merge(addressesAt({.object = object}, std::nullopt, how));
                }
                return addresses;
            }

            /// The same, but for what the object itself holds.
            [[nodiscard]] std::set<Distance> addressesReadBeside(const llvm::Value& pointer,
                                                                 std::optional<std::uint64_t> bytes,
                                                                 Read how) const
            {
                std::set<Distance> addresses = addressesReadBeyond(pointer, bytes, how);
                if (std::all_of(holders_.begin(), holders_.end(), [&](const Holder& holder)
                                { return holder.place.object == &object_; }))
                    return addresses;
                const auto into = [this](const llvm::Function& function)
                { return callsInto(function); };
                // Each round asks about the same pointers.
                const auto [known, first] = readAt_.try_emplace(&pointer);
                if (first)
                    known->second = rootedPlaces(pointer, 0, into, layout_);
                const std::optional<std::vector<RootedPlace>>& places = known->second;
                if (!places.has_value())
                {
                    for (const Holder& holder : holders_)
                        if (holder.place.object != &object_ &&
                            !(holder.inLibrary && how == Read::Bytes) &&
                            (!bytes.has_value() || *bytes >= pointerBytes()))
                            addresses.insert(holder.at);
                    return addresses;
                }
                for (const RootedPlace& place : *places)
                    if (place.object != &object_ &&
                        (place.object != nullptr ? !readsNumber(pointer, bytes, *place.object)
                                                 : keptByLibrary()))
                        addresses.merge(addressesAt(place, bytes, how, /*own=*/false));
                return addresses;
            }

            /// Whether a read of `bytes` at `read` may overlap `held` bytes at `holder`. A place
            /// without an object lies past a pointer read from memory or returned by a call: into
            /// this object only when that pointer may be its address, a value followed here, and
            /// then at an offset the address was stored with; into another object only once
            /// that object's address may come back.
            /// What the C++ library keeps, in an object it is handed or where nothing names, is
            /// read there only.
            [[nodiscard]] bool mayOverlap(const RootedPlace& read,
                                          std::optional<std::uint64_t> bytes,
                                          const RootedPlace& holder,
                                          std::optional<std::uint64_t> held,
                                          bool inLibrary = false) const
            {
                const auto overlap =
                    [](std::optional<std::int64_t> one, std::optional<std::uint64_t> oneBytes,
                       std::optional<std::int64_t> other, std::optional<std::uint64_t> otherBytes)
                {
                    return !one.has_value() || !other.has_value() || !oneBytes.has_value() ||
                           !otherBytes.has_value() ||
                           (*one < *other + static_cast<std::int64_t>(*otherBytes) &&
                            *other < *one + static_cast<std::int64_t>(*oneBytes));
                };
                if (read.object != nullptr && holder.object != nullptr)
                    return read.object == holder.object &&
                           overlap(read.offset, bytes, holder.offset, held);
                if (read.object == nullptr && holder.object == nullptr)
                    return true;
                if (inLibrary)
                    return false;
                const RootedPlace& named = read.object != nullptr ? read : holder;
                const RootedPlace& unnamed = read.object != nullptr ? holder : read;
                if (named.object != &object_)
                {
                    if (!isKept(*named.object, /*inLibrary=*/false))
                        return false;
                    // One followed in turn is read only through a value that leads to it.
                    const AddressHolders* found = read.object == nullptr && read.through != nullptr
                                                      ? beyond(holder)
                                                      : nullptr;
                    if (found == nullptr)
                        return true;
                    const auto known = found->followed_.find(read.through);
                    return known != found->followed_.end() &&
                           !(bytes.has_value() && *bytes < pointerBytes()) &&
                           llvm::any_of(known->second,
                                        [&](Distance at)
                                        {
                                            return !at.has_value() || !read.offset.has_value() ||
                                                   overlap(*at + *read.offset, bytes, holder.offset,
                                                           held);
                                        });
                }
                if (unnamed.through != nullptr && !followed_.contains(unnamed.through))
                    return false;
                // Past a pointer read back, at each distance an address was stored with, plus its
                // own.
                return std::any_of(holders_.begin(), holders_.end(),
                                   [&](const Holder& stored)
                                   {
                                       return !stored.at.has_value() ||
                                              !unnamed.offset.has_value() ||
                                              overlap(*stored.at + *unnamed.offset,
                                                      read.object != nullptr ? held : bytes,
                                                      named.offset,
                                                      read.object != nullptr ? bytes : held);
                                   });
            }

            [[nodiscard]] std::uint64_t pointerBytes() const
            {
                return layout_.getPointerSize();
            }

            /// The size of the object, when its definition tells.
            [[nodiscard]] std::optional<std::int64_t> sizeOfObject() const
            {
                if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(&object_);
                    global != nullptr && global->hasInitializer())
                    return static_cast<std::int64_t>(
                        layout_.getTypeAllocSize(global->getValueType()).getFixedValue());
                const auto* local = llvm::dyn_cast<llvm::AllocaInst>(&object_);
                const auto size =
                    local != nullptr ? local->getAllocationSize(layout_) : std::nullopt;
                return size.has_value() && !size->isScalable()
                           ? std::optional(static_cast<std::int64_t>(size->getFixedValue()))
                           : std::nullopt;
            }

            // ponytail: bounded distances; past them a value may lead anywhere in the object.
            static constexpr std::size_t kMaxDistances = 32;
            const llvm::Value& object_;
            const ConcurrencySymbolClassifier& classifier_;
            const llvm::Module& module_;
            const llvm::DataLayout& layout_;
            const std::optional<BytesAsked> asked_;
            FollowedObjects& others_;
            LibraryLeads& leads_;
            const std::optional<std::int64_t> size_ = sizeOfObject();
            llvm::Type* const type_ = typeOfObject();
            bool unknown_ = false;
            /// Whether a value was followed or a holder found since the last round started.
            bool grew_ = false;
            /// Whether an array of numbers may hold the address: it was copied with other bytes, or
            /// stored where no type tells of a pointer.
            bool inBytes_ = false;
            std::vector<Holder> holders_;
            /// How far into the object the addresses the C++ library keeps lead.
            std::set<Distance> library_;
            std::unordered_map<const llvm::Value*, std::set<Distance>> followed_;
            std::vector<const llvm::Instruction*> readsBack_;
            /// Asked about in each round: where the pointers read through lead, and whether the
            /// address of an object is kept.
            mutable std::unordered_map<const llvm::Value*, std::optional<std::vector<RootedPlace>>>
                readAt_;
            mutable std::map<std::pair<const llvm::Value*, bool>, bool> kept_;
            /// What following the objects that hold the address and are led to in turn finds.
            mutable std::map<std::pair<const llvm::Value*, Distance>, const AddressHolders*>
                beyond_;
        };

        /// What following the addresses of objects finds, kept while a question is answered.
        class FollowedObjects
        {
          public:
            explicit FollowedObjects(const ConcurrencySymbolClassifier& classifier)
                : classifier_(classifier)
            {
            }

            /// Where in `object`, of which the bytes `asked` matter, a pointer based on `root`,
            /// which nothing names, may lead: at the distances given, none when it is no address of
            /// the object, or anywhere when nothing is returned. The address of an object other
            /// units name may come from them: only what the C++ library gives, or a function takes,
            /// tells then, where `globals` holds no unit to keep that address.
            [[nodiscard]] std::optional<std::set<std::int64_t>>
            leads(const llvm::Value& object, const PointerRoot& root,
                  std::optional<BytesAsked> asked, const GlobalAddressKeeping* globals)
            {
                const llvm::Value* value = root.object != nullptr ? root.object : root.given;
                const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(&object);
                const auto* call = llvm::dyn_cast_or_null<llvm::CallBase>(value);
                // What is made anew is no object that was there.
                if (root.readFrom == nullptr && isAllocation(value))
                    return std::set<std::int64_t>{};
                const bool fromKnownCode =
                    root.readFrom == nullptr &&
                    (llvm::isa_and_nonnull<llvm::Function>(value) ||
                     (call != nullptr && callsStandardLibrary(*call, classifier_)));
                if ((root.readFrom == nullptr && value == nullptr) ||
                    (global != nullptr
                         ? !global->hasLocalLinkage() &&
                               (!fromKnownCode || keptElsewhere(*global, globals))
                         : !llvm::isa<llvm::AllocaInst>(object) && !isAllocation(&object)))
                    return std::nullopt;
                const AddressHolders& followed = *of(object, asked);
                return root.readFrom != nullptr
                           ? followed.distancesAt(
                                 RootedPlace{.object = root.readFrom, .offset = root.readFromAt})
                           : followed.distancesOf(*value);
            }

            /// Whether the address of `object`, a global or what an instruction makes, may go where
            /// code without a body here reads it back.
            [[nodiscard]] bool lost(const llvm::Value& object, std::optional<BytesAsked> asked)
            {
                return of(object, asked)->unknown();
            }

            /// What following the address of `object`, a global or what an instruction makes,
            /// finds. Null when another one, followed for this question, waits for it, or when too
            /// many wait in turn.
            [[nodiscard]] const AddressHolders* of(const llvm::Value& object,
                                                   std::optional<BytesAsked> asked)
            {
                // ponytail: bounded nesting; past it the address of the outer object is lost.
                constexpr unsigned kMaxNested = 8;
                if (nested_ == kMaxNested)
                    return nullptr;
                const auto [known, first] = known_.try_emplace(std::pair(&object, asked));
                if (first)
                {
                    const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(&object);
                    const auto* parameter = llvm::dyn_cast<llvm::Argument>(&object);
                    const llvm::Module& unit =
                        global != nullptr      ? *global->getParent()
                        : parameter != nullptr ? *parameter->getParent()->getParent()
                                               : *llvm::cast<llvm::Instruction>(object).getModule();
                    ++nested_;
                    known->second = std::make_unique<AddressHolders>(
                        object, classifier_, unit, asked, *this,
                        leads_.has_value() ? *leads_ : leads_.emplace(unit, classifier_));
                    --nested_;
                }
                return known->second.get();
            }

          private:
            const ConcurrencySymbolClassifier& classifier_;
            std::map<std::pair<const llvm::Value*, std::optional<BytesAsked>>,
                     std::unique_ptr<AddressHolders>>
                known_;
            unsigned nested_ = 0;
            std::optional<LibraryLeads> leads_;
        };

        bool AddressHolders::goesElsewhere(const llvm::Value& pointer) const
        {
            const AddressHolders* found = others_.of(pointer, std::nullopt);
            return found == nullptr || found->unknown();
        }

        const AddressHolders* AddressHolders::beyond(const RootedPlace& place) const
        {
            const auto [known, first] =
                beyond_.try_emplace(std::pair(place.object, place.offset), nullptr);
            if (first && (llvm::isa<llvm::GlobalVariable, llvm::AllocaInst>(place.object) ||
                          isAllocation(place.object)))
            {
                const AddressHolders* found = others_.of(
                    *place.object, place.offset.has_value()
                                       ? std::optional(bytesAskedAt(*place.offset, pointerBytes()))
                                       : std::nullopt);
                known->second = found != nullptr && !found->unknown() ? found : nullptr;
            }
            return known->second;
        }

        /// Answers `question` in the frame its bases belong to, adding to `verdict`. Two places
        /// in one object, or past one pointer read twice, are compared: the thread replaces the
        /// handle when what its entry writes past the pointer it is handed reaches the handle's
        /// bytes, or when either place or the entry is unknown. So are those past a pointer read
        /// from a global, wherever in the object the addresses the unit stores there lead. Two
        /// objects are judged by `aliasOf`.
        void answer(const HandleAliasQuestion& question, const llvm::DataLayout& layout,
                    ParameterFootprints& footprints, const GlobalAddressKeeping* globals,
                    FollowedObjects& followed, OwnHandleRewrite& verdict)
        {
            KeptAddresses kept(footprints.classifier(), globals);
            const auto bytesOf = [&question](const PointerRoot& storage)
            {
                return storage.offset.has_value() && question.size.has_value()
                           ? std::optional(bytesAskedAt(*storage.offset, *question.size))
                           : std::nullopt;
            };
            // Code without a body here writes any global another unit may name, any object whose
            // address it may read back, and anything a caller may pass that is such.
            if (question.byUnknownCode)
            {
                for (const PointerRoot& storage : rootsOf(
                         question.handle, layout, &footprints.classifier(), globals, &footprints))
                {
                    const llvm::Value* object = storage.object;
                    if (object != nullptr &&
                        (storage.readAt.has_value() || llvm::isa<llvm::Argument>(object)))
                    {
                        verdict.ifCallersAlias.push_back(
                            HandleAliasQuestion{.handle = askedOf(storage),
                                                .size = question.size,
                                                .byUnknownCode = true});
                        continue;
                    }
                    if (object != nullptr && (llvm::isa<llvm::Function>(object) ||
                                              llvm::isa<llvm::ConstantPointerNull>(object) ||
                                              llvm::isa<llvm::UndefValue>(object)))
                        continue;
                    const auto* global = llvm::dyn_cast_or_null<llvm::GlobalVariable>(object);
                    const bool identified = global != nullptr ||
                                            llvm::isa_and_nonnull<llvm::AllocaInst>(object) ||
                                            isAllocation(object);
                    if (!identified || (global != nullptr && !global->hasLocalLinkage()) ||
                        (kept.keeps(*object) && followed.lost(*object, bytesOf(storage))))
                    {
                        verdict.always = true;
                        return;
                    }
                }
                return;
            }
            const std::vector<PointerRoot> handedRoots =
                rootsOf(question.handed, layout, &footprints.classifier(), globals, &footprints);
            for (const PointerRoot& storage :
                 rootsOf(question.handle, layout, &footprints.classifier(), globals, &footprints))
            {
                for (const PointerRoot& handed : handedRoots)
                {
                    if (storage.object != nullptr &&
                        ((storage.object == handed.object && storage.readAt == handed.readAt) ||
                         readSameValue(storage.object, handed.object, layout)))
                    {
                        if (reachesHandle(question, storage, handed, 0, footprints))
                        {
                            verdict.always = true;
                            return;
                        }
                        continue;
                    }
                    const Alias alias = aliasOf(storage, handed, kept);
                    if (alias == Alias::No)
                        continue;
                    // What a parameter designates, a call of the function names.
                    if (alias == Alias::AskCallers ||
                        (llvm::isa_and_nonnull<llvm::Argument>(storage.object) &&
                         !storage.readAt.has_value()))
                    {
                        verdict.ifCallersAlias.push_back(
                            HandleAliasQuestion{.handle = askedOf(storage),
                                                .size = question.size,
                                                .handed = askedOf(handed),
                                                .entry = question.entry,
                                                .written = question.written,
                                                .every = question.every,
                                                .times = question.times,
                                                .leadsOn = question.leadsOn,
                                                .keptHere = alias == Alias::Yes});
                        continue;
                    }
                    const auto distances =
                        storage.object != nullptr &&
                                (handed.readFrom != nullptr || !question.leadsOn)
                            ? followed.leads(*storage.object, handed, bytesOf(storage), globals)
                            : std::nullopt;
                    if (!distances.has_value() ||
                        std::any_of(distances->begin(), distances->end(),
                                    [&](std::int64_t distance)
                                    {
                                        return reachesHandle(question, storage, handed, distance,
                                                             footprints);
                                    }))
                    {
                        verdict.always = true;
                        return;
                    }
                }
            }
        }

        /// Whether the code the thread `creation` starts on `entry` writes, itself and through the
        /// functions it calls, none of the `size` bytes at `handle`: each place it writes,
        /// followed to objects every frame names, its entry's parameter to what the creation hands
        /// it, misses them. A lock operation writes its lock only; a thread it starts, a call to a
        /// function without a body here or one another unit may replace, may write anywhere, as
        /// may a write whose place cannot be followed.
        bool threadWritesMissHandle(const llvm::CallBase& creation, const llvm::Function& entry,
                                    const std::vector<RootedPlace>& handle,
                                    std::optional<std::uint64_t> size,
                                    const ConcurrencySymbolClassifier& classifier,
                                    const llvm::DataLayout& layout)
        {
            const auto into =
                [&](const llvm::Function& function) -> std::optional<std::vector<CallInto>>
            {
                if (&function == &entry)
                    return std::vector{CallInto{.call = &creation, .startsThread = true}};
                return callsIntoLocal(function, classifier);
            };
            const auto bytesOf = [&layout](const llvm::Type& type) -> std::optional<std::uint64_t>
            {
                const llvm::TypeSize stored =
                    layout.getTypeStoreSize(const_cast<llvm::Type*>(&type));
                if (stored.isScalable())
                    return std::nullopt;
                return stored.getFixedValue();
            };
            std::vector<const llvm::Function*> pending{&entry};
            std::set<const llvm::Function*> seen;
            while (!pending.empty())
            {
                const llvm::Function* function = pending.back();
                pending.pop_back();
                if (!seen.insert(function).second)
                    continue;
                for (const llvm::Instruction& instruction : llvm::instructions(*function))
                {
                    if (!instruction.mayWriteToMemory() || llvm::isa<llvm::FenceInst>(instruction))
                        continue;
                    const llvm::Value* target = nullptr;
                    std::optional<std::uint64_t> bytes;
                    if (const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(&instruction);
                        intrinsic != nullptr && (intrinsic->isLifetimeStartOrEnd() ||
                                                 llvm::isa<llvm::DbgInfoIntrinsic>(intrinsic)))
                        continue;
                    if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction))
                    {
                        target = store->getPointerOperand();
                        bytes = bytesOf(*store->getValueOperand()->getType());
                    }
                    else if (const auto* update = llvm::dyn_cast<llvm::AtomicRMWInst>(&instruction))
                    {
                        target = update->getPointerOperand();
                        bytes = bytesOf(*update->getValOperand()->getType());
                    }
                    else if (const auto* exchange =
                                 llvm::dyn_cast<llvm::AtomicCmpXchgInst>(&instruction))
                    {
                        target = exchange->getPointerOperand();
                        bytes = bytesOf(*exchange->getNewValOperand()->getType());
                    }
                    else if (const auto* transfer =
                                 llvm::dyn_cast<llvm::MemIntrinsic>(&instruction))
                    {
                        target = transfer->getRawDest();
                        if (const auto* length =
                                llvm::dyn_cast<llvm::ConstantInt>(transfer->getLength()))
                            bytes = length->getZExtValue();
                    }
                    else if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction))
                    {
                        switch (classifier.classify(*call))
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
                        const llvm::Function* callee = classifier.directCallee(*call);
                        if (callee == nullptr || callee->isDeclaration() ||
                            callee->isInterposable())
                            return false;
                        pending.push_back(callee);
                        continue;
                    }
                    else
                        return false;
                    const std::optional<std::vector<RootedPlace>> places =
                        rootedPlaces(*target, 0, into, layout);
                    if (!places.has_value())
                        return false;
                    for (const RootedPlace& written : *places)
                        for (const RootedPlace& held : handle)
                            if (rootedPlacesMayOverlap(held, size, written, bytes, classifier))
                                return false;
                }
            }
            return true;
        }

        /// Whether `read`, in the function the helper call `join` runs, comes only past one of
        /// that function's own joins of the handle the call hands it, once that join has
        /// certainly waited.
        bool readPastHelperJoin(const JoinSite& join, const llvm::Instruction& read,
                                const ConcurrencySymbolClassifier& classifier,
                                const MemberJoins& members, const llvm::DataLayout& layout);

        /// What a join is proven to do to the storage of the thread it waits for: nothing it does
        /// before its joins may change the storage, or the proof is refused. Past its last join it
        /// may still change it, which matters to a caller making another join after it: a write
        /// there may precede that join. A change may also come before any of its joins has
        /// certainly waited, on a path reaching none of them or past one that failed: the thread
        /// may still run there, which matters to whoever follows it into the function.
        enum class JoinProof
        {
            Refused,
            Unchanged,
            /// Changed only where, on every path from the function's entry, a join has certainly
            /// waited.
            ChangedOnceWaited,
            /// Changed past its joins, and on some path before any of them has certainly waited.
            ChangedAfter,
        };

        JoinProof waitsForUnchangedHandle(const JoinSite& join, llvm::ArrayRef<unsigned> aliases,
                                          llvm::ArrayRef<const llvm::CallBase*> callers,
                                          const MemberJoins& members,
                                          LlvmFunctionAnalysisProvider& analyses,
                                          const ConcurrencySymbolClassifier& classifier,
                                          bool storageMayComeBack);

        /// Whether `point` may run after `writer` and before `join`: `writer` may reach it, and it
        /// may reach `join`.
        bool between(const llvm::Instruction& writer, const llvm::Instruction& point,
                     const llvm::Instruction& join, const llvm::DominatorTree& dominators)
        {
            return llvm::isPotentiallyReachable(&writer, &point, nullptr, &dominators) &&
                   llvm::isPotentiallyReachable(&point, &join, nullptr, &dominators);
        }

        /// The handle `writer` stores into a local is still there when `join` reads it: nothing
        /// writes the local or exposes its address between them, another spawn storing into it
        /// only where `fills` shows it never meets `writer`'s slots. Where the handle lies in the
        /// local is not proven, so a write anywhere in it counts.
        ///
        /// Thread lifecycle calls keep their meaning: joins read the handle; creations, moves of a
        /// started thread and default constructions store one, `writer` among them; a
        /// std::thread destroyed past the join reads it. Any other call handed the local is judged
        /// from what its effects say it does there, and from where it runs: one that may write the
        /// local may not run between `writer` and `join` on any path, and one that may keep its
        /// address may not run before `join` on any path, since anything may write through the
        /// address later. A call or a store before `writer` that runs again before `join`, as in a
        /// loop, is between them. A pointer any of these calls returns may be the local's address
        /// once that address may come back, as `KeptAddresses` tells: it may then only be read
        /// through, compared, or handed to a join or a destructor.
        ///
        /// Two cases keep the refusal any such call met before effects were read: the local
        /// handed to a thread a creation starts, which may change the handle unseen, and a join
        /// made by a function not proven to wait for the thread it is handed unchanged. Neither
        /// applies to a direct join of a local no call but its creations is handed: another thread
        /// handed it, or `writer`'s own where its code does not place the write, may replace the
        /// handle unseen, and what follows the join is then missed (#210). `writer`'s own thread
        /// writing its handle at a place its code gives is refused whatever joins it.
        ///
        /// `through`, when given, receives what the join is proven to do to the storage where that
        /// proof was needed, and is left as it was otherwise. It means nothing when the storage is
        /// not proven unchanged.
        bool arrayStorageUnchanged(const llvm::CallBase& writer, const JoinSite& join,
                                   const SpawnFills* fills, const llvm::DominatorTree& dominators,
                                   const ConcurrencySymbolClassifier& classifier,
                                   const MemberJoins& members,
                                   LlvmFunctionAnalysisProvider& analyses,
                                   JoinProof* through = nullptr)
        {
            const llvm::Value* base = llvm::getUnderlyingObject(writer.getArgOperand(0));
            if (!llvm::isa<llvm::AllocaInst>(base) ||
                threadWritesOwnHandle(writer, classifier, members.footprints))
                return false;
            // The array's address may be kept in locals only loaded from (a range-for's cursor,
            // an aggregate initializer's cleanup cursor). A pointer read back from one is followed
            // too, but may only be read through, compared, or handed to a join or a destructor:
            // the second walk below does not see through those locals.
            std::vector<std::pair<const llvm::CallBase*, unsigned>> judged;
            std::vector<unsigned> joinAliases;
            bool handedToThread = false;
            std::optional<bool> keptAnywhere;
            const auto addressKept = [&]
            {
                if (!keptAnywhere.has_value())
                    keptAnywhere = KeptAddresses(classifier).keeps(*base);
                return *keptAnywhere;
            };
            // Whether `call` may give the local's address back: a function without a body here
            // may; one this unit defines may when a return gives anything but a pointer read
            // where, as this call hands it its parameters, the address cannot have been stored.
            FollowedObjects followed(classifier);
            const llvm::DataLayout& layout = writer.getModule()->getDataLayout();
            // The handle lies in the local at a place the creation proves.
            const auto handlePlace = constantOffsetFrom(*writer.getArgOperand(0), 0, layout);
            const std::optional<std::uint64_t> handleBytes =
                handleSize(*writer.getArgOperand(0), layout);
            const std::optional<BytesAsked> asked =
                handlePlace.has_value() && handlePlace->first == base && handleBytes.has_value()
                    ? std::optional(bytesAskedAt(handlePlace->second, *handleBytes))
                    : std::nullopt;
            const auto mayReturnAddress = [&](const llvm::CallBase& call)
            {
                if (!addressKept())
                    return false;
                const llvm::Function* callee = classifier.directCallee(call);
                if (callee == nullptr || callee->isDeclaration() || callee->isInterposable())
                    return true;
                const AddressHolders& holders = *followed.of(*base, asked);
                const auto into =
                    [&](const llvm::Function& function) -> std::optional<std::vector<CallInto>>
                {
                    if (&function == callee)
                        return std::vector{CallInto{.call = &call}};
                    return callsIntoLocal(function, classifier);
                };
                for (const llvm::BasicBlock& block : *callee)
                {
                    const auto* exit = llvm::dyn_cast<llvm::ReturnInst>(block.getTerminator());
                    if (exit == nullptr || exit->getReturnValue() == nullptr)
                        continue;
                    const llvm::Value* returned = invariantValue(exit->getReturnValue());
                    if (returned == nullptr)
                        return true;
                    returned = returned->stripPointerCasts();
                    if (llvm::isa<llvm::ConstantPointerNull>(returned) ||
                        llvm::isa<llvm::UndefValue>(returned))
                        continue;
                    const auto* read = llvm::dyn_cast<llvm::LoadInst>(returned);
                    const std::optional<std::vector<RootedPlace>> places =
                        read != nullptr ? rootedPlaces(*read->getPointerOperand(), 0, into, layout)
                                        : std::nullopt;
                    if (!places.has_value())
                        return true;
                    const std::uint64_t bytes =
                        layout.getTypeStoreSize(read->getType()).getFixedValue();
                    if (std::any_of(places->begin(), places->end(), [&](const RootedPlace& place)
                                    { return holders.mayRead(place, bytes); }))
                        return true;
                }
                return false;
            };
            // Where the local's address is stored in memory, whatever reads it back may write the
            // handle through it: it must read it back only once the join has waited, here past the
            // join's success, or in the function the join calls past one of its own joins of the
            // handle. Anything else reading it back, or the address lost, refuses.
            std::optional<bool> readBackPastJoin;
            const auto storedAddressReadPastJoin = [&]
            {
                if (readBackPastJoin.has_value())
                    return *readBackPastJoin;
                const AddressHolders& holders = *followed.of(*base, asked);
                readBackPastJoin =
                    !holders.unknown() && !holders.keptByLibrary() &&
                    std::all_of(holders.readsBack().begin(), holders.readsBack().end(),
                                [&](const llvm::Instruction* read)
                                {
                                    if (read->getFunction() == writer.getFunction())
                                        return join.success.has_value() &&
                                               join.success->covers(*read, dominators);
                                    return readPastHelperJoin(join, *read, classifier, members,
                                                              layout);
                                });
                return *readBackPastJoin;
            };
            // Whether a store into the local writes bytes the handle does not lie in.
            const auto missesHandle = [&](const llvm::StoreInst& store)
            {
                const auto place = constantOffsetFrom(*store.getPointerOperand(), 0, layout);
                const llvm::TypeSize stored =
                    layout.getTypeStoreSize(store.getValueOperand()->getType());
                return handlePlace.has_value() && handleBytes.has_value() && place.has_value() &&
                       place->first == handlePlace->first && !stored.isScalable() &&
                       (place->second + static_cast<std::int64_t>(stored.getFixedValue()) <=
                            handlePlace->second ||
                        handlePlace->second + static_cast<std::int64_t>(*handleBytes) <=
                            place->second);
            };
            // A thread handed the local that cannot replace the handle, by its footprint or by
            // each place its code writes missing the handle's bytes, and that lets the local's
            // address back only past the join, if at all.
            std::optional<std::vector<RootedPlace>> handleRoots;
            const auto threadWritesApart = [&](const llvm::CallBase& call)
            {
                const llvm::Function* entry = entryNamedBy(call);
                if (entry == nullptr || entry->isDeclaration() || entry->isInterposable())
                    return false;
                if (!handleRoots.has_value())
                {
                    handleRoots = rootedPlaces(
                        *writer.getArgOperand(0), 0, [&](const llvm::Function& function)
                        { return callsIntoLocal(function, classifier); }, layout);
                    if (!handleRoots.has_value())
                        handleRoots.emplace();
                }
                return !handleRoots->empty() &&
                       threadWritesMissHandle(call, *entry, *handleRoots, handleBytes, classifier,
                                              layout);
            };
            const auto threadHandedApart = [&](const llvm::CallBase& call, const llvm::Use& use)
            {
                constexpr unsigned kThreadArgumentOperand = 3;
                const CallKind kind = classifier.classify(call);
                return kind == CallKind::PThreadCreate && call.isArgOperand(&use) &&
                       call.getArgOperandNo(&use) == kThreadArgumentOperand &&
                       (!threadMayReplaceHandle(call, kind, entryNamedBy(call), use,
                                                *writer.getArgOperand(0), members.footprints) ||
                        threadWritesApart(call)) &&
                       (!addressKept() || storedAddressReadPastJoin());
            };
            std::vector<std::pair<const llvm::Value*, bool>> pointers{{base, false}};
            llvm::SmallPtrSet<const llvm::Value*, 16> seen;
            while (!pointers.empty())
            {
                const auto [pointer, kept] = pointers.back();
                pointers.pop_back();
                if (!seen.insert(pointer).second)
                    continue;
                for (const llvm::Use& use : pointer->uses())
                {
                    const llvm::User* user = use.getUser();
                    if (llvm::isa<llvm::GetElementPtrInst>(user) ||
                        llvm::isa<llvm::BitCastInst>(user) || llvm::isa<llvm::PHINode>(user) ||
                        llvm::isa<llvm::SelectInst>(user))
                        pointers.emplace_back(user, kept);
                    else if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                    {
                        if (store->getValueOperand() == pointer)
                        {
                            if (!isPointerLocal(*store->getPointerOperand()))
                            {
                                if (!storedAddressReadPastJoin())
                                    return false;
                                continue;
                            }
                            for (const auto* reader : store->getPointerOperand()->users())
                                if (llvm::isa<llvm::LoadInst>(reader))
                                    pointers.emplace_back(reader, true);
                        }
                        else if (kept)
                            return false;
                    }
                    else if (const auto* call = llvm::dyn_cast<llvm::CallBase>(user))
                    {
                        const auto kind = classifier.classify(*call);
                        const bool reads = call == join.call || kind == CallKind::PThreadJoin ||
                                           kind == CallKind::StdThreadJoin ||
                                           kind == CallKind::StdThreadDtor ||
                                           llvm::isa<llvm::IntrinsicInst>(call);
                        const bool starts =
                            kind == CallKind::PThreadCreate || kind == CallKind::StdThreadCtor;
                        const bool stores = call == &writer || starts || buildsEmptyThread(*call) ||
                                            (fills != nullptr && fills->contains(call));
                        // A creation handed the local as anything but the handle it fills or the
                        // attributes it reads gives the thread it starts the local's address,
                        // through which it may replace the handle before the join reads it.
                        if (starts &&
                            (!call->isArgOperand(&use) || call->getArgOperandNo(&use) != 0) &&
                            threadMayReplaceHandle(*call, kind, entryNamedBy(*call), use,
                                                   *writer.getArgOperand(0), members.footprints) &&
                            !threadHandedApart(*call, use))
                            handedToThread = true;
                        // The join may be handed the local through more operands than its handle.
                        if (call == join.call && call->isArgOperand(&use))
                            joinAliases.push_back(call->getArgOperandNo(&use));
                        // A pointer the call returns may be the local's address, as a copy the
                        // second walk does not see through, once that address may come back and
                        // the call may give it back.
                        if (call->getType()->isPointerTy() && mayReturnAddress(*call))
                            pointers.emplace_back(call, true);
                        if (reads)
                            continue;
                        if (kept)
                            return false;
                        if (!stores)
                        {
                            if (!call->isArgOperand(&use))
                                return false;
                            judged.emplace_back(call, call->getArgOperandNo(&use));
                        }
                    }
                    else if (!llvm::isa<llvm::LoadInst>(user) && !llvm::isa<llvm::ICmpInst>(user))
                        return false;
                }
            }
            // A join made through a call handed the storage waits for the thread the handle holds
            // only when nothing changes the handle before that call's own joins, whether or not
            // anything else is handed the storage: neither the call, nor a thread handed the
            // storage. One handed the handle's value cannot change it. A change the join makes past
            // its own joins follows every one of them, the join of the handle proven among them.
            // A direct join with no other call judged skips this check, `handedToThread` included:
            // a thread handed the local that may replace the handle is not refused there (#210).
            const CallKind joinKind = classifier.classify(*join.call);
            const bool callHandedStorage = joinKind != CallKind::PThreadJoin &&
                                           joinKind != CallKind::StdThreadJoin &&
                                           !joinAliases.empty();
            if (!judged.empty() || callHandedStorage)
            {
                if (handedToThread)
                    return false;
                const JoinProof proof = waitsForUnchangedHandle(
                    join, joinAliases, {}, members, analyses, classifier, addressKept());
                if (proof == JoinProof::Refused)
                    return false;
                if (through != nullptr)
                    *through = proof;
            }
            for (const auto& [call, argument] : judged)
            {
                const ArgumentEffect effect = members.held.effectOn(*call, argument);
                if (effect.keeps &&
                    llvm::isPotentiallyReachable(call, join.call, nullptr, &dominators))
                    return false;
                if (effect.writes && between(writer, *call, *join.call, dominators))
                    return false;
            }
            // A std::thread destroyed on the unwind path of its join is on no normal return.
            const auto reaching = blocksReachingNormalReturn(*writer.getFunction());
            for (const auto& block : *writer.getFunction())
            {
                if (!reaching.contains(&block))
                    continue;
                for (const auto& instruction : block)
                {
                    if (&instruction == &writer || &instruction == join.call)
                        continue;
                    if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction))
                    {
                        if (llvm::getUnderlyingObject(store->getPointerOperand()) == base)
                        {
                            if (between(writer, instruction, *join.call, dominators) &&
                                !missesHandle(*store))
                                return false;
                        }
                        else if (store->getValueOperand()->getType()->isPointerTy() &&
                                 llvm::getUnderlyingObject(store->getValueOperand()) == base &&
                                 !isPointerLocal(*store->getPointerOperand()) &&
                                 !dominators.dominates(&instruction, &writer) &&
                                 !storedAddressReadPastJoin())
                            return false;
                        continue;
                    }
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    if (call == nullptr || dominators.dominates(&instruction, &writer) ||
                        llvm::any_of(judged,
                                     [&](const auto& entry) { return entry.first == call; }))
                        continue;
                    const auto kind = classifier.classify(*call);
                    if (llvm::isa<llvm::DbgInfoIntrinsic>(call) || kind == CallKind::PThreadJoin ||
                        kind == CallKind::StdThreadJoin ||
                        (kind == CallKind::StdThreadDtor && dominators.dominates(join.call, call)))
                        continue;
                    for (const auto& argument : call->args())
                        if (argument->getType()->isPointerTy() &&
                            llvm::getUnderlyingObject(argument.get()) == base &&
                            !(argument.getOperandNo() == 0 && fillsApart(writer, *call, fills)) &&
                            !threadHandedApart(*call, argument))
                            return false;
                }
            }
            return true;
        }

        std::string calledName(const llvm::CallBase& call)
        {
            const auto* function = call.getCalledFunction();
            if (!function)
                return {};
            std::string name = llvm::demangle(function->getName().str());
            for (std::size_t pos = name.find("[abi:"); pos != std::string::npos;
                 pos = name.find("[abi:"))
            {
                const auto end = name.find(']', pos);
                if (end == std::string::npos)
                    break;
                name.erase(pos, end - pos + 1);
            }
            return name;
        }

        /// The standard sequences the vector proofs read alike: each appends at its end with
        /// `push_back` or `emplace_back` without moving an element out, and walks every element from
        /// `begin()` to `end()`. Their members are known by name.
        constexpr std::string_view kSequences[] = {"vector", "deque", "list"};

        /// How `vectorMethod` names the constructor and the destructor of any of the sequences.
        constexpr std::string_view kConstructor = "vector";
        constexpr std::string_view kDestructor = "~vector";

        /// The sequence `function` is a member of, if any. Only a mangled name holding the class's
        /// own name can be one of its members; the check spares demangling every other function.
        std::optional<std::string_view> sequenceOf(const llvm::Function& function)
        {
            const llvm::StringRef mangled = function.getName();
            if (llvm::none_of(kSequences, [&](std::string_view sequence)
                              { return mangled.contains(sequence); }))
                return std::nullopt;
            const std::optional<DemangledName> name = demangleFunction(mangled);
            if (!name.has_value())
                return std::nullopt;
            for (const std::string_view sequence : kSequences)
                if (isStdClass(name->context, sequence))
                    return sequence;
            return std::nullopt;
        }

        /// Whether `call` calls the member `method` of one of the sequences, read from the
        /// callee's scope and name alone: a member returning `void`, such as `push_back`, or a
        /// member template, such as `emplace_back` before C++17, has a demangled name starting with
        /// its return type. `kConstructor` and `kDestructor` name the sequence's own.
        bool vectorMethod(const llvm::CallBase& call, std::string_view method)
        {
            const llvm::Function* callee = call.getCalledFunction();
            const std::optional<std::string_view> sequence =
                callee != nullptr ? sequenceOf(*callee) : std::nullopt;
            if (!sequence)
                return false;
            const std::optional<DemangledName> name = demangleFunction(callee->getName());
            if (method == kConstructor)
                return name->base == *sequence;
            if (method == kDestructor)
                return name->base == "~" + std::string(*sequence);
            return name->base == method;
        }

        /// The iterators of the sequences, in libc++ and libstdc++.
        constexpr std::string_view kSequenceIterators[] = {
            "std::__1::__wrap_iter<",      "__gnu_cxx::__normal_iterator<",
            "std::__1::__deque_iterator<", "std::_Deque_iterator<",
            "std::__1::__list_iterator<",  "std::_List_iterator<"};

        bool iteratorMethod(const llvm::CallBase& call, std::string_view method)
        {
            const std::string name = calledName(call);
            return llvm::any_of(kSequenceIterators, [&](std::string_view iterator)
                                { return name.find(iterator) != std::string::npos; }) &&
                   name.find("operator" + std::string(method)) != std::string::npos;
        }

        /// The argument a member call is made on: past the slot a returned object is built in.
        unsigned thisIndex(const llvm::CallBase& call)
        {
            return call.paramHasAttr(0, llvm::Attribute::StructRet) ? 1 : 0;
        }

        /// Whether `call` reads the element an iterator designates: `*it`, or `it->` before a
        /// member call such as `it->join()`. Both yield the same element.
        bool dereferencesIterator(const llvm::CallBase& call)
        {
            return iteratorMethod(call, "*") || iteratorMethod(call, "->");
        }

        /// Strip an iterator object's zero-offset ABI wrapper without conflating array
        /// elements. References copied to local slots are followed only with one store.
        const llvm::Value* object(const llvm::Value* value)
        {
            llvm::SmallPtrSet<const llvm::Value*, 16> seen;
            while (seen.insert(value).second)
            {
                value = value->stripPointerCasts();
                if (const auto* gep = llvm::dyn_cast<llvm::GEPOperator>(value))
                {
                    if (!gep->hasAllZeroIndices())
                        return value;
                    value = gep->getPointerOperand();
                }
                else if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(value))
                {
                    const auto* store = uniqueStore(load->getPointerOperand());
                    if (!store)
                        return value;
                    value = store->getValueOperand();
                }
                else
                    return value;
            }
            return nullptr;
        }

        /// Where a vector lies in this function's frame: the object holding it, a local or the
        /// object a parameter points to, and its offset in that object. A vector that is itself
        /// the object lies at offset 0; a vector member of it, at the member's offset.
        struct ContainerPlace
        {
            const llvm::Value* object = nullptr;
            std::int64_t offset = 0;

            friend bool operator==(const ContainerPlace&, const ContainerPlace&) = default;
        };

        /// The place `value` points to, through casts, constant offsets and locals stored once.
        /// Nothing when an offset is not constant, or the object is neither a local nor the object
        /// a parameter points to.
        std::optional<ContainerPlace> framePlaceOf(const llvm::Value* value,
                                                   const llvm::DataLayout& layout)
        {
            std::int64_t offset = 0;
            llvm::SmallPtrSet<const llvm::Value*, 16> seen;
            while (value != nullptr && seen.insert(value).second)
            {
                value = value->stripPointerCasts();
                if (llvm::isa<llvm::AllocaInst, llvm::Argument>(value))
                    return ContainerPlace{.object = value, .offset = offset};
                if (const auto* gep = llvm::dyn_cast<llvm::GEPOperator>(value))
                {
                    llvm::APInt step(layout.getIndexTypeSizeInBits(gep->getType()), 0);
                    if (!gep->accumulateConstantOffset(layout, step))
                        return std::nullopt;
                    offset += step.getSExtValue();
                    value = gep->getPointerOperand();
                }
                else if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(value))
                {
                    const auto* store = uniqueStore(load->getPointerOperand());
                    if (store == nullptr)
                        return std::nullopt;
                    value = store->getValueOperand();
                }
                else
                    return std::nullopt;
            }
            return std::nullopt;
        }

        /// The place `value` points to, when its object is a local. The object a parameter points
        /// to may be reached through other pointers the caller holds.
        std::optional<ContainerPlace> placeOf(const llvm::Value* value,
                                              const llvm::DataLayout& layout)
        {
            std::optional<ContainerPlace> place = framePlaceOf(value, layout);
            if (place && !llvm::isa<llvm::AllocaInst>(place->object))
                return std::nullopt;
            return place;
        }

        /// Where a loop reads one end of the vector range it traverses: the store setting its
        /// iterator from the vector's `begin()` or `end()`, once and before the loop, that read,
        /// and the vector, as a value and as a place.
        struct RangeEnd
        {
            /// The store setting the iterator, or the call building it in place.
            const llvm::Instruction* store = nullptr;
            const llvm::CallBase* read = nullptr;
            const llvm::Value* container = nullptr;
            ContainerPlace place;
        };

        std::optional<RangeEnd> vectorRangeEnd(const llvm::Value* iterator, const llvm::Loop& loop,
                                               std::string_view method,
                                               const llvm::DominatorTree& dominators)
        {
            iterator = object(iterator);
            if (!iterator)
                return std::nullopt;
            std::optional<RangeEnd> result;
            for (const auto& block : *loop.getHeader()->getParent())
                for (const auto& instruction : block)
                {
                    const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction);
                    const auto* built = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    const llvm::CallBase* call = nullptr;
                    if (store != nullptr && object(store->getPointerOperand()) == iterator)
                    {
                        const llvm::Value* stored = store->getValueOperand();
                        while (const auto* cast = llvm::dyn_cast<llvm::CastInst>(stored))
                            stored = cast->getOperand(0);
                        call = llvm::dyn_cast<llvm::CallBase>(stored);
                        if (call == nullptr)
                            return std::nullopt;
                    }
                    else if (built != nullptr && thisIndex(*built) == 1 &&
                             object(built->getArgOperand(0)) == iterator)
                        call = built;
                    else
                        continue;
                    const unsigned self = thisIndex(*call);
                    if (call->arg_size() <= self || !vectorMethod(*call, method) ||
                        !dominators.dominates(&instruction, loop.getHeader()->getTerminator()) ||
                        result)
                        return std::nullopt;
                    const std::optional<ContainerPlace> place =
                        framePlaceOf(call->getArgOperand(self), call->getModule()->getDataLayout());
                    if (!place)
                        return std::nullopt;
                    result =
                        RangeEnd{&instruction, call, object(call->getArgOperand(self)), *place};
                }
            if (!result || !result->container)
                return std::nullopt;
            return result;
        }

        const llvm::CallBase* joinedDereference(const JoinSite& join)
        {
            const llvm::Value* value = &join.handle();
            llvm::SmallPtrSet<const llvm::Value*, 8> seen;
            while (seen.insert(value).second)
            {
                if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(value))
                {
                    const auto* store = uniqueStore(load->getPointerOperand());
                    value = store ? store->getValueOperand() : load->getPointerOperand();
                }
                else
                    return llvm::dyn_cast<llvm::CallBase>(value);
            }
            return nullptr;
        }

        /// The block holding `loop`'s test: its header, or, when the header ends in an invoked
        /// comparison, as with an iterator whose comparison may throw, the block the comparison
        /// returns to, entered from the header alone. A comparison that throws leaves the loop
        /// without the test's exit.
        const llvm::BasicBlock* loopTest(const llvm::Loop& loop)
        {
            const llvm::BasicBlock* header = loop.getHeader();
            if (llvm::isa<llvm::BranchInst>(header->getTerminator()))
                return header;
            const auto* invoke = llvm::dyn_cast<llvm::InvokeInst>(header->getTerminator());
            const llvm::BasicBlock* test = invoke != nullptr ? invoke->getNormalDest() : nullptr;
            if (test == nullptr || !loop.contains(test) || test->getSinglePredecessor() != header ||
                !llvm::isa<llvm::BranchInst>(test->getTerminator()))
                return nullptr;
            return test;
        }

        /// The iterator a loop advances to join each element, and the value it is compared with to
        /// stop: both as objects the loop reads.
        struct TraversedRange
        {
            const llvm::Value* iterator = nullptr;
            const llvm::Value* end = nullptr;
        };

        /// What a call handed the iterator a range walk advances, or the end it stops at, as its
        /// argument `index` does to it: a comparison reads either, the iterator's own `*` and `->`
        /// read it and its `++` steps it, and a member returning an iterator in place builds it.
        /// Anything else may move it.
        enum class RangeStep
        {
            Read,
            Step,
            Build,
            Unknown,
        };

        RangeStep rangeStep(const llvm::CallBase& call, unsigned index, bool walked)
        {
            if (iteratorMethod(call, "==") || iteratorMethod(call, "!="))
                return RangeStep::Read;
            if (index == 0 && thisIndex(call) == 1)
                return RangeStep::Build;
            if (walked && index == 0 && dereferencesIterator(call))
                return RangeStep::Read;
            if (walked && index == 0 && iteratorMethod(call, "++"))
                return RangeStep::Step;
            return RangeStep::Unknown;
        }

        /// How `loop` walks a range to join each element: an iterator advanced by one `++` a
        /// round, serving only the join, through `*` or `->`, and the loop's test, which leaves the
        /// loop once the iterator equals the end. Nothing else is handed the iterator or the end.
        std::optional<TraversedRange> traversedRange(const JoinSite& join, const llvm::Loop& loop,
                                                     const llvm::DominatorTree& dominators)
        {
            const auto* dereference = joinedDereference(join);
            if (!dereference || dereference->arg_size() != 1 || !dereferencesIterator(*dereference))
                return std::nullopt;
            const llvm::Value* iterator = object(dereference->getArgOperand(0));
            const llvm::BasicBlock* test = loopTest(loop);
            const auto* branch =
                test != nullptr ? llvm::dyn_cast<llvm::BranchInst>(test->getTerminator()) : nullptr;
            if (!iterator || !branch || !branch->isConditional() ||
                !loop.contains(branch->getSuccessor(0)) || loop.contains(branch->getSuccessor(1)))
                return std::nullopt;
            const llvm::Value* condition = branch->getCondition();
            bool inverted = false;
            if (const auto* negate = llvm::dyn_cast<llvm::BinaryOperator>(condition))
                if (negate->getOpcode() == llvm::Instruction::Xor &&
                    llvm::isa<llvm::ConstantInt>(negate->getOperand(1)) &&
                    llvm::cast<llvm::ConstantInt>(negate->getOperand(1))->isOne())
                {
                    inverted = true;
                    condition = negate->getOperand(0);
                }
            const auto* compare = llvm::dyn_cast<llvm::CallBase>(condition);
            if (!compare || compare->arg_size() != 2 ||
                !iteratorMethod(*compare, inverted ? "==" : "!=") ||
                object(compare->getArgOperand(0)) != iterator)
                return std::nullopt;
            // Every call handed the iterator or the end, through any of its arguments, must be one
            // of the walk's own steps: one moving either otherwise could skip elements.
            const llvm::Value* end = object(compare->getArgOperand(1));
            if (end == nullptr)
                return std::nullopt;
            unsigned increments = 0;
            for (const auto& block : *loop.getHeader()->getParent())
                for (const auto& instruction : block)
                {
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    if (call == nullptr)
                        continue;
                    for (unsigned index = 0; index < call->arg_size(); ++index)
                    {
                        const llvm::Value* used = object(call->getArgOperand(index));
                        if (used != iterator && used != end)
                            continue;
                        const RangeStep step = rangeStep(*call, index, used == iterator);
                        if (step == RangeStep::Unknown)
                            return std::nullopt;
                        if (step != RangeStep::Step)
                            continue;
                        if (!loop.contains(call) ||
                            !dominators.dominates(call, loop.getLoopLatch()->getTerminator()))
                            return std::nullopt;
                        ++increments;
                    }
                }
            if (increments != 1)
                return std::nullopt;
            return TraversedRange{.iterator = iterator, .end = compare->getArgOperand(1)};
        }

        /// The members whose iterators bound a sequence's whole range, one way or the other.
        struct WholeRange
        {
            std::string_view first;
            std::string_view last;
        };
        constexpr WholeRange kWholeRanges[] = {{.first = "begin", .last = "end"},
                                               {.first = "rbegin", .last = "rend"}};

        /// The two ends of the vector range `loop` reads to join each element, when it traverses
        /// the whole range: an iterator from `begin()` to `end()`, or from `rbegin()` to `rend()`,
        /// both read before the first round, walked as `traversedRange` checks it.
        std::optional<std::pair<RangeEnd, RangeEnd>>
        wholeRangeJoin(const JoinSite& join, const llvm::Loop& loop,
                       const llvm::DominatorTree& dominators)
        {
            const std::optional<TraversedRange> range = traversedRange(join, loop, dominators);
            if (!range)
                return std::nullopt;
            for (const WholeRange& whole : kWholeRanges)
            {
                const std::optional<RangeEnd> begin =
                    vectorRangeEnd(range->iterator, loop, whole.first, dominators);
                const std::optional<RangeEnd> end =
                    vectorRangeEnd(range->end, loop, whole.last, dominators);
                if (begin && end && end->place == begin->place)
                    return std::pair{*begin, *end};
            }
            return std::nullopt;
        }

        /// Whether `access` reads the element of the vector at `container` at the index `count`
        /// runs over.
        bool accessesInductionElement(const llvm::CallBase& access, const ContainerPlace& container,
                                      const CountedLoop& count)
        {
            if (access.arg_size() != 2 || !vectorMethod(access, "operator[]") ||
                framePlaceOf(access.getArgOperand(0), access.getModule()->getDataLayout()) !=
                    container)
                return false;
            const auto* index =
                llvm::dyn_cast<llvm::LoadInst>(stripIntegerCasts(access.getArgOperand(1)));
            return index && index->getPointerOperand() == count.induction;
        }

        bool vectorJoinRange(const llvm::CallBase& create, const JoinSite& join,
                             const llvm::Loop& first, const llvm::Loop& second,
                             const CountedLoop& count, const llvm::DominatorTree& dominators)
        {
            const auto* access = llvm::dyn_cast<llvm::CallBase>(create.getArgOperand(0));
            const auto* zero = llvm::dyn_cast<llvm::ConstantInt>(count.begin);
            if (!access || access->arg_empty() || !zero || !zero->isZero())
                return false;
            const llvm::Value* container = object(access->getArgOperand(0));
            const auto* local = llvm::dyn_cast_or_null<llvm::AllocaInst>(container);
            if (local == nullptr ||
                !accessesInductionElement(*access, ContainerPlace{.object = local}, count))
                return false;
            const auto range = wholeRangeJoin(join, second, dominators);
            if (!range || range->first.container != container)
                return false;
            bool constructed = false;
            for (const auto& block : *create.getFunction())
                for (const auto& instruction : block)
                {
                    if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction))
                    {
                        const auto* target =
                            llvm::dyn_cast<llvm::CallBase>(store->getPointerOperand());
                        if (target && target->arg_size() > 0 &&
                            object(target->getArgOperand(0)) == container &&
                            !dominators.dominates(store, &create))
                            return false;
                    }
                    if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction))
                    {
                        if (call->arg_empty())
                            continue;
                        for (unsigned index = 1; index < call->arg_size(); ++index)
                            if (object(call->getArgOperand(index)) == container)
                                return false;
                        if (object(call->getArgOperand(0)) != container)
                            continue;
                        if (vectorMethod(*call, kConstructor) && call->arg_size() >= 2 &&
                            invariantValue(call->getArgOperand(1)) == count.end &&
                            dominators.dominates(call, first.getHeader()->getTerminator()))
                            constructed = true;
                        else if (vectorMethod(*call, kDestructor))
                        {
                            if (dominators.dominates(call, join.call))
                                return false;
                        }
                        else if (!vectorMethod(*call, "operator[]") &&
                                 !vectorMethod(*call, "begin") && !vectorMethod(*call, "end"))
                            return false;
                    }
                }
            return constructed;
        }

        /// Whether `store` writes back into `slot` the value read from it plus one.
        bool raisesByOne(const llvm::StoreInst& store, const llvm::Value& slot)
        {
            const auto* add = llvm::dyn_cast<llvm::BinaryOperator>(store.getValueOperand());
            if (add == nullptr || add->getOpcode() != llvm::Instruction::Add ||
                store.getPointerOperand() != &slot)
                return false;
            const auto* old = llvm::dyn_cast<llvm::LoadInst>(add->getOperand(0));
            const auto* step = llvm::dyn_cast<llvm::ConstantInt>(add->getOperand(1));
            return old != nullptr && old->getPointerOperand() == &slot && step != nullptr &&
                   step->isOne();
        }

        std::optional<CountedLoop> countedLoop(const llvm::Loop& loop,
                                               const llvm::DominatorTree& dominators)
        {
            const auto* branch =
                llvm::dyn_cast<llvm::BranchInst>(loop.getHeader()->getTerminator());
            const auto* latch = loop.getLoopLatch();
            if (branch == nullptr || !branch->isConditional() || latch == nullptr ||
                !loop.contains(branch->getSuccessor(0)) || loop.contains(branch->getSuccessor(1)))
                return std::nullopt;
            const auto* compare = llvm::dyn_cast<llvm::ICmpInst>(branch->getCondition());
            if (compare == nullptr || (compare->getPredicate() != llvm::CmpInst::ICMP_SLT &&
                                       compare->getPredicate() != llvm::CmpInst::ICMP_ULT))
                return std::nullopt;
            const auto* counter = llvm::dyn_cast<llvm::LoadInst>(compare->getOperand(0));
            if (counter == nullptr || !llvm::isa<llvm::AllocaInst>(counter->getPointerOperand()))
                return std::nullopt;
            const llvm::Value* slot = counter->getPointerOperand();
            const llvm::StoreInst* initial = nullptr;
            const llvm::StoreInst* increment = nullptr;
            for (const llvm::User* user : slot->users())
            {
                if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                {
                    if (store->getPointerOperand() != slot)
                        return std::nullopt;
                    auto*& target = loop.contains(store) ? increment : initial;
                    if (target != nullptr)
                        return std::nullopt;
                    target = store;
                }
                else if (!llvm::isa<llvm::LoadInst>(user) &&
                         !llvm::isa<llvm::DbgInfoIntrinsic>(user))
                    return std::nullopt;
            }
            if (initial == nullptr || increment == nullptr ||
                !dominators.dominates(initial, loop.getHeader()->getTerminator()) ||
                !dominators.dominates(increment, latch->getTerminator()) ||
                !raisesByOne(*increment, *slot))
                return std::nullopt;
            const llvm::Value* begin = invariantValue(initial->getValueOperand());
            const llvm::Value* end = invariantValue(compare->getOperand(1));
            // Reject mutable bounds, including memory changed indirectly inside either loop. A
            // local written more than once passes: only a count whose writes all precede the loop
            // can match it (`countedSlots`).
            const auto* read = llvm::dyn_cast_or_null<llvm::LoadInst>(end);
            if (begin == nullptr || end == nullptr ||
                (read != nullptr && !llvm::isa<llvm::AllocaInst>(read->getPointerOperand())))
                return std::nullopt;
            return CountedLoop{slot, begin, end, compare->getPredicate(), increment};
        }

        const llvm::Value* handleAddress(const llvm::Value& handle, bool byValue)
        {
            const llvm::Value* value = &handle;
            if (byValue)
            {
                const auto* load = llvm::dyn_cast<llvm::LoadInst>(value);
                if (load == nullptr)
                    return nullptr;
                value = load->getPointerOperand();
            }
            return value->stripPointerCasts();
        }

        /// A handle address as `object + offset + scale * index`, `index` being the one value
        /// that varies, null when none does.
        struct SlotAddress
        {
            const llvm::Value* object = nullptr;
            std::int64_t offset = 0;
            const llvm::Value* index = nullptr;
            std::int64_t scale = 0;
        };

        /// Reads `pointer` through its chain of element addresses; the index of any of them
        /// becomes a byte offset, so two paths to one element read alike.
        std::optional<SlotAddress> slotAddress(const llvm::Value* pointer,
                                               const llvm::DataLayout& layout)
        {
            SlotAddress address;
            pointer = pointer->stripPointerCasts();
            while (const auto* element = llvm::dyn_cast<llvm::GEPOperator>(pointer))
            {
                const unsigned width = layout.getIndexSizeInBits(element->getPointerAddressSpace());
                llvm::SmallMapVector<llvm::Value*, llvm::APInt, 4> variables;
                llvm::APInt constant(width, 0);
                if (width > 64 || !element->collectOffset(layout, width, variables, constant) ||
                    variables.size() > (address.index == nullptr ? 1U : 0U))
                    return std::nullopt;
                if (!variables.empty())
                {
                    address.index = variables.front().first;
                    address.scale = variables.front().second.getSExtValue();
                }
                const auto offset = llvm::checkedAdd(address.offset, constant.getSExtValue());
                if (!offset)
                    return std::nullopt;
                address.offset = *offset;
                pointer = element->getPointerOperand()->stripPointerCasts();
            }
            address.object = pointer;
            return address;
        }

        SlotBound slotBound(const llvm::Value* value)
        {
            // A negative constant is left to identity: signed and unsigned loops read it apart.
            if (const auto* constant = llvm::dyn_cast<llvm::ConstantInt>(value);
                constant != nullptr && !constant->isNegative() &&
                constant->getValue().getActiveBits() < 64)
                return {.index = constant->getSExtValue()};
            return {.value = value};
        }

        /// The value a local counting rounds ends with: set once to a constant before a counted
        /// loop of constant bounds, and raised by one exactly once in each of that loop's rounds,
        /// which no early exit cuts short. Nothing else writes it, so past the loop it holds its
        /// first value plus the number of rounds.
        std::optional<std::int64_t> countAfterRounds(const llvm::AllocaInst& local,
                                                     const llvm::LoopInfo& loops,
                                                     const llvm::DominatorTree& dominators)
        {
            const llvm::StoreInst* initial = nullptr;
            const llvm::StoreInst* raise = nullptr;
            for (const llvm::User* user : local.users())
            {
                const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                if (store == nullptr)
                {
                    if (!llvm::isa<llvm::LoadInst>(user) &&
                        !llvm::isa<llvm::DbgInfoIntrinsic>(user))
                        return std::nullopt;
                    continue;
                }
                if (store->getPointerOperand() != &local)
                    return std::nullopt;
                auto*& target = loops.getLoopFor(store->getParent()) == nullptr ? initial : raise;
                if (target != nullptr)
                    return std::nullopt;
                target = store;
            }
            if (initial == nullptr || raise == nullptr || !raisesByOne(*raise, local))
                return std::nullopt;
            const llvm::Loop* loop = loops.getLoopFor(raise->getParent());
            const std::optional<CountedLoop> rounds = countedLoop(*loop, dominators);
            const SlotBound first = slotBound(initial->getValueOperand());
            if (loop->getParentLoop() != nullptr || !rounds || !noEarlyNormalExit(*loop) ||
                !dominators.dominates(initial, loop->getHeader()) ||
                !dominators.dominates(raise, loop->getLoopLatch()->getTerminator()) || !first.index)
                return std::nullopt;
            const SlotBound begin = slotBound(rounds->begin);
            const SlotBound end = slotBound(rounds->end);
            if (!begin.index || !end.index)
                return std::nullopt;
            return llvm::checkedAdd(*first.index,
                                    std::max<std::int64_t>(*end.index - *begin.index, 0));
        }

        /// A bound read from a local written more than once: the value a count of that local ends
        /// with. It is known when the local counts rounds, and names the local otherwise.
        SlotBound countBound(const llvm::AllocaInst& local, const llvm::LoopInfo& loops,
                             const llvm::DominatorTree& dominators)
        {
            if (const std::optional<std::int64_t> final =
                    countAfterRounds(local, loops, dominators))
                return {.index = *final};
            return {.value = &local};
        }

        /// The slots `pointer` names over the rounds of a counted loop: its only varying index
        /// must be the counter, read in the round before the counter is raised. Read after,
        /// it names the next round's slot, one past the range.
        std::optional<SlotRange> countedSlots(const llvm::Value* pointer, const CountedLoop& count,
                                              const llvm::LoopInfo& loops,
                                              const llvm::DominatorTree& dominators,
                                              const llvm::DataLayout& layout)
        {
            const std::optional<SlotAddress> address =
                pointer != nullptr ? slotAddress(pointer, layout) : std::nullopt;
            if (!address || address->index == nullptr || address->scale <= 0)
                return std::nullopt;
            const auto* read = llvm::dyn_cast<llvm::LoadInst>(stripIntegerCasts(address->index));
            if (read == nullptr || read->getPointerOperand() != count.induction ||
                !dominators.dominates(read, count.increment))
                return std::nullopt;
            const auto* readEnd = llvm::dyn_cast<llvm::LoadInst>(count.end);
            const auto* local = readEnd != nullptr
                                    ? llvm::dyn_cast<llvm::AllocaInst>(readEnd->getPointerOperand())
                                    : nullptr;
            return SlotRange{.array = address->object,
                             .origin = address->offset,
                             .stride = address->scale,
                             .begin = slotBound(count.begin),
                             .end = local != nullptr ? countBound(*local, loops, dominators)
                                                     : slotBound(count.end),
                             .predicate = count.predicate};
        }

        /// Whether every path from `from` to the end of `loop`'s round passes one of `raises`. A
        /// path leaving the loop elsewhere only unwinds (`noEarlyNormalExit`).
        bool raisedOnEveryPath(const JoinSuccess& from, const llvm::Loop& loop,
                               const llvm::SmallPtrSetImpl<const llvm::Instruction*>& raises)
        {
            // The first block is entered past `from`'s call, or at the successor of its branch.
            const llvm::Instruction* start = from.after;
            const llvm::BasicBlock* first = from.successor;
            if (const auto* invoke = llvm::dyn_cast_or_null<llvm::InvokeInst>(start))
            {
                first = invoke->getNormalDest();
                start = nullptr;
            }
            else if (start != nullptr)
                first = start->getParent();
            std::vector<std::pair<const llvm::BasicBlock*, const llvm::Instruction*>> pending{
                {first, start}};
            llvm::SmallPtrSet<const llvm::BasicBlock*, 16> visited;
            while (!pending.empty())
            {
                const auto [block, after] = pending.back();
                pending.pop_back();
                if (!loop.contains(block) || (after == nullptr && !visited.insert(block).second))
                    continue;
                bool raised = false;
                for (const llvm::Instruction& instruction : *block)
                    raised = raised || ((after == nullptr || after->comesBefore(&instruction)) &&
                                        raises.contains(&instruction));
                if (raised)
                    continue;
                if (block == loop.getLoopLatch())
                    return false;
                for (const llvm::BasicBlock* successor : llvm::successors(block))
                    pending.emplace_back(successor, nullptr);
            }
            return true;
        }

        /// The slots a spawn fills when a local counts the handles stored so far (#157): the spawn
        /// stores at `array[count]`, and the count, set once before the loop and raised by one in
        /// it, is raised past that slot before the next round wherever the spawn succeeded. Each
        /// thread started then keeps its own slot below the count's final value; a failed spawn's
        /// slot is used again. `writer` stores the handle: `create`, or the move that takes it.
        std::optional<SlotRange> slotsUpToCount(const llvm::CallBase& create,
                                                const llvm::CallBase& writer, CallKind kind,
                                                const llvm::Loop& loop, const llvm::LoopInfo& loops,
                                                const llvm::DominatorTree& dominators,
                                                const llvm::DataLayout& layout)
        {
            const std::optional<SlotAddress> address = slotAddress(writer.getArgOperand(0), layout);
            if (!address || address->index == nullptr || address->scale <= 0)
                return std::nullopt;
            const auto* read = llvm::dyn_cast<llvm::LoadInst>(stripIntegerCasts(address->index));
            const auto* count = read != nullptr
                                    ? llvm::dyn_cast<llvm::AllocaInst>(read->getPointerOperand())
                                    : nullptr;
            if (count == nullptr)
                return std::nullopt;
            const llvm::StoreInst* initial = nullptr;
            llvm::SmallPtrSet<const llvm::Instruction*, 4> raises;
            for (const llvm::User* user : count->users())
            {
                const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                if (store == nullptr)
                {
                    if (!llvm::isa<llvm::LoadInst>(user) &&
                        !llvm::isa<llvm::DbgInfoIntrinsic>(user))
                        return std::nullopt;
                }
                else if (store->getPointerOperand() != count || (!loop.contains(store) && initial))
                    return std::nullopt;
                else if (!loop.contains(store))
                    initial = store;
                else if (raisesByOne(*store, *count))
                    raises.insert(store);
                else
                    return std::nullopt;
            }
            const llvm::Value* begin =
                initial != nullptr ? invariantValue(initial->getValueOperand()) : nullptr;
            if (begin == nullptr || llvm::isa<llvm::LoadInst>(begin) || raises.empty() ||
                !dominators.dominates(initial, loop.getHeader()))
                return std::nullopt;

            // The count leaves the slot behind before the handle is stored, or on every path from
            // the spawn's success. `pthread_create` reports success as `pthread_join` does, and a
            // `std::thread` constructor throws as `join` does.
            bool leftBehind = false;
            for (const llvm::Instruction* raise : raises)
                leftBehind = leftBehind || (dominators.dominates(read, raise) &&
                                            dominators.dominates(raise, &writer));
            const std::optional<JoinSuccess> success =
                joinSuccessOf(create, kind == CallKind::StdThreadCtor ? CallKind::StdThreadJoin
                                                                      : CallKind::PThreadJoin);
            if (!leftBehind &&
                !raisedOnEveryPath(success.value_or(JoinSuccess{.after = &create}), loop, raises))
                return std::nullopt;
            return SlotRange{.array = address->object,
                             .origin = address->offset,
                             .stride = address->scale,
                             .begin = slotBound(begin),
                             .end = countBound(*count, loops, dominators)};
        }

        /// The slots `writer` stores the handle of the thread `create` starts into over the run,
        /// when its address names them.
        std::optional<SlotRange> slotsFilled(const llvm::CallBase& create,
                                             const llvm::CallBase& writer, CallKind kind,
                                             const llvm::LoopInfo& loops,
                                             const llvm::DominatorTree& dominators)
        {
            const llvm::Loop* loop = loops.getLoopFor(create.getParent());
            const llvm::DataLayout& layout = create.getModule()->getDataLayout();
            // A creation outside any loop runs at most once, and fills the one slot its constant
            // address names.
            if (loop == nullptr)
            {
                const std::optional<SlotAddress> address =
                    slotAddress(writer.getArgOperand(0), layout);
                if (!address || address->index != nullptr)
                    return std::nullopt;
                return SlotRange{.array = address->object,
                                 .origin = address->offset,
                                 .stride = 0,
                                 .begin = {.index = 0},
                                 .end = {.index = 1}};
            }
            // A spawn loop whose bound may change fills a range no join loop can be matched with.
            if (const std::optional<CountedLoop> count = countedLoop(*loop, dominators);
                count && !llvm::isa<llvm::LoadInst>(count->end))
                if (std::optional<SlotRange> slots =
                        countedSlots(writer.getArgOperand(0), *count, loops, dominators, layout))
                    return slots;
            return slotsUpToCount(create, writer, kind, *loop, loops, dominators, layout);
        }

        /// The value a load reads from a local written once, followed through such locals: the
        /// pointer a range-for keeps in its element reference, or the iteration pointer itself.
        const llvm::Value* throughSingleStoreLocals(const llvm::Value* value)
        {
            llvm::SmallPtrSet<const llvm::Value*, 8> seen;
            while (seen.insert(value).second)
            {
                const auto* load = llvm::dyn_cast<llvm::LoadInst>(value);
                if (load == nullptr || !llvm::isa<llvm::AllocaInst>(load->getPointerOperand()))
                    return value;
                const llvm::StoreInst* store = uniqueStore(load->getPointerOperand());
                if (store == nullptr)
                    return value;
                value = store->getValueOperand();
            }
            return value;
        }

        /// `slotAddress` of `pointer`, its object followed through locals written once: a
        /// range-for keeps the array's address in such a local before taking its elements.
        std::optional<SlotAddress> slotAddressThroughLocals(const llvm::Value* pointer,
                                                            const llvm::DataLayout& layout)
        {
            std::optional<SlotAddress> address =
                slotAddress(throughSingleStoreLocals(pointer), layout);
            for (unsigned step = 0; address && step < 4; ++step)
            {
                const llvm::Value* object = throughSingleStoreLocals(address->object);
                if (object == address->object)
                    return address;
                const std::optional<SlotAddress> inner = slotAddress(object, layout);
                const auto offset =
                    inner ? llvm::checkedAdd(inner->offset, address->offset) : std::nullopt;
                if (!inner || !offset || (inner->index != nullptr && address->index != nullptr))
                    return std::nullopt;
                address = SlotAddress{.object = inner->object,
                                      .offset = *offset,
                                      .index = address->index ? address->index : inner->index,
                                      .scale = address->index ? address->scale : inner->scale};
            }
            return address;
        }

        /// The slots a loop visits by moving a pointer over a handle array, as a range-for over an
        /// array does: `p != end`, `p` a local set once before the loop to an element of the
        /// array and moved by one element at the end of every round, `end` an element of the same
        /// array past it. `element` must be the pointer the round reads, before it moves.
        std::optional<SlotRange> pointerSlots(const llvm::Value* element, const llvm::Loop& loop,
                                              const llvm::DominatorTree& dominators,
                                              const llvm::DataLayout& layout)
        {
            const auto* branch =
                llvm::dyn_cast<llvm::BranchInst>(loop.getHeader()->getTerminator());
            const auto* latch = loop.getLoopLatch();
            if (branch == nullptr || !branch->isConditional() || latch == nullptr ||
                !loop.contains(branch->getSuccessor(0)) || loop.contains(branch->getSuccessor(1)))
                return std::nullopt;
            const auto* compare = llvm::dyn_cast<llvm::ICmpInst>(branch->getCondition());
            if (compare == nullptr || compare->getPredicate() != llvm::CmpInst::ICMP_NE)
                return std::nullopt;
            const auto* current = llvm::dyn_cast<llvm::LoadInst>(compare->getOperand(0));
            if (current == nullptr || !llvm::isa<llvm::AllocaInst>(current->getPointerOperand()))
                return std::nullopt;
            const llvm::Value* slot = current->getPointerOperand();
            const llvm::StoreInst* initial = nullptr;
            const llvm::StoreInst* advance = nullptr;
            for (const llvm::User* user : slot->users())
            {
                const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                if (store == nullptr)
                {
                    if (!llvm::isa<llvm::LoadInst>(user) &&
                        !llvm::isa<llvm::DbgInfoIntrinsic>(user))
                        return std::nullopt;
                    continue;
                }
                if (store->getPointerOperand() != slot)
                    return std::nullopt;
                auto*& target = loop.contains(store) ? advance : initial;
                if (target != nullptr)
                    return std::nullopt;
                target = store;
            }
            // The advance need not run every round: every round joins the cursor's element, and
            // the loop ends only once the cursor has moved over every element in turn.
            if (initial == nullptr || advance == nullptr ||
                !dominators.dominates(initial, loop.getHeader()->getTerminator()))
                return std::nullopt;
            // One element further each round.
            const auto* step = llvm::dyn_cast<llvm::GetElementPtrInst>(advance->getValueOperand());
            const auto* moved = step != nullptr
                                    ? llvm::dyn_cast<llvm::LoadInst>(step->getPointerOperand())
                                    : nullptr;
            const auto* one = step != nullptr && step->getNumIndices() == 1
                                  ? llvm::dyn_cast<llvm::ConstantInt>(step->getOperand(1))
                                  : nullptr;
            if (moved == nullptr || moved->getPointerOperand() != slot || one == nullptr ||
                !one->isOne())
                return std::nullopt;
            const std::int64_t stride =
                static_cast<std::int64_t>(layout.getTypeAllocSize(step->getSourceElementType()));
            const std::optional<SlotAddress> first =
                slotAddressThroughLocals(initial->getValueOperand(), layout);
            const std::optional<SlotAddress> last =
                slotAddressThroughLocals(compare->getOperand(1), layout);
            if (stride <= 0 || !first || !last || first->index != nullptr ||
                last->index != nullptr || first->object != last->object)
                return std::nullopt;
            const auto span = llvm::checkedSub(last->offset, first->offset);
            if (!span || *span < 0 || *span % stride != 0)
                return std::nullopt;
            // The round must read the element before the pointer moves.
            const auto* read = llvm::dyn_cast<llvm::LoadInst>(throughSingleStoreLocals(element));
            if (read == nullptr || read->getPointerOperand() != slot ||
                !dominators.dominates(read, advance))
                return std::nullopt;
            return SlotRange{.array = first->object,
                             .origin = first->offset,
                             .stride = stride,
                             .begin = {.index = 0},
                             .end = {.index = *span / stride}};
        }

        std::optional<ThreadCompletion>
        loopCompletion(const llvm::CallBase& create, const llvm::CallBase& writer,
                       const JoinSite& join, const SpawnFills& fills, const llvm::LoopInfo& loops,
                       const llvm::DominatorTree& dominators,
                       const ConcurrencySymbolClassifier& classifier, const MemberJoins& members,
                       LlvmFunctionAnalysisProvider& analyses)
        {
            const llvm::Loop* first = loops.getLoopFor(create.getParent());
            const llvm::Loop* second = loops.getLoopFor(join.call->getParent());
            const auto filled = fills.find(&writer);
            // A creation outside any loop fills one slot. That it comes before the join loop is
            // `completionCoversReturns`'s to check: every path from it must leave that loop.
            const bool once = first == nullptr && filled != fills.end() &&
                              filled->second.stride == 0 && second != nullptr;
            if ((first == nullptr && !once) || second == nullptr || first == second ||
                (first != nullptr && first->getLoopLatch() == nullptr) ||
                second->getLoopLatch() == nullptr ||
                (first != nullptr &&
                 !dominators.dominates(&create, first->getLoopLatch()->getTerminator())) ||
                !dominators.dominates(join.call, second->getLoopLatch()->getTerminator()) ||
                (first != nullptr && !noEarlyNormalExit(*first)) || !noEarlyNormalExit(*second))
                return std::nullopt;
            const auto a = first != nullptr ? countedLoop(*first, dominators) : std::nullopt;
            const auto b = countedLoop(*second, dominators);
            // The join loop joins every thread the spawn started when it visits every slot the
            // spawn filled, and no other spawn stores over them in between.
            const llvm::DataLayout& layout = create.getModule()->getDataLayout();
            const llvm::Value* joined = handleAddress(join.handle(), join.byValue);
            std::optional<SlotRange> visited =
                b && joined ? countedSlots(joined, *b, loops, dominators, layout) : std::nullopt;
            if (!visited && joined)
                visited = pointerSlots(joined, *second, dominators, layout);
            const bool indexed = filled != fills.end() && visited &&
                                 covers(*visited, filled->second) &&
                                 arrayStorageUnchanged(writer, join, &fills, dominators, classifier,
                                                       members, analyses);
            if (!indexed && !(a && vectorJoinRange(create, join, *first, *second, *a, dominators)))
                return std::nullopt;
            const auto* firstBranch =
                first != nullptr
                    ? llvm::dyn_cast<llvm::BranchInst>(first->getHeader()->getTerminator())
                    : nullptr;
            const auto* secondBranch =
                llvm::dyn_cast<llvm::BranchInst>(second->getHeader()->getTerminator());
            const llvm::BasicBlock* firstExit =
                firstBranch ? firstBranch->getSuccessor(1) : nullptr;
            const llvm::BasicBlock* secondExit =
                secondBranch ? secondBranch->getSuccessor(1) : nullptr;
            if (secondExit == nullptr ||
                (!once &&
                 (firstExit == nullptr || !dominators.dominates(firstExit, second->getHeader()))))
                return std::nullopt;
            const llvm::Instruction& barrier = *secondExit->getFirstNonPHIOrDbgOrLifetime();
            if (!completionCoversReturns(create, barrier))
                return std::nullopt;
            // Every round makes its join; all the threads have ended past the loop only when each
            // round goes on past its join's success.
            ThreadCompletion completion;
            if (join.success.has_value() &&
                join.success->covers(*second->getLoopLatch()->getTerminator(), dominators))
            {
                completion.ended =
                    JoinSuccess{.branch = second->getHeader(), .successor = secondExit};
                // Both slots read at their loop's counter: the thread a round joins is the one
                // the spawn loop's round of the same counter value started. A join loop with a
                // counter tests it, so its slots were read at that counter (`countedSlots`).
                if (indexed && a && b &&
                    countedSlots(writer.getArgOperand(0), *a, loops, dominators, layout))
                    completion.roundJoin = RoundJoin{.loop = second, .success = *join.success};
            }
            return completion;
        }

        /// Whether every path from `start` to `target` goes past `through` first. Along an invoke's
        /// unwind edge, `through` has not gone past: the call did not complete.
        bool passesThrough(const llvm::Instruction& start, const llvm::Instruction& through,
                           const llvm::Instruction& target)
        {
            // A block to walk, and the instruction past which to walk it: none for a whole block.
            std::vector<std::pair<const llvm::BasicBlock*, const llvm::Instruction*>> pending{
                {start.getParent(), &start}};
            llvm::SmallPtrSet<const llvm::BasicBlock*, 32> visited;
            while (!pending.empty())
            {
                const auto [block, from] = pending.back();
                pending.pop_back();
                if (from == nullptr && !visited.insert(block).second)
                    continue;
                auto ahead = [&](const llvm::Instruction& instruction)
                {
                    return instruction.getParent() == block &&
                           (from == nullptr || from->comesBefore(&instruction));
                };
                const bool reachesThrough = ahead(through);
                if (ahead(target) && (!reachesThrough || target.comesBefore(&through)))
                    return false;
                if (reachesThrough)
                {
                    if (const auto* invoke = llvm::dyn_cast<llvm::InvokeInst>(&through))
                        pending.emplace_back(invoke->getUnwindDest(), nullptr);
                    continue;
                }
                for (const auto* successor : llvm::successors(block))
                    pending.emplace_back(successor, nullptr);
            }
            return true;
        }

        /// A user of a value, or of one of its copies, with the copy it uses.
        struct CopyUse
        {
            const llvm::User* user = nullptr;
            const llvm::Value* copy = nullptr;
        };

        /// The users of `value` and of its copies: the loads of the locals it is stored in, locals
        /// that store alone writes and nothing but loads reads. A store anywhere else is a use,
        /// where the value leaves this function's hands.
        std::vector<CopyUse> usersThroughLocals(const llvm::Value& value)
        {
            std::vector<CopyUse> uses;
            std::vector<const llvm::Value*> copies{&value};
            llvm::SmallPtrSet<const llvm::Value*, 16> seen;
            while (!copies.empty())
            {
                const llvm::Value* copy = copies.back();
                copies.pop_back();
                if (!seen.insert(copy).second)
                    continue;
                for (const llvm::User* user : copy->users())
                {
                    const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                    if (store == nullptr)
                    {
                        uses.push_back(CopyUse{user, copy});
                        continue;
                    }
                    const llvm::Value* slot = store->getPointerOperand();
                    if (store->getValueOperand() != copy || !llvm::isa<llvm::AllocaInst>(slot) ||
                        uniqueStore(slot) != store)
                    {
                        uses.push_back(CopyUse{user, copy});
                        continue;
                    }
                    for (const llvm::User* reader : slot->users())
                        if (llvm::isa<llvm::LoadInst>(reader))
                            copies.push_back(reader);
                }
            }
            return uses;
        }

        /// How many calls deep the code an object is handed to is read.
        constexpr unsigned kMaxCalleeDepth = 4;

        /// Whether `function` is a member of one of the sequences: what it does to its sequence is
        /// known by its name, never read from its body.
        bool memberOfSequence(const llvm::Function& function)
        {
            return sequenceOf(function).has_value();
        }

        /// The uses a vector may have: as `this` of a member of `std::vector` that `methods`
        /// names, or of one of `reads`.
        struct VectorUses
        {
            llvm::ArrayRef<std::string_view> methods;
            llvm::ArrayRef<const llvm::Instruction*> reads;

            bool operator()(const CopyUse& use) const
            {
                const auto* call = llvm::dyn_cast<llvm::CallBase>(use.user);
                if (call == nullptr)
                    return false;
                if (llvm::isa<llvm::IntrinsicInst>(call))
                    return true;
                for (unsigned index = 0; index < call->arg_size(); ++index)
                    if (index != thisIndex(*call) && call->getArgOperand(index) == use.copy)
                        return false;
                for (const std::string_view method : methods)
                    if (vectorMethod(*call, method))
                        return true;
                return llvm::is_contained(reads, call);
            }
        };

        constexpr std::string_view kBuildingMethods[] = {kConstructor, kDestructor};
        constexpr std::string_view kAppendingMethods[] = {kConstructor, "reserve", "push_back",
                                                          "emplace_back", kDestructor};

        bool never(const llvm::Instruction&)
        {
            return false;
        }

        /// Whether the vector at `container` is only built and destroyed by the code a pointer
        /// `pointer` to its object reaches, `pointer` lying at `offset` in that object: another
        /// member's own uses are free, and a constructor, destructor or other function the
        /// object is handed to is read for what it does to the vector in turn. At the vector
        /// itself, `atVector` judges each use. Anything else may reach it, and refuses.
        bool usesOnlyAsAllowed(const llvm::Value& pointer, std::int64_t offset,
                               const ContainerPlace& container, const llvm::DataLayout& layout,
                               llvm::function_ref<bool(const CopyUse&)> atVector,
                               llvm::function_ref<bool(const llvm::Instruction&)> later,
                               unsigned depth)
        {
            for (const CopyUse& use : usersThroughLocals(pointer))
            {
                const auto* instruction = llvm::dyn_cast<llvm::Instruction>(use.user);
                if (instruction != nullptr && later(*instruction))
                    continue;
                if (const auto* gep = llvm::dyn_cast<llvm::GEPOperator>(use.user);
                    gep != nullptr && gep->getPointerOperand() == use.copy)
                {
                    llvm::APInt step(layout.getIndexTypeSizeInBits(gep->getType()), 0);
                    if (!gep->accumulateConstantOffset(layout, step))
                        return false;
                    const std::int64_t start = offset + step.getSExtValue();
                    const llvm::Type* member = gep->getResultElementType();
                    // A member that does not hold the vector's first byte does not hold it.
                    if (member->isSized() &&
                        (container.offset < start ||
                         container.offset >=
                             start + static_cast<std::int64_t>(
                                         layout.getTypeAllocSize(const_cast<llvm::Type*>(member))
                                             .getFixedValue())))
                        continue;
                    if (!usesOnlyAsAllowed(*gep, start, container, layout, atVector, later, depth))
                        return false;
                    continue;
                }
                // Handing the object back to the caller, which reads the call's result in turn.
                if (llvm::isa<llvm::ReturnInst>(use.user))
                    continue;
                // At the vector's own address, a call to one of its members uses the vector; any
                // other function may be handed the object holding it, and is read below.
                const auto* call = llvm::dyn_cast<llvm::CallBase>(use.user);
                const llvm::Function* callee =
                    call != nullptr ? call->getCalledFunction() : nullptr;
                if (offset == container.offset &&
                    (callee == nullptr || callee->isDeclaration() ||
                     llvm::isa<llvm::IntrinsicInst>(call) || memberOfSequence(*callee)))
                {
                    if (!atVector(use))
                        return false;
                    continue;
                }
                // Marking the object's lifetime or its debug location leaves it unchanged.
                if (const auto* intrinsic = llvm::dyn_cast_or_null<llvm::IntrinsicInst>(call);
                    intrinsic != nullptr && (intrinsic->isLifetimeStartOrEnd() ||
                                             llvm::isa<llvm::DbgInfoIntrinsic>(intrinsic)))
                    continue;
                if (callee == nullptr || callee->isDeclaration() || depth == 0)
                    return false;
                for (unsigned index = 0; index < call->arg_size(); ++index)
                {
                    if (call->getArgOperand(index) != use.copy)
                        continue;
                    if (index >= callee->arg_size() ||
                        !usesOnlyAsAllowed(*callee->getArg(index), offset, container, layout,
                                           VectorUses{.methods = kBuildingMethods}, never,
                                           depth - 1))
                        return false;
                }
                // The callee may hand the object back, as a constructor returning `this` does.
                if (call->getType()->isPointerTy() &&
                    !usesOnlyAsAllowed(*call, offset, container, layout, atVector, later, depth))
                    return false;
            }
            return true;
        }

        /// Whether the vector of `container` is only built, reserved, appended to and destroyed,
        /// and read by `reads` alone: nothing may take a thread out of it, nor join, detach or
        /// move one. It is used as `this` only. Code its object is handed to may only build or
        /// destroy it. Any use `later` accepts is left free: it can only run once every thread
        /// the proof covers has been joined.
        bool onlyAppendedAndReadBy(const ContainerPlace& container,
                                   llvm::ArrayRef<const llvm::Instruction*> reads,
                                   llvm::function_ref<bool(const llvm::Instruction&)> later,
                                   const llvm::DataLayout& layout)
        {
            return usesOnlyAsAllowed(*container.object, 0, container, layout,
                                     VectorUses{.methods = kAppendingMethods, .reads = reads},
                                     later, kMaxCalleeDepth);
        }

        /// Whether the element `element` reads serves `uses` alone, through the locals it is kept
        /// in: nothing else takes its thread.
        bool servesOnly(const llvm::Value& element, llvm::ArrayRef<const llvm::Instruction*> uses)
        {
            for (const CopyUse& use : usersThroughLocals(element))
            {
                if (!llvm::is_contained(uses, use.user))
                    return false;
            }
            return true;
        }

        /// How a loop reads the vector whose elements it joins: the vector, the loop's calls
        /// reading it, and the last of them before the first round, by which every thread to be
        /// joined must be in the vector.
        struct VectorTraversal
        {
            ContainerPlace container;
            std::vector<const llvm::Instruction*> reads;
            const llvm::Instruction* lastRead = nullptr;
            /// For an index below a constant rather than the vector's size, that constant: the
            /// loop reads the whole vector only if it holds that many threads.
            std::optional<std::int64_t> size;
        };

        /// The member a loop emptying a sequence reads an end through, and the one removing it.
        struct PoppedEnd
        {
            std::string_view read;
            std::string_view pop;
        };
        constexpr PoppedEnd kPoppedEnds[] = {{.read = "back", .pop = "pop_back"},
                                             {.read = "front", .pop = "pop_front"}};

        /// Whether `call` is handed the object holding the vector at `container`, through any of
        /// its arguments, but as the sequence a standard sequence's member works on when that
        /// sequence lies at another offset: two sequences of one object are distinct members, and
        /// such a member reaches nothing beyond its own.
        bool handsObjectOf(const llvm::CallBase& call, const ContainerPlace& container)
        {
            const llvm::DataLayout& layout = call.getModule()->getDataLayout();
            const llvm::Function* callee = call.getCalledFunction();
            const bool sequenceMember = callee != nullptr && memberOfSequence(*callee);
            for (unsigned index = 0; index < call.arg_size(); ++index)
            {
                const std::optional<ContainerPlace> place =
                    framePlaceOf(call.getArgOperand(index), layout);
                if (!place || place->object != container.object)
                    continue;
                if (sequenceMember && index == thisIndex(call) && place->offset != container.offset)
                    continue;
                return true;
            }
            return false;
        }

        /// How `loop` empties the vector `join` takes its elements from: its test leaves the loop
        /// once `empty()` is true, and each round joins the element `back()` reads, then removes
        /// it with `pop_back()` past the join's success, or `front()` and `pop_front()`. Nothing
        /// else in the loop is handed the vector. At the test's exit, every thread the vector held
        /// when the loop started was joined before it was removed.
        std::optional<VectorTraversal> poppedUntilEmpty(const JoinSite& join,
                                                        const llvm::Loop& loop,
                                                        const llvm::DominatorTree& dominators)
        {
            const llvm::CallBase* element = joinedDereference(join);
            const llvm::BasicBlock* test = loopTest(loop);
            const llvm::BasicBlock* preheader = loop.getLoopPreheader();
            const auto* branch =
                test != nullptr ? llvm::dyn_cast<llvm::BranchInst>(test->getTerminator()) : nullptr;
            if (element == nullptr || element->arg_size() != 1 || preheader == nullptr ||
                branch == nullptr || !branch->isConditional() ||
                !loop.contains(branch->getSuccessor(0)) || loop.contains(branch->getSuccessor(1)))
                return std::nullopt;
            const llvm::DataLayout& layout = element->getModule()->getDataLayout();
            const std::optional<ContainerPlace> container =
                framePlaceOf(element->getArgOperand(0), layout);
            // The loop goes on while the vector is not empty.
            const auto* negate = llvm::dyn_cast<llvm::BinaryOperator>(branch->getCondition());
            const auto* one = negate != nullptr && negate->getOpcode() == llvm::Instruction::Xor
                                  ? llvm::dyn_cast<llvm::ConstantInt>(negate->getOperand(1))
                                  : nullptr;
            const auto* empty = one != nullptr && one->isOne()
                                    ? llvm::dyn_cast<llvm::CallBase>(negate->getOperand(0))
                                    : nullptr;
            if (!container || empty == nullptr || empty->arg_size() != 1 ||
                !vectorMethod(*empty, "empty") ||
                framePlaceOf(empty->getArgOperand(0), layout) != container)
                return std::nullopt;
            for (const PoppedEnd& end : kPoppedEnds)
            {
                if (!vectorMethod(*element, end.read))
                    continue;
                const llvm::CallBase* pop = nullptr;
                for (const llvm::BasicBlock* block : loop.blocks())
                    for (const llvm::Instruction& instruction : *block)
                    {
                        const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                        if (call == nullptr || call == empty || call == element ||
                            !handsObjectOf(*call, *container))
                            continue;
                        if (pop != nullptr || call->arg_size() != 1 ||
                            !vectorMethod(*call, end.pop) ||
                            framePlaceOf(call->getArgOperand(0), layout) != container)
                            return std::nullopt;
                        pop = call;
                    }
                if (pop == nullptr || !join.success->covers(*pop, dominators) ||
                    !dominators.dominates(pop, loop.getLoopLatch()->getTerminator()))
                    return std::nullopt;
                return VectorTraversal{.container = *container,
                                       .reads = {empty, element, pop},
                                       .lastRead = preheader->getTerminator()};
            }
            return std::nullopt;
        }

        /// How `loop` traverses the whole vector `join` takes its elements from: popping each until
        /// it is empty, as `poppedUntilEmpty` checks it, an iterator from `begin()` to `end()`, as
        /// `wholeRangeJoin` checks it, or an index from 0 below the vector's `size()`, read before
        /// the loop or at each test, one more each round, or below a constant the vector's size must
        /// then be.
        std::optional<VectorTraversal> wholeVectorJoin(const JoinSite& join, const llvm::Loop& loop,
                                                       const llvm::DominatorTree& dominators)
        {
            if (std::optional<VectorTraversal> popped = poppedUntilEmpty(join, loop, dominators))
                return popped;
            if (const auto range = wholeRangeJoin(join, loop, dominators))
                return VectorTraversal{.container = range->first.place,
                                       .reads = {range->first.read, range->second.read},
                                       .lastRead = range->second.store};
            const std::optional<CountedLoop> count = countedLoop(loop, dominators);
            const auto* zero = count ? llvm::dyn_cast<llvm::ConstantInt>(count->begin) : nullptr;
            const auto* size = count ? llvm::dyn_cast<llvm::CallBase>(count->end) : nullptr;
            const llvm::CallBase* element = joinedDereference(join);
            if (const auto* bound = count ? llvm::dyn_cast<llvm::ConstantInt>(count->end) : nullptr)
            {
                const llvm::BasicBlock* preheader = loop.getLoopPreheader();
                const std::optional<ContainerPlace> container =
                    element != nullptr && element->arg_size() == 2
                        ? framePlaceOf(element->getArgOperand(0),
                                       element->getModule()->getDataLayout())
                        : std::nullopt;
                if (!zero || !zero->isZero() || bound->isNegative() || preheader == nullptr ||
                    !container || !accessesInductionElement(*element, *container, *count))
                    return std::nullopt;
                return VectorTraversal{.container = *container,
                                       .reads = {element},
                                       .lastRead = preheader->getTerminator(),
                                       .size = bound->getSExtValue()};
            }
            const std::optional<ContainerPlace> container =
                size && size->arg_size() == 1
                    ? framePlaceOf(size->getArgOperand(0), size->getModule()->getDataLayout())
                    : std::nullopt;
            if (!zero || !zero->isZero() || !container || !vectorMethod(*size, "size") ||
                !element || !accessesInductionElement(*element, *container, *count))
                return std::nullopt;
            return VectorTraversal{
                .container = *container, .reads = {size, element}, .lastRead = size};
        }

        /// A vector a function reaches through a parameter: the one at `offset` in the object its
        /// parameter `index` points to.
        struct ParameterVector
        {
            unsigned index = 0;
            std::int64_t offset = 0;

            friend bool operator==(const ParameterVector&, const ParameterVector&) = default;
        };

        /// Past this many, a function's joins through a pointer-to-member are no longer recorded:
        /// a recursion stepping the pair's offset would otherwise grow them without end.
        constexpr std::size_t kMaxMemberJoins = 8;

        /// An invocation through a pointer-to-member that `call` makes, itself or through the
        /// function it calls: on `object`, its operand `operand`, with the pair in the terms of the
        /// function making `call`.
        struct MemberInvocation
        {
            unsigned operand = 0;
            const llvm::Value* object = nullptr;
            MemberCondition member;
        };

        std::vector<MemberInvocation> memberInvocations(const llvm::CallBase& call,
                                                        const MemberJoins& members)
        {
            std::vector<MemberInvocation> found;
            if (const std::optional<MemberCall> direct = members.held.memberCall(call))
            {
                if (const std::optional<HeldPair> pair = members.held.pairOf(*direct))
                    found.push_back(MemberInvocation{
                        .object = direct->object,
                        .member = MemberCondition{.pair = *pair, .call = *direct}});
                return found;
            }
            const auto summary = members.byFunction.find(call.getCalledFunction());
            if (summary == members.byFunction.end())
                return found;
            for (const MemberJoin& join : summary->second)
                if (join.object < call.arg_size())
                    if (const std::optional<HeldPair> pair =
                            members.held.atCall(join.member.pair, call))
                        found.push_back(MemberInvocation{
                            .operand = join.object,
                            .object = call.getArgOperand(join.object),
                            .member = MemberCondition{.pair = *pair, .call = join.member.call}});
            return found;
        }

        bool constantPair(const HeldPair& pair)
        {
            for (const WordSource& word : pair)
                if (word.kind != WordSource::Kind::Constant)
                    return false;
            return true;
        }

        /// Whether calling `function` on an object joins the thread that object is:
        /// `std::thread::join`, or a function joining its first parameter on every normal return.
        bool isThreadJoin(const llvm::Function& function)
        {
            const std::optional<DemangledName> name = demangleFunction(function.getName());
            return name && !name->constructor && name->base == "join" &&
                   isStdClass(name->context, "thread");
        }

        /// The offsets, past the address of the object `function` is called on, of the handles it
        /// joins on every normal return: 0 for `std::thread::join`, and each offset at which it
        /// joins its first parameter.
        llvm::SmallVector<std::int64_t, 2> objectJoinOffsets(const llvm::Function& function,
                                                             const JoiningHelpers& helpers)
        {
            if (isThreadJoin(function))
                return {0};
            llvm::SmallVector<std::int64_t, 2> offsets;
            if (const auto helper = helpers.find(&function); helper != helpers.end())
                for (const JoinedParameter& parameter : helper->second)
                    if (parameter.index == 0 && parameter.ended &&
                        !llvm::is_contained(offsets, parameter.offset))
                        offsets.push_back(parameter.offset);
            return offsets;
        }

        /// Whether calling `function` joins the handle at the address of the object it is called
        /// on.
        bool joinsItsObject(const llvm::Function& function, const JoiningHelpers& helpers)
        {
            return llvm::is_contained(objectJoinOffsets(function, helpers), 0);
        }

        /// Whether the member `member` names, with its pair resolved at `call`, joins its object.
        bool joinsThrough(const MemberCondition& member, const llvm::CallBase& call,
                          const MemberJoins& members)
        {
            const std::optional<HeldPair> pair = members.held.atCall(member.pair, call);
            const llvm::Function* called =
                pair && constantPair(*pair) ? members.held.calledWith(member.call, *pair) : nullptr;
            return called != nullptr && !members.possibleStarters.contains(called) &&
                   joinsItsObject(*called, members.helpers);
        }

        /// The joins `function` makes through a pointer-to-member whose pair depends on its own
        /// parameters: each join site, with the condition its callers must meet.
        std::vector<std::pair<JoinSite, MemberCondition>>
        conditionalMemberSites(const llvm::Function& function, const MemberJoins& members)
        {
            std::vector<std::pair<JoinSite, MemberCondition>> sites;
            for (const llvm::Instruction& instruction : llvm::instructions(function))
                if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction))
                    for (const MemberInvocation& invocation : memberInvocations(*call, members))
                        if (!constantPair(invocation.member.pair))
                            sites.emplace_back(JoinSite{.call = call,
                                                        .operand = invocation.operand,
                                                        .success = JoinSuccess{.after = call},
                                                        .object = invocation.object},
                                               invocation.member);
            return sites;
        }

        /// Records, to a fixed point, the parameters each function invokes a member on, on every
        /// normal return, through a pointer-to-member. A pair already constant is recorded too: a
        /// wrapper fixing the member is then resolved at its own callers, as a join written in
        /// place is. A record is only ever added, and each function holds a bounded number of them.
        void collectMemberJoins(const llvm::Module& module, MemberJoins& members)
        {
            bool changed = true;
            while (changed)
            {
                changed = false;
                for (const llvm::Function& function : module)
                {
                    if (function.isDeclaration())
                        continue;
                    const llvm::Instruction& entry = function.getEntryBlock().front();
                    for (const llvm::Instruction& instruction : llvm::instructions(function))
                    {
                        const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                        if (call == nullptr)
                            continue;
                        for (const MemberInvocation& invocation : memberInvocations(*call, members))
                        {
                            const std::optional<unsigned> object =
                                members.held.parameterOf(*invocation.object);
                            if (!object ||
                                !completionCoversReturns(entry, JoinSuccess{.after = call}))
                                continue;
                            std::vector<MemberJoin>& joins = members.byFunction[&function];
                            const MemberJoin join{.object = *object, .member = invocation.member};
                            if (joins.size() < kMaxMemberJoins && !llvm::is_contained(joins, join))
                            {
                                joins.push_back(join);
                                changed = true;
                            }
                        }
                    }
                }
            }
        }

        /// A range a function joins every thread of on every normal return: from the iterator its
        /// parameter `first` holds to the one its parameter `last` holds.
        struct JoinedRange
        {
            unsigned first = 0;
            unsigned last = 0;
            /// The range is joined only where the pointer-to-member a caller hands names a member
            /// joining its object.
            std::optional<MemberCondition> member;

            friend bool operator==(const JoinedRange&, const JoinedRange&) = default;
        };

        using ParameterVectors =
            std::unordered_map<const llvm::Function*, std::vector<ParameterVector>>;

        /// What each function this module defines does to the threads of vectors it is handed: the
        /// vectors and ranges it joins every thread of on every normal return, and the vectors it
        /// fills with every thread it leaves running.
        struct VectorHelpers
        {
            ParameterVectors vectors;
            std::unordered_map<const llvm::Function*, std::vector<JoinedRange>> ranges;
            ParameterVectors fillers;
            /// What resolves the condition of a range joined through a pointer-to-member.
            const MemberJoins* members = nullptr;
        };

        /// Whether no argument of `call` but the one at `kept` reaches `object`: through any other,
        /// the function called could take a thread out of the vector unseen. Each other argument
        /// is a constant, or resolves to another object of the frame. One whose place is unknown
        /// may be the vector itself, as the reference a function handed it returns, which the
        /// caller's check that the vector never escapes follows up to this call.
        bool reachedOnlyThrough(const llvm::CallBase& call, const llvm::Value& object,
                                unsigned kept)
        {
            const llvm::DataLayout& layout = call.getModule()->getDataLayout();
            for (unsigned index = 0; index < call.arg_size(); ++index)
            {
                const llvm::Value* argument = call.getArgOperand(index);
                if (index == kept || llvm::isa<llvm::ConstantData>(argument))
                    continue;
                const std::optional<ContainerPlace> other = framePlaceOf(argument, layout);
                if (!other || other->object == &object)
                    return false;
            }
            return true;
        }

        /// The vectors `call` hands, through one argument alone, to a function `summaries` records
        /// for them.
        std::vector<ContainerPlace> vectorsHandedTo(const llvm::CallBase& call,
                                                    const ParameterVectors& summaries)
        {
            std::vector<ContainerPlace> joined;
            const auto found = summaries.find(call.getCalledFunction());
            if (found == summaries.end())
                return joined;
            for (const ParameterVector& vector : found->second)
            {
                if (vector.index >= call.arg_size())
                    continue;
                std::optional<ContainerPlace> place = framePlaceOf(
                    call.getArgOperand(vector.index), call.getModule()->getDataLayout());
                if (!place || !reachedOnlyThrough(call, *place->object, vector.index))
                    continue;
                place->offset += vector.offset;
                joined.push_back(*place);
            }
            return joined;
        }

        /// The vectors `call` hands to a function joining every thread of them.
        std::vector<ContainerPlace> joinedVectorsOf(const llvm::CallBase& call,
                                                    const VectorHelpers& joining)
        {
            return vectorsHandedTo(call, joining.vectors);
        }

        bool joinsVector(const llvm::Instruction& instruction, const ContainerPlace& container,
                         const VectorHelpers& joining)
        {
            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
            return call != nullptr &&
                   llvm::is_contained(joinedVectorsOf(*call, joining), container);
        }

        /// Whether `instruction` hands the vector at `container` to a function joining every thread
        /// of it or filling it: neither takes a thread out of it.
        bool handsOn(const llvm::Instruction& instruction, const ContainerPlace& container,
                     const VectorHelpers& helpers);

        /// Whether `instruction` hands the vector at `container` to a function filling it with
        /// every thread it leaves running: only appending to it.
        bool fillsVector(const llvm::Instruction& instruction, const ContainerPlace& container,
                         const VectorHelpers& helpers)
        {
            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
            return call != nullptr &&
                   llvm::is_contained(vectorsHandedTo(*call, helpers.fillers), container);
        }

        bool handsOn(const llvm::Instruction& instruction, const ContainerPlace& container,
                     const VectorHelpers& helpers)
        {
            return joinsVector(instruction, container, helpers) ||
                   fillsVector(instruction, container, helpers);
        }

        /// Whether the vector at `container` holds exactly `size` threads once the loop inserting
        /// them is over: this function builds it empty, and inserts into it with one call alone,
        /// in a counted loop of `size` rounds, outside any other loop, without an early exit. The
        /// call runs once in every round, and a round it throws in does not go on.
        bool holdsExactly(const ContainerPlace& container, std::int64_t size,
                          const llvm::Function& function, const llvm::LoopInfo& loops,
                          const llvm::DominatorTree& dominators, const VectorHelpers& helpers)
        {
            const llvm::DataLayout& layout = function.getParent()->getDataLayout();
            const llvm::CallBase* insertion = nullptr;
            unsigned builds = 0;
            bool builtEmpty = false;
            for (const llvm::BasicBlock& block : function)
                for (const llvm::Instruction& instruction : block)
                {
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    // A call filling the vector adds threads this count does not see.
                    if (call != nullptr && fillsVector(*call, container, helpers))
                        return false;
                    if (call == nullptr || call->arg_empty() ||
                        placeOf(call->getArgOperand(0), layout) != container)
                        continue;
                    if (vectorMethod(*call, kConstructor))
                    {
                        ++builds;
                        builtEmpty = call->arg_size() == 1;
                    }
                    else if (vectorMethod(*call, "push_back") ||
                             vectorMethod(*call, "emplace_back"))
                    {
                        if (insertion != nullptr)
                            return false;
                        insertion = call;
                    }
                }
            if (builds != 1 || !builtEmpty || insertion == nullptr)
                return false;
            const llvm::Loop* loop = loops.getLoopFor(insertion->getParent());
            if (loop == nullptr || loop->getParentLoop() != nullptr ||
                loop->getLoopLatch() == nullptr || !noEarlyNormalExit(*loop) ||
                !dominators.dominates(insertion, loop->getLoopLatch()->getTerminator()))
                return false;
            if (const auto* invoke = llvm::dyn_cast<llvm::InvokeInst>(insertion);
                invoke != nullptr &&
                llvm::isPotentiallyReachable(invoke->getUnwindDest(), loop->getHeader(), nullptr,
                                             &dominators, &loops))
                return false;
            const std::optional<CountedLoop> rounds = countedLoop(*loop, dominators);
            const auto* begin = rounds ? llvm::dyn_cast<llvm::ConstantInt>(rounds->begin) : nullptr;
            const auto* end = rounds ? llvm::dyn_cast<llvm::ConstantInt>(rounds->end) : nullptr;
            return begin != nullptr && end != nullptr &&
                   end->getSExtValue() - begin->getSExtValue() == size;
        }

        /// The loop `join` stands in when each round goes on only past the join's success, and the
        /// element it joins serves the join alone.
        const llvm::Loop* joiningLoop(const JoinSite& join, const llvm::LoopInfo& loops,
                                      const llvm::DominatorTree& dominators)
        {
            const llvm::Loop* loop = loops.getLoopFor(join.call->getParent());
            const llvm::CallBase* element = joinedDereference(join);
            if (loop == nullptr || loop->getLoopLatch() == nullptr || loopTest(*loop) == nullptr ||
                !join.success.has_value() ||
                !join.success->covers(*loop->getLoopLatch()->getTerminator(), dominators) ||
                element == nullptr || !servesOnly(*element, {join.call}))
                return nullptr;
            return loop;
        }

        /// The edge `loop`'s test exits by, for a loop with a test: a break entering its block too,
        /// having skipped rounds, leaves that block uncovered.
        JoinSuccess loopExit(const llvm::Loop& loop)
        {
            const llvm::BasicBlock* test = loopTest(loop);
            return JoinSuccess{
                .branch = test,
                .successor = llvm::cast<llvm::BranchInst>(test->getTerminator())->getSuccessor(1),
            };
        }

        /// How a loop joins every thread of a vector: how it traverses the vector, and the edge its
        /// test exits by, past which every thread the vector held when the loop last read it
        /// before starting has been joined.
        struct VectorCompletion
        {
            VectorTraversal traversal;
            JoinSuccess exit;
        };

        /// How `join`, in a loop, joins every thread of the vector it takes its elements from: the
        /// loop takes each element of the whole vector and joins it, each round going on only past
        /// its join's success. Nothing but that loop reads the vector before leaving it, and each
        /// element it takes serves the join alone: no thread left the vector unjoined.
        std::optional<VectorCompletion> wholeVectorCompletion(const JoinSite& join,
                                                              const llvm::LoopInfo& loops,
                                                              const llvm::DominatorTree& dominators,
                                                              const VectorHelpers& helpers)
        {
            const llvm::Loop* loop = joiningLoop(join, loops, dominators);
            std::optional<VectorTraversal> traversal =
                loop != nullptr ? wholeVectorJoin(join, *loop, dominators) : std::nullopt;
            if (!traversal)
                return std::nullopt;
            // A use of the vector past the loop's exit finds every thread joined; a call filling
            // it only appends to it.
            const JoinSuccess exit = loopExit(*loop);
            const ContainerPlace& container = traversal->container;
            auto free = [&](const llvm::Instruction& use)
            { return exit.covers(use, dominators) || fillsVector(use, container, helpers); };
            if (!onlyAppendedAndReadBy(container, traversal->reads, free,
                                       join.call->getModule()->getDataLayout()))
                return std::nullopt;
            return VectorCompletion{.traversal = std::move(*traversal), .exit = exit};
        }

        /// Threads moved into the vector at `container`: started by `start`, a thread's start or a
        /// call filling the vector, and moved in by `insertion`, the call itself for the latter.
        struct MovedIn
        {
            const llvm::CallBase* start = nullptr;
            const llvm::CallBase* insertion = nullptr;
            ContainerPlace container;
        };

        /// Whether every thread `create` starts is in the vector once `insertion` has run, at
        /// `point`: every path from the start to the point goes past the insertion, unless both
        /// are one call, starting its threads into the vector before it returns.
        bool insertedBy(const llvm::CallBase& create, const llvm::CallBase& insertion,
                        const llvm::Instruction& point)
        {
            return &create == &insertion || passesThrough(create, insertion, point);
        }

        /// Where the threads `create` starts have been joined, `insertion` having moved them into
        /// the vector at `container`, as `join` proves: its loop joins every thread the vector held
        /// when the loop last read it before starting. Every path from `create` to that last read
        /// goes past `insertion`, which may not run once the read is made: the threads are among
        /// those joined.
        std::optional<JoinSuccess> insertedThreadsCompletion(
            const llvm::CallBase& create, const llvm::CallBase& insertion,
            const ContainerPlace& container, const JoinSite& join, const llvm::LoopInfo& loops,
            const llvm::DominatorTree& dominators, const VectorHelpers& helpers)
        {
            const std::optional<VectorCompletion> completion =
                wholeVectorCompletion(join, loops, dominators, helpers);
            if (!completion || completion->traversal.container != container ||
                (completion->traversal.size &&
                 !holdsExactly(container, *completion->traversal.size, *insertion.getFunction(),
                               loops, dominators, helpers)))
                return std::nullopt;
            // A thread `insertion` adds is read by the loop before its test can exit: every path
            // from the insertion to that test goes past the loop's last read first, as in a later
            // round of a loop around both, where a new thread is inserted and joined anew.
            if (!passesThrough(insertion, *completion->traversal.lastRead,
                               *completion->exit.branch->getTerminator()) ||
                !insertedBy(create, insertion, *completion->traversal.lastRead))
                return std::nullopt;
            return completion->exit;
        }

        /// Where the thread `create` started has been joined, `insertion` having moved it into a
        /// vector, when `join` joins the element `back()` or `front()` reads and goes on only past
        /// its join's success. That element is the thread `insertion` moved in:
        /// - `back()`, the last element: every path from `insertion` to any insertion into the
        ///   vector, itself in a later round included, reads the element first;
        /// - `front()`, the first: this function builds the vector empty, every path from that
        ///   build to any other insertion goes past `insertion` first, and `insertion` runs again
        ///   only once the vector has been built again.
        /// The thread is in the vector when the element is read, the element serves the join alone,
        /// and nothing else reads the vector nor takes a thread out of it before the join.
        std::optional<JoinSuccess> accessedElementCompletion(const llvm::CallBase& create,
                                                             const llvm::CallBase& insertion,
                                                             const JoinSite& join,
                                                             const llvm::DominatorTree& dominators)
        {
            const llvm::DataLayout& layout = insertion.getModule()->getDataLayout();
            const std::optional<ContainerPlace> container =
                placeOf(insertion.getArgOperand(0), layout);
            const llvm::CallBase* element = joinedDereference(join);
            if (!container || !join.success.has_value() || element == nullptr ||
                element->arg_size() != 1 ||
                placeOf(element->getArgOperand(0), layout) != container ||
                !servesOnly(*element, {join.call}) || !insertedBy(create, insertion, *element))
                return std::nullopt;
            const bool last = vectorMethod(*element, "back");
            if (!last && !vectorMethod(*element, "front"))
                return std::nullopt;

            std::vector<const llvm::CallBase*> builds;
            std::vector<const llvm::CallBase*> insertions;
            for (const llvm::BasicBlock& block : *insertion.getFunction())
                for (const llvm::Instruction& instruction : block)
                {
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    if (call == nullptr || call->arg_empty() ||
                        placeOf(call->getArgOperand(0), layout) != container)
                        continue;
                    if (vectorMethod(*call, kConstructor))
                        builds.push_back(call);
                    else if (vectorMethod(*call, "push_back") ||
                             vectorMethod(*call, "emplace_back"))
                        insertions.push_back(call);
                }
            const bool builtEmptyOnce = builds.size() == 1 && builds.front()->arg_size() == 1;
            if (!last && !builtEmptyOnce)
                return std::nullopt;
            for (const llvm::CallBase* other : insertions)
            {
                if (last && !passesThrough(insertion, *element, *other))
                    return std::nullopt;
                if (!last && other == &insertion &&
                    !passesThrough(insertion, *builds.front(), insertion))
                    return std::nullopt;
                if (!last && other != &insertion &&
                    !passesThrough(*builds.front(), insertion, *other))
                    return std::nullopt;
            }

            auto pastJoin = [&](const llvm::Instruction& use)
            { return join.success->covers(use, dominators); };
            if (!onlyAppendedAndReadBy(*container, {element}, pastJoin, layout))
                return std::nullopt;
            return join.success;
        }

        /// Whether `call` alone takes `value`, directly or once cast, as an iterator passed by value
        /// is.
        bool takenOnlyBy(const llvm::Value& value, const llvm::CallBase& call)
        {
            for (const llvm::User* user : value.users())
            {
                const auto* cast = llvm::dyn_cast<llvm::CastInst>(user);
                if (user != &call && (cast == nullptr || !takenOnlyBy(*cast, call)))
                    return false;
            }
            return true;
        }

        /// The one store into the iterator object `iterator`, through its zero-offset fields, when
        /// nothing else changes or copies it. Its other uses are, with `passedTo`, loads whose value
        /// that call alone takes, the iterator passed by value; without, the iterator's own `++`,
        /// `*`, `->`, `==` and `!=`.
        const llvm::StoreInst* soleStore(const llvm::Value& iterator,
                                         const llvm::CallBase* passedTo)
        {
            const llvm::StoreInst* found = nullptr;
            std::vector<const llvm::Value*> pointers{&iterator};
            while (!pointers.empty())
            {
                const llvm::Value* pointer = pointers.back();
                pointers.pop_back();
                for (const llvm::User* user : pointer->users())
                {
                    const auto* gep = llvm::dyn_cast<llvm::GEPOperator>(user);
                    const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                    const auto* load = llvm::dyn_cast<llvm::LoadInst>(user);
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(user);
                    if (gep != nullptr && gep->hasAllZeroIndices())
                        pointers.push_back(gep);
                    else if (store != nullptr && store->getPointerOperand() == pointer &&
                             found == nullptr)
                        found = store;
                    else if (load != nullptr && passedTo != nullptr &&
                             takenOnlyBy(*load, *passedTo))
                        continue;
                    else if (call == nullptr || passedTo != nullptr ||
                             (!dereferencesIterator(*call) && !iteratorMethod(*call, "++") &&
                              !iteratorMethod(*call, "==") && !iteratorMethod(*call, "!=")))
                        return nullptr;
                }
            }
            return found;
        }

        /// `value` once the casts between a pointer and the integer it is passed as are undone.
        const llvm::Value* uncast(const llvm::Value* value)
        {
            while (const auto* cast = llvm::dyn_cast<llvm::CastInst>(value))
                value = cast->getOperand(0);
            return value;
        }

        /// The parameter whose value the iterator object `iterator` receives, once, before `loop`
        /// starts, when the parameter serves that store alone and the iterator is only walked:
        /// the range end is the caller's.
        const llvm::Argument* storedParameter(const llvm::Value* iterator, const llvm::Loop& loop,
                                              const llvm::DominatorTree& dominators)
        {
            iterator = object(iterator);
            const llvm::StoreInst* store =
                iterator != nullptr && llvm::isa<llvm::AllocaInst>(iterator)
                    ? soleStore(*iterator, nullptr)
                    : nullptr;
            if (store == nullptr || !dominators.dominates(store, loop.getHeader()->getTerminator()))
                return nullptr;
            const llvm::Value* value = store->getValueOperand();
            while (const auto* cast = llvm::dyn_cast<llvm::CastInst>(value))
            {
                if (!cast->hasOneUse())
                    return nullptr;
                value = cast->getOperand(0);
            }
            const auto* parameter = llvm::dyn_cast<llvm::Argument>(value);
            return parameter != nullptr && parameter->hasOneUse() ? parameter : nullptr;
        }

        /// The range of its parameters a function joins every thread of, as `join` proves it: in a
        /// loop, it walks an iterator from the one parameter to the other, as `traversedRange`
        /// checks it, joining each element.
        std::optional<std::pair<JoinedRange, JoinSuccess>>
        parameterRangeJoin(const JoinSite& join, const llvm::LoopInfo& loops,
                           const llvm::DominatorTree& dominators)
        {
            const llvm::Loop* loop = joiningLoop(join, loops, dominators);
            const std::optional<TraversedRange> range =
                loop != nullptr ? traversedRange(join, *loop, dominators) : std::nullopt;
            if (!range)
                return std::nullopt;
            const llvm::Argument* first = storedParameter(range->iterator, *loop, dominators);
            const llvm::Argument* last = storedParameter(range->end, *loop, dominators);
            if (first == nullptr || last == nullptr || first == last)
                return std::nullopt;
            return std::pair{JoinedRange{.first = first->getArgNo(), .last = last->getArgNo()},
                             loopExit(*loop)};
        }

        /// The end of a vector range `call` is handed as the argument `value`: an iterator read
        /// from the vector's `method`, `begin()` or `end()`, stored once into a local the call
        /// alone loads, before the call.
        std::optional<RangeEnd> passedRangeEnd(const llvm::Value* value, std::string_view method,
                                               const llvm::CallBase& call,
                                               const llvm::DominatorTree& dominators)
        {
            const auto* load = llvm::dyn_cast<llvm::LoadInst>(uncast(value));
            const llvm::Value* iterator =
                load != nullptr ? object(load->getPointerOperand()) : nullptr;
            const llvm::StoreInst* store =
                iterator != nullptr && llvm::isa<llvm::AllocaInst>(iterator)
                    ? soleStore(*iterator, &call)
                    : nullptr;
            const auto* read =
                store != nullptr ? llvm::dyn_cast<llvm::CallBase>(uncast(store->getValueOperand()))
                                 : nullptr;
            if (read == nullptr || read->arg_empty() || !vectorMethod(*read, method) ||
                !dominators.dominates(store, &call))
                return std::nullopt;
            const std::optional<ContainerPlace> place =
                framePlaceOf(read->getArgOperand(0), call.getModule()->getDataLayout());
            if (!place)
                return std::nullopt;
            return RangeEnd{store, read, object(read->getArgOperand(0)), *place};
        }

        /// A vector a call hands over to a function joining every thread of it, and the calls
        /// reading it for that: none when the call hands the vector itself, `begin()` and `end()`
        /// when it hands its whole range.
        struct HandOff
        {
            ContainerPlace container;
            std::vector<const llvm::Instruction*> reads;
        };

        std::vector<HandOff> handOffsOf(const llvm::CallBase& call, const VectorHelpers& joining,
                                        const llvm::DominatorTree& dominators)
        {
            std::vector<HandOff> handOffs;
            for (const ContainerPlace& container : joinedVectorsOf(call, joining))
                handOffs.push_back(HandOff{.container = container});
            const auto found = joining.ranges.find(call.getCalledFunction());
            if (found == joining.ranges.end())
                return handOffs;
            for (const JoinedRange& range : found->second)
            {
                if (range.first >= call.arg_size() || range.last >= call.arg_size() ||
                    (range.member && (joining.members == nullptr ||
                                      !joinsThrough(*range.member, call, *joining.members))))
                    continue;
                const std::optional<RangeEnd> begin =
                    passedRangeEnd(call.getArgOperand(range.first), "begin", call, dominators);
                const std::optional<RangeEnd> end =
                    passedRangeEnd(call.getArgOperand(range.last), "end", call, dominators);
                // Handing the vector itself along with its range is a use of it the caller's
                // check refuses: unlike a call handing the vector over, this one is not left free.
                if (begin && end && begin->place == end->place)
                    handOffs.push_back(
                        HandOff{.container = begin->place, .reads = {begin->read, end->read}});
            }
            return handOffs;
        }

        /// Where every thread the vector `handOff` names holds when `call` reads it has been joined:
        /// past the call's return. Nothing but those reads and calls handing the vector itself to a
        /// function joining it reads the vector before: no thread left it unjoined.
        std::optional<JoinSuccess> handedVectorCompletion(const llvm::CallBase& call,
                                                          const HandOff& handOff,
                                                          const VectorHelpers& joining,
                                                          const llvm::DominatorTree& dominators)
        {
            const JoinSuccess returned{.after = &call};
            const ContainerPlace& container = handOff.container;
            auto free = [&](const llvm::Instruction& use)
            { return returned.covers(use, dominators) || handsOn(use, container, joining); };
            if (!onlyAppendedAndReadBy(container, handOff.reads, free,
                                       call.getModule()->getDataLayout()))
                return std::nullopt;
            return returned;
        }

        /// Where the thread `create` started has been joined, `insertion` having moved it into the
        /// vector `call` hands over as `handOff`: past the call's return. Every path from `create`
        /// to the call, and to each of its reads, goes past `insertion`, which may not run between
        /// a read and the call; `create` may not run once the call is made: every thread it starts
        /// is in the vector each time the call reads it. `insertion` running again past the call
        /// could only move in the emptied local.
        std::optional<JoinSuccess>
        handedThreadsCompletion(const llvm::CallBase& create, const llvm::CallBase& insertion,
                                const ContainerPlace& container, const llvm::CallBase& call,
                                const HandOff& handOff, const VectorHelpers& joining,
                                const llvm::DominatorTree& dominators)
        {
            if (container != handOff.container ||
                llvm::isPotentiallyReachable(&call, &create, nullptr, &dominators) ||
                !insertedBy(create, insertion, call))
                return std::nullopt;
            for (const llvm::Instruction* read : handOff.reads)
                if (!insertedBy(create, insertion, *read) || !passesThrough(insertion, *read, call))
                    return std::nullopt;
            return handedVectorCompletion(call, handOff, joining, dominators);
        }

        /// The call moving the thread `create` starts out of a local, when `create` starts it into
        /// a local only to be moved: a temporary, or a local handed over with `std::move`, which
        /// clang folds away. The call takes the local as its second operand, the value it moves.
        /// Nothing else may use the local but its own destruction: the local still holds the thread
        /// `create` started when the call moves it out, and is empty afterwards.
        const llvm::CallBase* moveTaking(const llvm::CallBase& create,
                                         const ConcurrencySymbolClassifier& classifier)
        {
            const auto* local = llvm::dyn_cast<llvm::AllocaInst>(object(create.getArgOperand(0)));
            if (local == nullptr)
                return nullptr;
            const llvm::CallBase* move = nullptr;
            for (const llvm::Use& use : local->uses())
            {
                const auto* call = llvm::dyn_cast<llvm::CallBase>(use.getUser());
                if (call == nullptr)
                    return nullptr;
                if (use.getOperandNo() == 0 &&
                    (call == &create || classifier.classify(*call) == CallKind::StdThreadDtor))
                    continue;
                if (const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(call);
                    intrinsic != nullptr && (intrinsic->isLifetimeStartOrEnd() ||
                                             llvm::isa<llvm::DbgInfoIntrinsic>(intrinsic)))
                    continue;
                if (move != nullptr || use.getOperandNo() != 1)
                    return nullptr;
                move = call;
            }
            return move;
        }

        /// The `push_back` or `emplace_back` moving the thread `create` starts into a vector.
        const llvm::CallBase* insertionTaking(const llvm::CallBase& create,
                                              const ConcurrencySymbolClassifier& classifier)
        {
            const llvm::CallBase* move = moveTaking(create, classifier);
            return move != nullptr &&
                           (vectorMethod(*move, "push_back") || vectorMethod(*move, "emplace_back"))
                       ? move
                       : nullptr;
        }

        /// The call storing the handle of the thread `create` starts: `create`, or the
        /// `std::thread` move taking it from the local `create` starts it into, as the assignment
        /// in `threads[i] = std::thread(worker)` does. The move runs once after every start that
        /// reaches a normal return: a thread left in the local is destroyed there while joinable,
        /// which ends the program.
        const llvm::CallBase& handleWriter(const llvm::CallBase& create,
                                           const ConcurrencySymbolClassifier& classifier)
        {
            const llvm::CallBase* move = moveTaking(create, classifier);
            return move != nullptr && classifier.classify(*move) == CallKind::StdThreadMove
                       ? *move
                       : create;
        }

        /// The joins `function` makes. One joining a member of the object its operand points to,
        /// at a nonzero offset, is listed only when `atOffsets` asks for it.
        std::vector<JoinSite> joinSites(const llvm::Function& function,
                                        const ConcurrencySymbolClassifier& classifier,
                                        const JoiningHelpers& helpers,
                                        const MemberJoins* members = nullptr,
                                        bool atOffsets = false)
        {
            std::vector<JoinSite> sites;
            for (const llvm::BasicBlock& block : function)
                for (const llvm::Instruction& instruction : block)
                {
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    if (call == nullptr || call->arg_empty())
                        continue;
                    const auto kind = classifier.classify(*call);
                    if (kind == CallKind::PThreadJoin || kind == CallKind::StdThreadJoin)
                    {
                        sites.push_back({.call = call,
                                         .operand = 0,
                                         .byValue = kind == CallKind::PThreadJoin,
                                         .reportsStatus = kind == CallKind::PThreadJoin,
                                         .success = joinSuccessOf(*call, kind)});
                        continue;
                    }
                    // A call through a pointer-to-member joins as the member it resolves to does: on
                    // its normal return, the join has.
                    if (members != nullptr)
                        for (const MemberInvocation& invocation :
                             memberInvocations(*call, *members))
                            if (constantPair(invocation.member.pair))
                                if (const llvm::Function* called = members->held.calledWith(
                                        invocation.member.call, invocation.member.pair);
                                    called != nullptr &&
                                    !members->possibleStarters.contains(called))
                                    for (const std::int64_t offset :
                                         objectJoinOffsets(*called, members->helpers))
                                        if (offset == 0 || atOffsets)
                                            sites.push_back({.call = call,
                                                             .operand = invocation.operand,
                                                             .success = JoinSuccess{.after = call},
                                                             .object = invocation.object,
                                                             .offset = offset});
                    const auto helper = helpers.find(call->getCalledFunction());
                    if (helper == helpers.end())
                        continue;
                    for (const JoinedParameter& parameter : helper->second)
                    {
                        if (parameter.index >= call->arg_size() ||
                            (parameter.offset != 0 && !atOffsets))
                            continue;
                        std::optional<JoinSuccess> success;
                        if (parameter.ended)
                            success = JoinSuccess{.after = call};
                        else if (parameter.reported)
                            success = joinSuccessOf(*call, CallKind::PThreadJoin);
                        sites.push_back({.call = call,
                                         .operand = parameter.index,
                                         .byValue = parameter.byValue,
                                         .reportsStatus = parameter.reported,
                                         .success = success,
                                         .offset = parameter.offset});
                    }
                }
            return sites;
        }

        /// The parameter of its function whose thread a join waits for, and where the handle lies
        /// in what that parameter points to.
        struct JoinedPlace
        {
            const llvm::Argument* parameter = nullptr;
            std::int64_t offset = 0;
            /// The handle is the parameter itself.
            bool byValue = false;
        };

        /// Where the handle `site` joins lies. A handle travelling by value is the parameter
        /// itself, or is read from a place a parameter points to: that place is then the handle
        /// joined, as for one handed by address. One handed by address may lie at a constant
        /// offset into the object a parameter points to, the offset of the helper the site calls
        /// added. Nothing when the handle is not found from a parameter that way.
        std::optional<JoinedPlace> joinedPlace(const JoinSite& site, const llvm::DataLayout& layout)
        {
            const llvm::Argument* parameter = nullptr;
            const llvm::Value* address = &site.handle();
            if (site.byValue)
            {
                const llvm::Value* read = invariantValue(&site.handle());
                parameter = llvm::dyn_cast_or_null<llvm::Argument>(read);
                address = parameter == nullptr && read != nullptr
                              ? handleAddress(*read, /*byValue=*/true)
                              : nullptr;
            }
            if (parameter != nullptr)
                return JoinedPlace{.parameter = parameter, .byValue = true};
            if (address == nullptr)
                return std::nullopt;
            const auto place = constantOffsetFrom(*address, site.offset, layout);
            if (!place.has_value() || !llvm::isa<llvm::Argument>(place->first))
                return std::nullopt;
            return JoinedPlace{.parameter = llvm::cast<llvm::Argument>(place->first),
                               .offset = place->second};
        }

        bool readPastHelperJoin(const JoinSite& join, const llvm::Instruction& read,
                                const ConcurrencySymbolClassifier& classifier,
                                const MemberJoins& members, const llvm::DataLayout& layout)
        {
            const llvm::Function* helper = classifier.directCallee(*join.call);
            if (helper == nullptr || helper != read.getFunction() || helper->isDeclaration())
                return false;
            std::vector<JoinSuccess> waited;
            for (const JoinSite& site :
                 joinSites(*helper, classifier, members.helpers, &members, /*atOffsets=*/true))
            {
                const std::optional<JoinedPlace> place = joinedPlace(site, layout);
                if (place.has_value() && place->parameter->getArgNo() == join.operand &&
                    place->offset == join.offset && place->byValue == join.byValue &&
                    site.success.has_value())
                    waited.push_back(*site.success);
            }
            return !waited.empty() &&
                   completedOnEveryPath(helper->getEntryBlock().front(), waited, &read);
        }

        /// Past this many calls deep, a chain of functions handing a thread on to the one joining
        /// it is not followed: the join it ends in is not trusted.
        constexpr std::size_t kMaxJoinDepth = 4;

        /// Past this many pointers into what a parameter points to, its uses are not followed.
        constexpr std::size_t kMaxParameterPointers = 256;

        /// The function `member` invokes, its pair being in the terms of the function the last of
        /// `calls` calls: the pair is carried through each call, from the last to the first, until
        /// it is constant. Null when it is not by the first.
        const llvm::Function* memberThrough(const MemberCondition& member,
                                            llvm::ArrayRef<const llvm::CallBase*> calls,
                                            const MemberJoins& members)
        {
            std::optional<HeldPair> pair = member.pair;
            for (auto call = calls.rbegin(); call != calls.rend() && pair && !constantPair(*pair);
                 ++call)
                pair = members.held.atCall(*pair, **call);
            return pair && constantPair(*pair) ? members.held.calledWith(member.call, *pair)
                                               : nullptr;
        }

        /// Whether a call to `function`, the last of `callers`, waits for the thread its
        /// parameters `parameters` hand it, each pointing into that thread's storage, as the
        /// thread was when the call was made. It must join it, and every join it makes on it must
        /// itself wait so; before any of them, nothing it does may write the storage through any
        /// of those parameters or let its address escape. A join it makes that may still change
        /// the storage past its own joins counts as such a change wherever it may precede another
        /// join, its own next round included. "Before" and "past" follow the control flow,
        /// exception edges included: a change on a path through a landing pad that rejoins a
        /// normal return is placed as any other. A pointer a call handed one of them returns is
        /// followed as they are, unless the storage's address cannot come back:
        /// `storageMayComeBack` false says no function it is handed returns it and no memory keeps
        /// it, so that such a pointer lies elsewhere. A use it cannot follow, a pair it is handed
        /// that its callers do
        /// not resolve, or a declaration refuses. Anything left past every join is told apart:
        /// the joins a caller makes after this call are not covered by it. So is a change some
        /// path from the function's entry reaches before any of its joins has certainly waited,
        /// itself or in a function making one of them: on a path that never returns, or past a
        /// join that failed, the thread handed may still run when the storage changes. Only a
        /// join of the handle counts there, which `joined`, the join a call to `function` makes,
        /// places in what its parameter points to: a join of anything else the storage holds
        /// waits for another thread.
        JoinProof
        joinsWithoutChanging(const llvm::Function& function, llvm::ArrayRef<unsigned> parameters,
                             const JoinSite& joined, llvm::ArrayRef<const llvm::CallBase*> callers,
                             const MemberJoins& members, LlvmFunctionAnalysisProvider& analyses,
                             const ConcurrencySymbolClassifier& classifier, bool storageMayComeBack)
        {
            if (function.isDeclaration())
                return JoinProof::Refused;
            // The pointers into the storage, through the slots unoptimized code keeps them in,
            // and what each of their uses does.
            std::vector<const llvm::Value*> pending;
            for (const unsigned parameter : parameters)
            {
                if (parameter >= function.arg_size())
                    return JoinProof::Refused;
                pending.push_back(function.getArg(parameter));
            }
            llvm::SmallPtrSet<const llvm::Value*, 16> pointers;
            std::vector<std::pair<const llvm::CallBase*, unsigned>> calls;
            std::vector<const llvm::Instruction*> changes;
            while (!pending.empty())
            {
                const llvm::Value* pointer = pending.back();
                pending.pop_back();
                if (!pointers.insert(pointer).second)
                    continue;
                if (pointers.size() > kMaxParameterPointers)
                    return JoinProof::Refused;
                for (const llvm::Use& use : pointer->uses())
                {
                    const llvm::User* user = use.getUser();
                    if (llvm::isa<llvm::GEPOperator, llvm::BitCastOperator, llvm::PHINode,
                                  llvm::SelectInst>(user))
                        pending.push_back(user);
                    else if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                    {
                        if (use.getOperandNo() != store->getPointerOperandIndex() &&
                            isPointerLocal(*store->getPointerOperand()))
                        {
                            for (const llvm::User* reader : store->getPointerOperand()->users())
                                if (llvm::isa<llvm::LoadInst>(reader))
                                    pending.push_back(reader);
                        }
                        else
                            changes.push_back(store);
                    }
                    else if (const auto* call = llvm::dyn_cast<llvm::CallBase>(user);
                             call != nullptr && call->isArgOperand(&use))
                    {
                        calls.emplace_back(call, call->getArgOperandNo(&use));
                        // A pointer the call returns may be the parameter.
                        if (call->getType()->isPointerTy() && storageMayComeBack)
                            pending.push_back(call);
                    }
                    else if (!llvm::isa<llvm::LoadInst, llvm::ICmpInst>(user))
                        return JoinProof::Refused;
                }
            }
            // A handle travelling by value is read from the storage, through a local copy written
            // once if any, as the summaries of the joining functions read it.
            const auto handedTo = [&](const JoinSite& site)
            {
                const auto* load = llvm::dyn_cast_or_null<llvm::LoadInst>(
                    site.byValue ? invariantValue(&site.handle()) : &site.handle());
                return pointers.contains(&site.handle()) ||
                       (site.byValue && load != nullptr &&
                        pointers.contains(load->getPointerOperand()));
            };
            // The operands of a call handed a pointer into the storage.
            const auto aliasesAt = [&](const llvm::CallBase& call)
            {
                std::vector<unsigned> aliases;
                for (const llvm::Use& argument : call.args())
                    if (pointers.contains(argument.get()))
                        aliases.push_back(call.getArgOperandNo(&argument));
                return aliases;
            };
            std::vector<const llvm::CallBase*> joins;
            // The joins that may still change the storage past their own joins.
            std::vector<const llvm::CallBase*> changingJoins;
            // Where a join of the handle has certainly waited, and the joins changing the storage
            // where none has inside them: those of anything else the storage holds, and those of
            // the handle changing it before any of their own has waited.
            std::vector<JoinSuccess> waited;
            std::vector<const llvm::CallBase*> uncovered;
            const auto record = [&](const llvm::CallBase& call, JoinProof proof, bool ofTheHandle)
            {
                joins.push_back(&call);
                if (proof == JoinProof::ChangedOnceWaited || proof == JoinProof::ChangedAfter)
                    changingJoins.push_back(&call);
                if (proof == JoinProof::ChangedAfter ||
                    (proof == JoinProof::ChangedOnceWaited && !ofTheHandle))
                    uncovered.push_back(&call);
                return proof != JoinProof::Refused;
            };
            // Whether `site` joins the handle itself, and not something else the storage holds.
            const llvm::DataLayout& layout = function.getParent()->getDataLayout();
            const auto joinsTheHandle = [&](const JoinSite& site)
            {
                const std::optional<JoinedPlace> place = joinedPlace(site, layout);
                return place.has_value() && place->parameter->getArgNo() == joined.operand &&
                       place->offset == joined.offset && place->byValue == joined.byValue;
            };
            for (const JoinSite& site :
                 joinSites(function, classifier, members.helpers, &members, /*atOffsets=*/true))
            {
                if (!handedTo(site))
                    continue;
                const bool ofTheHandle = joinsTheHandle(site);
                if (!record(*site.call,
                            waitsForUnchangedHandle(site, aliasesAt(*site.call), callers, members,
                                                    analyses, classifier, storageMayComeBack),
                            ofTheHandle))
                    return JoinProof::Refused;
                if (ofTheHandle && site.success.has_value())
                    waited.push_back(*site.success);
            }
            // A pair the function is handed names what its callers resolve it to.
            for (const llvm::Instruction& instruction : llvm::instructions(function))
                if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction))
                    for (const MemberInvocation& invocation : memberInvocations(*call, members))
                    {
                        if (constantPair(invocation.member.pair) ||
                            !pointers.contains(invocation.object))
                            continue;
                        if (!record(*call,
                                    waitsForUnchangedHandle(JoinSite{.call = call,
                                                                     .operand = invocation.operand,
                                                                     .object = invocation.object},
                                                            aliasesAt(*call), callers, members,
                                                            analyses, classifier,
                                                            storageMayComeBack),
                                    /*ofTheHandle=*/false))
                            return JoinProof::Refused;
                    }
            if (joins.empty())
                return JoinProof::Refused;
            const llvm::DominatorTree& dominators = analyses.getDominatorTree(function);
            const auto beforeAJoin = [&](const llvm::Instruction& point)
            {
                return llvm::any_of(
                    joins, [&](const llvm::CallBase* join)
                    { return llvm::isPotentiallyReachable(&point, join, nullptr, &dominators); });
            };
            // A join changing the storage past its own joins does so before any other join it may
            // reach, and in a loop before its own next round.
            const llvm::LoopInfo& loops = analyses.getLoopInfo(function);
            for (const llvm::CallBase* changing : changingJoins)
            {
                if (loops.getLoopFor(changing->getParent()) != nullptr)
                    return JoinProof::Refused;
                for (const llvm::CallBase* join : joins)
                    if (join != changing &&
                        llvm::isPotentiallyReachable(changing, join, nullptr, &dominators))
                        return JoinProof::Refused;
            }
            // Whether some path from the entry reaches `point` before any join of the handle has
            // certainly waited.
            const auto beforeEveryWait = [&](const llvm::Instruction& point)
            { return !completedOnEveryPath(function.getEntryBlock().front(), waited, &point); };
            bool unwaited = false;
            for (const llvm::CallBase* join : uncovered)
                unwaited = unwaited || beforeEveryWait(*join);
            bool changedAfter = !changingJoins.empty();
            for (const auto& [call, argument] : calls)
            {
                if (llvm::is_contained(joins, call))
                    continue;
                const ArgumentEffect effect = members.held.effectOn(*call, argument);
                if (!effect.keeps && !effect.writes)
                    continue;
                if (beforeAJoin(*call))
                    return JoinProof::Refused;
                changedAfter = true;
                unwaited = unwaited || beforeEveryWait(*call);
            }
            for (const llvm::Instruction* change : changes)
            {
                if (beforeAJoin(*change))
                    return JoinProof::Refused;
                changedAfter = true;
                unwaited = unwaited || beforeEveryWait(*change);
            }
            if (!changedAfter)
                return JoinProof::Unchanged;
            return unwaited ? JoinProof::ChangedAfter : JoinProof::ChangedOnceWaited;
        }

        /// Whether `join`, made in the function the last of `callers` calls or, without any, in the
        /// one whose storage is proven, waits for the thread its handle holds when it is made. A
        /// join call does. A call through a pointer-to-member does when the member its pair names
        /// there is std::thread::join, or joins its object unchanged; a call to any other function
        /// does when that function joins the parameter unchanged. `aliases` are the operands of
        /// `join` handed a pointer into the thread's storage besides its handle: what the function
        /// does through each of them is proven too. A join call changes nothing but the handle it
        /// empties, which then holds no thread, unless another of its operands points into the
        /// storage: `pthread_join` writes the thread's result there, which refuses.
        /// `storageMayComeBack` is as `joinsWithoutChanging` takes it.
        JoinProof waitsForUnchangedHandle(const JoinSite& join, llvm::ArrayRef<unsigned> aliases,
                                          llvm::ArrayRef<const llvm::CallBase*> callers,
                                          const MemberJoins& members,
                                          LlvmFunctionAnalysisProvider& analyses,
                                          const ConcurrencySymbolClassifier& classifier,
                                          bool storageMayComeBack)
        {
            const CallKind kind = classifier.classify(*join.call);
            if (kind == CallKind::PThreadJoin || kind == CallKind::StdThreadJoin)
                return llvm::all_of(aliases,
                                    [&](unsigned operand) { return operand == join.operand; })
                           ? JoinProof::Unchanged
                           : JoinProof::Refused;
            if (callers.size() >= kMaxJoinDepth)
                return JoinProof::Refused;
            std::vector<const llvm::CallBase*> through(callers.begin(), callers.end());
            through.push_back(join.call);
            std::vector<unsigned> handed(aliases.begin(), aliases.end());
            if (!llvm::is_contained(handed, join.operand))
                handed.push_back(join.operand);
            if (const std::optional<MemberCall> direct = members.held.memberCall(*join.call))
            {
                const std::optional<HeldPair> pair = members.held.pairOf(*direct);
                const llvm::Function* member =
                    pair ? memberThrough(MemberCondition{.pair = *pair, .call = *direct}, callers,
                                         members)
                         : nullptr;
                if (member == nullptr)
                    return JoinProof::Refused;
                if (isThreadJoin(*member))
                    return JoinProof::Unchanged;
                return joinsWithoutChanging(*member, handed, join, through, members, analyses,
                                            classifier, storageMayComeBack);
            }
            const llvm::Function* callee = join.call->getCalledFunction();
            if (callee == nullptr)
                return JoinProof::Refused;
            return joinsWithoutChanging(*callee, handed, join, through, members, analyses,
                                        classifier, storageMayComeBack);
        }

        /// Records that `function` joins every thread of the vector at `container`, past
        /// `completion`, when the vector lies in an object a parameter points to and the
        /// completion covers every normal return. Whether the record is new.
        bool recordParameterVector(VectorHelpers& joining, const llvm::Function& function,
                                   const ContainerPlace& container, const JoinSuccess& completion)
        {
            const auto* parameter = llvm::dyn_cast<llvm::Argument>(container.object);
            if (parameter == nullptr ||
                !completionCoversReturns(function.getEntryBlock().front(), completion))
                return false;
            std::vector<ParameterVector>& joined = joining.vectors[&function];
            const ParameterVector vector{.index = parameter->getArgNo(),
                                         .offset = container.offset};
            if (llvm::is_contained(joined, vector))
                return false;
            joined.push_back(vector);
            return true;
        }

        bool startsThread(const llvm::CallBase& call, const ConcurrencySymbolClassifier& classifier)
        {
            const CallKind kind = classifier.classify(call);
            return kind == CallKind::PThreadCreate || kind == CallKind::StdThreadCtor;
        }

        using Starters = std::unordered_set<const llvm::Function*>;

        /// Whether `call` starts a thread, or calls directly a function among `starters`.
        bool startsDirectly(const llvm::CallBase& call, const Starters& starters,
                            const ConcurrencySymbolClassifier& classifier)
        {
            return startsThread(call, classifier) || starters.contains(call.getCalledFunction());
        }

        /// Whether `call` may start a thread, `starters` being the functions that may. A call
        /// through a function pointer reaches the function the pointer certainly holds; one whose
        /// callee is unknown, or only declared, since the classifier reads a direct call only, may
        /// start a thread. A declared function called directly starts what the classifier tells
        /// of it, as everywhere else in the analysis.
        bool mayStart(const llvm::CallBase& call, const Starters& starters,
                      const ConcurrencySymbolClassifier& classifier)
        {
            if (startsThread(call, classifier))
                return true;
            if (const llvm::Function* called = classifier.directCallee(call))
                return starters.contains(called);
            const llvm::Function* called = resolveFunctionValue(*call.getCalledOperand());
            return called == nullptr || called->isDeclaration() || starters.contains(called);
        }

        using StartTest = bool (*)(const llvm::CallBase&, const Starters&,
                                   const ConcurrencySymbolClassifier&);

        /// The functions this module defines that make a call `starts` accepts, `starts` being
        /// handed the functions found so far.
        Starters startersBy(const llvm::Module& module,
                            const ConcurrencySymbolClassifier& classifier, StartTest starts)
        {
            Starters starters;
            bool changed = true;
            while (changed)
            {
                changed = false;
                for (const llvm::Function& function : module)
                {
                    if (function.isDeclaration() || starters.contains(&function))
                        continue;
                    for (const llvm::Instruction& instruction : llvm::instructions(function))
                    {
                        const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                        if (call != nullptr && starts(*call, starters, classifier))
                        {
                            starters.insert(&function);
                            changed = true;
                            break;
                        }
                    }
                }
            }
            return starters;
        }

        /// The functions this module defines that may start a thread, themselves or through the
        /// functions they call: what a call can bring running threads from.
        Starters threadStarters(const llvm::Module& module,
                                const ConcurrencySymbolClassifier& classifier)
        {
            return startersBy(module, classifier, startsDirectly);
        }

        /// The functions this module defines that are not established to start no thread. Not
        /// starting one known to `threadStarters`, which follows direct calls only, is not enough:
        /// a function absent from these starts none whatever form its calls take.
        Starters possibleThreadStarters(const llvm::Module& module,
                                        const ConcurrencySymbolClassifier& classifier)
        {
            return startersBy(module, classifier, mayStart);
        }

        /// Whether every thread `function` may start, itself or through the functions it calls, is
        /// started into the object its parameter `index` points to: each start, and each call that
        /// may start one, is handed that object first. A `std::thread` constructor that does starts
        /// no thread but the one it builds; one whose body may start another, as the copy of an
        /// argument may, does not.
        bool startsOnlyInto(const llvm::Function& function, unsigned index,
                            const std::unordered_set<const llvm::Function*>& starters,
                            const ConcurrencySymbolClassifier& classifier,
                            std::set<std::pair<const llvm::Function*, unsigned>>& visiting)
        {
            if (index >= function.arg_size() || !visiting.emplace(&function, index).second)
                return false;
            const llvm::Argument* target = function.getArg(index);
            for (const llvm::Instruction& instruction : llvm::instructions(function))
            {
                const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                if (call == nullptr)
                    continue;
                const llvm::Function* callee = call->getCalledFunction();
                if (!startsThread(*call, classifier) && !starters.contains(callee))
                    continue;
                if (call->arg_empty() || object(call->getArgOperand(0)) != target)
                    return false;
                if (starters.contains(callee) &&
                    !startsOnlyInto(*callee, 0, starters, classifier, visiting))
                    return false;
            }
            return true;
        }

        bool startsOnlyInto(const llvm::Function& function, unsigned index,
                            const std::unordered_set<const llvm::Function*>& starters,
                            const ConcurrencySymbolClassifier& classifier)
        {
            std::set<std::pair<const llvm::Function*, unsigned>> visiting;
            return startsOnlyInto(function, index, starters, classifier, visiting);
        }

        /// Whether `instruction` may run more than once in a call to its function: a path leads
        /// from it back to it.
        bool mayRepeat(const llvm::Instruction& instruction)
        {
            for (const llvm::BasicBlock* successor : llvm::successors(instruction.getParent()))
                if (llvm::isPotentiallyReachable(&successor->front(), &instruction))
                    return true;
            return false;
        }

        /// Whether a call to `function` starts at most one thread, through a `std::thread`
        /// construction whose constructor starts no thread but the one it builds: it starts no
        /// thread otherwise, and the constructions and the calls that may start one exclude each
        /// other, none reachable from another or from itself, each of those calls starting at most
        /// one thread in turn. Nothing rests on the namespace of the functions on the way: an
        /// allocator, a specialization of a standard template or the copy of an argument starting
        /// a thread of its own, or a second construction, fails the proof.
        bool startsAtMostOneThread(const llvm::Function& function,
                                   const std::unordered_set<const llvm::Function*>& starters,
                                   const ConcurrencySymbolClassifier& classifier,
                                   std::unordered_map<const llvm::Function*, bool>& known)
        {
            if (const auto result = known.find(&function); result != known.end())
                return result->second;
            // A recursion is refused: its depth is unknown.
            known.emplace(&function, false);
            std::vector<const llvm::CallBase*> starts;
            for (const llvm::Instruction& instruction : llvm::instructions(function))
            {
                const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                if (call == nullptr)
                    continue;
                const llvm::Function* callee = call->getCalledFunction();
                if (startsThread(*call, classifier))
                {
                    if (classifier.classify(*call) != CallKind::StdThreadCtor ||
                        (starters.contains(callee) &&
                         !startsOnlyInto(*callee, 0, starters, classifier)))
                        return false;
                }
                else if (!starters.contains(callee))
                    continue;
                else if (!startsAtMostOneThread(*callee, starters, classifier, known))
                    return false;
                starts.push_back(call);
            }
            for (const llvm::CallBase* start : starts)
            {
                if (mayRepeat(*start))
                    return false;
                for (const llvm::CallBase* other : starts)
                    if (other != start && llvm::isPotentiallyReachable(start, other))
                        return false;
            }
            return known[&function] = true;
        }

        /// Whether `call` is `emplace_back` on a sequence of `std::thread` that starts a thread, as
        /// `starters` tells: handed what the new thread runs, it builds that thread in place, so the
        /// thread is in the sequence from its start. One handed a thread already started, as
        /// `push_back` hands its argument on, only moves it in. The call must start no other
        /// thread: an allocator, or the copy of an argument, may start threads the sequence never
        /// holds, which its join leaves running. The one construction it runs builds the element,
        /// as the allocator requirements have `construct` build it from the arguments.
        bool emplacesThread(const llvm::CallBase& call,
                            const std::unordered_set<const llvm::Function*>& starters,
                            const ConcurrencySymbolClassifier& classifier)
        {
            std::unordered_map<const llvm::Function*, bool> known;
            if (!vectorMethod(call, "emplace_back") ||
                !starters.contains(call.getCalledFunction()) ||
                !startsAtMostOneThread(*call.getCalledFunction(), starters, classifier, known))
                return false;
            const std::optional<DemangledName> name =
                demangleFunction(call.getCalledFunction()->getName());
            const std::size_t open = name->context.find('<');
            const std::size_t close = name->context.find(',', open);
            return open != std::string::npos && close != std::string::npos &&
                   isStdClass(std::string_view(name->context).substr(open + 1, close - open - 1),
                              "thread");
        }

        /// The vector `function` fills with every thread it leaves running, when there is one and
        /// a parameter reaches it: each thread it starts is moved into that vector on every path to
        /// a normal return, every other call that may start a thread fills that vector too, and
        /// the vector is only built and appended to. A call to it then leaves running no thread
        /// but those in the vector it hands over.
        std::optional<ContainerPlace>
        filledVector(const llvm::Function& function, const ConcurrencySymbolClassifier& classifier,
                     const VectorHelpers& helpers,
                     const std::unordered_set<const llvm::Function*>& starters)
        {
            const llvm::DataLayout& layout = function.getParent()->getDataLayout();
            std::optional<ContainerPlace> filled;
            for (const llvm::Instruction& instruction : llvm::instructions(function))
            {
                const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                std::optional<ContainerPlace> place;
                if (call != nullptr && startsThread(*call, classifier))
                {
                    const llvm::CallBase* insertion =
                        call->arg_empty() ? nullptr : insertionTaking(*call, classifier);
                    if (insertion == nullptr ||
                        !completionCoversReturns(*call, JoinSuccess{.after = insertion}))
                        return std::nullopt;
                    place = framePlaceOf(insertion->getArgOperand(0), layout);
                }
                // Building the thread in place starts it in the vector: no path can miss the
                // insertion.
                else if (call != nullptr && emplacesThread(*call, starters, classifier))
                    place = framePlaceOf(call->getArgOperand(0), layout);
                else if (call != nullptr && starters.contains(call->getCalledFunction()))
                {
                    const std::vector<ContainerPlace> places =
                        vectorsHandedTo(*call, helpers.fillers);
                    if (places.size() == 1)
                        place = places.front();
                }
                else
                    continue;
                if (!place || (filled && *filled != *place))
                    return std::nullopt;
                filled = place;
            }
            if (!filled || !llvm::isa<llvm::Argument>(filled->object))
                return std::nullopt;
            const ContainerPlace& container = *filled;
            auto fills = [&](const llvm::Instruction& use)
            { return fillsVector(use, container, helpers); };
            if (!onlyAppendedAndReadBy(container, {}, fills, layout))
                return std::nullopt;
            return filled;
        }

        /// What each function this module defines does to the threads of vectors it is handed.
        /// Fillers come first: a function joining a vector may fill it before. The calls are
        /// iterated to a fixed point, which grows only: a destructor handing its object to the one
        /// doing the work, or a helper handing its vector to another filling it, is found whatever
        /// order the module lists them in.
        VectorHelpers collectVectorHelpers(const llvm::Module& module,
                                           const ConcurrencySymbolClassifier& classifier,
                                           LlvmFunctionAnalysisProvider& analyses,
                                           const JoiningHelpers& helpers,
                                           const MemberJoins& members)
        {
            VectorHelpers joining;
            joining.members = &members;
            const std::unordered_set<const llvm::Function*> starters =
                threadStarters(module, classifier);
            bool filling = true;
            while (filling)
            {
                filling = false;
                for (const llvm::Function& function : module)
                {
                    if (function.isDeclaration() || joining.fillers.contains(&function))
                        continue;
                    const std::optional<ContainerPlace> filled =
                        filledVector(function, classifier, joining, starters);
                    if (!filled)
                        continue;
                    joining.fillers[&function].push_back(ParameterVector{
                        .index = llvm::cast<llvm::Argument>(filled->object)->getArgNo(),
                        .offset = filled->offset});
                    filling = true;
                }
            }
            for (const llvm::Function& function : module)
            {
                if (function.isDeclaration())
                    continue;
                const llvm::Instruction& entry = function.getEntryBlock().front();
                for (const JoinSite& join : joinSites(function, classifier, helpers, &members))
                {
                    const llvm::LoopInfo& loops = analyses.getLoopInfo(function);
                    const llvm::DominatorTree& dominators = analyses.getDominatorTree(function);
                    const std::optional<VectorCompletion> completion =
                        wholeVectorCompletion(join, loops, dominators, joining);
                    // A loop below a constant joins the whole vector only if it holds that many
                    // threads, which the caller alone knows.
                    if (completion && !completion->traversal.size)
                        recordParameterVector(joining, function, completion->traversal.container,
                                              completion->exit);
                    const auto range = parameterRangeJoin(join, loops, dominators);
                    if (range && completionCoversReturns(entry, range->second) &&
                        !llvm::is_contained(joining.ranges[&function], range->first))
                        joining.ranges[&function].push_back(range->first);
                }
                // A range joined through a pointer-to-member the function is handed is joined
                // only where its caller's pair names a member joining its object.
                for (const auto& [join, member] : conditionalMemberSites(function, members))
                {
                    auto range = parameterRangeJoin(join, analyses.getLoopInfo(function),
                                                    analyses.getDominatorTree(function));
                    if (!range || !completionCoversReturns(entry, range->second))
                        continue;
                    range->first.member = member;
                    if (!llvm::is_contained(joining.ranges[&function], range->first))
                        joining.ranges[&function].push_back(range->first);
                }
            }
            bool changed = !joining.vectors.empty() || !joining.ranges.empty();
            while (changed)
            {
                changed = false;
                for (const llvm::Function& function : module)
                    for (const llvm::BasicBlock& block : function)
                        for (const llvm::Instruction& instruction : block)
                        {
                            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                            if (call == nullptr)
                                continue;
                            const llvm::DominatorTree& dominators =
                                analyses.getDominatorTree(function);
                            for (const HandOff& handOff : handOffsOf(*call, joining, dominators))
                                if (const std::optional<JoinSuccess> returned =
                                        handedVectorCompletion(*call, handOff, joining, dominators))
                                    changed = recordParameterVector(joining, function,
                                                                    handOff.container, *returned) ||
                                              changed;
                        }
            }
            return joining;
        }

    } // namespace

    std::unordered_set<const llvm::Function*>
    selfContainedThreadConstructors(const llvm::Module& module,
                                    const ConcurrencySymbolClassifier& classifier)
    {
        const std::unordered_set<const llvm::Function*> starters =
            threadStarters(module, classifier);
        std::unordered_set<const llvm::Function*> constructors;
        for (const llvm::Function& function : module)
            for (const llvm::Instruction& instruction : llvm::instructions(function))
                if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    call != nullptr && classifier.classify(*call) == CallKind::StdThreadCtor &&
                    starters.contains(call->getCalledFunction()) &&
                    startsOnlyInto(*call->getCalledFunction(), 0, starters, classifier))
                    constructors.insert(call->getCalledFunction());
        return constructors;
    }

    bool JoinSuccess::covers(const llvm::Instruction& point,
                             const llvm::DominatorTree& dominators) const
    {
        if (after != nullptr)
            return after != &point && dominators.dominates(after, &point);
        return dominators.dominates(llvm::BasicBlockEdge(branch, successor), point.getParent());
    }

    std::optional<JoinSuccess> joinSuccessOf(const llvm::CallBase& join, CallKind kind)
    {
        if (kind == CallKind::StdThreadJoin)
            return JoinSuccess{.after = &join};

        // A read proves success only by testing the result for a branch, which gives that
        // branch's edge; any other read proves nothing, and a result never read counts as
        // success, as an unused one does. A local keeping the result is followed to its loads
        // after the store in the same block: a load elsewhere may read an earlier call's.
        std::optional<JoinSuccess> success;
        bool readOtherwise = false;
        auto read = [&](const llvm::User& user, const llvm::Value& result)
        {
            if (std::optional<JoinSuccess> tested = successTestedBy(user, result))
                success = tested;
            else
                readOtherwise = true;
        };

        for (const llvm::User* user : join.users())
        {
            const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
            const llvm::AllocaInst* local = store != nullptr && store->getValueOperand() == &join
                                                ? localWrittenOnlyBy(*store)
                                                : nullptr;
            if (local == nullptr)
            {
                read(*user, join);
                continue;
            }
            for (const llvm::User* reader : local->users())
            {
                const auto* load = llvm::dyn_cast<llvm::LoadInst>(reader);
                if (load == nullptr)
                    continue;
                if (load->getParent() != store->getParent() || !store->comesBefore(load))
                    readOtherwise = true;
                else
                    for (const llvm::User* use : load->users())
                        read(*use, *load);
            }
        }

        if (success.has_value())
            return success;
        if (!readOtherwise)
            return JoinSuccess{.after = &join};
        return std::nullopt;
    }

    bool returnsResultOf(const llvm::Instruction& call)
    {
        for (const llvm::BasicBlock& block : *call.getFunction())
        {
            const auto* exit = llvm::dyn_cast<llvm::ReturnInst>(block.getTerminator());
            if (exit != nullptr && exit->getReturnValue() != &call &&
                !readsBack(exit->getReturnValue(), call))
                return false;
        }
        return true;
    }

    std::optional<LoopCounter> loopCounter(const llvm::Loop& loop,
                                           const llvm::DominatorTree& dominators)
    {
        const std::optional<CountedLoop> counted = countedLoop(loop, dominators);
        if (!counted.has_value())
            return std::nullopt;
        return LoopCounter{.variable = counted->induction, .increment = counted->increment};
    }

    bool completionCoversReturns(const llvm::Instruction& start,
                                 const llvm::Instruction& completion)
    {
        return completionCoversReturns(start, JoinSuccess{.after = &completion});
    }

    bool completionCoversReturns(const llvm::Instruction& start, const JoinSuccess& completion)
    {
        return completedOnEveryPath(start, {completion});
    }

    bool completedOnEveryPath(const llvm::Instruction& start,
                              const std::vector<JoinSuccess>& completions,
                              const llvm::Instruction* point)
    {
        // A completion past an instruction cuts off what follows it, successors included, but for
        // an invoke's unwind edge: the call did not complete along it. One past a branch cuts off
        // that edge only.
        llvm::SmallPtrSet<const llvm::BasicBlock*, 32> entered;
        std::vector<const llvm::BasicBlock*> pending;
        // Whether a path walking `block` from `first` reaches `point`, or a return when there is
        // no point, before any completion. Successors it may go on to are queued.
        auto reaches = [&](const llvm::BasicBlock& block, llvm::BasicBlock::const_iterator first)
        {
            for (auto instruction = first; instruction != block.end(); ++instruction)
            {
                if (&*instruction == point)
                    return true;
                for (const JoinSuccess& completion : completions)
                {
                    if (completion.after != &*instruction)
                        continue;
                    if (const auto* invoke = llvm::dyn_cast<llvm::InvokeInst>(&*instruction);
                        invoke != nullptr && entered.insert(invoke->getUnwindDest()).second)
                        pending.push_back(invoke->getUnwindDest());
                    return false;
                }
            }
            if (point == nullptr && llvm::isa<llvm::ReturnInst>(block.getTerminator()))
                return true;
            for (const llvm::BasicBlock* successor : llvm::successors(&block))
            {
                bool cutOff = false;
                for (const JoinSuccess& completion : completions)
                {
                    cutOff = cutOff ||
                             (completion.branch == &block && completion.successor == successor);
                }
                if (!cutOff && entered.insert(successor).second)
                    pending.push_back(successor);
            }
            return false;
        };

        if (reaches(*start.getParent(), start.getIterator()))
            return false;
        while (!pending.empty())
        {
            const llvm::BasicBlock* block = pending.back();
            pending.pop_back();
            if (reaches(*block, block->begin()))
                return false;
        }
        return true;
    }

    /// Past this many, a function's joined parameters are no longer recorded: each distinct
    /// offset is an entry of its own, and a recursion stepping the offset would grow them without
    /// end. A join left out is only a join not known.
    constexpr std::size_t kMaxJoinedParameters = 8;

    /// A function joins a parameter when a join of it, in place or through another joining
    /// helper, stands on every path from the entry to a normal return. The parameter is
    /// followed only through a local copy written once and the constant in-bounds offsets the
    /// data layout computes, so the handle joined lies where the caller's argument, that offset
    /// added, says. Whether the thread has also ended there, or the function hands the join's
    /// status to its caller, is summarized beside it. Iterated to a fixed point: a helper calling
    /// a helper is found whatever order the module lists them in.
    JoiningHelpers collectJoiningHelpers(const llvm::Module& module,
                                         const ConcurrencySymbolClassifier& classifier,
                                         JoiningHelpers known)
    {
        JoiningHelpers helpers = std::move(known);
        const llvm::DataLayout& layout = module.getDataLayout();
        bool changed = true;
        while (changed)
        {
            changed = false;
            for (const llvm::Function& function : module)
            {
                if (function.isDeclaration())
                    continue;
                const llvm::Instruction& entry = function.getEntryBlock().front();
                for (const JoinSite& site :
                     joinSites(function, classifier, helpers, nullptr, /*atOffsets=*/true))
                {
                    const std::optional<JoinedPlace> place = joinedPlace(site, layout);
                    if (!place.has_value() || !completionCoversReturns(entry, *site.call))
                        continue;
                    const bool ended =
                        site.success.has_value() && completionCoversReturns(entry, *site.success);
                    const bool reported = site.reportsStatus && returnsResultOf(*site.call);
                    std::vector<JoinedParameter>& joined = helpers[&function];
                    JoinedParameter* summary = nullptr;
                    for (JoinedParameter& existing : joined)
                    {
                        if (existing.index == place->parameter->getArgNo() &&
                            existing.offset == place->offset)
                            summary = &existing;
                    }
                    if (summary == nullptr)
                    {
                        // A recursion stepping its parameter's offset would add entries without
                        // end: past the bound, a join is not summarised.
                        if (joined.size() >= kMaxJoinedParameters)
                            continue;
                        joined.push_back({.index = place->parameter->getArgNo(),
                                          .byValue = place->byValue,
                                          .offset = place->offset,
                                          .ended = ended,
                                          .reported = reported});
                        changed = true;
                    }
                    else if ((ended && !summary->ended) || (reported && !summary->reported))
                    {
                        summary->ended = summary->ended || ended;
                        summary->reported = summary->reported || reported;
                        changed = true;
                    }
                }
            }
        }
        return helpers;
    }
    const llvm::Function* entryNamedBy(const llvm::CallBase& creation)
    {
        return creation.arg_size() > 2
                   ? llvm::dyn_cast<llvm::Function>(creation.getArgOperand(2)->stripPointerCasts())
                   : nullptr;
    }

    bool threadMayReplaceHandle(const llvm::CallBase& creation, CallKind kind,
                                const llvm::Function* entry, const llvm::Use& handed,
                                const llvm::Value& handle, ParameterFootprints& footprints)
    {
        if (!creation.isArgOperand(&handed))
            return true;
        const unsigned operand = creation.getArgOperandNo(&handed);
        if (isThreadAttributes(kind, operand))
            return false;
        if (kind != CallKind::PThreadCreate || operand != 3)
            return true;
        if (entry == nullptr || entry->isDeclaration())
            return true;
        const llvm::DataLayout& layout = creation.getModule()->getDataLayout();
        const auto handedPlace = constantOffsetFrom(*handed.get(), 0, layout);
        const auto handlePlace = constantOffsetFrom(handle, 0, layout);
        const std::optional<std::uint64_t> size = handleSize(handle, layout);
        if (!handedPlace.has_value() || !handlePlace.has_value() || !size.has_value() ||
            handedPlace->first != handlePlace->first)
            return true;
        const ParameterFootprint::Range bytes{.begin = handlePlace->second,
                                              .end = handlePlace->second +
                                                     static_cast<std::int64_t>(*size),
                                              .isAtomic = false};
        return threadMayWrite(*entry, handedPlace->second, bytes, footprints);
    }

    namespace
    {
        /// The pointers formed from the parameters of `function`, those read through them, and
        /// those the locals they are stored into give back: what a write through a parameter
        /// reaches, which the footprints of the parameters place.
        llvm::SmallPtrSet<const llvm::Value*, 16> parameterBased(const llvm::Function& function)
        {
            llvm::SmallPtrSet<const llvm::Value*, 16> based;
            std::vector<const llvm::Value*> pending;
            for (const llvm::Argument& parameter : function.args())
                if (parameter.getType()->isPointerTy())
                    pending.push_back(&parameter);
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
                        if (const auto* slot =
                                llvm::dyn_cast<llvm::AllocaInst>(store->getPointerOperand()))
                            for (const llvm::User* reader : slot->users())
                                if (llvm::isa<llvm::LoadInst>(reader))
                                    pending.push_back(reader);
                    }
                }
            }
            return based;
        }

        /// Where a thread writes, `offset` bytes past `place`, and how many bytes from there when
        /// that is all it writes, `times` times in all, `every` bytes apart.
        struct PlaceWritten
        {
            const llvm::Value* place = nullptr;
            std::int64_t offset = 0;
            std::optional<std::uint64_t> bytes;
            std::uint64_t every = 0;
            std::uint64_t times = 1;
            /// Nothing names the pointer written past. When `place` is a function, code this unit
            /// does not walk hands it that pointer, or is that function; when it is a call of the
            /// C++ library, a view or an iterator it is handed leads there: it leads into an object
            /// whose address goes there.
            bool handedUnseen = false;
        };

        /// What a thread writes by other ways than the pointers its creation hands it: the
        /// places, and whether it runs code without a body here that is not a library's, which
        /// may write whatever another unit can reach.
        struct WrittenAside
        {
            std::vector<PlaceWritten> places;
            bool runsUnknownCode = false;
        };

        /// The name `function` bears in the C library, without the variant Darwin tells after a
        /// dollar, and the same without the underscore Mach-O prefixes every C symbol with, which
        /// the asm labels some headers give keep.
        std::pair<llvm::StringRef, llvm::StringRef> libraryNames(const llvm::Function& function)
        {
            llvm::StringRef name = function.getName().split('$').first;
            name.consume_front("\x01");
            const llvm::Triple triple(function.getParent()->getTargetTriple());
            const llvm::StringRef bare =
                triple.isOSBinFormatMachO() && name.starts_with("_") ? name.drop_front() : name;
            return {name, bare};
        }

        /// The C library function `function` is, if any.
        std::optional<llvm::LibFunc> libraryFunctionOf(const llvm::Function& function)
        {
            const auto [name, bare] = libraryNames(function);
            const llvm::TargetLibraryInfoImpl library(
                llvm::Triple(function.getParent()->getTargetTriple()));
            llvm::LibFunc known = llvm::LibFunc::NumLibFuncs;
            if (library.getLibFunc(bare, known) || library.getLibFunc(name, known))
                return known;
            return std::nullopt;
        }

        /// Whether `function`, which this unit does not define, belongs to the C or POSIX library,
        /// the C++ standard library or the runtime: such a function names no global of the
        /// program, and writes only through the pointers it is handed and its own state. Any other
        /// function without a body here may be another unit of the program.
        bool isLibraryFunction(const llvm::Function& function)
        {
            const auto [name, bare] = libraryNames(function);
            // A program may start the names of its own functions with pthread_ too: past it, what
            // follows tells.
            static constexpr std::string_view kRuntimePrefixes[] = {
                "pthread_attr_", "pthread_barrier", "pthread_cond",  "pthread_key_",
                "pthread_mutex", "pthread_rwlock",  "pthread_spin_", "__cxa_",
                "__gxx_",        "_Unwind_",        "_ZNSt",         "_ZNKSt",
                "_ZSt",          "_ZNVSt",          "__stack_chk_",  "__once_proxy",
                "__pthread_"};
            static constexpr std::string_view kOnThreads[] = {
                "pthread_atfork",         "pthread_cancel",         "pthread_create",
                "pthread_detach",         "pthread_equal",          "pthread_exit",
                "pthread_getconcurrency", "pthread_getcpuclockid",  "pthread_getschedparam",
                "pthread_getspecific",    "pthread_join",           "pthread_kill",
                "pthread_once",           "pthread_self",           "pthread_setcancelstate",
                "pthread_setcanceltype",  "pthread_setconcurrency", "pthread_setschedparam",
                "pthread_setschedprio",   "pthread_setspecific",    "pthread_sigmask",
                "pthread_testcancel",     "pthread_yield"};
            // ponytail: what C, POSIX, Linux and Darwin add to what LLVM knows, but for what runs
            // code of the program where no operand shows it, as raise and sigaction do, and for
            // the plain words a program may well name its own functions with, as wait and link. One
            // missing here is taken for another unit's.
            static constexpr llvm::StringLiteral kOtherNames =
                "__atomic_compare_exchange __atomic_exchange __atomic_is_lock_free "
                "__ctype_b_loc __ctype_get_mb_cur_max __ctype_tolower_loc __ctype_toupper_loc "
                "__darwin_check_fd_set_overflow __divdc3 __divsc3 __divtc3 __divxc3 "
                "__fdelt_chk __fpclassify __fpclassifyd __fpclassifyf __fpclassifyl __isctype "
                "__isoc23_fscanf __isoc23_scanf __isoc23_strtoimax __isoc23_strtol "
                "__isoc23_strtoll __isoc23_strtoul __isoc23_strtoull __isoc23_strtoumax "
                "__libc_current_sigrtmax __libc_current_sigrtmin __maskrune __muldc3 __mulsc3 "
                "__multc3 __mulxc3 __srget __swbuf __tolower __toupper __wcwidth "
                "__xpg_basename __xpg_strerror_r a64l accept4 arc4random_buf "
                "arc4random_uniform asctime asctime_r asprintf basename bsearch btowc c16rtomb "
                "c32rtomb cacos cacosf cacosh cacoshf cacoshl cacosl carg cargf cargl casin "
                "casinf casinh casinhf casinhl casinl catan catanf catanh catanhf catanhl "
                "catanl ccos ccosf ccosh ccoshf ccoshl ccosl cexp cexpf cexpl chdir cimag "
                "cimagf cimagl clock_getres clock_settime confstr conj conjf conjl cpow cpowf "
                "cpowl cproj cprojf cprojl creal crealf creall creat csin csinf csinh csinhf "
                "csinhl csinl csqrt csqrtf csqrtl ctan ctanf ctanh ctanhf ctanhl ctanl ctime "
                "ctime_r difftime dirname div dlerror dlsym dprintf drand48 dup dup2 dup3 "
                "duplocale epoll_create epoll_create1 epoll_pwait erand48 erfc erfcf erfcl "
                "eventfd eventfd_read eventfd_write faccessat fchdir fchmod fchmodat fchown "
                "fchownat fdatasync feclearexcept fegetenv fegetexceptflag fegetround "
                "feholdexcept feraiseexcept fesetenv fesetexceptflag fesetround fetestexcept "
                "feupdateenv fgetwc fgetws flock fma fmaf fmal fmemopen fpathconf fputwc "
                "fputws freelocale freopen ftruncate futimens fwide fwprintf fwscanf "
                "gai_strerror get_nprocs getdelim getegid getentropy geteuid getgid getgroups "
                "getlogin getnameinfo getopt getopt_long getopt_long_only getpeername getpgid "
                "getpgrp getppid getpriority getrlimit getrusage getsid getsockname getsockopt "
                "getsubopt getuid getwc getwchar if_nametoindex imaxabs imaxdiv inet_addr "
                "inet_aton inet_ntoa inotify_add_watch inotify_init inotify_init1 "
                "inotify_rm_watch ioctl isalnum isalpha isatty isblank iscntrl isgraph islower "
                "isprint ispunct isspace isupper iswalnum iswalpha iswblank iswcntrl iswctype "
                "iswdigit iswgraph iswlower iswprint iswpunct iswspace iswupper iswxdigit "
                "isxdigit jrand48 kqueue l64a lcong48 ldiv lgamma lgammaf lgammal linkat lldiv "
                "llrint llrintf llrintl llround llroundf llroundl localeconv lockf lrand48 "
                "lrint lrintf lrintl lround lroundf lroundl mach_absolute_time "
                "mach_timebase_info madvise mblen mbrlen mbrtoc16 mbrtoc32 mbrtowc mbsinit "
                "mbsnrtowcs mbsrtowcs mbstowcs mbtowc mkdirat mkdtemp mkfifo mkstemp mkstemps "
                "mktemp mlock mprotect mrand48 msync munlock newlocale nextafter nextafterf "
                "nextafterl nexttoward nexttowardf nexttowardl nl_langinfo nrand48 "
                "open_memstream open_wmemstream openat pathconf pipe2 posix_madvise ppoll "
                "prctl preadv pselect putenv putwc putwchar pwritev readlinkat readv recvmsg "
                "renameat seed48 sendfile sendmsg setegid setenv seteuid setgid setlocale "
                "setpgid setpriority setregid setreuid setrlimit setsid setuid shm_open "
                "shm_unlink sigaddset sigdelset sigemptyset sigfillset sigismember signalfd "
                "sigpending sigprocmask sigtimedwait sigwait sigwaitinfo socketpair srand48 "
                "strptime strsignal strtoimax strtoumax swprintf swscanf symlink symlinkat "
                "syscall sysctl sysctlbyname sysinfo tcgetpgrp tcsetpgrp tempnam timegm "
                "timelocal timerfd_create timerfd_gettime timerfd_settime timespec_get tmpnam "
                "towctrans towlower towupper ttyname ttyname_r tzset umask ungetwc unlinkat "
                "uselocale utimensat vasprintf vdprintf vfwprintf vfwscanf vswprintf vswscanf "
                "vwprintf vwscanf wait3 wait4 waitid waitpid wcpcpy wcpncpy wcrtomb wcscasecmp "
                "wcscat wcschr wcscmp wcscoll wcscpy wcscspn wcsdup wcsftime wcsncasecmp "
                "wcsncat wcsncmp wcsncpy wcsnlen wcsnrtombs wcspbrk wcsrchr wcsrtombs wcsspn "
                "wcsstr wcstod wcstof wcstoimax wcstok wcstol wcstold wcstoll wcstombs wcstoul "
                "wcstoull wcstoumax wcswidth wcsxfrm wctob wctomb wctrans wctype wcwidth "
                "wmemchr wmemcmp wmemcpy wmemmove wmemset wprintf writev wscanf";
            static const std::unordered_set<std::string_view> kOthers = []
            {
                std::unordered_set<std::string_view> names;
                for (const llvm::StringRef each : llvm::split(kOtherNames, ' '))
                    names.insert(each);
                return names;
            }();
            for (const llvm::StringRef each : {name, bare})
                if (llvm::is_contained(kOnThreads, std::string_view(each)) ||
                    kOthers.contains(std::string_view(each)) ||
                    (each.starts_with("pthread_") && each.ends_with("_np")) ||
                    llvm::any_of(kRuntimePrefixes,
                                 [&](std::string_view prefix) { return each.starts_with(prefix); }))
                    return true;
            if (ConcurrencySymbolClassifier::isListedLibraryFunction(function) ||
                ConcurrencySymbolClassifier::isStandardLibrary(function))
                return true;
            return libraryFunctionOf(function).has_value();
        }

        /// Whether `function`, one of the C library, reads texts where it is handed pointers.
        bool worksOnText(const llvm::Function& function)
        {
            const llvm::StringRef name = libraryNames(function).second;
            return name.contains("str") || name.contains("print") || name.contains("puts");
        }

        /// The operands through which `function`, one of the C library, takes functions it calls.
        const std::vector<unsigned>& operandsCalledBack(const llvm::Function& function)
        {
            llvm::StringRef name = function.getName();
            name.consume_front("\x01");
            if (llvm::Triple(function.getParent()->getTargetTriple()).isOSBinFormatMachO())
                name.consume_front("_");
            // ponytail: the C and POSIX functions that call back what they are handed; one missing
            // here runs only the functions it is handed by name.
            static const std::unordered_map<std::string_view, std::vector<unsigned>> kCallingBack{
                {"qsort", {3}},
                {"qsort_r", {3, 4}},
                {"qsort_s", {3}},
                {"bsearch", {4}},
                {"bsearch_s", {4}},
                {"lfind", {4}},
                {"lsearch", {4}},
                {"tsearch", {2}},
                {"tfind", {2}},
                {"tdelete", {2}},
                {"twalk", {1}},
                {"twalk_r", {1}},
                {"tdestroy", {1}},
                {"scandir", {2, 3}},
                {"ftw", {1}},
                {"nftw", {1}},
                {"glob", {2}},
                {"pthread_once", {1}},
                {"call_once", {1}},
                {"pthread_atfork", {0, 1, 2}},
                {"pthread_key_create", {1}},
                {"atexit", {0}},
                {"at_quick_exit", {0}},
                {"on_exit", {0}},
                {"signal", {1}},
                {"dl_iterate_phdr", {0}}};
            static const std::vector<unsigned> kNone;
            const auto found = kCallingBack.find(std::string_view(name.data(), name.size()));
            return found == kCallingBack.end() ? kNone : found->second;
        }

        /// The program's code a call may run back on the calling thread, where the analyses do
        /// not walk the callee: each function the call is handed by name, as the comparator qsort
        /// calls or the routine pthread_once does, and those `functionsLedTo` gives for each
        /// parameter through which a library function calls back what it is handed.
        std::vector<const llvm::Function*> functionsCalledBack(const llvm::CallBase& call,
                                                               CallsInto callsInto)
        {
            std::vector<const llvm::Function*> back;
            const auto add = [&](const llvm::Value& handed)
            {
                llvm::append_range(
                    back, functionsLedTo(handed, callsInto, call.getModule()->getDataLayout()));
            };
            for (const llvm::Use& argument : call.args())
                if (const auto* handed =
                        llvm::dyn_cast<llvm::Function>(argument->stripPointerCasts());
                    handed != nullptr ? !handed->isIntrinsic()
                                      : ConcurrencySymbolClassifier::takesFunction(
                                            call, call.getArgOperandNo(&argument)))
                    add(*argument);
            if (const llvm::Function* callee = call.getCalledFunction())
                for (const unsigned position : operandsCalledBack(*callee))
                    if (position < call.arg_size())
                        add(*call.getArgOperand(position));
            return back;
        }

        /// Where the object whose table of virtual functions `call` goes through is read, null for
        /// any other call.
        const llvm::Value* virtuallyCalledOn(const llvm::CallBase& call)
        {
            const auto* entry = llvm::dyn_cast<llvm::LoadInst>(call.getCalledOperand());
            const auto* table = entry != nullptr
                                    ? llvm::dyn_cast<llvm::LoadInst>(
                                          llvm::getUnderlyingObject(entry->getPointerOperand()))
                                    : nullptr;
            return table != nullptr && !llvm::isa<llvm::AllocaInst>(table->getPointerOperand())
                       ? table->getPointerOperand()
                       : nullptr;
        }

        /// What stands for the code `call`, naming no function, runs, null when nothing tells it:
        /// the runtime's function that caught the exception `call` calls a virtual function of, in
        /// a function catching those of the C++ library only, for the virtual functions of the
        /// classes deriving from them; the function `call` lies in, where libstdc++ joins the
        /// thread of a std::async through a pointer, which runs nothing more.
        const llvm::Function* standInFor(const llvm::CallBase& call)
        {
            if (call.getFunction()->getName().starts_with("_ZSt13__invoke_implIvMSt6threadFvvE"))
                return call.getFunction();
            const llvm::Value* object = virtuallyCalledOn(call);
            const auto* caught = llvm::dyn_cast_or_null<llvm::CallBase>(
                object != nullptr ? invariantValue(object) : nullptr);
            const llvm::Function* catcher =
                caught != nullptr ? caught->getCalledFunction() : nullptr;
            return catcher != nullptr && catchesException(*catcher) &&
                           eachCaughtType(*call.getFunction(),
                                          [](llvm::StringRef type)
                                          {
                                              return !type.consume_front("_ZTI") ||
                                                     ConcurrencySymbolClassifier::inStandardLibrary(
                                                         type);
                                          })
                       ? catcher
                       : nullptr;
        }

        /// The functions `call`, no operation on a thread, may run, null for unknown code. Of what
        /// one run through a pointer does with the pointers it is handed, all must show: it is of
        /// the C library, works on no thread and calls nothing it is handed, or its parameters tell
        /// where it writes past them, which one it reads in what they designate does not (#250).
        std::vector<const llvm::Function*> functionsRunBy(const llvm::CallBase& call,
                                                          CallsInto callsInto,
                                                          ParameterFootprints& footprints)
        {
            const ConcurrencySymbolClassifier& classifier = footprints.classifier();
            if (const llvm::Function* named = classifier.directCallee(call))
                return {named};
            if (const llvm::Function* known = standInFor(call))
                return {known};
            const bool handsPointer = llvm::any_of(call.args(), [](const llvm::Use& argument)
                                                   { return argument->getType()->isPointerTy(); });
            const auto shows = [&](const llvm::Function& function)
            {
                if (!handsPointer)
                    return true;
                if (function.isDeclaration())
                    return isLibraryFunction(function) && operandsCalledBack(function).empty() &&
                           classifier.classify(function) == CallKind::Unknown;
                return llvm::none_of(function.args(),
                                     [&](const llvm::Argument& parameter)
                                     {
                                         if (!parameter.getType()->isPointerTy())
                                             return false;
                                         const ParameterFootprint footprint =
                                             footprints.of(function, parameter.getArgNo());
                                         return footprint.all.writesWholeObject ||
                                                footprint.handedOn;
                                     });
            };
            std::vector<const llvm::Function*> runs = functionsLedTo(
                *call.getCalledOperand(), callsInto, call.getModule()->getDataLayout());
            for (const llvm::Function*& run : runs)
                if (run != nullptr && !shows(*run))
                    run = nullptr;
            return runs;
        }

        /// Whether the functions `call` is handed, as `functionsCalledBack` tells, run where the
        /// analyses do not walk `runs`, the function it names.
        bool runsWhatItIsHanded(const llvm::Function* runs)
        {
            return runs == nullptr || runs->isDeclaration() || runs->isInterposable() ||
                   ConcurrencySymbolClassifier::isStandardLibrary(*runs);
        }

        /// What `function` itself writes by other ways than the pointers its parameters reach,
        /// outside its locals: each place with the bytes it covers, but no constant, and past each
        /// pointer of other origin handed to a call, what that call may write; and the functions it
        /// calls or starts a thread on, null where a call names none. Past such a pointer, a
        /// function of the C or POSIX library writes the object it designates only, the field or
        /// the array; the C++ library, the part it is handed; a function another unit of a project
        /// defines, what that unit tells; any other, anywhere.
        struct DirectWritesAside
        {
            std::vector<PlaceWritten> places;
            std::vector<const llvm::Function*> runs;
            /// Those a library runs back, with pointers of its own.
            std::vector<const llvm::Function*> runsBack;
        };

        DirectWritesAside directWritesAside(const llvm::Function& function, CallsInto callsInto,
                                            ParameterFootprints& footprints,
                                            const GlobalAddressKeeping* globals)
        {
            const ConcurrencySymbolClassifier& classifier = footprints.classifier();
            const llvm::DataLayout& layout = function.getParent()->getDataLayout();
            const auto bytesOf = [&layout](const llvm::Type& type) -> std::optional<std::uint64_t>
            {
                const llvm::TypeSize size = layout.getTypeStoreSize(const_cast<llvm::Type*>(&type));
                if (size.isScalable())
                    return std::nullopt;
                return size.getFixedValue();
            };
            DirectWritesAside direct;
            std::vector<PlaceWritten>& places = direct.places;
            const llvm::SmallPtrSet<const llvm::Value*, 16> based = parameterBased(function);
            const auto elsewhere = [&](const llvm::Value& target)
            {
                const llvm::Value* object = llvm::getUnderlyingObject(&target);
                const auto* local = llvm::dyn_cast<llvm::AllocaInst>(object);
                const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(object);
                return !based.contains(&target) && !based.contains(object) &&
                       !(local != nullptr && local->getFunction() == &function) &&
                       !(global != nullptr && global->isConstant());
            };
            // Adds `bytes` written `past` bytes past `target`: in its array, wherever an index
            // picks the element.
            const auto addWritten = [&](const llvm::Value& target,
                                        std::optional<std::uint64_t> bytes, std::int64_t past = 0)
            {
                const std::int64_t end = past + static_cast<std::int64_t>(bytes.value_or(0));
                const auto pointed = placesPointed(
                    target, static_cast<std::uint64_t>(std::max<std::int64_t>(end, 0)), layout);
                if (!pointed.has_value() && elsewhere(target))
                    places.push_back({.place = &target, .offset = past, .bytes = bytes});
                for (PointedPlace place : pointed.value_or(std::vector<PointedPlace>{}))
                {
                    if (!elsewhere(*place.base))
                        continue;
                    (place.array == 0 ? place.offset : place.within) += past;
                    const WrittenBytes written = place.written(bytes);
                    places.push_back({.place = place.base,
                                      .offset = written.offset,
                                      .bytes = written.bytes,
                                      .every = written.every,
                                      .times = written.times});
                }
            };
            // Adds what lies around `pointer`, wherever it may lead.
            const auto addAround = [&](const llvm::Value& pointer)
            {
                const auto pointed = placesPointed(pointer, /*width=*/0, layout);
                if (!pointed.has_value() && elsewhere(pointer))
                    places.push_back({.place = &pointer});
                for (const PointedPlace& place : pointed.value_or(std::vector<PointedPlace>{}))
                    if (elsewhere(*place.base))
                        places.push_back({.place = place.base});
            };
            // The object `pointer` designates, or the arrays it lies in; false when nothing tells.
            const auto addWithin = [&](const llvm::Value& pointer)
            {
                if (const auto object = designatedObject(pointer, layout))
                {
                    addWritten(pointer, object->bytes, object->begin);
                    return true;
                }
                const auto pointed = placesPointed(pointer, /*width=*/0, layout);
                if (!pointed.has_value() ||
                    llvm::any_of(
                        *pointed, [](const PointedPlace& place)
                        { return place.array == 0 || place.array == PointedPlace::kUnbounded; }))
                    return false;
                addWritten(pointer, std::nullopt);
                return true;
            };
            for (const llvm::Instruction& instruction : llvm::instructions(function))
            {
                if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction))
                    addWritten(*store->getPointerOperand(),
                               bytesOf(*store->getValueOperand()->getType()));
                else if (const auto* update = llvm::dyn_cast<llvm::AtomicRMWInst>(&instruction))
                    addWritten(*update->getPointerOperand(),
                               bytesOf(*update->getValOperand()->getType()));
                else if (const auto* exchange =
                             llvm::dyn_cast<llvm::AtomicCmpXchgInst>(&instruction))
                    addWritten(*exchange->getPointerOperand(),
                               bytesOf(*exchange->getNewValOperand()->getType()));
                else if (const auto* transfer = llvm::dyn_cast<llvm::MemIntrinsic>(&instruction))
                {
                    const auto* length = llvm::dyn_cast<llvm::ConstantInt>(transfer->getLength());
                    const llvm::Value& target = *transfer->getRawDest();
                    if (length != nullptr)
                        addWritten(target, length->getZExtValue());
                    else if (elsewhere(target) && !addWithin(target))
                        addAround(target);
                }
                const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                // A destructor registered for a static local runs once the program exits.
                if (call == nullptr || llvm::isa<llvm::IntrinsicInst>(call) ||
                    registersDestructor(*call))
                    continue;
                const CallKind kind = classifier.classify(*call);
                const llvm::Function* runs = nullptr;
                if (kind == CallKind::PThreadCreate)
                    runs = entryNamedBy(*call);
                else if (kind == CallKind::Unknown)
                    runs = classifier.directCallee(*call);
                if (kind == CallKind::PThreadCreate)
                    direct.runs.push_back(runs);
                else if (kind == CallKind::Unknown)
                    llvm::append_range(direct.runs, functionsRunBy(*call, callsInto, footprints));
                else if (const llvm::Function* library = libraryCodeRunBy(*call, classifier))
                    direct.runs.push_back(library);
                // A call this analysis does not walk runs back what it is handed.
                if (kind != CallKind::PThreadCreate && runsWhatItIsHanded(runs))
                    llvm::append_range(direct.runsBack, functionsCalledBack(*call, callsInto));
                // A creation writes the new thread's identifier where its first operand points.
                if (kind == CallKind::PThreadCreate && !call->arg_empty() &&
                    elsewhere(*call->getArgOperand(0)))
                    places.push_back(
                        PlaceWritten{.place = call->getArgOperand(0),
                                     .bytes = handleSize(*call->getArgOperand(0), layout)});
                // A join writes the thread's result where its second operand points.
                if (kind == CallKind::PThreadJoin && call->arg_size() > 1 &&
                    call->getArgOperand(1)->getType()->isPointerTy() &&
                    !llvm::isa<llvm::ConstantPointerNull>(call->getArgOperand(1)) &&
                    elsewhere(*call->getArgOperand(1)))
                    places.push_back(PlaceWritten{.place = call->getArgOperand(1),
                                                  .bytes = layout.getPointerSize()});
                for (const llvm::Use& argument : call->args())
                {
                    const llvm::Value* pointer = argument.get();
                    const unsigned operand = call->getArgOperandNo(&argument);
                    if (kind == CallKind::Unknown &&
                        ConcurrencySymbolClassifier::takesView(*call, operand,
                                                               /*besidePointers=*/true))
                        // A number lies on one side of where the identifier starts.
                        places.push_back({.place = call,
                                          .bytes = ConcurrencySymbolClassifier::viewsNumbers(
                                                       *call, operand, /*orPointers=*/true)
                                                       ? std::optional<std::uint64_t>(1)
                                                       : std::nullopt,
                                          .handedUnseen = true});
                    if (!pointer->getType()->isPointerTy() || !elsewhere(*pointer) ||
                        isThreadAttributes(kind, operand) ||
                        (kind != CallKind::Unknown && kind != CallKind::PThreadCreate) ||
                        classifier.onlyReads(*call, operand) ||
                        // An iterator, handed in a register.
                        ConcurrencySymbolClassifier::takesRecord(*call, operand,
                                                                 /*ifNotTold=*/false))
                        continue;
                    if (kind == CallKind::PThreadCreate && operand != 3)
                        continue;
                    const unsigned parameter = kind == CallKind::PThreadCreate ? 0 : operand;
                    const auto writtenPast = [&](std::int64_t begin, std::int64_t end)
                    { addWritten(*pointer, static_cast<std::uint64_t>(end - begin), begin); };
                    // The C++ library keeps to the part it is handed.
                    if (kind == CallKind::Unknown && callsStandardLibrary(*call, classifier))
                        if (const auto part = partHanded(*call, operand, layout))
                        {
                            writtenPast(part->begin,
                                        part->begin + static_cast<std::int64_t>(part->bytes));
                            continue;
                        }
                    if (runs == nullptr || runs->isDeclaration() || runs->isInterposable() ||
                        parameter >= runs->arg_size())
                    {
                        if (runs != nullptr && !runs->isInterposable() && isLibraryFunction(*runs))
                        {
                            const auto* length =
                                fillsBytesOnly(*runs)
                                    ? llvm::dyn_cast<llvm::ConstantInt>(
                                          call->getArgOperand(kFilledLengthOperand))
                                    : nullptr;
                            if (length != nullptr)
                            {
                                addWritten(*pointer, length->getZExtValue());
                                continue;
                            }
                            if (addWithin(*pointer))
                                continue;
                        }
                        std::optional<WritesAside> told;
                        if (runs != nullptr && globals != nullptr && globals->program != nullptr)
                            told = globals->program->writesAsideOf(runs->getGlobalIdentifier());
                        const auto* past = told.has_value() && told->past.contains(parameter)
                                               ? &told->past.at(parameter)
                                               : nullptr;
                        if (past == nullptr ||
                            (told->withinArray.contains(parameter) && !addWithin(*pointer)))
                            addAround(*pointer);
                        else
                            for (const auto& [begin, end] : *past)
                                writtenPast(begin, end);
                        continue;
                    }
                    const ParameterFootprint footprint = footprints.of(*runs, parameter);
                    if (footprint.all.writesBeyondArray || footprint.handedOn ||
                        (footprint.all.writesWholeObject && !addWithin(*pointer)))
                        addAround(*pointer);
                    else
                        for (const ParameterFootprint::Range& range : footprint.all.writes)
                            writtenPast(range.begin, range.end);
                }
            }
            return direct;
        }

        /// Whether what `function`, which has no body here, writes by other ways than the
        /// pointers it is handed is known: in a project, from what the units defining it and the
        /// functions it calls tell. The globals among those this unit names are added to `places`;
        /// one it does not name lies apart from every handle here, unless its address may be read
        /// back. A function no unit tells of yet is noted for this unit to be analysed again.
        bool writtenElsewhereIsKnown(const llvm::Function& function, const llvm::Module& module,
                                     const GlobalAddressKeeping* globals,
                                     std::vector<PlaceWritten>& places)
        {
            if (globals == nullptr || globals->program == nullptr)
                return false;
            const std::string symbol = function.getGlobalIdentifier();
            const std::optional<WritesAside> written = globals->program->writesAsideOf(symbol);
            if (!written.has_value())
            {
                if (globals->judgedUnknownCode != nullptr)
                    globals->judgedUnknownCode->insert(symbol);
                return false;
            }
            if (written->anywhere)
                return false;
            if (written->pastPointers)
                places.push_back(PlaceWritten{.place = &function, .handedUnseen = true});
            for (const auto& [name, bytes] : written->globals)
            {
                const auto here = std::find_if(module.global_begin(), module.global_end(),
                                               [&name](const llvm::GlobalVariable& global)
                                               { return global.getGlobalIdentifier() == name; });
                if (here != module.global_end() && bytes.has_value())
                    places.push_back(PlaceWritten{
                        .place = &*here,
                        .offset = bytes->first,
                        .bytes = static_cast<std::uint64_t>(bytes->second - bytes->first)});
                else if (here != module.global_end())
                    places.push_back(PlaceWritten{.place = &*here});
                else if (globals->keptElsewhere == nullptr ||
                         globals->keptElsewhere->contains(name))
                    places.push_back(PlaceWritten{.place = &function, .handedUnseen = true});
            }
            return true;
        }

        /// Whether `value`, a function or a constant holding its address, is only called by its
        /// name or in tables: the lists the loader reads, as those of constructors run before the
        /// program's entry, and those of virtual functions.
        bool onlyInTables(const llvm::Constant& value)
        {
            return llvm::all_of(
                value.uses(),
                [](const llvm::Use& use)
                {
                    const llvm::User* user = use.getUser();
                    if (const auto* call = llvm::dyn_cast<llvm::CallBase>(user))
                        return call->isCallee(&use);
                    const auto* table = llvm::dyn_cast<llvm::GlobalVariable>(user);
                    return table != nullptr ? table->hasAppendingLinkage() ||
                                                  table->getName().starts_with("_ZTV")
                                            : llvm::isa<llvm::ConstantAggregate>(user) &&
                                                  onlyInTables(*llvm::cast<llvm::Constant>(user));
                });
        }

        /// Whether the class whose type information is `type` derives from one of the C++ library,
        /// which may then call its virtual functions; it may when nothing tells.
        bool derivesFromStandardLibrary(const llvm::Constant& type)
        {
            const auto* information = llvm::dyn_cast<llvm::GlobalVariable>(&type);
            if (information == nullptr)
                return true;
            llvm::StringRef name = information->getName();
            name.consume_front("_ZTI");
            if (ConcurrencySymbolClassifier::inStandardLibrary(name) ||
                !information->hasInitializer())
                return true;
            // Past its own table and its name come its bases, among numbers.
            constexpr unsigned kFirstBase = 2;
            return llvm::any_of(
                llvm::drop_begin(information->getInitializer()->operands(), kFirstBase),
                [](const llvm::Use& part)
                {
                    return part->getType()->isPointerTy() &&
                           derivesFromStandardLibrary(*llvm::cast<llvm::Constant>(part));
                });
        }

        /// The functions of a unit some code runs, given one by one. Code this unit does not show
        /// may be or run back every virtual one, and every one whose address goes elsewhere than to
        /// a call of it, to the creation of a thread or to the loader. What the units defining it
        /// tell in a project is known instead. The C library runs only what it is handed. The C++
        /// one, whose code the unit may hold, writes only what it is handed and what it owns, so
        /// that none of its functions is given: only those of the program it calls, by name,
        /// through a pointer, or by a table of virtual functions, of a class deriving from its own
        /// when the unit does not hold the code calling them, or that code names no class of the
        /// program's. Through a pointer it may call a function of another unit that this one names,
        /// and through a std::function any. The virtual functions it calls are taken to be those of
        /// the classes this unit shows, as those called on an exception are.
        class CodeRun
        {
          public:
            CodeRun(const llvm::Module& module, const ConcurrencySymbolClassifier& classifier,
                    const GlobalAddressKeeping* globals)
                : module_(module), classifier_(classifier), globals_(globals)
            {
            }

            /// Adds what running `function`, null for one no call names, runs.
            void add(const llvm::Function* function)
            {
                if (function != nullptr && !function->isDeclaration())
                    pending_.push_back(function);
                else if (function != nullptr &&
                         (ConcurrencySymbolClassifier::isStandardLibrary(*function) ||
                          catchesException(*function)))
                    addVirtual(/*ofTheLibrary=*/true);
                if (function != nullptr && !function->isInterposable() &&
                    (!function->isDeclaration() || isLibraryFunction(*function)))
                    return;
                if (function != nullptr &&
                    writtenElsewhereIsKnown(*function, module_, globals_, written_))
                    return;
                unknownCode_ = true;
                addRunBack();
                addVirtual(/*ofTheLibrary=*/false);
            }

            /// The next function run, null once there is none left.
            [[nodiscard]] const llvm::Function* next()
            {
                while (!pending_.empty())
                {
                    const llvm::Function* function = pending_.back();
                    pending_.pop_back();
                    if (!seen_.insert(function).second)
                        continue;
                    if (!ConcurrencySymbolClassifier::isStandardLibrary(*function))
                        return function;
                    addCalledByLibrary(*function);
                }
                return nullptr;
            }

            /// Whether some of it is code of which nothing is known.
            [[nodiscard]] bool unknownCode() const
            {
                return unknownCode_;
            }

            /// The globals the units defining some of it tell it writes.
            [[nodiscard]] const std::vector<PlaceWritten>& written() const
            {
                return written_;
            }

            /// Those of the functions given that code this unit does not walk may call, with
            /// pointers of its own.
            [[nodiscard]] const std::set<const llvm::Function*>& calledUnseen() const
            {
                return calledUnseen_;
            }

            /// Adds the functions of the program the runtime was handed to keep, and runs on the
            /// thread that needs them: the destructor of a key, the handler of a failed allocation,
            /// the callback of a stream. The handler of a signal is left out: most run code of
            /// other units, on a thread nothing tells.
            void addKeptByRuntime()
            {
                const auto keeps = [](const llvm::Function& function)
                {
                    const llvm::StringRef name = libraryNames(function).second;
                    return name == "pthread_key_create" ||
                           (ConcurrencySymbolClassifier::isStandardLibrary(function) &&
                            (name.contains("set_new_handler") ||
                             name.contains("register_callback")));
                };
                const auto into = [this](const llvm::Function& function)
                { return callsHanding(function, classifier_); };
                for (const llvm::Function& function : module_)
                    for (const llvm::Use& use : function.uses())
                        if (const auto* call = llvm::dyn_cast<llvm::CallBase>(use.getUser());
                            call != nullptr && call->isCallee(&use) && keeps(function))
                            for (const llvm::Function* kept : functionsCalledBack(*call, into))
                                addCalledUnseen(kept);
            }

            /// Adds what running `function` runs, null for one no call names, when code this unit
            /// does not walk calls it.
            void addCalledUnseen(const llvm::Function* function)
            {
                add(function);
                if (function != nullptr && !function->isDeclaration() &&
                    !ConcurrencySymbolClassifier::isStandardLibrary(*function))
                    calledUnseen_.insert(function);
            }

          private:
            void addRunBack()
            {
                if (std::exchange(runBack_, true))
                    return;
                for (const llvm::Function& back : module_)
                    if (!back.isIntrinsic() && !callsHere(back, classifier_).has_value() &&
                        !onlyInTables(back))
                        addCalledUnseen(&back);
            }

            void addCalledByLibrary(const llvm::Function& function)
            {
                for (const llvm::Instruction& instruction : llvm::instructions(function))
                {
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    if (call == nullptr || llvm::isa<llvm::IntrinsicInst>(call))
                        continue;
                    // What it names may be called where nothing shows it, as call_once does.
                    for (const llvm::Use& argument : call->args())
                        if (const auto* handed =
                                llvm::dyn_cast<llvm::Function>(argument->stripPointerCasts()))
                        {
                            addCalledUnseen(handed);
                            if (handed->isDeclaration())
                                addRunBack();
                        }
                    if (const llvm::Function* callee = classifier_.directCallee(*call))
                        addCalledUnseen(callee);
                    // A std::function may hold a function of any unit.
                    else if (callsAnyFunction(function))
                        add(nullptr);
                    else if (virtuallyCalledOn(*call) != nullptr)
                        addVirtual(ConcurrencySymbolClassifier::namesOnlyTheLibrary(function));
                    // What it is handed itself, the calls handing it tell.
                    else if (const llvm::Value* called = invariantValue(call->getCalledOperand());
                             called == nullptr || !llvm::isa<llvm::Argument>(called))
                    {
                        addRunBack();
                        // A pointer to a member leads to a virtual function, or to another.
                        if (called == nullptr || llvm::isa<llvm::PHINode, llvm::SelectInst>(called))
                            addVirtual(/*ofTheLibrary=*/false);
                    }
                }
            }

            /// Adds the virtual functions of every class, or of those deriving from one of the
            /// library's: a table holds the type information of its class before them.
            void addVirtual(bool ofTheLibrary)
            {
                constexpr unsigned kTypeInformation = 1;
                if (std::exchange(ofTheLibrary ? virtualOfTheLibrary_ : virtual_, true))
                    return;
                for (const llvm::GlobalVariable& table : module_.globals())
                {
                    if (!table.getName().starts_with("_ZTV") || !table.hasInitializer())
                        continue;
                    for (const llvm::Use& entries : table.getInitializer()->operands())
                    {
                        const auto& list = *llvm::cast<llvm::Constant>(entries);
                        const auto* type = list.getAggregateElement(kTypeInformation);
                        if (ofTheLibrary && type != nullptr && !derivesFromStandardLibrary(*type))
                            continue;
                        for (const llvm::Use& entry : list.operands())
                            if (const auto* function = llvm::dyn_cast<llvm::Function>(entry))
                                addCalledUnseen(function);
                    }
                }
            }

            const llvm::Module& module_;
            const ConcurrencySymbolClassifier& classifier_;
            const GlobalAddressKeeping* globals_;
            std::vector<const llvm::Function*> pending_;
            std::set<const llvm::Function*> seen_;
            std::set<const llvm::Function*> calledUnseen_;
            std::vector<PlaceWritten> written_;
            bool unknownCode_ = false;
            bool runBack_ = false;
            bool virtual_ = false;
            bool virtualOfTheLibrary_ = false;
        };

        /// What the functions of `code` that code this unit does not walk may call write past their
        /// parameters. One writing further than the object a reference gives it goes around that
        /// object, in one nothing here names.
        std::vector<PlaceWritten> writtenPastParameters(const CodeRun& code,
                                                        ParameterFootprints& footprints)
        {
            std::vector<PlaceWritten> places;
            for (const llvm::Function* function : code.calledUnseen())
                for (const llvm::Argument& parameter : function->args())
                {
                    const ParameterFootprint footprint =
                        footprints.of(*function, parameter.getArgNo());
                    if (footprint.all.writesWholeObject || footprint.handedOn)
                    {
                        places.push_back({.place = function, .handedUnseen = true});
                        continue;
                    }
                    const auto object =
                        static_cast<std::int64_t>(parameter.getDereferenceableBytes());
                    for (const ParameterFootprint::Range& range : footprint.all.writes)
                    {
                        const bool around = object != 0 && (range.begin < 0 || range.end > object);
                        places.push_back(
                            {.place = around ? nullptr : function,
                             .offset = range.begin,
                             .bytes = static_cast<std::uint64_t>(range.end - range.begin),
                             .handedUnseen = true});
                    }
                }
            return places;
        }

        /// The places the thread running `entry`, null for one no call names, may write by other
        /// ways than the pointers its creation hands it, which the footprints place: in its code
        /// and in that of the functions it calls or the threads it starts, as `CodeRun` gives them,
        /// each write outside the function's locals and the pointers its parameters reach, with
        /// the bytes it covers, and each pointer of other origin handed to a call that may write
        /// through it, anywhere around. So it does past the parameters of a function that code this
        /// unit does not walk may call.
        WrittenAside writtenAsideByEntry(const llvm::Function* entry, const llvm::Module& module,
                                         ParameterFootprints& footprints,
                                         const GlobalAddressKeeping* globals)
        {
            WrittenAside aside;
            CodeRun code(module, footprints.classifier(), globals);
            code.add(entry);
            code.addKeptByRuntime();
            // Only the calls of this unit run a function on this thread, unless its code is unknown.
            const auto into = [&footprints](const llvm::Function& function)
            { return callsHere(function, footprints.classifier()); };
            while (const llvm::Function* function = code.next())
            {
                const DirectWritesAside direct =
                    directWritesAside(*function, into, footprints, globals);
                aside.places.insert(aside.places.end(), direct.places.begin(), direct.places.end());
                for (const llvm::Function* runs : direct.runs)
                    code.add(runs);
                for (const llvm::Function* back : direct.runsBack)
                    code.addCalledUnseen(back);
            }
            aside.places.insert(aside.places.end(), code.written().begin(), code.written().end());
            const std::vector<PlaceWritten> unseen = writtenPastParameters(code, footprints);
            aside.places.insert(aside.places.end(), unseen.begin(), unseen.end());
            aside.runsUnknownCode = code.unknownCode();
            return aside;
        }

        /// Answers, for the handle `size` bytes long at `handle`, the questions the places
        /// `aside` writes ask, and whether code without a body here may reach it, into `verdict`.
        void answerAside(const PlacedPointer& handle, std::optional<std::uint64_t> size,
                         const WrittenAside& aside, const llvm::DataLayout& layout,
                         ParameterFootprints& footprints, const GlobalAddressKeeping* globals,
                         FollowedObjects& followed, OwnHandleRewrite& verdict)
        {
            for (const PlaceWritten& written : aside.places)
            {
                answer(HandleAliasQuestion{.handle = handle,
                                           .size = size,
                                           .handed = written.handedUnseen
                                                         ? PlacedPointer{.offset = written.offset,
                                                                         .given = written.place}
                                                         : PlacedPointer{.base = written.place,
                                                                         .offset = written.offset},
                                           .entry = nullptr,
                                           .written = written.bytes,
                                           .every = written.every,
                                           .times = written.times},
                       layout, footprints, globals, followed, verdict);
                if (verdict.always)
                    return;
            }
            if (aside.runsUnknownCode)
                answer(HandleAliasQuestion{.handle = handle, .size = size, .byUnknownCode = true},
                       layout, footprints, globals, followed, verdict);
        }

        /// The functions with a body here that `runners` run on their thread: themselves, the
        /// functions they call, those a library call runs back and, once they run code this unit
        /// does not show, every function that code may run back; not the threads they start, which
        /// are judged on their own. `unknownCode` tells whether that code also runs code without
        /// a body here that is not the library's, nor known from the units defining it.
        std::vector<const llvm::Function*>
        codeRunBeside(const std::vector<const llvm::Function*>& runners,
                      ParameterFootprints& footprints, const GlobalAddressKeeping* globals,
                      bool& unknownCode)
        {
            const ConcurrencySymbolClassifier& classifier = footprints.classifier();
            std::vector<const llvm::Function*> code;
            CodeRun run(*runners.front()->getParent(), classifier, globals);
            for (const llvm::Function* runner : runners)
                run.add(runner);
            // Another unit may call one that starts the thread, and hand it anything.
            const auto into = [&](const llvm::Function& function)
            {
                return llvm::is_contained(runners, &function) ? callsIntoLocal(function, classifier)
                                                              : callsHere(function, classifier);
            };
            while (const llvm::Function* function = run.next())
            {
                code.push_back(function);
                for (const llvm::Instruction& instruction : llvm::instructions(*function))
                {
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                    if (call == nullptr || llvm::isa<llvm::IntrinsicInst>(call))
                        continue;
                    const CallKind kind = classifier.classify(*call);
                    if (kind == CallKind::PThreadCreate)
                        continue;
                    const llvm::Function* callee =
                        kind == CallKind::Unknown ? classifier.directCallee(*call) : nullptr;
                    if (kind == CallKind::Unknown)
                        for (const llvm::Function* runs : functionsRunBy(*call, into, footprints))
                            run.add(runs);
                    else if (const llvm::Function* library = libraryCodeRunBy(*call, classifier))
                        run.add(library);
                    if (runsWhatItIsHanded(callee))
                        for (const llvm::Function* back : functionsCalledBack(*call, into))
                            run.add(back);
                }
            }
            unknownCode = unknownCode || run.unknownCode();
            return code;
        }

        /// Follows, in code running beside a thread started on an object, the pointers read out
        /// of memory that object may lead to, where the thread may have left a copy of a pointer
        /// it read there: through the pointers formed from them, those read through them, the
        /// locals they are kept in, the bytes copied from them and the calls handed them or
        /// returning them. A store, an update or a fill of bytes through one, or a call that may
        /// write through one, writes past it; so does one put where the walk does not follow it.
        /// A write done before the thread starts is not counted: the creation fills the handle
        /// after it. A pointer put where the walk does not follow it is counted wherever that is
        /// done, as it may be written past later.
        class ReadOutWalk
        {
          public:
            ReadOutWalk(const llvm::CallBase& creation, CallsInto callsInto,
                        WrittenBeforeStart writtenBeforeStart, ParameterFootprints& footprints,
                        const GlobalAddressKeeping* globals)
                : creation_(creation), callsInto_(callsInto),
                  writtenBeforeStart_(writtenBeforeStart), footprints_(footprints),
                  globals_(globals), layout_(creation.getModule()->getDataLayout()),
                  objectRoots_(rootedPlaces(*creation.getArgOperand(kThreadArgumentOperand), 0,
                                            callsInto, layout_))
            {
            }

            /// Whether some function of `code` may write past such a pointer. A function that
            /// may return one hands it to every call of it, and the walk starts again until no
            /// more does.
            [[nodiscard]] bool writes(const std::vector<const llvm::Function*>& code)
            {
                for (bool grew = true; grew;)
                {
                    grew = false;
                    for (const llvm::Function* function : code)
                    {
                        bool returns = false;
                        if (writesIn(*function, returns))
                            return true;
                        if (returns && returnsReadOut_.insert(function).second)
                            grew = true;
                    }
                }
                return false;
            }

          private:
            static constexpr unsigned kThreadArgumentOperand = 3;

            /// Whether memory at `address` may lie in the object the thread is started on, a
            /// place unknown on either side counting as one that may.
            [[nodiscard]] bool mayLieInObject(const llvm::Value& address) const
            {
                if (!objectRoots_.has_value())
                    return true;
                const auto roots = rootedPlaces(address, 0, callsInto_, layout_);
                if (!roots.has_value())
                    return true;
                for (const RootedPlace& object : *objectRoots_)
                    for (const RootedPlace& root : *roots)
                        if (rootedPlacesMayOverlap(object, std::nullopt, root, std::nullopt,
                                                   footprints_.classifier(), globals_))
                            return true;
                return false;
            }

            /// Whether `call` may run code without a body here other than the library's: through
            /// a pointer, or a function another unit defines or may replace.
            [[nodiscard]] bool runsUnseenCode(const llvm::CallBase& call) const
            {
                const llvm::Function* callee = footprints_.classifier().directCallee(call);
                return callee == nullptr || callee->isInterposable() ||
                       (callee->isDeclaration() && !isLibraryFunction(*callee));
            }

            /// Whether the pointer `call` returns may be such a pointer whatever it is handed:
            /// one a function of the walk returns, or one code without a body here returns.
            [[nodiscard]] bool returnsReadOut(const llvm::CallBase& call) const
            {
                const llvm::Function* callee = footprints_.classifier().directCallee(call);
                return runsUnseenCode(call) ||
                       (callee != nullptr && returnsReadOut_.contains(callee));
            }

            /// Whether `call` may write through the pointer it is handed at `use`.
            [[nodiscard]] bool writesThrough(const llvm::CallBase& call, const llvm::Use& use) const
            {
                const unsigned operand = call.getArgOperandNo(&use);
                const CallKind kind = footprints_.classifier().classify(call);
                if (kind != CallKind::Unknown)
                {
                    // The attributes are only read, and a joined or detached handle names a
                    // thread; what a creation hands its thread is judged with that thread, and the
                    // creation of the thread itself fills its own handle. The runtime writes the
                    // rest: a handle filled, a join's result, a lock or a condition.
                    if (isThreadAttributes(kind, operand) || isThreadHandleValue(kind, operand))
                        return false;
                    if (kind == CallKind::PThreadCreate)
                        return operand == 0 && &call != &creation_;
                    return true;
                }
                // Thread identifiers compared name threads, as a joined handle does.
                if (footprints_.classifier().comparesThreadIdentifiers(call))
                    return false;
                const llvm::Function* callee = footprints_.classifier().directCallee(call);
                if (callee != nullptr && !callee->isDeclaration() && !callee->isInterposable() &&
                    operand < callee->arg_size())
                {
                    const ParameterFootprint footprint = footprints_.of(*callee, operand);
                    return footprint.all.writesAnything() || footprint.handedOn ||
                           footprint.locks.wholeObject || !footprint.locks.ranges.empty();
                }
                return !footprints_.classifier().onlyReads(call, operand);
            }

            /// Whether `call` may write through the pointer it is handed at `use` only until it
            /// returns: a creation filling the handle there, the C runtime locking, unlocking or
            /// setting up what lies there or leaving a joined thread's result there, or a function
            /// with a body here that hands it on to nothing. Any other call may keep the pointer
            /// and write through it later.
            [[nodiscard]] bool writesOnlyWhileRunning(const llvm::CallBase& call,
                                                      const llvm::Use& use) const
            {
                const unsigned operand = call.getArgOperandNo(&use);
                switch (footprints_.classifier().classify(call))
                {
                case CallKind::PThreadCreate:
                    return operand == 0;
                case CallKind::PThreadJoin:
                case CallKind::PThreadMutexLock:
                case CallKind::PThreadMutexUnlock:
                case CallKind::PThreadMutexTryLock:
                case CallKind::PThreadRwLockAcquire:
                case CallKind::PThreadRwLockTryAcquire:
                case CallKind::PThreadRwLockUnlock:
                case CallKind::PThreadSpinLock:
                case CallKind::PThreadSpinUnlock:
                case CallKind::PThreadSpinTryLock:
                case CallKind::PThreadMutexInit:
                case CallKind::PThreadMutexAttrSetType:
                    return true;
                case CallKind::Unknown:
                    break;
                default:
                    return false;
                }
                const llvm::Function* callee = footprints_.classifier().directCallee(call);
                if (callee == nullptr || callee->isInterposable())
                    return false;
                if (callee->isDeclaration())
                    return operand == 0 && fillsBytesOnly(*callee);
                return operand < callee->arg_size() && !footprints_.of(*callee, operand).handedOn;
            }

            /// Walks `function`: whether it may write past such a pointer, and, in `returns`,
            /// whether it may return one.
            [[nodiscard]] bool writesIn(const llvm::Function& function, bool& returns) const
            {
                std::unordered_set<const llvm::Value*> tainted;
                std::unordered_set<const llvm::AllocaInst*> holding;
                std::vector<const llvm::Value*> pending;
                const auto taint = [&](const llvm::Value& value)
                {
                    if (mayCarryAddress(*value.getType()) && tainted.insert(&value).second)
                        pending.push_back(&value);
                };
                // A local of the function holding such pointers gives one back wherever it is
                // read, as do the bytes copied out of it; a local used any other way may hand
                // them on, and so may any other memory they are put in.
                std::function<bool(const llvm::Value&)> holdIn =
                    [&](const llvm::Value& place) -> bool
                {
                    const auto* local =
                        llvm::dyn_cast<llvm::AllocaInst>(llvm::getUnderlyingObject(&place));
                    if (local == nullptr || local->getFunction() != &function)
                        return false;
                    if (!holding.insert(local).second)
                        return true;
                    std::vector<const llvm::Value*> addresses{local};
                    llvm::SmallPtrSet<const llvm::Value*, 8> seen;
                    while (!addresses.empty())
                    {
                        const llvm::Value* address = addresses.back();
                        addresses.pop_back();
                        if (!seen.insert(address).second)
                            continue;
                        for (const llvm::Use& use : address->uses())
                        {
                            const llvm::User* user = use.getUser();
                            if (llvm::isa<llvm::GEPOperator>(user) ||
                                llvm::isa<llvm::BitCastOperator>(user))
                                addresses.push_back(user);
                            else if (const auto* read = llvm::dyn_cast<llvm::LoadInst>(user))
                                taint(*read);
                            else if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                            {
                                if (store->getValueOperand() == address)
                                    return false;
                            }
                            else if (const auto* transfer =
                                         llvm::dyn_cast<llvm::MemTransferInst>(user))
                            {
                                if (transfer->getRawSource() == address &&
                                    !holdIn(*transfer->getRawDest()))
                                    return false;
                            }
                            else if (const auto* intrinsic =
                                         llvm::dyn_cast<llvm::IntrinsicInst>(user);
                                     intrinsic != nullptr &&
                                     (llvm::isa<llvm::MemSetInst>(intrinsic) ||
                                      llvm::isa<llvm::DbgInfoIntrinsic>(intrinsic) ||
                                      intrinsic->isLifetimeStartOrEnd()))
                                continue;
                            else if (!llvm::isa<llvm::ICmpInst>(user))
                                return false;
                        }
                    }
                    return true;
                };
                for (const llvm::Instruction& instruction : llvm::instructions(function))
                {
                    if (const auto* read = llvm::dyn_cast<llvm::LoadInst>(&instruction))
                    {
                        if (mayLieInObject(*read->getPointerOperand()))
                            taint(*read);
                    }
                    else if (const auto* update = llvm::dyn_cast<llvm::AtomicRMWInst>(&instruction))
                    {
                        if (mayLieInObject(*update->getPointerOperand()))
                            taint(*update);
                    }
                    else if (const auto* exchange =
                                 llvm::dyn_cast<llvm::AtomicCmpXchgInst>(&instruction))
                    {
                        if (mayLieInObject(*exchange->getPointerOperand()))
                            taint(*exchange);
                    }
                    else if (const auto* transfer =
                                 llvm::dyn_cast<llvm::MemTransferInst>(&instruction))
                    {
                        if (mayLieInObject(*transfer->getRawSource()) &&
                            !holdIn(*transfer->getRawDest()))
                            return true;
                    }
                    else if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                             call != nullptr && !llvm::isa<llvm::IntrinsicInst>(call) &&
                             footprints_.classifier().classify(*call) == CallKind::Unknown)
                    {
                        // Code without a body here handed the object may read the copy there and
                        // write past it, whatever the units defining it tell of what they write
                        // aside: they leave out what they write through their parameters.
                        for (const llvm::Use& argument : call->args())
                            if (argument->getType()->isPointerTy() && runsUnseenCode(*call) &&
                                mayLieInObject(*argument))
                                return true;
                        if (returnsReadOut(*call))
                            taint(*call);
                    }
                }
                while (!pending.empty())
                {
                    const llvm::Value* value = pending.back();
                    pending.pop_back();
                    for (const llvm::Use& use : value->uses())
                    {
                        const llvm::User* user = use.getUser();
                        if (const auto* gep = llvm::dyn_cast<llvm::GEPOperator>(user))
                        {
                            if (gep->getPointerOperand() == value)
                                taint(*gep);
                        }
                        else if (llvm::isa<llvm::BitCastOperator>(user) ||
                                 llvm::isa<llvm::AddrSpaceCastOperator>(user) ||
                                 llvm::isa<llvm::PHINode>(user) ||
                                 llvm::isa<llvm::SelectInst>(user) ||
                                 llvm::isa<llvm::FreezeInst>(user) ||
                                 llvm::isa<llvm::ExtractValueInst>(user) ||
                                 llvm::isa<llvm::LoadInst>(user))
                            taint(*user);
                        else if (llvm::isa<llvm::ReturnInst>(user))
                            returns = true;
                        // Written through, such a pointer is written past; stored, it is put in
                        // memory.
                        else if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                        {
                            if (use.getOperandNo() == llvm::StoreInst::getPointerOperandIndex()
                                    ? !writtenBeforeStart_(*store)
                                    : !holdIn(*store->getPointerOperand()))
                                return true;
                        }
                        else if (const auto* update = llvm::dyn_cast<llvm::AtomicRMWInst>(user))
                        {
                            if (use.getOperandNo() == llvm::AtomicRMWInst::getPointerOperandIndex()
                                    ? !writtenBeforeStart_(*update)
                                    : !holdIn(*update->getPointerOperand()))
                                return true;
                            // What it reads through such a pointer, as a load would.
                            taint(*update);
                        }
                        else if (const auto* exchange =
                                     llvm::dyn_cast<llvm::AtomicCmpXchgInst>(user))
                        {
                            // The value compared comes back as the old one on success.
                            if (use.getOperandNo() ==
                                        llvm::AtomicCmpXchgInst::getPointerOperandIndex()
                                    ? !writtenBeforeStart_(*exchange)
                                    : exchange->getNewValOperand() == value &&
                                          !holdIn(*exchange->getPointerOperand()))
                                return true;
                            taint(*exchange);
                        }
                        else if (const auto* call = llvm::dyn_cast<llvm::CallBase>(user))
                        {
                            // A call through such a pointer runs code the walk already covers.
                            if (!call->isArgOperand(&use))
                                continue;
                            if (const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(call))
                            {
                                // The size of what it leads to is only measured.
                                if (llvm::isa<llvm::DbgInfoIntrinsic>(intrinsic) ||
                                    intrinsic->isLifetimeStartOrEnd() ||
                                    intrinsic->getIntrinsicID() == llvm::Intrinsic::objectsize)
                                    continue;
                                // Bytes filled or copied into it are written past it; bytes
                                // copied out of it are kept only in a local the walk follows.
                                if (const auto* fill = llvm::dyn_cast<llvm::MemIntrinsic>(call);
                                    fill != nullptr && &use == &fill->getRawDestUse())
                                {
                                    if (!writtenBeforeStart_(*call))
                                        return true;
                                    continue;
                                }
                                const auto* transfer = llvm::dyn_cast<llvm::MemTransferInst>(call);
                                if (transfer == nullptr || transfer->getRawSource() != value ||
                                    !holdIn(*transfer->getRawDest()))
                                    return true;
                                continue;
                            }
                            if (writesThrough(*call, use) &&
                                !(writesOnlyWhileRunning(*call, use) && writtenBeforeStart_(*call)))
                                return true;
                            // What a call handed such a pointer returns may be one.
                            taint(*call);
                        }
                        else if (!llvm::isa<llvm::ICmpInst>(user))
                            return true;
                    }
                }
                return false;
            }

            const llvm::CallBase& creation_;
            CallsInto callsInto_;
            WrittenBeforeStart writtenBeforeStart_;
            ParameterFootprints& footprints_;
            const GlobalAddressKeeping* globals_;
            const llvm::DataLayout& layout_;
            std::optional<std::vector<RootedPlace>> objectRoots_;
            std::set<const llvm::Function*> returnsReadOut_;
        };
    } // namespace

    WritesAside ownWritesAside(const llvm::Function& function, ParameterFootprints& footprints)
    {
        WritesAside written;
        const llvm::DataLayout& layout = function.getParent()->getDataLayout();
        for (const llvm::Argument& parameter : function.args())
        {
            if (!parameter.getType()->isPointerTy())
                continue;
            const ParameterFootprint footprint = footprints.of(function, parameter.getArgNo());
            if (footprint.all.writesBeyondArray || footprint.handedOn)
                continue;
            if (footprint.all.writesWholeObject)
                written.withinArray.insert(parameter.getArgNo());
            auto& past = written.past[parameter.getArgNo()];
            for (const ParameterFootprint::Range& range : footprint.all.writes)
                past.emplace(range.begin, range.end);
        }
        const auto into = [&footprints](const llvm::Function& local)
        { return callsIntoLocal(local, footprints.classifier()); };
        const DirectWritesAside direct =
            directWritesAside(function, into, footprints, /*globals=*/nullptr);
        for (const PlaceWritten& place : direct.places)
        {
            // What the function allocates is created once the thread calling it runs, after
            // every handle it started on. A global no other unit names, whose address this unit
            // keeps, may lie under a pointer another unit reads: only this unit can tell, and
            // the program does not, so its write counts as one past such a pointer.
            llvm::SmallVector<const llvm::Value*, 4> objects;
            llvm::getUnderlyingObjects(place.place, objects);
            const auto from = constantOffsetFrom(*place.place, place.offset, layout);
            for (const llvm::Value* object : objects)
            {
                if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(object);
                    global != nullptr && !(global->hasLocalLinkage() &&
                                           globalAddressKept(*global, footprints.classifier())))
                    written.globals.emplace(
                        global->getGlobalIdentifier(),
                        from.has_value() && from->first == global && place.bytes.has_value()
                            ? WritesAside::Bytes{{from->second,
                                                  from->second +
                                                      static_cast<std::int64_t>((place.times - 1) *
                                                                                    place.every +
                                                                                *place.bytes)}}
                            : std::nullopt);
                else if (!isAllocation(object))
                    written.pastPointers = true;
            }
        }
        CodeRun library(*function.getParent(), footprints.classifier(), /*globals=*/nullptr);
        for (const llvm::Function* runs : direct.runs)
        {
            if (runs == nullptr)
                written.anywhere = true;
            else if (ConcurrencySymbolClassifier::isStandardLibrary(*runs) ||
                     catchesException(*runs))
                library.add(runs);
            else if (!runs->isDeclaration() || runs->isInterposable() || !isLibraryFunction(*runs))
                written.calls.insert(runs->getGlobalIdentifier());
        }
        // Of what the C++ library runs, only the program's functions write more than it is handed.
        while (const llvm::Function* runs = library.next())
            written.calls.insert(runs->getGlobalIdentifier());
        written.anywhere = written.anywhere || library.unknownCode();
        written.pastPointers =
            written.pastPointers || !writtenPastParameters(library, footprints).empty();
        return written;
    }

    bool fillsBytesOnly(const llvm::Function& function)
    {
        switch (libraryFunctionOf(function).value_or(llvm::LibFunc::NumLibFuncs))
        {
        case llvm::LibFunc_memset:
        case llvm::LibFunc_memcpy:
        case llvm::LibFunc_memmove:
        case llvm::LibFunc_memset_chk:
        case llvm::LibFunc_memcpy_chk:
        case llvm::LibFunc_memmove_chk:
            return true;
        default:
            return false;
        }
    }

    OwnHandleRewrite ownHandleRewriteBy(const llvm::CallBase& creation, CallKind kind,
                                        const llvm::Function* entry,
                                        ParameterFootprints& footprints,
                                        const GlobalAddressKeeping* globals)
    {
        if (creation.arg_empty())
            return {};
        return handleRewriteBy(*creation.getArgOperand(0), creation, kind, entry,
                               /*handedInFrame=*/true, footprints, globals);
    }

    OwnHandleRewrite handleRewriteBy(const llvm::Value& handle, const llvm::CallBase& creation,
                                     CallKind kind, const llvm::Function* entry, bool handedInFrame,
                                     ParameterFootprints& footprints,
                                     const GlobalAddressKeeping* globals)
    {
        OwnHandleRewrite verdict;
        const llvm::DataLayout& layout = creation.getModule()->getDataLayout();
        const auto handlePlace = constantOffsetFrom(handle, 0, layout);
        if (!handlePlace.has_value())
        {
            verdict.always = true;
            return verdict;
        }
        const std::optional<std::uint64_t> size = handleSize(handle, layout);
        FollowedObjects followed(footprints.classifier());
        const auto handed = handedInFrame
                                ? creation.args()
                                : llvm::make_range(creation.arg_end(), creation.arg_end());
        for (const llvm::Use& argument : handed)
        {
            constexpr unsigned kRoutineOperand = 2;
            constexpr unsigned kThreadArgumentOperand = 3;
            const unsigned operand = creation.getArgOperandNo(&argument);
            // The attributes are only read, and the routine a pthread_create is given is what
            // the thread runs: neither is a pointer the thread receives.
            if (operand == 0 || !argument.get()->getType()->isPointerTy() ||
                isThreadAttributes(kind, operand) ||
                (kind == CallKind::PThreadCreate && operand == kRoutineOperand))
                continue;
            // What a thread writes past the pointer it is handed is known only for the argument
            // of a pthread_create whose entry the unit defines, as the code that runs: another
            // unit's definition may replace an interposable one.
            const bool known = kind == CallKind::PThreadCreate &&
                               operand == kThreadArgumentOperand && entry != nullptr &&
                               !entry->isDeclaration() && !entry->isInterposable();
            if (known && !threadMayWriteAnywhere(*entry, footprints))
                continue;
            answer(HandleAliasQuestion{.handle = PlacedPointer{.base = handlePlace->first,
                                                               .offset = handlePlace->second},
                                       .size = size,
                                       .handed = PlacedPointer{.base = argument.get(), .offset = 0},
                                       .entry = known ? entry : nullptr,
                                       .leadsOn = true},
                   layout, footprints, globals, followed, verdict);
            if (verdict.always)
                break;
        }
        // The thread may reach its handle by other ways than what it is handed: a global it
        // writes, a pointer it reads from memory, one a function it calls is handed. Each such
        // place is judged against the handle's storage the same way. Code without a body here,
        // its entry's or that of a function it calls, may write whatever another unit reaches,
        // unless the units defining it tell what it writes.
        // ponytail: a std::thread's callable is not walked here, as before; its writes aside
        // and the code without a body it runs are left to a change of their own.
        const PlacedPointer handlePlaced{.base = handlePlace->first, .offset = handlePlace->second};
        if (!verdict.always && kind == CallKind::PThreadCreate)
            answerAside(handlePlaced, size,
                        writtenAsideByEntry(entry, *creation.getModule(), footprints, globals),
                        layout, footprints, globals, followed, verdict);
        if (verdict.always)
            verdict.ifCallersAlias.clear();
        return verdict;
    }

    bool runsOnlyBeforeCreation(const llvm::Instruction& instruction,
                                const llvm::CallBase& creation,
                                const llvm::DominatorTree& dominators, const llvm::LoopInfo& loops)
    {
        const llvm::Function& function = *creation.getFunction();
        return instruction.getFunction() == &function &&
               !function.callsFunctionThatReturnsTwice() &&
               !llvm::isPotentiallyReachable(&creation, &instruction, nullptr, &dominators, &loops);
    }

    OwnHandleRewrite writesPastReadOut(const llvm::CallBase& creation,
                                       const std::vector<const llvm::Function*>& runners,
                                       CallsInto callsInto, WrittenBeforeStart writtenBeforeStart,
                                       ParameterFootprints& footprints,
                                       const GlobalAddressKeeping* globals)
    {
        constexpr unsigned kThreadArgumentOperand = 3;
        OwnHandleRewrite verdict;
        if (creation.arg_size() <= kThreadArgumentOperand || runners.empty())
            return verdict;
        const llvm::DataLayout& layout = creation.getModule()->getDataLayout();
        const llvm::Value& handle = *creation.getArgOperand(0);
        const auto handlePlace = constantOffsetFrom(handle, 0, layout);
        if (!handlePlace.has_value())
        {
            verdict.always = true;
            return verdict;
        }
        const std::optional<std::uint64_t> size = handleSize(handle, layout);
        bool unknownCode = false;
        const std::vector<const llvm::Function*> code =
            codeRunBeside(runners, footprints, globals, unknownCode);
        // A pointer read from memory designates a place only in an object whose address may come
        // back: a handle in none is out of reach of whatever is written past one.
        const auto handleRoots = rootedPlaces(handle, 0, callsInto, layout);
        const bool reachable =
            !handleRoots.has_value() ||
            llvm::any_of(*handleRoots,
                         [&](const RootedPlace& root)
                         {
                             return rootedPlacesMayOverlap(root, size, RootedPlace{}, std::nullopt,
                                                           footprints.classifier(), globals);
                         });
        if (reachable &&
            ReadOutWalk(creation, callsInto, writtenBeforeStart, footprints, globals).writes(code))
        {
            verdict.always = true;
            return verdict;
        }
        FollowedObjects followed(footprints.classifier());
        if (unknownCode)
            answer(HandleAliasQuestion{.handle = PlacedPointer{.base = handlePlace->first,
                                                               .offset = handlePlace->second},
                                       .size = size,
                                       .byUnknownCode = true},
                   layout, footprints, globals, followed, verdict);
        if (verdict.always)
            verdict.ifCallersAlias.clear();
        return verdict;
    }

    OwnHandleRewrite answerAtCall(const llvm::CallBase& call, const llvm::Function& callee,
                                  const HandleAliasQuestion& question,
                                  const llvm::DominatorTree& dominators,
                                  ParameterFootprints& footprints,
                                  const GlobalAddressKeeping* globals)
    {
        OwnHandleRewrite verdict;
        HandleAliasQuestion passed = question;
        const llvm::DataLayout& layout = call.getModule()->getDataLayout();
        // A handle whose address is the parameter itself is sized by what the call passes.
        if (const auto* parameter = llvm::dyn_cast_or_null<llvm::Argument>(question.handle.base);
            parameter != nullptr && !question.size.has_value() && question.handle.offset == 0 &&
            !question.handle.readAt.has_value() && parameter->getArgNo() < call.arg_size())
            passed.size = handleSize(*call.getArgOperand(parameter->getArgNo()), layout);
        for (PlacedPointer* place : {&passed.handle, &passed.handed})
        {
            const auto* parameter = llvm::dyn_cast_or_null<llvm::Argument>(place->base);
            if (parameter == nullptr)
                continue;
            if (parameter->getParent() != &callee || parameter->getArgNo() >= call.arg_size())
            {
                verdict.always = true;
                return verdict;
            }
            const llvm::Value& argument = *call.getArgOperand(parameter->getArgNo());
            if (!place->readAt.has_value())
            {
                place->base = &argument;
                continue;
            }
            // The pointer the callee reads in what the parameter designates, as the caller left
            // it: read in turn from one of its own parameters' objects when nothing before the
            // call writes those bytes, or stored into a local only this call is handed.
            const auto read = constantOffsetFrom(argument, *place->readAt, layout);
            const llvm::Value* readFrom = read.has_value() ? read->first : nullptr;
            if (const auto* caller = llvm::dyn_cast_or_null<llvm::Argument>(readFrom);
                caller != nullptr &&
                !mayWriteParameterBefore(call, *caller, read->second, layout.getPointerSize(),
                                         footprints.classifier(), globals, layout))
            {
                *place = PlacedPointer{
                    .base = readFrom, .offset = place->offset, .readAt = read->second};
                continue;
            }
            const auto* local = llvm::dyn_cast_or_null<llvm::AllocaInst>(readFrom);
            const llvm::Value* stored =
                local != nullptr ? storedBefore(*local, read->second, layout.getPointerSize(), call,
                                                layout, dominators, footprints)
                                 : nullptr;
            *place = stored != nullptr ? PlacedPointer{.base = stored, .offset = place->offset}
                                       : PlacedPointer{};
        }
        FollowedObjects followed(footprints.classifier());
        answer(passed, layout, footprints, globals, followed, verdict);
        if (verdict.always)
            verdict.ifCallersAlias.clear();
        return verdict;
    }

    OwnHandleRewrite pointersMayDesignateOneObject(const llvm::Value& first,
                                                   const llvm::Value* second,
                                                   const llvm::DataLayout& layout,
                                                   ParameterFootprints& footprints,
                                                   const GlobalAddressKeeping* globals)
    {
        OwnHandleRewrite verdict;
        FollowedObjects followed(footprints.classifier());
        answer(HandleAliasQuestion{.handle = PlacedPointer{.base = &first, .offset = 0},
                                   .size = std::nullopt,
                                   .handed = second != nullptr
                                                 ? PlacedPointer{.base = second, .offset = 0}
                                                 : PlacedPointer{},
                                   .entry = nullptr},
               layout, footprints, globals, followed, verdict);
        if (verdict.always)
            verdict.ifCallersAlias.clear();
        return verdict;
    }

    std::optional<std::vector<const llvm::GlobalVariable*>>
    globalsDesignatedBy(const llvm::Value& pointer, const llvm::DataLayout& layout)
    {
        std::vector<const llvm::GlobalVariable*> globals;
        for (const PointerRoot& root :
             rootsOf(PlacedPointer{.base = &pointer, .offset = 0}, layout))
        {
            if (root.object == nullptr || root.readAt.has_value() ||
                llvm::isa<llvm::Argument>(root.object))
                return std::nullopt;
            if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(root.object))
                globals.push_back(global);
            else if (!llvm::isa<llvm::AllocaInst>(root.object) && !isAllocation(root.object) &&
                     !llvm::isa<llvm::ConstantPointerNull>(root.object) &&
                     !llvm::isa<llvm::UndefValue>(root.object) &&
                     !llvm::isa<llvm::Function>(root.object))
                return std::nullopt;
        }
        return globals;
    }

    bool globalAddressKept(const llvm::GlobalVariable& global,
                           const ConcurrencySymbolClassifier& classifier)
    {
        return KeptAddresses(classifier).keeps(global);
    }

    std::optional<std::uint64_t> handleBytes(const llvm::Value& address,
                                             const llvm::DataLayout& layout)
    {
        return handleSize(address, layout);
    }

    std::optional<std::vector<CallInto>>
    callsIntoLocal(const llvm::Function& function, const ConcurrencySymbolClassifier& classifier)
    {
        return function.hasLocalLinkage() ? callsHere(function, classifier) : std::nullopt;
    }

    std::optional<std::vector<CallInto>> callsHere(const llvm::Function& function,
                                                   const ConcurrencySymbolClassifier& classifier)
    {
        constexpr unsigned kRoutineOperand = 2;
        std::vector<CallInto> calls;
        for (const llvm::Use& use : function.uses())
        {
            const auto* call = llvm::dyn_cast<llvm::CallBase>(use.getUser());
            if (call == nullptr)
                return std::nullopt;
            if (call->isCallee(&use))
                calls.push_back(CallInto{.call = call});
            else if (call->isArgOperand(&use) && call->getArgOperandNo(&use) == kRoutineOperand &&
                     classifier.classify(*call) == CallKind::PThreadCreate)
                calls.push_back(CallInto{.call = call, .startsThread = true});
            else if (registersDestructor(*call) && call->getArgOperandNo(&use) == 0)
                calls.push_back(CallInto{.call = call, .destroysAtExit = true});
            else
                return std::nullopt;
        }
        return calls;
    }

    namespace
    {
        /// Bound on the frames a place is followed up through.
        // ponytail: fixed depth, as for the callers asked about aliases.
        constexpr unsigned kMaxRootFrames = 8;

        /// The parameters and the static pointers being followed, each with how far past it.
        using PointersFollowed =
            std::set<std::pair<const llvm::Value*, std::optional<std::int64_t>>>;

        bool collectRootedPlaces(const llvm::Value& pointer, std::optional<std::int64_t> offset,
                                 CallsInto callsInto, const llvm::DataLayout& layout,
                                 unsigned depth, PointersFollowed& following,
                                 std::vector<RootedPlace>& places);

        /// Adds the places `offset` bytes past what `call` returns, wherever the function it runs,
        /// one this unit defines, returns from: its parameters are what this call hands it. False
        /// when it runs another, or one of these places is not found.
        bool collectPlacesGiven(const llvm::CallBase& call, std::optional<std::int64_t> offset,
                                CallsInto callsInto, const llvm::DataLayout& layout, unsigned depth,
                                const PointersFollowed& following, std::vector<RootedPlace>& places)
        {
            const llvm::Function* callee = call.getCalledFunction();
            if (callee == nullptr || callee->isDeclaration() || callee->isInterposable() ||
                ConcurrencySymbolClassifier::isStandardLibrary(*callee))
                return false;
            // Its parameters may be followed already, for another call.
            PointersFollowed others = following;
            std::erase_if(others,
                          [callee](const auto& followed)
                          {
                              const auto* parameter =
                                  llvm::dyn_cast<llvm::Argument>(followed.first);
                              return parameter != nullptr && parameter->getParent() == callee;
                          });
            const auto into =
                [&](const llvm::Function& function) -> std::optional<std::vector<CallInto>>
            {
                return &function == callee ? std::vector{CallInto{.call = &call}}
                                           : callsInto(function);
            };
            return llvm::all_of(
                *callee,
                [&](const llvm::BasicBlock& block)
                {
                    const auto* exit = llvm::dyn_cast<llvm::ReturnInst>(block.getTerminator());
                    return exit == nullptr ||
                           collectRootedPlaces(*exit->getReturnValue(), offset, into, layout,
                                               depth + 1, others, places);
                });
        }

        /// The same of the pointer `read` gives, from a static pointer the unit only reads and
        /// writes: wherever any pointer stored there leads. False when it reads another place.
        bool collectPlacesRead(const llvm::LoadInst& read, std::optional<std::int64_t> offset,
                               CallsInto callsInto, const llvm::DataLayout& layout, unsigned depth,
                               const PointersFollowed& following, std::vector<RootedPlace>& places)
        {
            const auto* from = llvm::dyn_cast<llvm::GlobalVariable>(read.getPointerOperand());
            if (from == nullptr || !from->getValueType()->isPointerTy() ||
                !from->hasInitializer() || !addressOnlyAccessed(*from))
                return false;
            PointersFollowed others = following;
            if (!others.insert({from, offset}).second)
                return true;
            // Another unit may call the function storing one there, whatever runs the read.
            const auto into = [&callsInto](const llvm::Function& function)
            {
                return function.hasLocalLinkage() ? callsInto(function)
                                                  : std::optional<std::vector<CallInto>>{};
            };
            return collectRootedPlaces(*from->getInitializer(), offset, into, layout, depth + 1,
                                       others, places) &&
                   llvm::all_of(from->users(),
                                [&](const llvm::User* user)
                                {
                                    const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                                    return store != nullptr
                                               ? collectRootedPlaces(*store->getValueOperand(),
                                                                     offset, into, layout,
                                                                     depth + 1, others, places)
                                               : llvm::isa<llvm::LoadInst>(user);
                                });
        }

        bool collectRootedPlaces(const llvm::Value& pointer, std::optional<std::int64_t> offset,
                                 CallsInto callsInto, const llvm::DataLayout& layout,
                                 unsigned depth, PointersFollowed& following,
                                 std::vector<RootedPlace>& places)
        {
            // Past a variable index the distance is lost: the place may lie anywhere past the
            // object.
            std::vector<std::pair<const llvm::Value*, std::optional<std::int64_t>>> bases;
            if (const auto pointed = placesPointed(pointer, /*width=*/0, layout))
                for (const PointedPlace& place : *pointed)
                    bases.emplace_back(place.base, offset.has_value() && place.array == 0
                                                       ? std::optional(place.offset + *offset)
                                                       : std::nullopt);
            else
            {
                llvm::SmallVector<const llvm::Value*, 4> objects;
                llvm::getUnderlyingObjects(&pointer, objects);
                for (const llvm::Value* object : objects)
                {
                    const auto place = constantOffsetFrom(*object, 0, layout);
                    bases.emplace_back(place.has_value() ? place->first : object, std::nullopt);
                }
            }
            for (const auto& [base, at] : bases)
            {
                if (llvm::isa<llvm::ConstantPointerNull>(base) || llvm::isa<llvm::UndefValue>(base))
                    continue;
                if (llvm::isa<llvm::Function>(base) || llvm::isa<llvm::GlobalVariable>(base) ||
                    llvm::isa<llvm::AllocaInst>(base) || isAllocation(base))
                {
                    places.push_back(RootedPlace{.object = base, .offset = at});
                    continue;
                }
                const auto* parameter = llvm::dyn_cast<llvm::Argument>(base);
                if (parameter == nullptr)
                {
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(base);
                    const auto* read = llvm::dyn_cast<llvm::LoadInst>(base);
                    if (std::vector<RootedPlace> given;
                        depth < kMaxRootFrames &&
                        ((call != nullptr && collectPlacesGiven(*call, at, callsInto, layout, depth,
                                                                following, given)) ||
                         (read != nullptr && collectPlacesRead(*read, at, callsInto, layout, depth,
                                                               following, given))))
                        llvm::append_range(places, given);
                    else
                        places.push_back(RootedPlace{.offset = at, .through = base});
                    continue;
                }
                if (depth >= kMaxRootFrames)
                    return false;
                if (!following.insert({parameter, at}).second)
                    continue;
                const std::optional<std::vector<CallInto>> calls =
                    callsInto(*parameter->getParent());
                if (!calls.has_value())
                    return false;
                // A function no call here runs, as `main`, is handed what nothing here names.
                if (calls->empty())
                    places.push_back(RootedPlace{.offset = at, .through = parameter});
                for (const CallInto& into : *calls)
                {
                    constexpr unsigned kThreadArgumentOperand = 3;
                    constexpr unsigned kDestroyedOperand = 1;
                    const unsigned operand = into.startsThread     ? kThreadArgumentOperand
                                             : into.destroysAtExit ? kDestroyedOperand
                                                                   : parameter->getArgNo();
                    if (((into.startsThread || into.destroysAtExit) &&
                         parameter->getArgNo() != 0) ||
                        operand >= into.call->arg_size())
                        return false;
                    if (!collectRootedPlaces(*into.call->getArgOperand(operand), at, callsInto,
                                             layout, depth + 1, following, places))
                        return false;
                }
                following.erase({parameter, at});
            }
            return true;
        }

        /// Adds to `functions` those `constant` holds, as a table does. False when it holds what
        /// may lead to another.
        bool holdsFunctions(const llvm::Constant& constant,
                            std::vector<const llvm::Function*>& functions)
        {
            if (llvm::isa<llvm::ConstantAggregate>(constant))
                return llvm::all_of(
                    constant.operands(), [&](const llvm::Use& part)
                    { return holdsFunctions(*llvm::cast<llvm::Constant>(part), functions); });
            const auto* function = llvm::dyn_cast<llvm::Function>(&constant);
            if (function != nullptr)
                functions.push_back(function);
            return function != nullptr ||
                   llvm::isa<llvm::ConstantData, llvm::GlobalVariable>(constant);
        }

        /// The functions `pointer`, one to a function or to the local or the constant one is kept
        /// in, may lead to, null for any nothing here names: followed as `rootedPlaces` does, and
        /// read in a constant table wherever the read falls in it.
        std::vector<const llvm::Function*> functionsLedTo(const llvm::Value& pointer,
                                                          CallsInto callsInto,
                                                          const llvm::DataLayout& layout)
        {
            std::vector<const llvm::Function*> functions;
            if (const auto* local = llvm::dyn_cast<llvm::AllocaInst>(&pointer))
            {
                for (const llvm::Use& use : local->uses())
                {
                    const auto* store = llvm::dyn_cast<llvm::StoreInst>(use.getUser());
                    const auto* call = llvm::dyn_cast<llvm::CallBase>(use.getUser());
                    if (store != nullptr && store->getPointerOperand() == local &&
                        !llvm::isa<llvm::AllocaInst>(store->getValueOperand()))
                        llvm::append_range(functions, functionsLedTo(*store->getValueOperand(),
                                                                     callsInto, layout));
                    else if (call != nullptr ? (!llvm::isa<llvm::IntrinsicInst>(call) ||
                                                llvm::isa<llvm::MemIntrinsic>(call)) &&
                                                   !ConcurrencySymbolClassifier::takesFunction(
                                                       *call, call->getArgOperandNo(&use))
                                             : !llvm::isa<llvm::LoadInst>(use.getUser()))
                        functions.push_back(nullptr);
                }
                return functions;
            }
            PointersFollowed following;
            std::vector<RootedPlace> places;
            if (!collectRootedPlaces(pointer, 0, callsInto, layout, 0, following, places))
                return {nullptr};
            for (const RootedPlace& place : places)
            {
                // A number other than an address, as SIG_IGN, names no code.
                if (const auto* number = llvm::dyn_cast_or_null<llvm::ConstantExpr>(place.through);
                    number != nullptr && llvm::isa<llvm::ConstantInt>(number->getOperand(0)))
                    continue;
                const auto* read = llvm::dyn_cast_or_null<llvm::LoadInst>(place.through);
                const llvm::Value* from =
                    read != nullptr ? read->getPointerOperand() : place.object;
                const auto* table =
                    from != nullptr
                        ? llvm::dyn_cast<llvm::GlobalVariable>(llvm::getUnderlyingObject(from))
                        : nullptr;
                if (table == nullptr || !table->isConstant() ||
                    !table->hasDefinitiveInitializer() ||
                    !holdsFunctions(*table->getInitializer(), functions))
                    functions.push_back(llvm::dyn_cast_or_null<llvm::Function>(place.object));
            }
            return functions;
        }
    } // namespace

    std::optional<std::vector<RootedPlace>> rootedPlaces(const llvm::Value& pointer,
                                                         std::int64_t offset, CallsInto callsInto,
                                                         const llvm::DataLayout& layout)
    {
        PointersFollowed following;
        std::vector<RootedPlace> places;
        if (!collectRootedPlaces(pointer, offset, callsInto, layout, 0, following, places))
            return std::nullopt;
        // No object lies in a function.
        std::erase_if(places, [](const RootedPlace& place)
                      { return llvm::isa_and_nonnull<llvm::Function>(place.object); });
        return places;
    }

    bool rootedPlacesMayOverlap(const RootedPlace& first, std::optional<std::uint64_t> firstSize,
                                const RootedPlace& second, std::optional<std::uint64_t> secondSize,
                                const ConcurrencySymbolClassifier& classifier,
                                const GlobalAddressKeeping* globals)
    {
        if (first.object == nullptr && second.object == nullptr)
            return true;
        if (first.object == nullptr || second.object == nullptr)
            return KeptAddresses(classifier, globals)
                .keeps(*(first.object != nullptr ? first.object : second.object));
        if (first.object != second.object)
            return false;
        if (!first.offset.has_value() || !second.offset.has_value() || !firstSize.has_value() ||
            !secondSize.has_value())
            return true;
        return *first.offset < *second.offset + static_cast<std::int64_t>(*secondSize) &&
               *second.offset < *first.offset + static_cast<std::int64_t>(*firstSize);
    }

    std::optional<PlacesInOneObject> placesInOneObject(const llvm::Value& first,
                                                       const llvm::Value& second,
                                                       const llvm::DataLayout& layout)
    {
        const auto one = constantOffsetFrom(first, 0, layout);
        const auto other = constantOffsetFrom(second, 0, layout);
        if (!one.has_value() || !other.has_value() || one->first != other->first)
            return std::nullopt;
        return PlacesInOneObject{.first = one->second,
                                 .second = other->second,
                                 .firstSize = handleSize(first, layout),
                                 .secondSize = handleSize(second, layout)};
    }

    bool rewritesHandleInOneObject(const HandleAliasQuestion& question, std::int64_t handleAt,
                                   std::int64_t handedAt, std::optional<std::uint64_t> sizeAtCall,
                                   ParameterFootprints& footprints)
    {
        if (question.byUnknownCode)
            return true;
        std::optional<std::uint64_t> size = question.size;
        if (!size.has_value() && question.handle.offset == 0)
            size = sizeAtCall;
        if (!size.has_value() || !question.handle.offset.has_value() ||
            !question.handed.offset.has_value())
            return true;
        const std::int64_t begin = handleAt + *question.handle.offset;
        const ParameterFootprint::Range bytes{
            .begin = begin, .end = begin + static_cast<std::int64_t>(*size), .isAtomic = false};
        return questionMayWrite(question, handedAt + *question.handed.offset, bytes, footprints);
    }

    bool creationMayReplaceOwnHandle(const llvm::CallBase& creation, CallKind kind,
                                     const llvm::Function* entry, ParameterFootprints& footprints)
    {
        const OwnHandleRewrite rewrite = ownHandleRewriteBy(creation, kind, entry, footprints);
        return rewrite.always || !rewrite.ifCallersAlias.empty();
    }

    ThreadCompletionMap collectThreadCompletions(const llvm::Module& module,
                                                 const ConcurrencySymbolClassifier& classifier,
                                                 LlvmFunctionAnalysisProvider& analyses,
                                                 const JoiningHelpers& helpers)
    {
        ThreadCompletionMap result;
        const HeldMemberAnalysis held(module);
        const std::unordered_set<const llvm::Function*> possibleStarters =
            possibleThreadStarters(module, classifier);
        ParameterFootprints footprints(classifier, module.getDataLayout(), {},
                                       /*heldToTheLanguage=*/true);
        MemberJoins members{.held = held,
                            .helpers = helpers,
                            .possibleStarters = possibleStarters,
                            .footprints = footprints,
                            .byFunction = {}};
        collectMemberJoins(module, members);
        const VectorHelpers joining =
            collectVectorHelpers(module, classifier, analyses, helpers, members);
        const std::unordered_set<const llvm::Function*> starters =
            threadStarters(module, classifier);
        for (const llvm::Function& function : module)
        {
            std::vector<const llvm::CallBase*> creates;
            for (const llvm::BasicBlock& block : function)
                for (const llvm::Instruction& instruction : block)
                    if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction))
                    {
                        const auto kind = classifier.classify(*call);
                        if (kind == CallKind::PThreadCreate || kind == CallKind::StdThreadCtor)
                            creates.push_back(call);
                    }
            std::vector<const llvm::CallBase*> fillCalls;
            std::vector<const llvm::CallBase*> emplaces;
            for (const llvm::Instruction& instruction : llvm::instructions(function))
                if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction))
                {
                    if (joining.fillers.contains(call->getCalledFunction()))
                        fillCalls.push_back(call);
                    else if (emplacesThread(*call, starters, classifier))
                        emplaces.push_back(call);
                }
            if (creates.empty() && fillCalls.empty() && emplaces.empty())
                continue;
            // Only the match of a creation to its join below reads a join of an object's member at
            // a nonzero offset: every other proof reads a site's operand as the handle itself.
            const std::vector<JoinSite> allJoins =
                joinSites(function, classifier, helpers, &members, /*atOffsets=*/true);
            std::vector<JoinSite> joins;
            llvm::copy_if(allJoins, std::back_inserter(joins),
                          [](const JoinSite& join) { return join.offset == 0; });
            std::vector<const llvm::CallBase*> handOffs;
            for (const llvm::BasicBlock& block : function)
                for (const llvm::Instruction& instruction : block)
                    if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                        call != nullptr && (joining.vectors.contains(call->getCalledFunction()) ||
                                            joining.ranges.contains(call->getCalledFunction())))
                        handOffs.push_back(call);
            if (allJoins.empty() && handOffs.empty())
                continue;
            const auto& dominators = analyses.getDominatorTree(function);
            const auto& loops = analyses.getLoopInfo(function);
            SpawnFills fills;
            for (const auto* create : creates)
            {
                if (create->arg_empty())
                    continue;
                const llvm::CallBase& writer = handleWriter(*create, classifier);
                if (std::optional<SlotRange> filled = slotsFilled(
                        *create, writer, classifier.classify(*create), loops, dominators))
                    fills.emplace(&writer, *filled);
            }
            // A thread moved into a vector is joined through the vector: the local it was started
            // into is empty past the move, and no join below names it. A call filling a local
            // vector with every thread it leaves running both starts them and moves them in.
            const llvm::DataLayout& layout = module.getDataLayout();
            std::vector<MovedIn> movedIn;
            for (const auto* create : creates)
            {
                const llvm::CallBase* insertion =
                    create->arg_empty() ? nullptr : insertionTaking(*create, classifier);
                if (const std::optional<ContainerPlace> container =
                        insertion != nullptr ? placeOf(insertion->getArgOperand(0), layout)
                                             : std::nullopt)
                    movedIn.push_back(
                        MovedIn{.start = create, .insertion = insertion, .container = *container});
            }
            // An `emplace_back` building its thread in place starts it in the sequence: the call
            // is its start and its insertion at once.
            for (const llvm::CallBase* call : emplaces)
                if (const std::optional<ContainerPlace> container =
                        placeOf(call->getArgOperand(0), layout))
                    movedIn.push_back(
                        MovedIn{.start = call, .insertion = call, .container = *container});
            for (const llvm::CallBase* call : fillCalls)
                for (const ContainerPlace& container : vectorsHandedTo(*call, joining.fillers))
                    if (llvm::isa<llvm::AllocaInst>(container.object))
                        movedIn.push_back(
                            MovedIn{.start = call, .insertion = call, .container = container});
            for (const MovedIn& moved : movedIn)
            {
                const llvm::CallBase& start = *moved.start;
                auto proves = [&](const std::optional<JoinSuccess>& ended)
                {
                    if (!ended || !completionCoversReturns(start, *ended))
                        return false;
                    result.emplace(&start, ThreadCompletion{.ended = ended});
                    return true;
                };
                bool proven = false;
                for (const JoinSite& join : joins)
                {
                    proven =
                        proven ||
                        proves(insertedThreadsCompletion(start, *moved.insertion, moved.container,
                                                         join, loops, dominators, joining));
                    // The element back() or front() reads is told among single insertions alone: a
                    // creation moved in, or a thread built in place, but not a call filling the
                    // vector with any number of them.
                    proven = proven || (!llvm::is_contained(fillCalls, &start) &&
                                        proves(accessedElementCompletion(start, *moved.insertion,
                                                                         join, dominators)));
                }
                for (const llvm::CallBase* call : handOffs)
                    for (const HandOff& handOff : handOffsOf(*call, joining, dominators))
                        proven =
                            proven ||
                            proves(handedThreadsCompletion(start, *moved.insertion, moved.container,
                                                           *call, handOff, joining, dominators));
            }
            for (const auto* create : creates)
                for (const JoinSite& join : allJoins)
                {
                    if (create->arg_empty())
                        continue;
                    if (join.offset == 0)
                        if (const std::optional<ThreadCompletion> completion = loopCompletion(
                                *create, handleWriter(*create, classifier), join, fills, loops,
                                dominators, classifier, members, analyses))
                        {
                            result.emplace(create, *completion);
                            break;
                        }
                    if (loops.getLoopFor(create->getParent()) != nullptr)
                        continue;
                    const llvm::CallBase& writer = handleWriter(*create, classifier);
                    const auto first = canonicalStorageGroupId(*writer.getArgOperand(0));
                    const auto second = canonicalStorageGroupId(join.handle());
                    const auto* createAddress = handleAddress(*writer.getArgOperand(0), false);
                    const auto* joinAddress = handleAddress(join.handle(), join.byValue);
                    // Wildcard storage-group indices cannot establish handle identity.
                    bool sameAddress = createAddress && createAddress == joinAddress;
                    const auto* createGep =
                        llvm::dyn_cast_or_null<llvm::GEPOperator>(createAddress);
                    const auto* joinGep = llvm::dyn_cast_or_null<llvm::GEPOperator>(joinAddress);
                    if (createGep && joinGep && createGep->hasAllConstantIndices() &&
                        joinGep->hasAllConstantIndices() && first && first == second)
                        sameAddress = true;
                    // A join names the handle itself only at no offset into what it is handed.
                    // Otherwise, as for any address, the handle is the value the address is a
                    // constant offset from and that offset, the join's own added.
                    const bool named = join.offset == 0 && sameAddress && first && first == second;
                    const auto created = createAddress != nullptr
                                             ? constantOffsetFrom(*createAddress, 0, layout)
                                             : std::nullopt;
                    const auto joined = joinAddress != nullptr
                                            ? constantOffsetFrom(*joinAddress, join.offset, layout)
                                            : std::nullopt;
                    const bool located = created && joined && *created == *joined;
                    // Another creation storing at the handle leaves the join's thread ambiguous. It
                    // is told by the storage group, and by the same location a match may rest on:
                    // a creation writing there through another spelling of the address is no less
                    // one.
                    bool overwritten = false;
                    for (const auto* other : creates)
                    {
                        if (other == create || other->arg_empty())
                            continue;
                        const llvm::Value& stored =
                            *handleWriter(*other, classifier).getArgOperand(0);
                        const auto* storedAddress = handleAddress(stored, false);
                        if (canonicalStorageGroupId(stored) == first ||
                            (created && storedAddress != nullptr &&
                             constantOffsetFrom(*storedAddress, 0, layout) == created))
                            overwritten = true;
                    }
                    JoinProof through = JoinProof::Unchanged;
                    if (!overwritten && (named || located) &&
                        arrayStorageUnchanged(writer, join, nullptr, dominators, classifier,
                                              members, analyses, &through) &&
                        dominators.dominates(&writer, join.call) &&
                        completionCoversReturns(*create, *join.call))
                    {
                        ThreadCompletion completion;
                        // The thread is followed into a function making the join only where that
                        // function changes the storage once a join of it has certainly waited.
                        if (through != JoinProof::ChangedAfter)
                            completion.joinedBy = join.call;
                        if (join.success.has_value() &&
                            completionCoversReturns(*create, *join.success))
                            completion.ended = join.success;
                        result.emplace(create, completion);
                        break;
                    }
                }
        }
        return result;
    }
} // namespace ctrace::concurrency::internal::analysis
