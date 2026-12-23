// SPDX-License-Identifier: Apache-2.0
#include "program_symbol_index.hpp"

#include "internal/analysis/facts.hpp"

#include <llvm/IR/GlobalValue.h>

#include <algorithm>

namespace ctrace::concurrency::internal::analysis
{
    std::string programSymbol(const llvm::GlobalValue& value)
    {
        return value.getGlobalIdentifier();
    }

    void ProgramSymbolIndex::addUnit(std::size_t unit, const TUFacts& facts)
    {
        const ProgramSymbolFacts& program = facts.program;
        definedGlobals_.insert(program.definedGlobals.begin(), program.definedGlobals.end());
        for (const auto& [functionId, symbol] : program.functionSymbolsById)
        {
            const auto [units, firstSeen] =
                unitsByFunction_.try_emplace(symbol, FunctionUnits{.first = unit});
            if (!firstSeen && units->second.first != unit)
                units->second.several = true;
        }
        reapsChildren_ = reapsChildren_ || facts.reapsChildProcesses;

        // `entryConcurrency` is already corrected by this unit's own may-happen-in-parallel
        // analysis: two spawns on mutually exclusive branches count as one instance. Re-counting
        // spawn calls here would discard that verdict and report races the unit had ruled out.
        for (const std::string& handleGroupId : facts.resolvedGlobalHandleIds)
        {
            if (const auto it = program.handleSymbolsByGroupId.find(handleGroupId);
                it != program.handleSymbolsByGroupId.end())
            {
                resolvedHandleSymbols_.insert(it->second);
            }
        }

        for (const auto& [helperFunctionId, parameterEffects] : facts.lockWrapperSummaries)
        {
            const auto it = program.functionSymbolsById.find(helperFunctionId);
            if (it != program.functionSymbolsById.end() &&
                !program.declaredFunctions.contains(it->second))
            {
                lockSummariesBySymbol_.emplace(it->second, parameterEffects);
            }
        }

        for (const auto& [helperFunctionId, joinedParameters] : facts.joiningHelpers)
        {
            const auto it = program.functionSymbolsById.find(helperFunctionId);
            if (it != program.functionSymbolsById.end() &&
                !program.declaredFunctions.contains(it->second))
            {
                joiningHelpersBySymbol_.emplace(it->second, joinedParameters);
            }
        }

        // A unit reports its calls to the functions another unit may define or hold a copy of: each
        // unit judging its own definition reads what the others hand theirs.
        const auto symbolOf = [&program](const std::string& functionId) -> const std::string*
        {
            const auto it = program.functionSymbolsById.find(functionId);
            return it == program.functionSymbolsById.end() ? nullptr : &it->second;
        };
        for (const CallArgumentAliasing& call : facts.callArgumentAliasing)
        {
            if (const std::string* symbol = symbolOf(call.calleeFunctionId))
                callsBySymbol_[*symbol].push_back(UnitCall{.unit = unit, .call = call});
        }
        for (const std::string& functionId : facts.functionsCalledUnseen)
        {
            if (const std::string* symbol = symbolOf(functionId))
                unitsCallingUnseen_[*symbol].insert(unit);
        }
        for (const auto& [functionId, entries] : facts.initialThreadCallsToOtherUnits)
        {
            if (const std::string* symbol = symbolOf(functionId))
                initialThreadCallers_[*symbol].emplace_back(unit, entries);
        }
        for (const std::string& global : facts.globalsWithKeptAddress)
            globalKeepers_[global].insert(unit);
        for (const auto& [symbol, written] : facts.writesAsideByFunction)
        {
            const auto [known, first] = writesAsideBySymbol_.try_emplace(symbol, written);
            if (first)
                continue;
            WritesAside& merged = known->second;
            merged.globals.insert(written.globals.begin(), written.globals.end());
            merged.calls.insert(written.calls.begin(), written.calls.end());
            merged.withinArray.insert(written.withinArray.begin(), written.withinArray.end());
            merged.pastPointers = merged.pastPointers || written.pastPointers;
            merged.anywhere = merged.anywhere || written.anywhere;
            // Past a pointer one definition may write anywhere, so may the function.
            for (auto past = merged.past.begin(); past != merged.past.end();)
            {
                const auto also = written.past.find(past->first);
                if (also == written.past.end())
                {
                    past = merged.past.erase(past);
                    continue;
                }
                past->second.insert(also->second.begin(), also->second.end());
                ++past;
            }
        }

        for (const auto& [entryFunctionId, concurrency] : facts.entryConcurrency)
        {
            const auto it = program.functionSymbolsById.find(entryFunctionId);
            if (it == program.functionSymbolsById.end())
                continue;

            EntrySpawns& spawns = spawnSitesByEntry_[it->second];
            // Instances created by different units have no dominance relation to sequence them,
            // so their counts add up.
            spawns.instanceCount += concurrency.staticSpawnCount;
            spawns.insideLoop = spawns.insideLoop || concurrency.hasSpawnInLoop;
        }
    }

    const std::vector<ParameterLockEffect>*
    ProgramSymbolIndex::lockSummaryFor(const std::string& symbol) const
    {
        const auto it = lockSummariesBySymbol_.find(symbol);
        return it == lockSummariesBySymbol_.end() ? nullptr : &it->second;
    }

    bool ProgramSymbolIndex::resolvesHandleElsewhere(const std::string& symbol) const
    {
        return resolvedHandleSymbols_.contains(symbol);
    }

    const std::vector<JoinedParameter>*
    ProgramSymbolIndex::joinedParametersOf(const std::string& symbol) const
    {
        const auto it = joiningHelpersBySymbol_.find(symbol);
        return it == joiningHelpersBySymbol_.end() ? nullptr : &it->second;
    }

    bool ProgramSymbolIndex::isThreadEntry(const std::string& symbol) const
    {
        return spawnSitesByEntry_.contains(symbol);
    }

    std::size_t ProgramSymbolIndex::spawnCount(const std::string& symbol) const
    {
        const auto it = spawnSitesByEntry_.find(symbol);
        return it == spawnSitesByEntry_.end() ? 0 : it->second.instanceCount;
    }

    bool ProgramSymbolIndex::spawnedInLoop(const std::string& symbol) const
    {
        const auto it = spawnSitesByEntry_.find(symbol);
        return it != spawnSitesByEntry_.end() && it->second.insideLoop;
    }

    bool ProgramSymbolIndex::appearsInSeveralUnits(const std::string& symbol) const
    {
        const auto it = unitsByFunction_.find(symbol);
        return it != unitsByFunction_.end() && it->second.several;
    }

    std::vector<const CallArgumentAliasing*>
    ProgramSymbolIndex::callsElsewhere(const std::string& symbol, std::size_t unit) const
    {
        std::vector<const CallArgumentAliasing*> calls;
        if (const auto it = callsBySymbol_.find(symbol); it != callsBySymbol_.end())
        {
            for (const UnitCall& reported : it->second)
            {
                if (reported.unit != unit)
                    calls.push_back(&reported.call);
            }
        }
        return calls;
    }

    bool ProgramSymbolIndex::calledUnseenElsewhere(const std::string& symbol,
                                                   std::size_t unit) const
    {
        const auto it = unitsCallingUnseen_.find(symbol);
        return it != unitsCallingUnseen_.end() &&
               std::any_of(it->second.begin(), it->second.end(),
                           [unit](std::size_t other) { return other != unit; });
    }

    bool ProgramSymbolIndex::calledElsewhere(const std::string& symbol, std::size_t unit) const
    {
        return !callsElsewhere(symbol, unit).empty() || calledUnseenElsewhere(symbol, unit);
    }

    std::optional<ThreadEntrySet>
    ProgramSymbolIndex::entriesWhereInitialThreadCallsElsewhere(const std::string& symbol,
                                                                std::size_t unit) const
    {
        const auto it = initialThreadCallers_.find(symbol);
        if (it == initialThreadCallers_.end())
            return std::nullopt;
        std::optional<ThreadEntrySet> entries;
        for (const auto& [caller, running] : it->second)
        {
            if (caller == unit)
                continue;
            if (!entries.has_value())
                entries.emplace();
            entries->insert(running.begin(), running.end());
        }
        return entries;
    }

    bool ProgramSymbolIndex::isDefinedSomewhere(const std::string& symbol) const
    {
        return definedGlobals_.contains(symbol);
    }

    std::unordered_set<std::string> ProgramSymbolIndex::globalsKeptElsewhere(std::size_t unit) const
    {
        std::unordered_set<std::string> kept;
        for (const auto& [global, keepers] : globalKeepers_)
            if (keepers.size() > (keepers.contains(unit) ? 1U : 0U))
                kept.insert(global);
        return kept;
    }

    std::optional<WritesAside> ProgramSymbolIndex::writesAsideOf(const std::string& symbol) const
    {
        if (!writesAsideBySymbol_.contains(symbol))
            return std::nullopt;
        WritesAside closed;
        closed.past = writesAsideBySymbol_.at(symbol).past;
        closed.withinArray = writesAsideBySymbol_.at(symbol).withinArray;
        std::unordered_set<std::string> seen;
        std::vector<std::string> pending{symbol};
        while (!pending.empty() && !closed.anywhere)
        {
            const std::string next = std::move(pending.back());
            pending.pop_back();
            if (!seen.insert(next).second)
                continue;
            const auto it = writesAsideBySymbol_.find(next);
            if (it == writesAsideBySymbol_.end())
            {
                closed.anywhere = true;
                break;
            }
            closed.globals.insert(it->second.globals.begin(), it->second.globals.end());
            closed.pastPointers = closed.pastPointers || it->second.pastPointers;
            closed.anywhere = closed.anywhere || it->second.anywhere;
            pending.insert(pending.end(), it->second.calls.begin(), it->second.calls.end());
        }
        return closed;
    }
} // namespace ctrace::concurrency::internal::analysis
