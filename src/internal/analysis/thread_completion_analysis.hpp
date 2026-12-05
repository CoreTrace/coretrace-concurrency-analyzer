// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "concurrency_symbol_classifier.hpp"

#include <cstdint>
#include <optional>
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
    class Instruction;
    class Loop;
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
    /// the function's own locals: `at` included when a cycle brings it back.
    [[nodiscard]] bool mayWriteOutsideLocalsBefore(const llvm::Instruction& at);

    /// The pointer one store left in the `size` bytes `offset` bytes into `object`, a local of
    /// the function making `call`, when `call` hands the local on. The local's address goes
    /// nowhere but into its own bytes, never read back here, and to `call`: no instruction
    /// unseen here, in this thread or another, can write it before the call. The store
    /// covers those bytes exactly, comes ahead of `call` on every path, and no other write
    /// to them can follow it before the call, which a cycle would bring back. Null otherwise.
    [[nodiscard]] const llvm::Value* storedBefore(const llvm::AllocaInst& object,
                                                  std::int64_t offset, std::uint64_t size,
                                                  const llvm::CallBase& call,
                                                  const llvm::DataLayout& layout,
                                                  const llvm::DominatorTree& dominators);

    /// The value the pointer `address` is a constant number of bytes past, and that number,
    /// `extra` added: through the locals unoptimized code keeps a pointer in, as
    /// `invariantValue` follows them, and the in-bounds offsets the data layout computes
    /// exactly. Any step LLVM cannot compute exactly stops there, so the value found is the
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

    /// Whether `creation` hands the thread it starts on `entry` a pointer that may point into the
    /// storage of the handle it fills, where `threadMayReplaceHandle` says that thread may write
    /// the handle. A handle whose place is unknown counts as such. A pointer may point into the
    /// storage when it is formed from it, at a constant place or among the objects a pointer whose
    /// place is unknown may come from, or, for a local whose address has escaped, when it is read
    /// from memory.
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
