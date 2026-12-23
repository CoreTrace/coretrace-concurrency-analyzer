// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "internal/analysis/facts.hpp"
#include "internal/analysis/ir_utils.hpp"
#include "internal/analysis/lock_wrapper_summaries.hpp"
#include "internal/analysis/thread_completion_analysis.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace llvm
{
    class GlobalValue;
} // namespace llvm

namespace ctrace::concurrency::internal::analysis
{
    struct TUFacts;

    /// Cross-translation-unit identity of a global value.
    ///
    /// `GlobalValue::getGlobalIdentifier` qualifies local-linkage symbols with the module that
    /// defines them, so two `static int counter` in different files stay distinct. Joining them
    /// by plain name would merge unrelated objects, which for a race detector invents a conflict
    /// between threads that share nothing.
    [[nodiscard]] std::string programSymbol(const llvm::GlobalValue& value);

    /// What one translation unit contributes to the whole-program view, and what it needs back.
    ///
    /// A translation unit sees only part of the program: it spawns a thread whose entry is
    /// defined elsewhere, or reads a global declared `extern` here and defined there. Both are
    /// dropped by the single-unit analysis, which is right on its own and wrong for a project.
    /// This index carries just enough across the boundary to repair those two blind spots.
    ///
    /// It is built from facts alone and answers by program symbol, so a unit's module may be
    /// gone by the time its facts are indexed or queried.
    class ProgramSymbolIndex
    {
      public:
        /// Records what a unit defines and what it spawns, reading the spawn counts from the
        /// facts its own single-unit analysis produced. Safe to call per unit in any order; the
        /// result does not depend on it. `unit` tells the units apart: the functions a unit
        /// shows are counted once for it, however often it is added.
        void addUnit(std::size_t unit, const TUFacts& facts);

        /// True when some translation unit passes this function to a thread creation API, even
        /// if the spawn site is in another unit.
        [[nodiscard]] bool isThreadEntry(const std::string& symbol) const;

        /// Instances that can run at once program-wide, and whether any spawn sits in a loop.
        /// Two threads running the same entry race with each other, and that fact may only be
        /// visible from the unit holding `main`.
        [[nodiscard]] std::size_t spawnCount(const std::string& symbol) const;
        [[nodiscard]] bool spawnedInLoop(const std::string& symbol) const;

        /// True when this function appears in more than one unit, declared or defined: one
        /// calls it, starts it or takes its address, on whatever it passes, and so does one
        /// defining a copy of its own, as every unit using an inline function does. Asked by a
        /// unit defining it, another unit may run it. A function local to a unit is one per
        /// unit: its symbol names the unit's file.
        [[nodiscard]] bool appearsInSeveralUnits(const std::string& symbol) const;

        /// What the calls units other than `unit` make to this function pass it. A unit reports
        /// its calls to the functions it only declares, and to its copies of those another unit
        /// may define too, as an inline function: the calls a unit makes to its own definition
        /// are its own to judge (#241).
        [[nodiscard]] std::vector<const CallArgumentAliasing*>
        callsElsewhere(const std::string& symbol, std::size_t unit) const;

        /// True when a unit other than `unit` uses this function's address otherwise than to
        /// call it, so that it may call the function with anything where no call shows (#241).
        [[nodiscard]] bool calledUnseenElsewhere(const std::string& symbol, std::size_t unit) const;

        /// True when a unit other than `unit` calls this function, from where a call shows or not.
        [[nodiscard]] bool calledElsewhere(const std::string& symbol, std::size_t unit) const;

        /// The entries that may run where units other than `unit` call this function from their
        /// initial thread, or nothing when none of them does: the function then runs on the
        /// initial thread among those threads (#241).
        [[nodiscard]] std::optional<ThreadEntrySet>
        entriesWhereInitialThreadCallsElsewhere(const std::string& symbol, std::size_t unit) const;

        /// The globals another unit than `unit` keeps the address of where it can be read back
        /// (#241).
        [[nodiscard]] std::unordered_set<std::string> globalsKeptElsewhere(std::size_t unit) const;

        /// What this function writes by other ways than the pointers it is handed, with what
        /// the functions it calls or starts a thread on write in turn, as the units defining them
        /// tell: every definition of a symbol may be the one that runs. Nothing when no unit
        /// defines the function; a function it calls that no unit defines may write anything
        /// (#241).
        [[nodiscard]] std::optional<WritesAside> writesAsideOf(const std::string& symbol) const;

        /// True when some unit of the program starts a thread. A `fork` is judged against the
        /// whole program, not against the unit it happens to sit in: the unit that forks and the
        /// unit that spawns are routinely different files.
        [[nodiscard]] bool programCreatesThreads() const noexcept
        {
            return !spawnSitesByEntry_.empty();
        }

        /// True when some unit of the program collects its terminated children. Like the
        /// threads a fork is judged against, the wait is routinely in another file than the
        /// fork: a helper that owns the child's pid.
        [[nodiscard]] bool programReapsChildren() const noexcept
        {
            return reapsChildren_;
        }

        /// True when a global declared here has a definition in another unit, so accesses to it
        /// describe real shared state rather than an unresolved symbol.
        [[nodiscard]] bool isDefinedSomewhere(const std::string& symbol) const;

        /// Lock effects of a helper defined in some other unit, or null when no unit
        /// summarises it.
        [[nodiscard]] const std::vector<ParameterLockEffect>*
        lockSummaryFor(const std::string& symbol) const;

        /// True when some unit joins or detaches the thread handle held in this global.
        [[nodiscard]] bool resolvesHandleElsewhere(const std::string& symbol) const;

        /// The parameters a helper defined in some other unit joins on every normal return, or
        /// null when no unit summarises it as joining any.
        [[nodiscard]] const std::vector<JoinedParameter>*
        joinedParametersOf(const std::string& symbol) const;

        [[nodiscard]] const ProgramDefinedGlobals& definedGlobals() const noexcept
        {
            return definedGlobals_;
        }

        [[nodiscard]] bool empty() const noexcept
        {
            return spawnSitesByEntry_.empty() && definedGlobals_.empty() &&
                   lockSummariesBySymbol_.empty();
        }

      private:
        struct EntrySpawns
        {
            std::size_t instanceCount = 0;
            bool insideLoop = false;
        };

        /// The first unit a function appears in, and whether another one shows it too.
        struct FunctionUnits
        {
            std::size_t first = 0;
            bool several = false;
        };

        std::unordered_map<std::string, EntrySpawns> spawnSitesByEntry_;
        std::unordered_map<std::string, FunctionUnits> unitsByFunction_;
        ProgramDefinedGlobals definedGlobals_;
        std::unordered_map<std::string, std::vector<ParameterLockEffect>> lockSummariesBySymbol_;
        std::unordered_set<std::string> resolvedHandleSymbols_;
        std::unordered_map<std::string, std::vector<JoinedParameter>> joiningHelpersBySymbol_;
        struct UnitCall
        {
            std::size_t unit = 0;
            CallArgumentAliasing call;
        };
        std::unordered_map<std::string, std::vector<UnitCall>> callsBySymbol_;
        std::unordered_map<std::string, std::unordered_set<std::size_t>> unitsCallingUnseen_;
        std::unordered_map<std::string, std::vector<std::pair<std::size_t, ThreadEntrySet>>>
            initialThreadCallers_;
        /// The units keeping the address of each global.
        std::unordered_map<std::string, std::unordered_set<std::size_t>> globalKeepers_;
        std::unordered_map<std::string, WritesAside> writesAsideBySymbol_;
        bool reapsChildren_ = false;
    };
} // namespace ctrace::concurrency::internal::analysis
