// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "facts.hpp"
#include "thread_completion_analysis.hpp"

#include <cstddef>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace llvm
{
    class CallBase;
    class Function;
    class Instruction;
    class Module;
} // namespace llvm

namespace ctrace::concurrency::internal::analysis
{
    class ConcurrencySymbolClassifier;
    class LlvmFunctionAnalysisProvider;
    class ProgramSymbolIndex;
    struct DirectCallSite;

    struct TaskConcurrencyResult
    {
        /// Functions executed by the initial thread, reached from `main` through direct calls.
        std::unordered_set<std::string> rootTaskFunctions;
        /// Spawned entries already running when an instruction of a root-task function executes.
        /// An instruction placed before any spawn, or after the matching join, maps to an empty set
        /// and therefore races with nothing.
        std::unordered_map<const llvm::Instruction*, ThreadEntrySet> liveEntriesAtInstruction;
        /// The part of `liveEntriesAtInstruction` the instruction's function started, itself or
        /// through the calls it made, rather than received running from its callers: a call to the
        /// function brings none of these, so they run beside the instruction at every call.
        std::unordered_map<const llvm::Instruction*, ThreadEntrySet> startedEntriesAtInstruction;
        /// Entries whose lifetimes are provably disjoint: of every instance of one and every
        /// instance of the other, one is joined before the other is spawned.
        std::unordered_set<EntryPair, EntryPairHash> sequencedEntryPairs;
        /// Entries a function starts and does not wait for, so its caller keeps running beside
        /// them once the call returns. An object that owns its thread is the usual source: the
        /// constructor spawns, and nothing joins until the destructor.
        std::unordered_map<std::string, ThreadEntrySet> entriesLeftRunningByFunction;
        /// Entries with at least two instances alive at once, established by observing a spawn
        /// while a previous instance of the same entry is still live.
        std::unordered_set<std::string> overlappingSpawnEntries;
        /// In a project-wide run, what the unit's calls to functions it only declares pass them,
        /// and the functions it only declares whose address it uses otherwise than to call them.
        std::vector<CallArgumentAliasing> callArgumentAliasing;
        std::unordered_set<std::string> functionsCalledUnseen;
        /// Functions other units may call whose threads were judged from this unit's calls alone
        /// (#241).
        std::unordered_set<std::string> functionsJudgedFromTheirCalls;
        /// In a project, the globals other units may name whose address this unit keeps where it
        /// can be read back, and those this unit judged no unit keeps the address of, by program
        /// symbol (#241).
        std::unordered_set<std::string> globalsWithKeptAddress;
        std::unordered_set<std::string> globalsJudgedNotKept;
        /// In a project, what each function this unit defines writes by other ways than the
        /// pointers it is handed, and the functions without a body here this unit's threads call
        /// that it took for unknown code, by program symbol (#241).
        std::unordered_map<std::string, WritesAside> writesAsideByFunction;
        std::unordered_set<std::string> functionsTakenForUnknownCode;
        /// In a project, the functions another unit may define that this unit's initial thread
        /// calls, by function id, each with the entries that may run at one of those calls, by
        /// program symbol (#241).
        std::unordered_map<std::string, ThreadEntrySet> initialThreadCallsToOtherUnits;
        /// The functions that return the identifier of a thread they leave running, each with
        /// where that value comes from there: the spawn starting the thread, or the call whose
        /// result the function returns.
        std::unordered_map<const llvm::Function*, const llvm::Instruction*>
            returnedIdentifierOrigins;
        /// The joins of an identifier a call returns, each with that call: past the join, once it
        /// succeeds, the thread the value identifies has ended.
        std::vector<std::pair<const llvm::CallBase*, const llvm::CallBase*>>
            joinsOfReturnedIdentifiers;
    };

    /// Builds the may-happen-in-parallel relation of the translation unit. Unlike a plain
    /// reachability query, it models the initial thread as a task and uses spawn/join dominance to
    /// bound each spawned task's lifetime.
    class TaskConcurrencyAnalyzer
    {
      public:
        explicit TaskConcurrencyAnalyzer(const ConcurrencySymbolClassifier& classifier,
                                         LlvmFunctionAnalysisProvider& analyses);

        /// `program` is the whole-program view of a project-wide run, null for a unit analysed
        /// alone. With it, entries are counted even when their body lives in another unit, as
        /// ThreadSpawnDetector does: whether two instances of an entry overlap is only
        /// observable here, at the spawn sites. It also tells what the other units, all but
        /// `unit`, the place of this one, pass the functions of this unit they call.
        [[nodiscard]] TaskConcurrencyResult
        analyze(const llvm::Module& module, const std::vector<DirectCallSite>& directCallSites,
                const ThreadCompletionMap& completions, const ProgramSymbolIndex* program = nullptr,
                std::size_t unit = 0) const;

      private:
        /// The functions this unit only declares that its initial thread calls, each with the
        /// entries running at one of those calls, for the unit defining it (#241).
        void reportInitialThreadCalls(const llvm::Module& module,
                                      TaskConcurrencyResult& result) const;

        const ConcurrencySymbolClassifier& classifier_;
        LlvmFunctionAnalysisProvider& analyses_;
    };
} // namespace ctrace::concurrency::internal::analysis
