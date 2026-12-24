// SPDX-License-Identifier: Apache-2.0
#include "coretrace_concurrency_analysis.hpp"
#include "coretrace_concurrency_analyzer.hpp"
#include "internal/analysis/concurrency_symbol_classifier.hpp"
#include "internal/analysis/cross_tu/program_symbol_index.hpp"
#include "internal/analysis/facts.hpp"
#include "internal/analysis/held_member_analysis.hpp"
#include "internal/analysis/ir_utils.hpp"
#include "internal/analysis/parameter_footprints.hpp"
#include "internal/analysis/thread_completion_analysis.hpp"
#include "internal/ir_loader.hpp"
#include "internal/diagnostics/diagnostic_catalog.hpp"

#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <variant>
#include <vector>

namespace
{
    using ctrace::concurrency::AnalysisOptions;
    using ctrace::concurrency::CompileRequest;
    using ctrace::concurrency::CompileResult;
    using ctrace::concurrency::ConfidenceLevel;
    using ctrace::concurrency::Diagnostic;
    using ctrace::concurrency::DiagnosticReport;
    using ctrace::concurrency::FunctionSummary;
    using ctrace::concurrency::InMemoryIRCompiler;
    using ctrace::concurrency::IRFormat;
    using ctrace::concurrency::RelatedLocation;
    using ctrace::concurrency::RuleId;
    using ctrace::concurrency::SingleTUConcurrencyAnalyzer;

    std::filesystem::path fixturePath(std::string_view relativePath)
    {
        return std::filesystem::path(CORETRACE_PROJECT_SOURCE_DIR) / relativePath;
    }

    bool assertTrue(bool condition, const std::string& message)
    {
        if (condition)
            return true;

        std::cerr << "[FAIL] " << message << "\n";
        return false;
    }

    std::optional<DiagnosticReport> analyzeFixture(std::string_view relativePath,
                                                   AnalysisOptions options = {},
                                                   std::vector<std::string> extraCompileArgs = {})
    {
        llvm::LLVMContext context;
        InMemoryIRCompiler compiler;

        CompileRequest request;
        request.inputFile = fixturePath(relativePath).string();
        request.extraCompileArgs = std::move(extraCompileArgs);
        request.format = IRFormat::BC;

        CompileResult compileResult = compiler.compile(request, context);
        if (!compileResult.success || compileResult.module == nullptr)
        {
            std::cerr << "[FAIL] fixture compile failed for " << relativePath << "\n";
            return std::nullopt;
        }

        SingleTUConcurrencyAnalyzer analyzer(std::move(options));
        return analyzer.analyze(*compileResult.module);
    }

    std::optional<std::string> symbolOf(const Diagnostic& diagnostic)
    {
        const auto it = diagnostic.properties.find("symbol");
        if (it == diagnostic.properties.end())
            return std::nullopt;

        if (const auto* value = std::get_if<std::string>(&it->second))
            return *value;

        return std::nullopt;
    }

    bool locationReferencesFixture(const ctrace::concurrency::SourceLocation& location,
                                   std::string_view fixtureName)
    {
        return location.file.find(fixtureName) != std::string::npos;
    }

    std::optional<std::string> stringPropertyOf(const Diagnostic& diagnostic,
                                                std::string_view propertyName)
    {
        const auto it = diagnostic.properties.find(std::string(propertyName));
        if (it == diagnostic.properties.end())
            return std::nullopt;

        if (const auto* value = std::get_if<std::string>(&it->second))
            return *value;

        return std::nullopt;
    }

    std::optional<std::int64_t> intPropertyOf(const Diagnostic& diagnostic,
                                              std::string_view propertyName)
    {
        const auto it = diagnostic.properties.find(std::string(propertyName));
        if (it == diagnostic.properties.end())
            return std::nullopt;

        if (const auto* value = std::get_if<std::int64_t>(&it->second))
            return *value;

        return std::nullopt;
    }

    std::optional<std::vector<std::string>> stringVectorPropertyOf(const Diagnostic& diagnostic,
                                                                   std::string_view propertyName)
    {
        const auto it = diagnostic.properties.find(std::string(propertyName));
        if (it == diagnostic.properties.end())
            return std::nullopt;

        if (const auto* value = std::get_if<std::vector<std::string>>(&it->second))
            return *value;

        return std::nullopt;
    }

    bool stringVectorPropertyContains(const Diagnostic& diagnostic, std::string_view propertyName,
                                      std::string_view expected)
    {
        const std::optional<std::vector<std::string>> values =
            stringVectorPropertyOf(diagnostic, propertyName);
        if (!values.has_value())
            return false;

        return std::find(values->begin(), values->end(), expected) != values->end();
    }

    bool hasDiagnosticForSymbol(const DiagnosticReport& report, std::string_view symbol)
    {
        return std::any_of(report.diagnostics.begin(), report.diagnostics.end(),
                           [symbol](const auto& diagnostic)
                           {
                               const std::optional<std::string> value = symbolOf(diagnostic);
                               return value.has_value() && *value == symbol;
                           });
    }

    const Diagnostic* findFirstDiagnosticForRule(const DiagnosticReport& report, RuleId ruleId)
    {
        const auto it = std::find_if(report.diagnostics.begin(), report.diagnostics.end(),
                                     [ruleId](const Diagnostic& diagnostic)
                                     { return diagnostic.ruleId == ruleId; });
        return it == report.diagnostics.end() ? nullptr : &*it;
    }

    std::size_t countDiagnosticsForRule(const DiagnosticReport& report, RuleId ruleId)
    {
        return static_cast<std::size_t>(std::count_if(
            report.diagnostics.begin(), report.diagnostics.end(),
            [ruleId](const Diagnostic& diagnostic) { return diagnostic.ruleId == ruleId; }));
    }

    /// Every diagnostic of `ruleId` for `fixture` must read exactly `expectedMessage`. Used to
    /// pin the wording `describeConflictSubject` chooses (#111): an object handed to a thread
    /// must never be described as if it were a global, and a real global must keep its own name.
    bool checkEveryDiagnosticMessage(std::string_view fixture, RuleId ruleId,
                                     std::string_view expectedMessage,
                                     std::vector<std::string> extraCompileArgs = {})
    {
        const std::optional<DiagnosticReport> report = analyzeFixture(
            fixture, AnalysisOptions{.enabledRules = {ruleId}}, std::move(extraCompileArgs));
        if (!assertTrue(report.has_value() && !report->diagnostics.empty(),
                        std::string(fixture) + " should report a diagnostic"))
        {
            return false;
        }

        bool ok = true;
        for (const Diagnostic& diagnostic : report->diagnostics)
        {
            ok = assertTrue(diagnostic.message == expectedMessage,
                            std::string(fixture) + ": expected message \"" +
                                std::string(expectedMessage) + "\", got \"" + diagnostic.message +
                                "\"") &&
                 ok;
        }
        return ok;
    }

    std::string describeLocation(const ctrace::concurrency::SourceLocation& location)
    {
        return location.file + ':' + std::to_string(location.line) + ':' +
               std::to_string(location.column) + '-' + std::to_string(location.endLine) + ':' +
               std::to_string(location.endColumn) + '@' + location.function;
    }

    std::string describeProperty(const ctrace::concurrency::DiagnosticPropertyValue& value)
    {
        if (const auto* flag = std::get_if<bool>(&value))
            return *flag ? "true" : "false";
        if (const auto* number = std::get_if<std::int64_t>(&value))
            return std::to_string(*number);
        if (const auto* text = std::get_if<std::string>(&value))
            return *text;

        std::string joined;
        for (const std::string& item : std::get<std::vector<std::string>>(value))
            joined += item + '\x1f';
        return joined;
    }

    /// Everything a diagnostic says, except the `id`. Ids are positions in the emitted list
    /// (`diag-1`, `diag-2`, ...), so they differ whenever the list differs and say nothing
    /// about the finding itself. Every other field is part of what the tool reports, down to
    /// the confidence, the taxonomies, the related locations, the notes and the properties.
    std::string describeDiagnostic(const Diagnostic& diagnostic)
    {
        std::string description;
        description += std::to_string(static_cast<int>(diagnostic.severity)) + '|';
        description += std::to_string(static_cast<int>(diagnostic.ruleId)) + '|';
        description += diagnostic.confidence.has_value()
                           ? std::to_string(static_cast<int>(*diagnostic.confidence))
                           : "-";
        description += '|' + describeLocation(diagnostic.location);
        description += '|' + diagnostic.message;
        for (const ctrace::concurrency::TaxonomyRef& taxonomy : diagnostic.taxonomies)
            description += "|tax:" + taxonomy.scheme + '/' + taxonomy.id + '/' + taxonomy.title;
        for (const ctrace::concurrency::RelatedLocation& related : diagnostic.relatedLocations)
            description += "|rel:" + related.label + '@' + describeLocation(related.location);
        for (const ctrace::concurrency::DiagnosticNote& note : diagnostic.notes)
            description += "|note:" + note.text;
        for (const auto& [key, value] : diagnostic.properties)
            description += "|prop:" + key + '=' + describeProperty(value);
        return description;
    }

    /// The diagnostics of one rule, fully described and in a canonical order. The order of the
    /// emitted list is not part of what the tool promises — `finalizeReport` sorts it, and the
    /// sort key is not a total order — so it is normalised away here; nothing else is.
    std::vector<std::string> describedDiagnosticsForRule(const DiagnosticReport& report,
                                                         RuleId ruleId)
    {
        std::vector<std::string> described;
        for (const Diagnostic& diagnostic : report.diagnostics)
        {
            if (diagnostic.ruleId == ruleId)
                described.push_back(describeDiagnostic(diagnostic));
        }
        std::sort(described.begin(), described.end());
        return described;
    }

    /// Holds a compiled fixture so several rule selections can be analysed without compiling
    /// it again; the context has to outlive the module it owns.
    struct CompiledFixture
    {
        std::unique_ptr<llvm::LLVMContext> context;
        std::unique_ptr<llvm::Module> module;
    };

    std::optional<CompiledFixture> compileFixture(std::string_view relativePath,
                                                  std::vector<std::string> extraCompileArgs = {})
    {
        CompiledFixture compiled;
        compiled.context = std::make_unique<llvm::LLVMContext>();

        CompileRequest request;
        request.inputFile = fixturePath(relativePath).string();
        request.extraCompileArgs = std::move(extraCompileArgs);
        request.format = IRFormat::BC;

        CompileResult result = InMemoryIRCompiler().compile(request, *compiled.context);
        if (!result.success || result.module == nullptr)
        {
            std::cerr << "[FAIL] fixture compile failed for " << relativePath << "\n";
            return std::nullopt;
        }

        compiled.module = std::move(result.module);
        return compiled;
    }

    bool testDataRaceBasicIsReported()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/data-race/data_race_basic.c",
                           AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        return assertTrue(!report->diagnostics.empty(), "data_race_basic should report a race") &&
               assertTrue(hasDiagnosticForSymbol(*report, "shared_counter"),
                          "data_race_basic should report shared_counter") &&
               assertTrue(report->diagnostics.front().ruleId == RuleId::DataRaceGlobal,
                          "diagnostics should carry a stable rule id") &&
               assertTrue(report->diagnostics.front().location.line == 10,
                          "data_race_basic should report line 10") &&
               assertTrue(report->diagnostics.front().location.column == 23,
                          "data_race_basic should report column 23") &&
               assertTrue(!report->diagnostics.front().location.function.empty(),
                          "diagnostics should carry function names") &&
               assertTrue(report->diagnosticsSummary.error >= 1,
                          "data_race_basic should count an error diagnostic");
    }

    bool testDataRaceBasicReportsDirectAliasHighConfidence()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/data-race/data_race_basic.c",
                           AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        const Diagnostic* diagnostic = findFirstDiagnosticForRule(*report, RuleId::DataRaceGlobal);
        return assertTrue(diagnostic != nullptr, "data_race_basic should report a race") &&
               assertTrue(diagnostic->confidence == ConfidenceLevel::High,
                          "direct global access should produce high confidence") &&
               assertTrue(stringPropertyOf(*diagnostic, "firstAliasProvenance") == "direct",
                          "first direct access should expose direct alias provenance") &&
               assertTrue(stringPropertyOf(*diagnostic, "secondAliasProvenance") == "direct",
                          "second direct access should expose direct alias provenance") &&
               assertTrue(stringVectorPropertyContains(*diagnostic, "variableAliasing", "direct"),
                          "direct race should expose direct variable aliasing");
    }

    bool testAtomicVsNonAtomicReportsSharedState()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/data-race/cpp_atomic_vs_non_atomic.cpp",
                           AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        return assertTrue(!report->diagnostics.empty(),
                          "cpp_atomic_vs_non_atomic should report a race") &&
               assertTrue(hasDiagnosticForSymbol(*report, "state"),
                          "cpp_atomic_vs_non_atomic should report state");
    }

    /// One std::for_each instantiation applies detach to one vector, then join to another: each
    /// call resolves its own pointer-to-member, so main's write races with the detached vector's
    /// reader alone, and not with the joined one's (c03).
    bool testMemberPointerCallsKeepTheirOwnContext()
    {
        const std::optional<DiagnosticReport> report = analyzeFixture(
            "tests/fixtures/concurrency/data-race/"
            "cpp_vector_threads_for_each_mem_fn_contexts_race.cpp",
            AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}}, {"-std=c++20"});
        if (!report.has_value())
            return false;

        std::vector<std::pair<std::string, std::string>> pairs;
        for (const Diagnostic& diagnostic : report->diagnostics)
            for (const ctrace::concurrency::RelatedLocation& related : diagnostic.relatedLocations)
                pairs.emplace_back(diagnostic.location.function, related.location.function);
        const std::vector<std::pair<std::string, std::string>> expected = {
            {"main", "detachedReader"}};
        return assertTrue(pairs == expected,
                          "the race is main against detachedReader alone, never joinedReader");
    }

    /// Whether each data-race fixture named reports a race between `first` and `second`, in either
    /// order: the pair is checked, not only a race on the symbol, which `first` racing with itself
    /// would also give.
    bool fixturesRaceFirstAgainstSecond(const std::vector<std::string_view>& fixtures)
    {
        bool passed = true;
        for (const std::string_view fixture : fixtures)
        {
            const std::string path = "tests/fixtures/concurrency/data-race/" + std::string(fixture);
            const std::optional<DiagnosticReport> report =
                analyzeFixture(path, AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
            if (!report.has_value())
            {
                passed = false;
                continue;
            }

            bool firstAgainstSecond = false;
            for (const Diagnostic& diagnostic : report->diagnostics)
                for (const ctrace::concurrency::RelatedLocation& related :
                     diagnostic.relatedLocations)
                {
                    const std::string& one = diagnostic.location.function;
                    const std::string& other = related.location.function;
                    firstAgainstSecond = firstAgainstSecond ||
                                         (one == "first" && other == "second") ||
                                         (one == "second" && other == "first");
                }
            passed = assertTrue(firstAgainstSecond, path + " should report first against second") &&
                     passed;
        }
        return passed;
    }

    /// In each fixture an instance of `first` runs beside one of `second`, which an order the two
    /// entries have elsewhere must not hide (#224).
    bool testEntriesOrderedElsewhereStillRaceFirstAgainstSecond()
    {
        return fixturesRaceFirstAgainstSecond({
            "data_race_entry_started_again_beside_other_race.c",
            "data_race_entry_started_by_other_entry_race.c",
            "data_race_entries_ordered_by_helpers_then_overlapping_race.c",
            "data_race_entry_started_again_by_helper_beside_other_race.c",
            "data_race_entries_ordered_by_worker_started_twice_race.c",
            "data_race_entries_ordered_at_each_level_of_recursion_race.c",
            "data_race_entry_started_again_through_select_race.c",
            "data_race_entry_started_again_through_entry_array_race.c",
            "data_race_entry_started_by_recursive_thread_entry_race.c",
            "data_race_entries_ordered_by_root_called_indirectly_race.c",
            "data_race_entries_ordered_by_helper_also_called_indirectly_race.c",
            "cpp_pthread_thread_left_by_exception_caught_in_helper_race.cpp",
        });
    }

    /// In each fixture `first` is handed the object holding its own handle, and something may
    /// replace that handle before finish joins it: the join may wait for another thread, so it
    /// does not order `first` before `second` (#201).
    bool testThreadHandedItsStorageStillRacesFirstAgainstSecond()
    {
        return fixturesRaceFirstAgainstSecond({
            "data_race_thread_rewriting_handle_in_its_storage_race.c",
            "data_race_child_rewriting_handle_in_parent_storage_race.c",
            "data_race_grandchild_rewriting_handle_in_storage_race.c",
            "data_race_child_started_through_callee_rewriting_handle_race.c",
            "data_race_thread_rewriting_handle_through_callee_race.c",
            "data_race_thread_handing_storage_to_unknown_function_race.c",
            "data_race_thread_letting_its_storage_escape_race.c",
            "data_race_thread_handed_pointer_onto_handle_race.c",
            "data_race_thread_handed_pointer_chosen_at_run_time_race.c",
            "data_race_child_of_handed_thread_on_unresolved_entry_race.c",
            "data_race_join_result_written_into_handle_in_storage_race.c",
            "data_race_thread_handing_storage_to_declared_reader_race.c",
            "data_race_thread_handed_storage_holding_its_attributes_replacing_handle_race.c",
            "data_race_child_started_with_attributes_in_parent_storage_rewriting_handle_race.c",
        });
    }

    /// The places a data-race fixture's races join, one `function:line ~ function:line` per pair,
    /// the two ends in order so that a pair reads the same whichever end the report starts from.
    std::optional<std::vector<std::string>> racingPlacesIn(std::string_view fixture)
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/data-race/" + std::string(fixture),
                           AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return std::nullopt;

        std::vector<std::string> places;
        for (const Diagnostic& diagnostic : report->diagnostics)
            for (const ctrace::concurrency::RelatedLocation& related : diagnostic.relatedLocations)
            {
                std::string one =
                    diagnostic.location.function + ":" + std::to_string(diagnostic.location.line);
                std::string other =
                    related.location.function + ":" + std::to_string(related.location.line);
                if (other < one)
                    std::swap(one, other);
                places.push_back(one + " ~ " + other);
            }
        std::sort(places.begin(), places.end());
        places.erase(std::unique(places.begin(), places.end()), places.end());
        return places;
    }

    /// A thread whose entry reaches its spawn as a parameter runs on the object the same call
    /// hands it. One helper called with two entries and two objects, directly or through
    /// launchers, keeps each entry on its own object, which the counts alone would not tell from
    /// the entries swapped. A helper writing the object races with its thread, and nothing after
    /// its join does. A direct spawn keeps its object when a call settles its entry on another,
    /// so main's race with the direct thread stays reported (#235).
    bool testEntryParameterThreadsKeepTheObjectOfTheirCall()
    {
        const std::optional<std::vector<std::string>> oneHelper =
            racingPlacesIn("data_race_entry_parameter_two_entries_two_objects_race.c");
        const std::optional<std::vector<std::string>> twoLaunchers =
            racingPlacesIn("data_race_entry_parameter_settled_by_two_launchers_race.c");
        const std::optional<std::vector<std::string>> helperWrites =
            racingPlacesIn("data_race_entry_parameter_helper_writes_handed_object_race.c");
        const std::optional<std::vector<std::string>> directAndSettled =
            racingPlacesIn("data_race_entry_started_directly_and_through_parameter_race.c");
        if (!oneHelper.has_value() || !twoLaunchers.has_value() || !helperWrites.has_value() ||
            !directAndSettled.has_value())
            return false;

        const std::vector<std::string> oneHelperPlaces = {"add:18 ~ main:39", "main:40 ~ peek:25"};
        const std::vector<std::string> twoLaunchersPlaces = {"add:17 ~ main:48",
                                                             "main:49 ~ peek:24"};
        const std::vector<std::string> helperWritesPlaces = {"add:17 ~ runWith:24"};
        const bool directKept = std::find(directAndSettled->begin(), directAndSettled->end(),
                                          "main:34 ~ write_value:19") != directAndSettled->end();
        return assertTrue(*oneHelper == oneHelperPlaces,
                          "one helper keeps add on first and peek on second") &&
               assertTrue(*twoLaunchers == twoLaunchersPlaces,
                          "two launchers keep add on first and peek on second") &&
               assertTrue(*helperWrites == helperWritesPlaces,
                          "the helper's write races with add, and main's read after its join "
                          "with nothing") &&
               assertTrue(directKept, "main's read of a still races with the direct thread on a");
    }

    /// Whether every place `wanted` names is among the races `fixture` reports, and none of
    /// `unwanted`: the races a fixture also reports beside them are not pinned.
    bool racesInclude(std::string_view fixture, const std::vector<std::string>& wanted,
                      const std::vector<std::string>& unwanted)
    {
        const std::optional<std::vector<std::string>> places = racingPlacesIn(fixture);
        if (!assertTrue(places.has_value(), std::string(fixture) + " should be analyzed"))
            return false;
        bool passed = true;
        for (const std::string& place : wanted)
            passed = assertTrue(std::find(places->begin(), places->end(), place) != places->end(),
                                std::string(fixture) + " should race at " + place) &&
                     passed;
        for (const std::string& place : unwanted)
            passed = assertTrue(std::find(places->begin(), places->end(), place) == places->end(),
                                std::string(fixture) + " should not race at " + place) &&
                     passed;
        return passed;
    }

    /// A thread its helper starts on a pointer read out of the object the helper is handed runs
    /// on what that pointer holds, not on the object handed. Where the caller's store is proven,
    /// the race is on the object stored there and never on the one passed; where it is not, the
    /// object passed is kept for lack of proof, and the race on it, which the field may well
    /// designate, stays. The counts alone would not tell the two objects apart (#242). Kept, the
    /// object names none of the locks its thread holds and grants it no exemption, which would
    /// hide the races of the object the thread may hold instead.
    bool testThreadsOnAPointerReadOutOfAHandedObjectRunOnWhatItHolds()
    {
        struct ExpectedPlaces
        {
            std::string_view fixture;
            std::vector<std::string> places;
        };
        // The store is proven: main's read of the object stored races, that of the object passed,
        // when it is another one, does not.
        const std::vector<ExpectedPlaces> proven = {
            {"data_race_object_read_from_handed_object_race.c", {"main:35 ~ writer:19"}},
            {"data_race_entry_parameter_object_read_from_handed_object_race.c",
             {"main:34 ~ writer:18"}},
            {"data_race_object_read_from_handed_object_pointing_to_itself_race.c",
             {"main:33 ~ writer:18"}},
            {"data_race_entry_parameter_object_read_from_handed_object_pointing_to_itself_race.c",
             {"main:33 ~ writer:18"}},
            {"data_race_object_read_from_handed_object_last_store_race.c", {"main:34 ~ writer:18"}},
            {"data_race_object_read_from_handed_object_two_frames_race.c", {"main:38 ~ writer:18"}},
            {"data_race_object_read_from_handed_object_store_after_call_race.c",
             {"main:33 ~ writer:17"}},
            {"data_race_object_read_from_member_of_handed_object_race.c", {"main:40 ~ writer:23"}},
        };
        // Nothing proves what the field holds, and it may hold the object passed: the object passed
        // is kept, and main's read of it still races.
        const std::vector<ExpectedPlaces> kept = {
            {"data_race_object_read_from_handed_object_stored_on_one_path_race.c",
             {"main:35 ~ writer:18"}},
            {"data_race_object_read_from_handed_object_address_copied_race.c",
             {"main:34 ~ writer:18"}},
            {"data_race_object_read_from_handed_object_repointed_by_helper_race.c",
             {"main:37 ~ writer:17"}},
            {"data_race_object_read_from_handed_object_repointed_by_spawning_helper_race.c",
             {"main:33 ~ writer:17"}},
            {"data_race_object_read_from_handed_object_repointed_by_outer_helper_race.c",
             {"main:37 ~ writer:17"}},
            {"data_race_object_read_from_handed_object_struct_copied_over_race.c",
             {"main:35 ~ writer:18"}},
            {"data_race_object_read_from_handed_object_store_not_on_every_path_race.c",
             {"main:35 ~ writer:17"}},
            {"data_race_object_read_from_handed_object_own_address_read_back_race.c",
             {"main:36 ~ writer:18"}},
            {"data_race_object_read_from_handed_object_own_address_copied_out_race.c",
             {"main:35 ~ writer:17"}},
            {"data_race_object_read_from_handed_object_own_address_stored_at_unknown_place_race.c",
             {"main:35 ~ writer:18"}},
        };
        // Kept, the object passed names none of the locks the thread holds, which may be those of
        // another object: main's read of shared under task's lock races with writer's write under
        // other's, a frame or two above the spawn. The lock around the accesses the thread is
        // taken to make to the object kept is still named after it: they race with main's only
        // if the thread holds that object, whose lock it then takes.
        const std::vector<ExpectedPlaces> keptLocks = {
            {"data_race_object_read_from_handed_object_under_its_own_lock_race.c",
             {"main:41 ~ writer:24"}},
            {"data_race_entry_parameter_object_read_from_handed_object_under_its_own_lock_race.c",
             {"main:49 ~ writer:26"}},
            {"data_race_object_read_from_handed_object_under_its_own_lock_no_fp.c", {}},
        };
        bool passed = true;
        for (const std::vector<ExpectedPlaces>* group : {&proven, &kept, &keptLocks})
            for (const ExpectedPlaces& expected : *group)
            {
                const std::optional<std::vector<std::string>> places =
                    racingPlacesIn(expected.fixture);
                passed = assertTrue(places.has_value() && *places == expected.places,
                                    std::string(expected.fixture) +
                                        " should race exactly at its expected places") &&
                         passed;
            }
        // Kept too, beside races these fixtures also report: the field race with the thread
        // repointing it, and the second thread's on the object passed. The loop's first thread
        // runs on other, a race the kept object misses.
        passed = racesInclude("data_race_object_read_from_handed_object_repointed_by_thread_race.c",
                              {"main:40 ~ repoint:30", "main:43 ~ writer:19"}, {}) &&
                 passed;
        passed = racesInclude("data_race_object_read_from_handed_object_repointed_in_loop_race.c",
                              {"main:36 ~ writer:19"}, {}) &&
                 passed;
        // A write where only the run knows leaves the read unproven: writer is not taken to run on
        // other, the object the field held before it. It runs on moved, a race this misses.
        passed = racesInclude("data_race_object_read_from_handed_object_written_at_unknown_place.c",
                              {}, {"main:39 ~ writer:20"}) &&
                 passed;
        // Kept, the elements passed grant their readers no exemption: the readers, which all run
        // on common, race with each other. Reported on the elements they are kept on, the pair is
        // pinned so that it is not dropped; nodes is a conservative attribution, not the object
        // they share. start's write of an element races with the worker on it; the readers' races
        // with both are false.
        passed = racesInclude("data_race_object_read_from_each_handed_element_race.c",
                              {"reader:35 ~ reader:35", "start:41 ~ worker:28"}, {}) &&
                 passed;
        return passed;
    }

    bool hasPlace(const std::vector<std::string>& places, std::string_view place)
    {
        return std::find(places.begin(), places.end(), place) != places.end();
    }

    /// Whether a pair among `places` joins a place in function `one` to one in function `other`.
    bool placesJoin(const std::vector<std::string>& places, std::string_view one,
                    std::string_view other)
    {
        for (const std::string_view place : places)
        {
            const std::string_view first = place.substr(0, place.find(':'));
            const std::string_view second = place.substr(place.find(" ~ ") + 3);
            const std::string_view secondFunction = second.substr(0, second.find(':'));
            if ((first == one && secondFunction == other) ||
                (first == other && secondFunction == one))
                return true;
        }
        return false;
    }

    /// A helper joining a thread before starting another on its handle does not end the one it
    /// leaves running: main races with it, and never with the thread the helper joined, even
    /// when the new one takes its entry from a parameter. A helper handed an entry that may
    /// rewrite the handle keeps that thread running past its join, whatever entry another call
    /// hands it, and so does one other units may call (#201, #235).
    bool testRestartedThreadsRaceWithMainAndNotWithTheJoinedOne()
    {
        const std::optional<std::vector<std::string>> restarted =
            racingPlacesIn("data_race_thread_restarted_by_helper_read_before_second_join_race.c");
        const std::optional<std::vector<std::string>> rewriting =
            racingPlacesIn("data_race_thread_restarted_on_entry_parameter_rewriting_handle_race.c");
        const std::optional<std::vector<std::string>> other =
            racingPlacesIn("data_race_thread_restarted_on_other_entry_parameter_race.c");
        const std::optional<std::vector<std::string>> external = racingPlacesIn(
            "data_race_thread_restarted_by_external_helper_on_rewriting_entry_race.c");
        const std::optional<std::vector<std::string>> safeAndRewriting =
            racingPlacesIn("data_race_helper_handed_safe_and_rewriting_entries_race.c");
        if (!restarted.has_value() || !rewriting.has_value() || !other.has_value() ||
            !external.has_value() || !safeAndRewriting.has_value())
            return false;

        return assertTrue(hasPlace(*restarted, "main:34 ~ run:19"),
                          "main's read races with the thread restart leaves running") &&
               assertTrue(
                   !placesJoin(*restarted, "run", "run"),
                   "run never races with itself: restart joined the first before the second") &&
               assertTrue(hasPlace(*rewriting, "main:51 ~ rewriting:34") &&
                              hasPlace(*rewriting, "main:52 ~ rewriting:35"),
                          "main races with rewriting on the handle and on value") &&
               assertTrue(!placesJoin(*rewriting, "main", "run"),
                          "main never races with run, which restart joined before rewriting") &&
               assertTrue(hasPlace(*other, "main:41 ~ other:26"),
                          "main's read races with the entry restart was handed") &&
               assertTrue(!placesJoin(*other, "main", "run"),
                          "main never races with run, which restart joined before other") &&
               assertTrue(hasPlace(*external, "main:53 ~ rewriting:34") &&
                              hasPlace(*external, "main:54 ~ rewriting:35") &&
                              !placesJoin(*external, "main", "run"),
                          "a helper other units may call keeps rewriting running past its join") &&
               assertTrue(
                   hasPlace(*safeAndRewriting, "main:52 ~ rewriting:35"),
                   "main's read races with rewriting despite the safe entry of another call");
    }

    /// A callee fills again the handle of a thread still running, then hands it to a function that
    /// joins it: that join waits for the new thread. The first runs on beside what the function
    /// writes past its join, and beside a thread the function starts there on the entry it is
    /// handed.
    bool testThreadWhoseHandleACalleeFillsAgainOutlivesLaterJoinsOfIt()
    {
        const bool besideTheWrite =
            racesInclude("data_race_thread_refilled_in_callee_then_joined_by_nested_helper_race.c",
                         {"finish:30 ~ run:18", "run:18 ~ run:18"}, {});
        const bool besideTheStart = racesInclude(
            "data_race_thread_refilled_in_callee_then_nested_helper_starts_handed_entry_race.c",
            {"run:19 ~ run:19"}, {});
        return besideTheWrite && besideTheStart;
    }

    /// A callee joins the thread its caller started, then starts another on the same handle. The
    /// first ends at that join alone: what the callee writes before it runs beside the thread.
    /// Where the join does not wait for the caller's thread, or not on every path, that thread
    /// runs on: a handle overwritten, swapped, rewritten through another pointer or filled again
    /// before the join, a thread started beside it, a join on one path, a join that failed, a
    /// thread replacing its own handle, and a function overwriting the handle before joining it
    /// on a path that exits (#201).
    bool testThreadJoinedByACalleeBeforeItsRestartEndsAtThatJoinAlone()
    {
        struct ExpectedRaces
        {
            std::string_view fixture;
            std::vector<std::string> wanted;
            std::vector<std::string> unwanted;
        };
        const std::vector<ExpectedRaces> expectations = {
            {"data_race_callee_writing_before_its_join_and_its_restart_race.c",
             {"restart:23 ~ run:17"},
             {}},
            {"data_race_callee_overwriting_handle_before_its_join_and_restart_race.c",
             {"main:43 ~ run:18", "run:18 ~ run:18"},
             {}},
            {"data_race_callee_swapping_handle_before_its_join_and_restart_race.c",
             {"main:45 ~ run:18", "run:18 ~ run:18"},
             {}},
            {"data_race_callee_rewriting_handle_through_alias_before_its_join_race.c",
             {"main:43 ~ run:18", "run:18 ~ run:18"},
             {}},
            {"data_race_callee_starting_into_handle_before_its_join_race.c",
             {"main:33 ~ run:18", "run:18 ~ run:18"},
             {}},
            {"data_race_callee_refilling_handle_then_joining_by_nested_helper_race.c",
             {"finish:26 ~ run:19", "run:19 ~ run:19"},
             {}},
            {"data_race_callee_starting_another_thread_before_its_join_race.c",
             {"run:19 ~ run:19"},
             {}},
            {"data_race_callee_joining_on_one_path_before_its_restart_race.c",
             {"main:36 ~ run:18", "run:18 ~ run:18"},
             {}},
            {"data_race_callee_restarting_without_joining_race.c",
             {"main:32 ~ run:17", "run:17 ~ run:17"},
             {}},
            {"data_race_thread_rewriting_handle_joined_then_restarted_by_callee_race.c",
             {"main:50 ~ rewriting:33", "rewriting:33 ~ run:25"},
             {}},
            {"data_race_restart_reporting_join_status_read_on_failure_race.c",
             {"main:36 ~ run:19"},
             {}},
            {"data_race_handle_swapped_and_joined_on_path_that_never_returns_race.c",
             {"run:20 ~ swap_and_join:36"},
             {"run:20 ~ run:20"}},
        };
        bool passed = true;
        for (const ExpectedRaces& expected : expectations)
            passed = racesInclude(expected.fixture, expected.wanted, expected.unwanted) && passed;
        return passed;
    }

    /// The thread a caller started is followed into the callee restarting its handle only where
    /// that callee changes the handle once a join of it has certainly waited. On a path that
    /// never returns a change may come first, and a helper joining on some of its paths only
    /// then joins another thread: what it writes or reads past that join runs beside the caller's
    /// thread. The handle is overwritten by that helper, by the callee itself, past the callee's
    /// own join that failed, or by a thread the callee starts once it has published the object;
    /// the callee may be reached through another function, and its own write may be the only
    /// change. A join of another handle the object holds, made by the callee or by a function
    /// overwriting this one, has waited for another thread and covers no change, whether the
    /// helper is then called by the callee or by that function itself; nor does a join of
    /// another object's thread, made through another parameter with the handle at the same place
    /// in it. The access is named with its place: a count alone would not tell it from the races
    /// these fixtures also report. On the other path the callee's join still ends the thread for
    /// main, whose read past its own join races with nothing (#201).
    bool testThreadOutlivesAJoinPastAChangeOfItsHandleOnAPathThatNeverReturns()
    {
        struct ExpectedRaces
        {
            std::string_view fixture;
            std::vector<std::string> wanted;
            std::vector<std::string> unwanted;
        };
        const std::vector<ExpectedRaces> expectations = {
            {"data_race_callee_exit_path_helper_overwriting_then_joining_handle_race.c",
             {"maybe:38 ~ run:20"},
             {"main:59 ~ run:20"}},
            {"data_race_callee_exit_path_overwriting_handle_joined_by_helper_race.c",
             {"maybe_join:35 ~ run:20"},
             {"main:59 ~ run:20"}},
            {"data_race_callee_failed_join_path_helper_overwriting_then_joining_handle_race.c",
             {"maybe:38 ~ run:20"},
             {"main:57 ~ run:20"}},
            {"data_race_callee_exit_path_publishing_handle_overwritten_by_thread_race.c",
             {"maybe_join:49 ~ run:24"},
             {}},
            {"data_race_callee_exit_path_helper_overwriting_handle_through_outer_helper_race.c",
             {"maybe:38 ~ run:20"},
             {"main:64 ~ run:20"}},
            {"data_race_callee_exit_path_overwriting_handle_read_past_helper_join_race.c",
             {"maybe_join:38 ~ run:23"},
             {"main:62 ~ run:23"}},
            {"data_race_callee_exit_path_overwriting_handle_past_join_of_other_handle_race.c",
             {"maybe_join:37 ~ run:22"},
             {"main:63 ~ run:22"}},
            {"data_race_callee_exit_path_helper_joining_other_handle_overwriting_handle_race.c",
             {"maybe_join:45 ~ run:22"},
             {"main:69 ~ run:22"}},
            {"data_race_callee_exit_path_helper_joining_other_handle_then_joining_this_one_race.c",
             {"maybe_join:38 ~ run:23"},
             {"main:70 ~ run:23"}},
            {"data_race_callee_exit_path_overwriting_handle_past_join_of_other_object_race.c",
             {"maybe_join:43 ~ run:28"},
             {"main:69 ~ run:28"}},
        };
        bool passed = true;
        for (const ExpectedRaces& expected : expectations)
            passed = racesInclude(expected.fixture, expected.wanted, expected.unwanted) && passed;
        return passed;
    }

    /// A thread handed the storage of its own handle through what its callers pass may replace the
    /// handle there: a join of the handle then waits for another thread, and what follows the join
    /// races with the first. Each fixture names its races: where the identifier saved under a gate
    /// is joined, the read of the handle without the gate against the thread's write of it alone;
    /// where the handles are swapped under a lock, the read past the join against the thread's
    /// write of shared alone. A count would not tell one race from the other (#241).
    bool testThreadsHandedTheirHandleStorageByTheirCallersOutliveTheJoin()
    {
        const std::vector<std::pair<std::string_view, std::vector<std::string>>> expectations = {
            {"data_race_restart_hands_interior_pointer_to_handle_saved_id_race.c",
             {"main:61 ~ replacing:39"}},
            {"data_race_locked_restart_hands_interior_pointer_to_handle_race.c",
             {"main:73 ~ replacing:46"}},
            {"data_race_locked_global_handle_thread_handed_pointer_read_from_global_race.c",
             {"main:58 ~ rewriting:37"}},
            {"data_race_locked_handle_thread_handed_pointer_a_call_returns_race.c",
             {"main:79 ~ rewriting:42"}},
            {"data_race_locked_handle_in_global_object_through_local_pointer_race.c",
             {"main:59 ~ rewriting:37"}},
            {"data_race_locked_handle_caller_keeps_address_in_global_race.c",
             {"main:79 ~ rewriting:43"}},
            {"data_race_locked_handle_function_caller_calls_keeps_address_race.c",
             {"main:84 ~ rewriting:43"}},
            {"data_race_locked_handle_callee_keeps_address_before_creation_race.c",
             {"main:79 ~ rewriting:43"}},
            {"data_race_locked_handle_undefined_function_may_keep_address_race.c",
             {"main:83 ~ rewriting:45"}},
            {"data_race_locked_handle_address_in_local_written_twice_race.c",
             {"main:80 ~ rewriting:42"}},
            {"data_race_locked_handle_address_returned_by_function_race.c",
             {"main:81 ~ rewriting:42"}},
            {"data_race_locked_handle_through_field_pointer_thread_handed_it_race.c",
             {"main:67 ~ rewriting:37"}},
            {"data_race_locked_handle_through_field_pointer_other_field_same_object_race.c",
             {"main:74 ~ rewriting:42"}},
            {"data_race_locked_external_global_handle_address_read_from_memory_race.c",
             {"main:61 ~ rewriting:38"}},
            {"data_race_locked_global_handle_address_in_pointer_initializer_race.c",
             {"main:61 ~ rewriting:37"}},
            {"data_race_locked_static_helper_one_call_of_two_with_one_object_race.c",
             {"main:65 ~ rewriting:37"}},
            {"data_race_locked_helper_called_through_address_with_one_object_race.c",
             {"rewriting:37 ~ work:54"}},
            {"data_race_locked_function_called_through_global_pointer_with_one_object_race.c",
             {"rewriting:38 ~ work:55"}},
            {"data_race_locked_handle_read_in_parameter_thread_handed_global_pointer_race.c",
             {"rewriting:39 ~ start:64"}},
            {"data_race_locked_handle_global_read_twice_around_its_write_race.c",
             {"rewriting_next:39 ~ start:61"}},
            {"data_race_locked_handle_callee_writes_parameter_object_before_reading_it_race.c",
             {"rewriting:38 ~ start:63"}},
            {"data_race_locked_handle_caller_writes_parameter_object_before_the_call_race.c",
             {"rewriting:38 ~ start:62"}},
            {"data_race_locked_handle_weak_function_may_keep_address_race.c",
             {"main:87 ~ rewriting:46"}},
            {"data_race_locked_weak_thread_entry_may_be_replaced_race.c",
             {"main:55 ~ rewriting:35"}},
            {"data_race_external_function_joining_on_aliasing_parameters_saved_id_race.c",
             {"rewriting:32 ~ work:44"}},
            {"data_race_locked_external_function_joining_on_aliasing_parameters_race.c",
             {"rewriting:38 ~ work:56"}},
            {"data_race_external_restart_hands_aliasing_parameter_saved_id_race.c",
             {"main:62 ~ rewriting:40"}},
            {"data_race_locked_external_restart_hands_aliasing_parameter_race.c",
             {"main:73 ~ rewriting:46"}},
            {"data_race_function_address_in_unread_local_aliasing_parameters_saved_id_race.c",
             {"rewriting:33 ~ work:45"}},
            {"data_race_locked_function_address_in_unread_local_aliasing_parameters_race.c",
             {"rewriting:39 ~ work:57"}},
            {"data_race_function_starting_and_joining_on_aliasing_parameters_saved_id_race.c",
             {"rewriting:32 ~ work:44"}},
            {"data_race_locked_function_starting_and_joining_on_aliasing_parameters_race.c",
             {"rewriting:38 ~ work:56"}},
            {"data_race_global_handle_helper_hands_parameter_aliasing_it_saved_id_race.c",
             {"main:52 ~ rewriting:33"}},
            {"data_race_locked_global_handle_helper_hands_parameter_aliasing_it_race.c",
             {"main:63 ~ rewriting:39"}},
            {"data_race_handle_through_global_pointer_handed_to_thread_saved_id_race.c",
             {"main:49 ~ rewriting:34"}},
            {"data_race_locked_handle_through_global_pointer_handed_to_thread_race.c",
             {"main:61 ~ rewriting:40"}},
            {"data_race_handle_through_global_pointer_read_again_after_a_call_saved_id_race.c",
             {"main:58 ~ rewriting:34"}},
            {"data_race_locked_handle_through_global_pointer_read_again_after_a_call_race.c",
             {"main:70 ~ rewriting:40"}},
            {"data_race_heap_handle_through_global_pointer_handed_to_thread_saved_id_race.c",
             {"main:51 ~ rewriting:35"}},
            {"data_race_locked_heap_handle_through_global_pointer_handed_to_thread_race.c",
             {"main:63 ~ rewriting:41"}},
            {"data_race_helper_handed_handle_and_its_object_thread_rewrites_handle_saved_id_race.c",
             {"main:53 ~ rewriting:33"}},
            {"data_race_locked_helper_handed_handle_and_its_object_thread_rewrites_handle_race.c",
             {"main:63 ~ rewriting:38"}},
            {"data_race_helper_hands_thread_global_caller_passes_as_handle_object_saved_id_race.c",
             {"main:52 ~ rewriting:33"}},
            {"data_race_locked_helper_hands_thread_global_caller_passes_as_handle_object_race.c",
             {"main:63 ~ rewriting:39"}},
            {"data_race_helper_two_frames_down_handed_handle_and_its_object_saved_id_race.c",
             {"main:59 ~ rewriting:33"}},
            {"data_race_locked_helper_two_frames_down_handed_handle_and_its_object_race.c",
             {"main:69 ~ rewriting:39"}},
            {"data_race_restart_after_join_reads_pointer_joined_thread_rewrote_saved_id_race.c",
             {"main:71 ~ rewriting:46"}},
            {"data_race_locked_restart_after_join_reads_pointer_joined_thread_rewrote_race.c",
             {"main:82 ~ rewriting:52"}},
            {"data_race_restart_hands_thread_parameter_aliasing_handle_object_saved_id_race.c",
             {"main:61 ~ rewriting:39"}},
            {"data_race_locked_restart_hands_thread_parameter_aliasing_handle_object_race.c",
             {"main:72 ~ rewriting:45"}},
            {"data_race_restart_hands_thread_pointer_read_from_handle_object_saved_id_race.c",
             {"main:63 ~ rewriting:40"}},
            {"data_race_locked_restart_hands_thread_pointer_read_from_handle_object_race.c",
             {"main:74 ~ rewriting:46"}},
            {"data_race_restart_one_call_down_hands_aliasing_parameter_saved_id_race.c",
             {"main:68 ~ rewriting:40"}},
            {"data_race_locked_restart_one_call_down_hands_aliasing_parameter_race.c",
             {"main:78 ~ rewriting:46"}},
            {"data_race_restart_reads_pointer_an_unjoined_thread_rewrites_saved_id_race.c",
             {"main:76 ~ rewriting:42", "meddler:52 ~ restart:60"}},
            {"data_race_locked_restart_reads_pointer_an_unjoined_thread_rewrites_race.c",
             {"main:87 ~ rewriting:48", "meddler:56 ~ restart:64"}},
        };
        bool passed = true;
        for (const auto& [fixture, places] : expectations)
        {
            const std::optional<std::vector<std::string>> found = racingPlacesIn(fixture);
            passed = assertTrue(found == places, std::string(fixture) +
                                                     " should race where it says, and nowhere "
                                                     "else") &&
                     passed;
        }
        return passed;
    }

    /// The resolver itself refuses a pointer-to-member adjusting `this`: the pair main reads in
    /// the base-adjustment control names std::thread::join with a non-zero adjustment, which it
    /// refuses, while the same pair with no adjustment names join. This tells a wrongly accepted
    /// adjustment apart whatever the completion analysis makes of the thread (#196).
    bool testMemberPointerResolverRefusesAnAdjustment()
    {
        llvm::LLVMContext context;
        CompileRequest request;
        request.inputFile = fixturePath("tests/fixtures/concurrency/data-race/"
                                        "cpp_thread_member_pointer_with_base_adjustment_race.cpp")
                                .string();
        request.extraCompileArgs = {"-std=c++20"};
        request.format = IRFormat::BC;
        CompileResult compiled = InMemoryIRCompiler().compile(request, context);
        const llvm::Function* entry =
            compiled.module != nullptr ? compiled.module->getFunction("main") : nullptr;
        if (!assertTrue(entry != nullptr, "the base-adjustment control compiles"))
            return false;

        const ctrace::concurrency::internal::analysis::HeldMemberAnalysis held(*compiled.module);
        std::optional<ctrace::concurrency::internal::analysis::MemberCall> member;
        for (const llvm::Instruction& instruction : llvm::instructions(*entry))
            if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction))
                if (auto found = held.memberCall(*call))
                    member = found;
        const auto pair = member ? held.pairOf(*member) : std::nullopt;
        if (!assertTrue(pair.has_value(), "main's call through the pointer-to-member is resolved"))
            return false;

        auto unadjusted = *pair;
        unadjusted[1].constant = llvm::ConstantInt::get(pair->at(1).constant->getType(), 0);
        const llvm::Function* joined = held.calledWith(*member, unadjusted);
        return assertTrue(held.calledWith(*member, *pair) == nullptr,
                          "a non-zero adjustment of this is refused") &&
               assertTrue(joined != nullptr && joined->getName().contains("thread4join"),
                          "the same pair with no adjustment names std::thread::join");
    }

    /// What a call may do to the object it is handed, as the storage proof reads it (#206):
    /// writing through it and keeping it are told apart, from what LLVM states about a declaration
    /// and from the effects of a definition, a write it cannot place counting as one through it.
    bool testArgumentEffectsTellWritesFromKeeping()
    {
        llvm::LLVMContext context;
        CompileRequest request;
        request.inputFile = fixturePath("tests/fixtures/argument_effects.c").string();
        request.format = IRFormat::BC;
        CompileResult compiled = InMemoryIRCompiler().compile(request, context);
        const llvm::Function* exercise =
            compiled.module != nullptr ? compiled.module->getFunction("exercise") : nullptr;
        if (!assertTrue(exercise != nullptr, "the argument effects fixture compiles"))
            return false;

        const ctrace::concurrency::internal::analysis::HeldMemberAnalysis held(*compiled.module);
        const auto effectIs = [&](llvm::StringRef callee, unsigned argument, bool keeps,
                                  bool writes, const std::string& message)
        {
            for (const llvm::Instruction& instruction : llvm::instructions(*exercise))
                if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction))
                    if (const llvm::Function* called = call->getCalledFunction();
                        called != nullptr && called->getName() == callee)
                    {
                        const auto effect = held.effectOn(*call, argument);
                        return assertTrue(effect.keeps == keeps && effect.writes == writes,
                                          message);
                    }
            return assertTrue(false, message + " (no call to " + callee.str() + ")");
        };

        bool ok = true;
        ok = effectIs("touch", 0, false, true,
                      "a declaration not capturing its argument may still write through it") &&
             ok;
        ok = effectIs("keep", 0, true, true,
                      "a declaration LLVM states nothing about keeps and writes its argument") &&
             ok;
        ok = effectIs("peek", 0, true, false,
                      "a declaration only reading memory may still keep its argument") &&
             ok;
        ok = effectIs("peek_in_place", 0, false, false,
                      "a declaration only reading and not capturing does neither") &&
             ok;
        ok = effectIs("sum", 0, false, false, "a definition only reading does neither") && ok;
        ok = effectIs("save", 0, true, false,
                      "a definition storing its argument keeps it without writing through it") &&
             ok;
        ok = effectIs("same", 0, false, false,
                      "a definition returning its argument leaves what it returns to its caller") &&
             ok;
        ok = effectIs("tally", 0, false, true,
                      "a write a definition cannot place counts as one through its argument") &&
             ok;
        ok = effectIs("forward", 1, true, true,
                      "an argument past a definition's parameters is kept and written") &&
             ok;
        ok = effectIs("llvm.memcpy.p0.p0.i64", 0, false, true, "a copy writes its destination") &&
             ok;
        ok = effectIs("llvm.memcpy.p0.p0.i64", 1, false, false,
                      "a copy neither writes nor keeps its source") &&
             ok;
        return ok;
    }

    /// Whether a thread started on an object holding its own handle may replace that handle when
    /// it takes a lock there (#201). The proof reads the lock's bytes from the lock's type, keeps
    /// them out of the accesses that report races, and refuses where the lock's type, place or
    /// extent is unknown, where the lock overlaps the handle, and where a call the classifier
    /// does not recognize is handed the lock. Several of these programs are invalid, so no race
    /// could show the refusal: the proof is asked directly.
    bool testLocksInHandleStorageLeaveTheHandleOnlyWhenTyped()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        llvm::LLVMContext context;
        CompileRequest request;
        request.inputFile = fixturePath("tests/fixtures/lock_footprints.c").string();
        request.format = IRFormat::BC;
        CompileResult compiled = InMemoryIRCompiler().compile(request, context);
        if (!assertTrue(compiled.module != nullptr, "the lock footprints fixture compiles"))
            return false;

        const llvm::Module& module = *compiled.module;
        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module.getDataLayout());
        const auto mayReplace = [&](llvm::StringRef start) -> std::optional<bool>
        {
            const llvm::Function* function = module.getFunction(start);
            if (function == nullptr)
                return std::nullopt;
            for (const llvm::Instruction& instruction : llvm::instructions(*function))
            {
                const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                if (call != nullptr &&
                    classifier.classify(*call) == analysis::CallKind::PThreadCreate)
                    return analysis::creationMayReplaceOwnHandle(
                        *call, analysis::CallKind::PThreadCreate, analysis::entryNamedBy(*call),
                        footprints);
            }
            return std::nullopt;
        };

        struct Case
        {
            llvm::StringRef start;
            bool refused;
            std::string_view message;
        };
        constexpr Case kCases[] = {
            {"first_start", false, "a typed lock declared first leaves the handle"},
            {"valued_start", false, "a typed lock past the handle, beside data, leaves it"},
            {"handed_start", false, "a helper locking the typed lock it is handed leaves it"},
            {"overlapping_start", true, "a lock sharing the handle's bytes is refused"},
            {"overlapping_helper_start", true, "so is one a helper handed it takes"},
            {"overlapping_object_helper_start", true, "so is one a helper handed the object takes"},
            {"beyond_start", true, "a lock a helper reaches past the one it is handed is refused"},
            {"inside_start", true, "a lock reached inside a typed one, past its start, is refused"},
            {"untyped_start", true, "a lock in bytes whose type names no lock is refused"},
            {"whole_start", true, "the object locked as a whole, untyped, is refused"},
            {"loaded_start", true, "a lock read out of the object is refused"},
            {"indexed_start", true, "a lock at a place read at run time is refused"},
            {"indexed_helper_start", true, "so is one handed to a helper"},
            {"guards_start", true, "so is a guard handed to a helper locking inside it"},
            {"spinning_start", true, "a spinlock, whose type names no lock, is refused"},
            {"unrecognized_start", true, "an unrecognized call handed the lock is refused"},
            {"escaping_start", true,
             "a write beside the lock to a global whose address the unit hands out is refused"},
            {"fielded_start", true, "so is one to a global whose field's address it hands out"},
            {"stored_start", true, "so is one to a global whose address it stores"},
            {"swapped_start", true, "so is one to a global whose address it swaps in atomically"},
            {"offered_start", true, "so is one to a global whose address it offers in an exchange"},
            {"read_start", false,
             "a write to a global only accessed leaves a handle read from the parameter's object"},
            {"passed_start", true, "so is one to a global whose address it hands to a call"},
            {"named_start", true, "so is one to a global another unit may name"},
        };
        bool ok = true;
        for (const Case& expected : kCases)
            ok = assertTrue(mayReplace(expected.start) == std::optional<bool>(expected.refused),
                            std::string(expected.message)) &&
                 ok;

        // The lock's bytes are synchronization: no access the data-race rule reads shows them,
        // and a write of data beside them keeps its own place.
        const llvm::Function* first = module.getFunction("first_entry");
        const llvm::Function* valued = module.getFunction("valued_entry");
        if (!assertTrue(first != nullptr && valued != nullptr, "the lock entries are found"))
            return false;
        const analysis::ParameterFootprint locked = footprints.of(*first, 0);
        ok = assertTrue(!locked.all.readsAnything() && !locked.all.writesAnything() &&
                            !locked.unshown.readsAnything() && !locked.unshown.writesAnything() &&
                            !locked.handedOn,
                        "taking a typed lock adds no access and hands nothing on") &&
             ok;

        llvm::StructType* valuedType = llvm::StructType::getTypeByName(context, "struct.Valued");
        if (!assertTrue(valuedType != nullptr, "the object holding a value is typed"))
            return false;
        const llvm::DataLayout& layout = module.getDataLayout();
        const auto valueBegin =
            static_cast<std::int64_t>(layout.getStructLayout(valuedType)->getElementOffset(2));
        const auto valueSize = static_cast<std::int64_t>(
            layout.getTypeStoreSize(valuedType->getElementType(2)).getFixedValue());
        const analysis::ParameterFootprint written = footprints.of(*valued, 0);
        ok = assertTrue(written.all.writes.size() == 1 && !written.all.writesWholeObject &&
                            written.all.writes.front().begin == valueBegin &&
                            written.all.writes.front().end == valueBegin + valueSize &&
                            !written.all.readsAnything() && !written.unshown.writesAnything() &&
                            !written.handedOn,
                        "a value written under the lock is the only write, at its own place") &&
             ok;
        return ok;
    }

    /// Whether a thread is handed the storage of its own handle when the handle's object and the
    /// pointer handed are two reads of one cell (#241). Two plain reads with nothing written
    /// between them give one value: another thread writing the cell meanwhile would race. Two
    /// atomic or volatile reads may give two, with no race, so the pointer handed may be the
    /// handle's own address, which the thread then writes. No C or C++ source clang compiles reads
    /// a pointer atomically, so the module is written by hand.
    bool testTwoReadsOfOneCellAreOneObjectOnlyWhenPlain()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
target datalayout = "e-m:e-i64:64-n32:64-S128"
%struct.Task = type { i32, i64, i64 }
@current = internal global ptr null, align 8
declare i32 @pthread_create(ptr, ptr, ptr, ptr)
define internal ptr @valuing(ptr %task) {
  store i32 1, ptr %task, align 8
  ret ptr null
}
define void @plain_start() {
  %task = load ptr, ptr @current, align 8
  %handle = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 1
  %handed = load ptr, ptr @current, align 8
  %started = call i32 @pthread_create(ptr %handle, ptr null, ptr @valuing, ptr %handed)
  ret void
}
define void @atomic_start() {
  %task = load atomic ptr, ptr @current seq_cst, align 8
  %handle = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 1
  %handed = load atomic ptr, ptr @current seq_cst, align 8
  %started = call i32 @pthread_create(ptr %handle, ptr null, ptr @valuing, ptr %handed)
  ret void
}
define void @relaxed_start() {
  %task = load atomic ptr, ptr @current monotonic, align 8
  %handle = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 1
  %handed = load atomic ptr, ptr @current monotonic, align 8
  %started = call i32 @pthread_create(ptr %handle, ptr null, ptr @valuing, ptr %handed)
  ret void
}
define void @volatile_start() {
  %task = load volatile ptr, ptr @current, align 8
  %handle = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 1
  %handed = load volatile ptr, ptr @current, align 8
  %started = call i32 @pthread_create(ptr %handle, ptr null, ptr @valuing, ptr %handed)
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of two reads parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        const auto mayReplace = [&](llvm::StringRef start) -> std::optional<bool>
        {
            const llvm::Function* function = module->getFunction(start);
            if (function == nullptr)
                return std::nullopt;
            for (const llvm::Instruction& instruction : llvm::instructions(*function))
            {
                const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                if (call != nullptr &&
                    classifier.classify(*call) == analysis::CallKind::PThreadCreate)
                {
                    const analysis::OwnHandleRewrite rewrite =
                        analysis::ownHandleRewriteBy(*call, analysis::CallKind::PThreadCreate,
                                                     analysis::entryNamedBy(*call), footprints);
                    return rewrite.always || !rewrite.ifCallersAlias.empty();
                }
            }
            return std::nullopt;
        };

        bool ok = assertTrue(mayReplace("plain_start") == std::optional<bool>(false),
                             "two plain reads of one cell are one object, written past the handle");
        ok = assertTrue(mayReplace("atomic_start") == std::optional<bool>(true),
                        "two atomic reads of one cell may give the handle's own address") &&
             ok;
        ok = assertTrue(mayReplace("relaxed_start") == std::optional<bool>(true),
                        "so may two relaxed ones") &&
             ok;
        ok = assertTrue(mayReplace("volatile_start") == std::optional<bool>(true),
                        "so may two volatile ones") &&
             ok;
        return ok;
    }

    /// The proof that a static task's self field holds the task's own address, asked directly:
    /// a function that may run again finds in the field, before its own store, the address an
    /// earlier run left there, and a write through that copy is a write of the field (#241).
    bool testOwnAddressOfAStaticTaskCountsWhatAnEarlierRunLeft()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Task = type { i64, i64, ptr }

@redirected = internal global %struct.Task zeroinitializer
@kept = internal global %struct.Task zeroinitializer
@other = internal global %struct.Task zeroinitializer

define void @redirecting() {
  %previous = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @redirected, i32 0, i32 2)
  store ptr @redirected, ptr getelementptr inbounds (%struct.Task, ptr @redirected, i32 0, i32 2)
  %field = getelementptr inbounds %struct.Task, ptr %previous, i32 0, i32 2
  store ptr @other, ptr %field
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @redirected, i32 0, i32 2)
  ret void
}

define i1 @keeping() {
  %previous = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @kept, i32 0, i32 2)
  %none = icmp eq ptr %previous, null
  store ptr @kept, ptr getelementptr inbounds (%struct.Task, ptr @kept, i32 0, i32 2)
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @kept, i32 0, i32 2)
  ret i1 %none
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr,
                        "the module of two static tasks parses: " + error.message))
            return false;

        // The read asked about is the last load of each function.
        const auto readIn = [&](llvm::StringRef name) -> const llvm::Instruction*
        {
            const llvm::Function* function = module->getFunction(name);
            if (function == nullptr)
                return nullptr;
            const llvm::Instruction* read = nullptr;
            for (const llvm::Instruction& instruction : llvm::instructions(*function))
                if (llvm::isa<llvm::LoadInst>(instruction))
                    read = &instruction;
            return read;
        };
        const llvm::GlobalVariable* redirected =
            module->getGlobalVariable("redirected", /*AllowInternal=*/true);
        const llvm::GlobalVariable* kept =
            module->getGlobalVariable("kept", /*AllowInternal=*/true);
        const llvm::Instruction* redirectedRead = readIn("redirecting");
        const llvm::Instruction* keptRead = readIn("keeping");
        if (!assertTrue(redirected != nullptr && kept != nullptr && redirectedRead != nullptr &&
                            keptRead != nullptr,
                        "each function reads its task's self field"))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        constexpr std::int64_t kSelfField = 16;
        constexpr std::uint64_t kPointerSize = 8;
        bool ok = assertTrue(
            !analysis::ownAddressRead(*redirected, kSelfField, kPointerSize, *redirectedRead,
                                      footprints)
                 .has_value(),
            "a write through the copy an earlier run may have left in the field leaves it unknown");
        ok = assertTrue(analysis::ownAddressRead(*kept, kSelfField, kPointerSize, *keptRead,
                                                 footprints) == std::optional<std::int64_t>(0),
                        "a copy only compared leaves the field holding the task's own address") &&
             ok;
        return ok;
    }

    /// What the own-address proof finds at the last read of a task's self field, 16 bytes into it,
    /// in `function`: the task is the global named `global`, or the function's first alloca. Empty
    /// when the module has no such read, so that a refusal is never taken for a missing case.
    std::optional<std::optional<std::int64_t>> ownAddressAtLastRead(
        const llvm::Module& module, llvm::StringRef function, llvm::StringRef global,
        ctrace::concurrency::internal::analysis::ParameterFootprints& footprints,
        const ctrace::concurrency::internal::analysis::GlobalAddressKeeping* globals = nullptr)
    {
        constexpr std::int64_t kSelfField = 16;
        constexpr std::uint64_t kPointerSize = 8;
        const llvm::Function* code = module.getFunction(function);
        if (code == nullptr)
            return std::nullopt;
        const llvm::Value* task =
            global.empty() ? nullptr : module.getGlobalVariable(global, /*AllowInternal=*/true);
        const llvm::Instruction* read = nullptr;
        for (const llvm::Instruction& instruction : llvm::instructions(*code))
        {
            if (task == nullptr && llvm::isa<llvm::AllocaInst>(instruction))
                task = &instruction;
            if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(&instruction);
                load != nullptr && task != nullptr &&
                llvm::getUnderlyingObject(load->getPointerOperand()) == task)
                read = load;
        }
        if (task == nullptr || read == nullptr)
            return std::nullopt;
        return ctrace::concurrency::internal::analysis::ownAddressRead(
            *task, kSelfField, kPointerSize, *read, footprints, globals);
    }

    /// What the own-address proof takes for a store of the task's address (#241): only an address
    /// computed from the task, stored through a pointer computed from it. A copy read back from the
    /// field may hold another address on a path where no store of the task's own preceded it, and a
    /// store of it, or through it, leaves the field unknown.
    bool testOwnAddressIsKeptOnlyByStoresComputedFromTheTask()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Task = type { i64, i64, ptr }

@other = internal global %struct.Task zeroinitializer

; C1, value side: a copy read back where the address is kept on one path only, stored back.
define void @c1_storing_copy_back(i1 %keep) {
entry:
  %task = alloca %struct.Task
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr @other, ptr %self
  br i1 %keep, label %own, label %join
own:
  store ptr %task, ptr %self
  br label %join
join:
  %copy = load ptr, ptr %self
  store ptr %copy, ptr %self
  %read = load ptr, ptr %self
  ret void
}

; C1, pointer side: the task's address stored through such a copy.
define void @c1_storing_through_copy(i1 %keep) {
entry:
  %task = alloca %struct.Task
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr @other, ptr %self
  br i1 %keep, label %own, label %join
own:
  store ptr %task, ptr %self
  br label %join
join:
  %copy = load ptr, ptr %self
  %field = getelementptr inbounds %struct.Task, ptr %copy, i32 0, i32 2
  store ptr %task, ptr %field
  %read = load ptr, ptr %self
  ret void
}

; C1, both sides: a copy stored through another copy, both read back where the address is kept
; on one path only.
define void @c1_both_copies(i1 %keep) {
entry:
  %task = alloca %struct.Task
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr @other, ptr %self
  br i1 %keep, label %own, label %join
own:
  store ptr %task, ptr %self
  br label %join
join:
  %copy = load ptr, ptr %self
  %again = load ptr, ptr %self
  %field = getelementptr inbounds %struct.Task, ptr %again, i32 0, i32 2
  store ptr %copy, ptr %field
  %read = load ptr, ptr %self
  ret void
}

; C1 control: unconditional store of the address, copy only compared.
define i1 @c1_comparing_copy() {
entry:
  %task = alloca %struct.Task
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr @other, ptr %self
  store ptr %task, ptr %self
  %copy = load ptr, ptr %self
  %none = icmp eq ptr %copy, null
  %read = load ptr, ptr %self
  ret i1 %none
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of tasks parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        using Held = std::optional<std::optional<std::int64_t>>;
        const Held refused{std::optional<std::int64_t>{}};
        const Held ownAddress{std::optional<std::int64_t>{0}};
        bool ok = true;
        ok = assertTrue(ownAddressAtLastRead(*module, "c1_storing_copy_back", "", footprints) ==
                            refused,
                        "a copy read back where the address is kept on one path only, stored back, "
                        "leaves the field unknown") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "c1_storing_through_copy", "", footprints) ==
                            refused,
                        "the task's address stored through such a copy may land in another task") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "c1_both_copies", "", footprints) == refused,
                        "a copy stored through another copy keeps nothing of the task's address") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "c1_comparing_copy", "", footprints) ==
                            ownAddress,
                        "a copy only compared leaves the field holding the task's own address") &&
             ok;
        return ok;
    }

    /// A copy of the task's address kept in a local slot whose address goes nowhere is followed through
    /// the slot's reads (#241): read back and only compared, it leaves the field holding the task's own
    /// address; read back and written through, stored back, handed on, or the slot reached otherwise or
    /// read as an integer, it leaves the field unknown.
    bool testOwnAddressFollowsCopiesKeptInLocalSlots()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Task = type { i64, i64, ptr }

@other = internal global %struct.Task zeroinitializer
@before = internal global %struct.Task zeroinitializer
@before_written = internal global %struct.Task zeroinitializer

declare void @keep(ptr)
declare void @use(ptr)

; (b) a copy kept in a local slot, only compared.
define i1 @b1_slot_only_compared() {
entry:
  %task = alloca %struct.Task
  %slot = alloca ptr
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr %task, ptr %self
  %copy = load ptr, ptr %self
  store ptr %copy, ptr %slot
  %again = load ptr, ptr %slot
  %none = icmp eq ptr %again, null
  %read = load ptr, ptr %self
  ret i1 %none
}

; (b) a copy kept in a local slot, read back and written through.
define void @b2_slot_written_through() {
entry:
  %task = alloca %struct.Task
  %slot = alloca ptr
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr %task, ptr %self
  %copy = load ptr, ptr %self
  store ptr %copy, ptr %slot
  %again = load ptr, ptr %slot
  %field = getelementptr inbounds %struct.Task, ptr %again, i32 0, i32 2
  store ptr @other, ptr %field
  %read = load ptr, ptr %self
  ret void
}

; (b) a copy kept in a slot where the address is kept on one path only, stored back.
define void @b3_slot_stored_back(i1 %keep) {
entry:
  %task = alloca %struct.Task
  %slot = alloca ptr
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr @other, ptr %self
  br i1 %keep, label %own, label %join
own:
  store ptr %task, ptr %self
  br label %join
join:
  %copy = load ptr, ptr %self
  store ptr %copy, ptr %slot
  %again = load ptr, ptr %slot
  store ptr %again, ptr %self
  %read = load ptr, ptr %self
  ret void
}

; (b) the slot's own address handed to a call: the copy may go anywhere.
define i1 @b4_slot_address_handed_on() {
entry:
  %task = alloca %struct.Task
  %slot = alloca ptr
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr %task, ptr %self
  %copy = load ptr, ptr %self
  store ptr %copy, ptr %slot
  call void @keep(ptr %slot)
  %again = load ptr, ptr %slot
  %none = icmp eq ptr %again, null
  %read = load ptr, ptr %self
  ret i1 %none
}

; (b) the slot overwritten with another task's address, then written through.
define void @b5_slot_overwritten_then_written() {
entry:
  %task = alloca %struct.Task
  %slot = alloca ptr
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr %task, ptr %self
  %copy = load ptr, ptr %self
  store ptr %copy, ptr %slot
  store ptr @other, ptr %slot
  %again = load ptr, ptr %slot
  %field = getelementptr inbounds %struct.Task, ptr %again, i32 0, i32 2
  store ptr @other, ptr %field
  %read = load ptr, ptr %self
  ret void
}

; (b) a static task's field read before the store into a slot, only compared (g10b).
define i1 @b6_static_read_before_only_compared() {
entry:
  %slot = alloca ptr
  %copy = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @before, i32 0, i32 2)
  store ptr %copy, ptr %slot
  store ptr @before, ptr getelementptr inbounds (%struct.Task, ptr @before, i32 0, i32 2)
  %again = load ptr, ptr %slot
  %none = icmp eq ptr %again, null
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @before, i32 0, i32 2)
  ret i1 %none
}

; (b) the same, the copy read back from the slot and written through (g6 by a slot).
define void @b7_static_read_before_written_through() {
entry:
  %slot = alloca ptr
  %copy = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @before_written, i32 0, i32 2)
  store ptr %copy, ptr %slot
  store ptr @before_written, ptr getelementptr inbounds (%struct.Task, ptr @before_written, i32 0, i32 2)
  %again = load ptr, ptr %slot
  %field = getelementptr inbounds %struct.Task, ptr %again, i32 0, i32 2
  store ptr @other, ptr %field
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @before_written, i32 0, i32 2)
  ret void
}

; (b) a copy handed on from the slot to a call this unit has no code for.
define void @b8_slot_copy_handed_to_call() {
entry:
  %task = alloca %struct.Task
  %slot = alloca ptr
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr %task, ptr %self
  %copy = load ptr, ptr %self
  store ptr %copy, ptr %slot
  %again = load ptr, ptr %slot
  call void @use(ptr %again)
  %read = load ptr, ptr %self
  ret void
}

; (b) the copy carried through a second slot, then written through.
define void @b9_two_slots_written_through() {
entry:
  %task = alloca %struct.Task
  %first = alloca ptr
  %second = alloca ptr
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr %task, ptr %self
  %copy = load ptr, ptr %self
  store ptr %copy, ptr %first
  %again = load ptr, ptr %first
  store ptr %again, ptr %second
  %last = load ptr, ptr %second
  %field = getelementptr inbounds %struct.Task, ptr %last, i32 0, i32 2
  store ptr @other, ptr %field
  %read = load ptr, ptr %self
  ret void
}

; (b) the slot read as an integer: the address taken apart.
define i64 @b10_slot_read_as_integer() {
entry:
  %task = alloca %struct.Task
  %slot = alloca ptr
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr %task, ptr %self
  %copy = load ptr, ptr %self
  store ptr %copy, ptr %slot
  %bits = load i64, ptr %slot
  %read = load ptr, ptr %self
  ret i64 %bits
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of tasks parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        using Held = std::optional<std::optional<std::int64_t>>;
        const Held refused{std::optional<std::int64_t>{}};
        const Held ownAddress{std::optional<std::int64_t>{0}};
        bool ok = true;
        ok = assertTrue(ownAddressAtLastRead(*module, "b1_slot_only_compared", "", footprints) ==
                            ownAddress,
                        "a copy kept in a slot and only compared leaves the field holding the "
                        "task's own address") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "b2_slot_written_through", "", footprints) ==
                            refused,
                        "a copy read back from a slot and written through writes the field") &&
             ok;
        ok = assertTrue(
                 ownAddressAtLastRead(*module, "b3_slot_stored_back", "", footprints) == refused,
                 "a copy read back from a slot and stored back keeps nothing of the address") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "b4_slot_address_handed_on", "",
                                             footprints) == refused,
                        "a slot whose address a call is handed may give the copy to anyone") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "b5_slot_overwritten_then_written", "",
                                             footprints) == refused,
                        "a slot overwritten and then written through may still write the field") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "b6_static_read_before_only_compared",
                                             "before", footprints) == ownAddress,
                        "a static task's field read into a slot before its address, only compared, "
                        "leaves the field holding it") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "b7_static_read_before_written_through",
                                             "before_written", footprints) == refused,
                        "the same copy written through may be the address an earlier run left") &&
             ok;
        ok = assertTrue(
                 ownAddressAtLastRead(*module, "b8_slot_copy_handed_to_call", "", footprints) ==
                     refused,
                 "a copy handed from a slot to a call without code here may be written through") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "b9_two_slots_written_through", "",
                                             footprints) == refused,
                        "a copy carried through two slots and written through writes the field") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "b10_slot_read_as_integer", "", footprints) ==
                            refused,
                        "a slot read as an integer takes the address apart") &&
             ok;
        return ok;
    }

    /// In the program's entry, when it runs once, a static task's field follows the order of that run
    /// (#241): another address written first, the field and the whole task copied before the task's own
    /// address, leave the field holding it; told nothing of the entry, the proof refuses, and another
    /// address written after the task's own leaves the field unknown either way.
    bool testOwnAddressOfAStaticTaskFollowsTheOrderOfAnEntryRunningOnce()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Task = type { i64, i64, ptr }

@other = internal global %struct.Task zeroinitializer
@task = internal global %struct.Task zeroinitializer
@late = internal global %struct.Task zeroinitializer

declare void @llvm.memcpy.p0.p0.i64(ptr, ptr, i64, i1)

; (a) main writes another address first, copies the field and the whole task, then keeps its own
; address: g10. With the entry running once, the copies come before every store of the address.
; @late: the task's own address kept, then another address written after it, before the read.
define i32 @main(i32 %argc) {
entry:
  %slot = alloca ptr
  %snapshot = alloca %struct.Task
  store ptr @other, ptr getelementptr inbounds (%struct.Task, ptr @task, i32 0, i32 2)
  %copy = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @task, i32 0, i32 2)
  store ptr %copy, ptr %slot
  call void @llvm.memcpy.p0.p0.i64(ptr %snapshot, ptr @task, i64 24, i1 false)
  store ptr @task, ptr getelementptr inbounds (%struct.Task, ptr @task, i32 0, i32 2)
  %again = load ptr, ptr %slot
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @task, i32 0, i32 2)
  store ptr @late, ptr getelementptr inbounds (%struct.Task, ptr @late, i32 0, i32 2)
  store ptr @other, ptr getelementptr inbounds (%struct.Task, ptr @late, i32 0, i32 2)
  %later = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @late, i32 0, i32 2)
  ret i32 0
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of tasks parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        using Held = std::optional<std::optional<std::int64_t>>;
        const Held refused{std::optional<std::int64_t>{}};
        const Held ownAddress{std::optional<std::int64_t>{0}};
        analysis::GlobalAddressKeeping once;
        once.entryRunningOnce = module->getFunction("main");
        bool ok = true;
        ok = assertTrue(ownAddressAtLastRead(*module, "main", "task", footprints, &once) ==
                            ownAddress,
                        "copies taken before the address in an entry running once lead nowhere "
                        "back to the task") &&
             ok;
        ok =
            assertTrue(ownAddressAtLastRead(*module, "main", "task", footprints) == refused,
                       "told nothing of the entry, a function that may run again keeps no order") &&
            ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "main", "late", footprints, &once) == refused,
                        "another address written after the task's own leaves the field unknown") &&
             ok;
        return ok;
    }

    /// What a read of a field finds once the field is settled (#241): every write leaves a known
    /// pointer, one comes ahead of the read on every path and none may follow it. A field moved to
    /// another task through a copy before the read holds the task or the other task; a write after the
    /// read, a pointer of unknown origin, no write ahead of the read, or a static task in a function that
    /// may run again leave nothing settled.
    bool testFieldReadIsSettledOnlyWhenNoWriteMayFollow()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Task = type { i64, i64, ptr }

@other = internal global %struct.Task zeroinitializer
@last = internal global %struct.Task zeroinitializer
@written_once = internal global %struct.Task zeroinitializer

; f1: the field pointed at the other task through a copy before the read, nothing after.
define void @f1_moved_before_read() {
  %task = alloca %struct.Task
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr %task, ptr %self
  %copy = load ptr, ptr %self
  %field = getelementptr inbounds %struct.Task, ptr %copy, i32 0, i32 2
  store ptr @other, ptr %field
  %read = load ptr, ptr %self
  ret void
}

; f2: the same, then the field written again after the read.
define void @f2_moved_after_read() {
  %task = alloca %struct.Task
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr %task, ptr %self
  %copy = load ptr, ptr %self
  %field = getelementptr inbounds %struct.Task, ptr %copy, i32 0, i32 2
  store ptr @other, ptr %field
  %read = load ptr, ptr %self
  store ptr @last, ptr %self
  ret void
}

; f3: a pointer of unknown origin written into the field.
define void @f3_unknown_value(ptr %somewhere) {
  %task = alloca %struct.Task
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr %task, ptr %self
  store ptr %somewhere, ptr %self
  %read = load ptr, ptr %self
  ret void
}

; The only write of the field does not come ahead of the read on every path.
define void @no_write_ahead(i1 %c) {
entry:
  %task = alloca %struct.Task
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  br i1 %c, label %write, label %join
write:
  store ptr @other, ptr %self
  br label %join
join:
  %read = load ptr, ptr %self
  ret void
}

; A static task's field written once before the read, in a function that may run again.
define void @static_written_once() {
  store ptr @other, ptr getelementptr inbounds (%struct.Task, ptr @written_once, i32 0, i32 2)
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @written_once, i32 0, i32 2)
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of tasks parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        // The pointers the last read of the task's self field may find, by object name, or nothing
        // when the field is not settled there; the task is the global named, or the first alloca.
        const auto settledAt = [&](llvm::StringRef name, llvm::StringRef global,
                                   const analysis::GlobalAddressKeeping* globals)
            -> std::optional<std::vector<std::string>>
        {
            const llvm::Function* function = module->getFunction(name);
            const llvm::Value* task =
                global.empty() ? nullptr
                               : module->getGlobalVariable(global, /*AllowInternal=*/true);
            const llvm::Instruction* read = nullptr;
            for (const llvm::Instruction& instruction : llvm::instructions(*function))
            {
                if (task == nullptr && llvm::isa<llvm::AllocaInst>(instruction))
                    task = &instruction;
                if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(&instruction);
                    load != nullptr && llvm::getUnderlyingObject(load->getPointerOperand()) == task)
                    read = load;
            }
            const analysis::FieldRead field =
                analysis::fieldRead(*task, 16, 8, *read, footprints, globals);
            if (!field.settled.has_value())
                return std::nullopt;
            std::vector<std::string> found;
            for (const auto& [object, offset] : *field.settled)
                found.push_back((object == task ? std::string("task") : object->getName().str()) +
                                "+" + std::to_string(offset));
            std::sort(found.begin(), found.end());
            return found;
        };
        analysis::GlobalAddressKeeping once;
        once.entryRunningOnce = module->getFunction("static_written_once");
        using Found = std::optional<std::vector<std::string>>;
        bool ok = assertTrue(settledAt("f1_moved_before_read", "", nullptr) ==
                                 Found{std::vector<std::string>{"other+0", "task+0"}},
                             "a field moved through a copy before the read holds the task or the "
                             "other task");
        ok = assertTrue(!settledAt("f2_moved_after_read", "", nullptr).has_value(),
                        "a write that may follow the read leaves nothing settled") &&
             ok;
        ok = assertTrue(!settledAt("f3_unknown_value", "", nullptr).has_value(),
                        "a pointer of unknown origin leaves nothing settled") &&
             ok;
        ok = assertTrue(!settledAt("no_write_ahead", "", nullptr).has_value(),
                        "with no write ahead of the read on every path, nothing is settled") &&
             ok;
        ok = assertTrue(!settledAt("static_written_once", "written_once", nullptr).has_value(),
                        "a static task's field in a function that may run again is not settled") &&
             ok;
        ok = assertTrue(settledAt("static_written_once", "written_once", &once) ==
                            Found{std::vector<std::string>{"other+0"}},
                        "the same field read in the entry running once is settled") &&
             ok;
        return ok;
    }

    /// The own-address proof refuses a global another unit may name (#241): its writes there are not
    /// in sight, whatever this unit writes. The same keeping of the task's address in a global this unit
    /// alone names leaves the field holding it.
    bool testOwnAddressOfAGlobalOtherUnitsMayNameIsRefused()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Task = type { i64, i64, ptr }

@shared_task = global %struct.Task zeroinitializer
@own_task = internal global %struct.Task zeroinitializer

define void @keeping_shared() {
  store ptr @shared_task, ptr getelementptr inbounds (%struct.Task, ptr @shared_task, i32 0, i32 2)
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @shared_task, i32 0, i32 2)
  ret void
}

define void @keeping_own() {
  store ptr @own_task, ptr getelementptr inbounds (%struct.Task, ptr @own_task, i32 0, i32 2)
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @own_task, i32 0, i32 2)
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of tasks parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        using Held = std::optional<std::optional<std::int64_t>>;
        const Held refused{std::optional<std::int64_t>{}};
        const Held ownAddress{std::optional<std::int64_t>{0}};
        bool ok = true;
        ok = assertTrue(ownAddressAtLastRead(*module, "keeping_shared", "shared_task",
                                             footprints) == refused,
                        "a global another unit may name is refused") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "keeping_own", "own_task", footprints) ==
                            ownAddress,
                        "the same in a global this unit alone names holds the task's address") &&
             ok;
        return ok;
    }

    /// A slot holding the task's address or another task's, read back (#241): stored back into the
    /// field, or the task's address stored through it, keeps nothing of the address, whichever store the
    /// walk meets first.
    bool testOwnAddressRefusesCopiesReadFromASlotHoldingEither()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Task = type { i64, i64, ptr }

@other = internal global %struct.Task zeroinitializer

; m02: a slot holding the task's address or the other task's, read back and stored into the field.
define void @k02_slot_maybe_stored_back(i1 %c) {
entry:
  %task = alloca %struct.Task
  %slot = alloca ptr
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr %task, ptr %slot
  br i1 %c, label %elsewhere, label %join
elsewhere:
  store ptr @other, ptr %slot
  br label %join
join:
  %r = load ptr, ptr %slot
  store ptr %r, ptr %self
  %read = load ptr, ptr %self
  ret void
}

; m03: the task's address stored through such a slot's read, the slot filled in a block parsed last.
define void @k03_address_stored_through_slot_read(i1 %c) {
entry:
  %task = alloca %struct.Task
  %slot = alloca ptr
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  br label %fill
use:
  %r = load ptr, ptr %slot
  %f = getelementptr inbounds %struct.Task, ptr %r, i32 0, i32 2
  store ptr %task, ptr %f
  %read = load ptr, ptr %self
  ret void
fill:
  store ptr %task, ptr %slot
  br i1 %c, label %elsewhere, label %use
elsewhere:
  store ptr @other, ptr %slot
  br label %use
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of tasks parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        using Held = std::optional<std::optional<std::int64_t>>;
        const Held refused{std::optional<std::int64_t>{}};
        const Held ownAddress{std::optional<std::int64_t>{0}};
        bool ok = true;
        ok = assertTrue(ownAddressAtLastRead(*module, "k02_slot_maybe_stored_back", "",
                                             footprints) == refused,
                        "a read of a slot holding either address, stored back, keeps nothing") &&
             ok;
        ok = assertTrue(
                 ownAddressAtLastRead(*module, "k03_address_stored_through_slot_read", "",
                                      footprints) == refused,
                 "the task's address stored through such a read may land in the other task") &&
             ok;
        (void)ownAddress;
        return ok;
    }

    /// A slot read as an integer, handed to a function that turns it back into a pointer and writes
    /// the field through it, leaves the field unknown (#241).
    bool testOwnAddressRefusesASlotReadAsAnIntegerHandedOn()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Task = type { i64, i64, ptr }

@other = internal global %struct.Task zeroinitializer

define internal void @rewrite_bits(i64 %bits) {
  %p = inttoptr i64 %bits to ptr
  %f = getelementptr inbounds %struct.Task, ptr %p, i32 0, i32 2
  store ptr @other, ptr %f
  ret void
}

; m06: the slot read as an integer and handed to a function writing through it.
define void @k06_slot_bits_handed_on() {
  %task = alloca %struct.Task
  %slot = alloca ptr
  %self = getelementptr inbounds %struct.Task, ptr %task, i32 0, i32 2
  store ptr %task, ptr %self
  %copy = load ptr, ptr %self
  store ptr %copy, ptr %slot
  %bits = load i64, ptr %slot
  call void @rewrite_bits(i64 %bits)
  %read = load ptr, ptr %self
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of tasks parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        using Held = std::optional<std::optional<std::int64_t>>;
        const Held refused{std::optional<std::int64_t>{}};
        const Held ownAddress{std::optional<std::int64_t>{0}};
        bool ok = true;
        ok = assertTrue(ownAddressAtLastRead(*module, "k06_slot_bits_handed_on", "", footprints) ==
                            refused,
                        "a slot read as an integer and handed on may write the field") &&
             ok;
        (void)ownAddress;
        return ok;
    }

    /// The order of a run holds only in the entry running once (#241): another function, which may run
    /// again, keeps none even told of that entry, and a helper writing the field leaves it unknown though
    /// main runs once, wherever main stores the address, while main's own task keeps its address.
    bool testOwnAddressKeepsOrderOnlyInTheEntryRunningOnce()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Task = type { i64, i64, ptr }

@other = internal global %struct.Task zeroinitializer
@entry_task = internal global %struct.Task zeroinitializer
@run_task = internal global %struct.Task zeroinitializer
@helper_task = internal global %struct.Task zeroinitializer

define i32 @main() {
  store ptr @entry_task, ptr getelementptr inbounds (%struct.Task, ptr @entry_task, i32 0, i32 2)
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @entry_task, i32 0, i32 2)
  store ptr @helper_task, ptr getelementptr inbounds (%struct.Task, ptr @helper_task, i32 0, i32 2)
  call void @point_helper_task_elsewhere()
  %helper_read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @helper_task, i32 0, i32 2)
  ret i32 0
}

; m07: a function other than the entry, which may run again, reading a static task.
define void @k07_run() {
  %previous = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @run_task, i32 0, i32 2)
  store ptr @run_task, ptr getelementptr inbounds (%struct.Task, ptr @run_task, i32 0, i32 2)
  %field = getelementptr inbounds %struct.Task, ptr %previous, i32 0, i32 2
  store ptr @other, ptr %field
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @run_task, i32 0, i32 2)
  ret void
}

; m08: a helper writing the static task's field, main running once.
define internal void @point_helper_task_elsewhere() {
  store ptr @other, ptr getelementptr inbounds (%struct.Task, ptr @helper_task, i32 0, i32 2)
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of tasks parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        using Held = std::optional<std::optional<std::int64_t>>;
        const Held refused{std::optional<std::int64_t>{}};
        const Held ownAddress{std::optional<std::int64_t>{0}};
        analysis::GlobalAddressKeeping once;
        once.entryRunningOnce = module->getFunction("main");
        bool ok = true;
        ok = assertTrue(ownAddressAtLastRead(*module, "k07_run", "run_task", footprints, &once) ==
                            refused,
                        "a function other than the entry keeps no order") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "main", "helper_task", footprints, &once) ==
                            refused,
                        "a helper writing the field leaves it unknown though main runs once") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*module, "main", "entry_task", footprints, &once) ==
                            ownAddress,
                        "main's own task keeps its address") &&
             ok;

        // The same stores past a branch, out of main's entry block.
        constexpr std::string_view kBranchingModule = R"(
%struct.Task = type { i64, i64, ptr }

@other = internal global %struct.Task zeroinitializer
@entry_task = internal global %struct.Task zeroinitializer
@helper_task = internal global %struct.Task zeroinitializer

define i32 @main() {
entry:
  br label %body
body:
  store ptr @entry_task, ptr getelementptr inbounds (%struct.Task, ptr @entry_task, i32 0, i32 2)
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @entry_task, i32 0, i32 2)
  store ptr @helper_task, ptr getelementptr inbounds (%struct.Task, ptr @helper_task, i32 0, i32 2)
  call void @point_helper_task_elsewhere()
  %helper_read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @helper_task, i32 0, i32 2)
  ret i32 0
}

define internal void @point_helper_task_elsewhere() {
  store ptr @other, ptr getelementptr inbounds (%struct.Task, ptr @helper_task, i32 0, i32 2)
  ret void
}
)";
        llvm::LLVMContext branchingContext;
        const std::unique_ptr<llvm::Module> branching =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kBranchingModule,
                                                                  branchingContext, error);
        if (!assertTrue(branching != nullptr,
                        "the module storing past a branch parses: " + error.message))
            return false;
        analysis::ParameterFootprints branchingFootprints(classifier, branching->getDataLayout());
        analysis::GlobalAddressKeeping branchingOnce;
        branchingOnce.entryRunningOnce = branching->getFunction("main");
        ok = assertTrue(ownAddressAtLastRead(*branching, "main", "helper_task", branchingFootprints,
                                             &branchingOnce) == refused,
                        "a helper writing the field leaves it unknown wherever main stores the "
                        "address") &&
             ok;
        ok = assertTrue(ownAddressAtLastRead(*branching, "main", "entry_task", branchingFootprints,
                                             &branchingOnce) == ownAddress,
                        "main's own task keeps its address past a branch") &&
             ok;
        return ok;
    }

    /// A function judged in its first run, which its caller proves no other run of precedes or
    /// overlaps, keeps the order of that run for a static task (#241): what an earlier run would
    /// leave in the field is not there yet. Another function writing the field, or a write of it
    /// after the task's own address, still leaves it unknown, and the first run of one function
    /// says nothing of another.
    bool testOwnAddressOfAStaticTaskInTheFirstRunOfItsFunction()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Task = type { i64, i64, ptr }

@other = internal global %struct.Task zeroinitializer
@first_task = internal global %struct.Task zeroinitializer
@elsewhere_task = internal global %struct.Task zeroinitializer
@after_task = internal global %struct.Task zeroinitializer

define i32 @main() {
  ret i32 0
}

; What an earlier run left in the field is read, the task's address stored, then the field the
; earlier value leads to pointed elsewhere.
define internal void @first_run() {
  %previous = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @first_task, i32 0, i32 2)
  store ptr @first_task, ptr getelementptr inbounds (%struct.Task, ptr @first_task, i32 0, i32 2)
  %field = getelementptr inbounds %struct.Task, ptr %previous, i32 0, i32 2
  store ptr @other, ptr %field
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @first_task, i32 0, i32 2)
  ret void
}

; The task's address stored and read back, the field also written by another function.
define internal void @elsewhere_run() {
  store ptr @elsewhere_task, ptr getelementptr inbounds (%struct.Task, ptr @elsewhere_task, i32 0, i32 2)
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @elsewhere_task, i32 0, i32 2)
  ret void
}

define internal void @point_elsewhere() {
  store ptr @other, ptr getelementptr inbounds (%struct.Task, ptr @elsewhere_task, i32 0, i32 2)
  ret void
}

; The field pointed elsewhere after the task's address is stored, in the same run.
define internal void @after_run() {
  store ptr @after_task, ptr getelementptr inbounds (%struct.Task, ptr @after_task, i32 0, i32 2)
  store ptr @other, ptr getelementptr inbounds (%struct.Task, ptr @after_task, i32 0, i32 2)
  %read = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @after_task, i32 0, i32 2)
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of first runs parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        using Held = std::optional<std::optional<std::int64_t>>;
        const Held refused{std::optional<std::int64_t>{}};
        const Held ownAddress{std::optional<std::int64_t>{0}};
        const auto judgedIn = [&](llvm::StringRef firstRun)
        {
            analysis::GlobalAddressKeeping globals;
            globals.entryRunningOnce = module->getFunction("main");
            globals.firstRunOf = firstRun.empty() ? nullptr : module->getFunction(firstRun);
            return globals;
        };
        bool ok = true;
        analysis::GlobalAddressKeeping globals = judgedIn("");
        ok = assertTrue(ownAddressAtLastRead(*module, "first_run", "first_task", footprints,
                                             &globals) == refused,
                        "a function not proven to run first keeps no order on a static task") &&
             ok;
        globals = judgedIn("first_run");
        ok = assertTrue(ownAddressAtLastRead(*module, "first_run", "first_task", footprints,
                                             &globals) == ownAddress,
                        "the first run of a function keeps its order on a static task") &&
             ok;
        globals = judgedIn("after_run");
        ok = assertTrue(ownAddressAtLastRead(*module, "first_run", "first_task", footprints,
                                             &globals) == refused,
                        "the first run of another function keeps no order here") &&
             ok;
        globals = judgedIn("elsewhere_run");
        ok = assertTrue(ownAddressAtLastRead(*module, "elsewhere_run", "elsewhere_task", footprints,
                                             &globals) == refused,
                        "a field another function writes stays unknown in the first run") &&
             ok;
        globals = judgedIn("after_run");
        ok = assertTrue(ownAddressAtLastRead(*module, "after_run", "after_task", footprints,
                                             &globals) == refused,
                        "a field pointed elsewhere after the task's address stays unknown in the "
                        "first run") &&
             ok;
        return ok;
    }

    /// `blockRuns` of the block named `blockName` of `module`'s function `name`. The cycles its
    /// tests stay in die here, so they are left out: a test is told by its block.
    std::optional<ctrace::concurrency::internal::analysis::BlockRuns>
    blockRunsOf(const llvm::Module& module, llvm::StringRef name, llvm::StringRef blockName,
                llvm::ArrayRef<const llvm::CallBase*> calls = {})
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        llvm::Function& function = *module.getFunction(name);
        const llvm::DominatorTree dominators(function);
        llvm::CycleInfo cycles;
        cycles.compute(function);
        const auto block = llvm::find_if(function, [&](const llvm::BasicBlock& each)
                                         { return each.getName() == blockName; });
        std::optional<analysis::BlockRuns> runs =
            analysis::blockRuns(*block, cycles, dominators, calls);
        if (runs.has_value())
        {
            for (auto& [test, cycle] : runs->tests)
                cycle = nullptr;
        }
        return runs;
    }

    std::optional<unsigned>
    countOf(const std::optional<ctrace::concurrency::internal::analysis::BlockRuns>& runs)
    {
        return runs.has_value() ? std::optional(runs->runs) : std::nullopt;
    }

    /// Whether `test` is the only test `runs` ends.
    bool endsOnly(const std::optional<ctrace::concurrency::internal::analysis::BlockRuns>& runs,
                  llvm::StringRef test)
    {
        return runs.has_value() && runs->tests.size() == 1 &&
               runs->tests.front().first->getName() == test;
    }

    /// The runs a block of a loop -O0 lowers from a local counter makes at most (#241): a counter
    /// stored a constant on the way in and its sum with a positive step, tested against a
    /// constant, bounds them, one more for a block running before the test; a bound read from a
    /// parameter, a counter written in the body or whose address goes elsewhere, a way back to
    /// the test skipping the step, a counter counting down, or one wrapping before the test
    /// leaves bounds nothing.
    bool testBlockRunsOfLoopsLoweredFromALocalCounter()
    {
        constexpr std::string_view kModule = R"(
declare void @use(ptr)

define void @two() {
entry:
  %i = alloca i32
  store i32 0, ptr %i
  br label %cond
cond:
  %v = load i32, ptr %i
  %c = icmp slt i32 %v, 2
  br i1 %c, label %body, label %end
body:
  br label %inc
inc:
  %w = load i32, ptr %i
  %n = add nsw i32 %w, 1
  store i32 %n, ptr %i
  br label %cond
end:
  ret void
}

define void @three() {
entry:
  %i = alloca i32
  store i32 0, ptr %i
  br label %cond
cond:
  %v = load i32, ptr %i
  %c = icmp slt i32 %v, 3
  br i1 %c, label %body, label %end
body:
  br label %inc
inc:
  %w = load i32, ptr %i
  %n = add nsw i32 %w, 1
  store i32 %n, ptr %i
  br label %cond
end:
  ret void
}

define void @inclusive() {
entry:
  %i = alloca i32
  store i32 0, ptr %i
  br label %cond
cond:
  %v = load i32, ptr %i
  %c = icmp sle i32 %v, 2
  br i1 %c, label %body, label %end
body:
  br label %inc
inc:
  %w = load i32, ptr %i
  %n = add nsw i32 %w, 1
  store i32 %n, ptr %i
  br label %cond
end:
  ret void
}

define void @unequal() {
entry:
  %i = alloca i32
  store i32 0, ptr %i
  br label %cond
cond:
  %v = load i32, ptr %i
  %c = icmp ne i32 %v, 2
  br i1 %c, label %body, label %end
body:
  br label %inc
inc:
  %w = load i32, ptr %i
  %n = add nsw i32 %w, 1
  store i32 %n, ptr %i
  br label %cond
end:
  ret void
}

define void @bound(i32 %limit) {
entry:
  %i = alloca i32
  %n.addr = alloca i32
  store i32 %limit, ptr %n.addr
  store i32 0, ptr %i
  br label %cond
cond:
  %v = load i32, ptr %i
  %m = load i32, ptr %n.addr
  %c = icmp slt i32 %v, %m
  br i1 %c, label %body, label %end
body:
  br label %inc
inc:
  %w = load i32, ptr %i
  %n = add nsw i32 %w, 1
  store i32 %n, ptr %i
  br label %cond
end:
  ret void
}

define void @written() {
entry:
  %i = alloca i32
  store i32 0, ptr %i
  br label %cond
cond:
  %v = load i32, ptr %i
  %c = icmp slt i32 %v, 2
  br i1 %c, label %body, label %end
body:
  store i32 0, ptr %i
  br label %inc
inc:
  %w = load i32, ptr %i
  %n = add nsw i32 %w, 1
  store i32 %n, ptr %i
  br label %cond
end:
  ret void
}

define void @escaped() {
entry:
  %i = alloca i32
  store i32 0, ptr %i
  br label %cond
cond:
  %v = load i32, ptr %i
  %c = icmp slt i32 %v, 2
  br i1 %c, label %body, label %end
body:
  call void @use(ptr %i)
  br label %inc
inc:
  %w = load i32, ptr %i
  %n = add nsw i32 %w, 1
  store i32 %n, ptr %i
  br label %cond
end:
  ret void
}

define void @two_latches(i1 %skip) {
entry:
  %i = alloca i32
  store i32 0, ptr %i
  br label %cond
cond:
  %v = load i32, ptr %i
  %c = icmp slt i32 %v, 2
  br i1 %c, label %body, label %end
body:
  br i1 %skip, label %cond, label %inc
inc:
  %w = load i32, ptr %i
  %n = add nsw i32 %w, 1
  store i32 %n, ptr %i
  br label %cond
end:
  ret void
}

define void @countdown() {
entry:
  %i = alloca i32
  store i32 2, ptr %i
  br label %cond
cond:
  %v = load i32, ptr %i
  %c = icmp sgt i32 %v, 0
  br i1 %c, label %body, label %end
body:
  br label %inc
inc:
  %w = load i32, ptr %i
  %n = add nsw i32 %w, -1
  store i32 %n, ptr %i
  br label %cond
end:
  ret void
}

; One block raising its counter before the test reads it, which never sees 0: from 0 while above
; 0, the loop runs until the counter wraps.
define void @single_block_raising_first() {
entry:
  %i = alloca i32
  store i32 0, ptr %i
  br label %loop
loop:
  call void @use(ptr null)
  %w = load i32, ptr %i
  %n = add i32 %w, 1
  store i32 %n, ptr %i
  %v = load i32, ptr %i
  %c = icmp sgt i32 %v, 0
  br i1 %c, label %loop, label %end
end:
  ret void
}

; One block raising its counter past the test's read: the test reads 0, 1 and 2.
define void @single_block_reading_first() {
entry:
  %i = alloca i32
  store i32 0, ptr %i
  br label %loop
loop:
  call void @use(ptr null)
  %v = load i32, ptr %i
  %n = add i32 %v, 1
  store i32 %n, ptr %i
  %c = icmp slt i32 %v, 2
  br i1 %c, label %loop, label %end
end:
  ret void
}

; One block raising its counter before the test reads it: the test reads 1 and 2.
define void @single_block_raising_first_below_two() {
entry:
  %i = alloca i32
  store i32 0, ptr %i
  br label %loop
loop:
  call void @use(ptr null)
  %w = load i32, ptr %i
  %n = add i32 %w, 1
  store i32 %n, ptr %i
  %v = load i32, ptr %i
  %c = icmp slt i32 %v, 2
  br i1 %c, label %loop, label %end
end:
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of loops parses: " + error.message))
            return false;

        const auto runsOf = [&](llvm::StringRef name, llvm::StringRef blockName)
        { return countOf(blockRunsOf(*module, name, blockName)); };
        const auto roundsOf = [&](llvm::StringRef name) { return runsOf(name, "body"); };
        bool ok = true;
        ok = assertTrue(roundsOf("two") == 2u, "a counter below 2 runs two rounds") && ok;
        ok = assertTrue(roundsOf("three") == 3u, "a counter below 3 runs three rounds") && ok;
        ok = assertTrue(roundsOf("inclusive") == 3u, "a counter up to 2 runs three rounds") && ok;
        ok = assertTrue(roundsOf("unequal") == 2u, "a counter unequal to 2 runs two rounds") && ok;
        ok = assertTrue(!roundsOf("bound").has_value(),
                        "a bound a parameter gives bounds nothing") &&
             ok;
        ok = assertTrue(!roundsOf("written").has_value(),
                        "a counter the body writes bounds nothing") &&
             ok;
        ok = assertTrue(!roundsOf("escaped").has_value(),
                        "a counter whose address goes to a call bounds nothing") &&
             ok;
        ok = assertTrue(!roundsOf("two_latches").has_value(),
                        "a way back to the test skipping the step bounds nothing") &&
             ok;
        ok = assertTrue(!roundsOf("countdown").has_value(),
                        "a counter counting down bounds nothing") &&
             ok;
        ok = assertTrue(!runsOf("single_block_raising_first", "loop").has_value(),
                        "one block raising its counter from 0 before a test staying above 0 bounds "
                        "nothing") &&
             ok;
        ok = assertTrue(runsOf("single_block_reading_first", "loop") == 3u,
                        "one block raising its counter past the test's read runs three times") &&
             ok;
        ok = assertTrue(runsOf("single_block_raising_first_below_two", "loop") == 2u,
                        "one block raising its counter before the test reads it runs twice") &&
             ok;
        return ok;
    }

    /// The runs of blocks in cycles a loop, a nest of loops or `goto` builds (#241): a block no
    /// cycle passes runs once; a cycle of two entries counts the runs of the one reaching the
    /// block before the test; an inner cycle counts its runs by those of the stores of its
    /// counter's constants and of the blocks entering it, a counter never reset leaving no run to
    /// a later entering, and one a break leaves before its step letting the next entering stay
    /// again; a bound read from a parameter, or a test comparing a value read before the cycle,
    /// bounds nothing.
    bool testBlockRunsOfCyclesNestedOrBuiltByGoto()
    {
        constexpr std::string_view kModule = R"(
; `if (c) use(); use();`: no cycle passes either call.
define void @straight(i32 noundef %c) {
entry:
  %c.addr = alloca i32, align 4
  store i32 %c, ptr %c.addr, align 4
  %0 = load i32, ptr %c.addr, align 4
  %tobool = icmp ne i32 %0, 0
  br i1 %tobool, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  call void @use()
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  call void @use()
  ret void
}

declare void @use()

; `for (int i = 0; i < 2; ++i) use();`
define void @loop_two() {
entry:
  %i = alloca i32, align 4
  store i32 0, ptr %i, align 4
  br label %for.cond

for.cond:                                         ; preds = %for.inc, %entry
  %0 = load i32, ptr %i, align 4
  %cmp = icmp slt i32 %0, 2
  br i1 %cmp, label %for.body, label %for.end

for.body:                                         ; preds = %for.cond
  call void @use()
  br label %for.inc

for.inc:                                          ; preds = %for.body
  %1 = load i32, ptr %i, align 4
  %inc = add nsw i32 %1, 1
  store i32 %inc, ptr %i, align 4
  br label %for.cond

for.end:                                          ; preds = %for.cond
  ret void
}

; `int i = 0; if (c) goto call; goto test; call: use(); test: if (i++ < 1) goto call;`:
; a cycle `goto` builds with two entries, the call one of them.
define void @goto_twice(i32 noundef %c) {
entry:
  %c.addr = alloca i32, align 4
  %i = alloca i32, align 4
  store i32 %c, ptr %c.addr, align 4
  store i32 0, ptr %i, align 4
  %0 = load i32, ptr %c.addr, align 4
  %tobool = icmp ne i32 %0, 0
  br i1 %tobool, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  br label %call

if.end:                                           ; preds = %entry
  br label %test

call:                                             ; preds = %if.then1, %if.then
  call void @use()
  br label %test

test:                                             ; preds = %call, %if.end
  %1 = load i32, ptr %i, align 4
  %inc = add nsw i32 %1, 1
  store i32 %inc, ptr %i, align 4
  %cmp = icmp slt i32 %1, 1
  br i1 %cmp, label %if.then1, label %if.end2

if.then1:                                         ; preds = %test
  br label %call

if.end2:                                          ; preds = %test
  ret void
}

; `int i = 0; if (c) goto bump; goto check; bump: ++i; check: if (i < 2) goto bump; use();`:
; the call past a cycle, on none.
define void @unrelated_cycle(i32 noundef %c) {
entry:
  %c.addr = alloca i32, align 4
  %i = alloca i32, align 4
  store i32 %c, ptr %c.addr, align 4
  store i32 0, ptr %i, align 4
  %0 = load i32, ptr %c.addr, align 4
  %tobool = icmp ne i32 %0, 0
  br i1 %tobool, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  br label %bump

if.end:                                           ; preds = %entry
  br label %check

bump:                                             ; preds = %if.then1, %if.then
  %1 = load i32, ptr %i, align 4
  %inc = add nsw i32 %1, 1
  store i32 %inc, ptr %i, align 4
  br label %check

check:                                            ; preds = %bump, %if.end
  %2 = load i32, ptr %i, align 4
  %cmp = icmp slt i32 %2, 2
  br i1 %cmp, label %if.then1, label %if.end2

if.then1:                                         ; preds = %check
  br label %bump

if.end2:                                          ; preds = %check
  call void @use()
  ret void
}

; `for (int a = 0; a < 2; ++a) for (int b = 0; b < 1; ++b) use();`
define void @nested() {
entry:
  %a = alloca i32, align 4
  %b = alloca i32, align 4
  store i32 0, ptr %a, align 4
  br label %for.cond

for.cond:                                         ; preds = %for.inc4, %entry
  %0 = load i32, ptr %a, align 4
  %cmp = icmp slt i32 %0, 2
  br i1 %cmp, label %for.body, label %for.end6

for.body:                                         ; preds = %for.cond
  store i32 0, ptr %b, align 4
  br label %for.cond1

for.cond1:                                        ; preds = %for.inc, %for.body
  %1 = load i32, ptr %b, align 4
  %cmp2 = icmp slt i32 %1, 1
  br i1 %cmp2, label %for.body3, label %for.end

for.body3:                                        ; preds = %for.cond1
  call void @use()
  br label %for.inc

for.inc:                                          ; preds = %for.body3
  %2 = load i32, ptr %b, align 4
  %inc = add nsw i32 %2, 1
  store i32 %inc, ptr %b, align 4
  br label %for.cond1

for.end:                                          ; preds = %for.cond1
  br label %for.inc4

for.inc4:                                         ; preds = %for.end
  %3 = load i32, ptr %a, align 4
  %inc5 = add nsw i32 %3, 1
  store i32 %inc5, ptr %a, align 4
  br label %for.cond

for.end6:                                         ; preds = %for.cond
  ret void
}

; `int b = 0; for (int a = 0; a < 2; ++a) for (; b < 1; ++b) use();`: the inner counter is
; stored 0 once, before the outer loop.
define void @never_reset() {
entry:
  %b = alloca i32, align 4
  %a = alloca i32, align 4
  store i32 0, ptr %b, align 4
  store i32 0, ptr %a, align 4
  br label %for.cond

for.cond:                                         ; preds = %for.inc4, %entry
  %0 = load i32, ptr %a, align 4
  %cmp = icmp slt i32 %0, 2
  br i1 %cmp, label %for.body, label %for.end6

for.body:                                         ; preds = %for.cond
  br label %for.cond1

for.cond1:                                        ; preds = %for.inc, %for.body
  %1 = load i32, ptr %b, align 4
  %cmp2 = icmp slt i32 %1, 1
  br i1 %cmp2, label %for.body3, label %for.end

for.body3:                                        ; preds = %for.cond1
  call void @use()
  br label %for.inc

for.inc:                                          ; preds = %for.body3
  %2 = load i32, ptr %b, align 4
  %inc = add nsw i32 %2, 1
  store i32 %inc, ptr %b, align 4
  br label %for.cond1

for.end:                                          ; preds = %for.cond1
  br label %for.inc4

for.inc4:                                         ; preds = %for.end
  %3 = load i32, ptr %a, align 4
  %inc5 = add nsw i32 %3, 1
  store i32 %inc5, ptr %a, align 4
  br label %for.cond

for.end6:                                         ; preds = %for.cond
  ret void
}

; `for (int i = 0; i < n; ++i) use();`
define void @unknown(i32 noundef %n) {
entry:
  %n.addr = alloca i32, align 4
  %i = alloca i32, align 4
  store i32 %n, ptr %n.addr, align 4
  store i32 0, ptr %i, align 4
  br label %for.cond

for.cond:                                         ; preds = %for.inc, %entry
  %0 = load i32, ptr %i, align 4
  %1 = load i32, ptr %n.addr, align 4
  %cmp = icmp slt i32 %0, %1
  br i1 %cmp, label %for.body, label %for.end

for.body:                                         ; preds = %for.cond
  call void @use()
  br label %for.inc

for.inc:                                          ; preds = %for.body
  %2 = load i32, ptr %i, align 4
  %inc = add nsw i32 %2, 1
  store i32 %inc, ptr %i, align 4
  br label %for.cond

for.end:                                          ; preds = %for.cond
  ret void
}

; `int b = 0; for (int a = 0; a < 3; ++a) for (; b < 1; ++b) { use(); if (c) break; }`: the
; break leaves the inner loop before its step, which the next round of the outer one enters
; with the counter unchanged.
define void @break_reentered(i32 noundef %c) {
entry:
  %c.addr = alloca i32, align 4
  %b = alloca i32, align 4
  %a = alloca i32, align 4
  store i32 %c, ptr %c.addr, align 4
  store i32 0, ptr %b, align 4
  store i32 0, ptr %a, align 4
  br label %for.cond

for.cond:                                         ; preds = %for.inc4, %entry
  %0 = load i32, ptr %a, align 4
  %cmp = icmp slt i32 %0, 3
  br i1 %cmp, label %for.body, label %for.end6

for.body:                                         ; preds = %for.cond
  br label %for.cond1

for.cond1:                                        ; preds = %for.inc, %for.body
  %1 = load i32, ptr %b, align 4
  %cmp2 = icmp slt i32 %1, 1
  br i1 %cmp2, label %for.body3, label %for.end

for.body3:                                        ; preds = %for.cond1
  call void @use()
  %2 = load i32, ptr %c.addr, align 4
  %tobool = icmp ne i32 %2, 0
  br i1 %tobool, label %if.then, label %if.end

if.then:                                          ; preds = %for.body3
  br label %for.end

if.end:                                           ; preds = %for.body3
  br label %for.inc

for.inc:                                          ; preds = %if.end
  %3 = load i32, ptr %b, align 4
  %inc = add nsw i32 %3, 1
  store i32 %inc, ptr %b, align 4
  br label %for.cond1

for.end:                                          ; preds = %if.then, %for.cond1
  br label %for.inc4

for.inc4:                                         ; preds = %for.end
  %4 = load i32, ptr %a, align 4
  %inc5 = add nsw i32 %4, 1
  store i32 %inc5, ptr %a, align 4
  br label %for.cond

for.end6:                                         ; preds = %for.cond
  ret void
}

; `int b = 0; for (int a = 0; a < 3; ++a) for (; b < 1; ++b) { use(); if (c) return; }`
define void @return_inside(i32 noundef %c) {
entry:
  %c.addr = alloca i32, align 4
  %b = alloca i32, align 4
  %a = alloca i32, align 4
  store i32 %c, ptr %c.addr, align 4
  store i32 0, ptr %b, align 4
  store i32 0, ptr %a, align 4
  br label %for.cond

for.cond:                                         ; preds = %for.inc4, %entry
  %0 = load i32, ptr %a, align 4
  %cmp = icmp slt i32 %0, 3
  br i1 %cmp, label %for.body, label %for.end6

for.body:                                         ; preds = %for.cond
  br label %for.cond1

for.cond1:                                        ; preds = %for.inc, %for.body
  %1 = load i32, ptr %b, align 4
  %cmp2 = icmp slt i32 %1, 1
  br i1 %cmp2, label %for.body3, label %for.end

for.body3:                                        ; preds = %for.cond1
  call void @use()
  %2 = load i32, ptr %c.addr, align 4
  %tobool = icmp ne i32 %2, 0
  br i1 %tobool, label %if.then, label %if.end

if.then:                                          ; preds = %for.body3
  br label %for.end6

if.end:                                           ; preds = %for.body3
  br label %for.inc

for.inc:                                          ; preds = %if.end
  %3 = load i32, ptr %b, align 4
  %inc = add nsw i32 %3, 1
  store i32 %inc, ptr %b, align 4
  br label %for.cond1

for.end:                                          ; preds = %for.cond1
  br label %for.inc4

for.inc4:                                         ; preds = %for.end
  %4 = load i32, ptr %a, align 4
  %inc5 = add nsw i32 %4, 1
  store i32 %inc5, ptr %a, align 4
  br label %for.cond

for.end6:                                         ; preds = %if.then, %for.cond
  ret void
}

; The test compares a value read before the loop, which the step never changes: the loop runs
; without end, though the counter rises below 2.
define void @stale_read() {
entry:
  %i = alloca i32
  store i32 0, ptr %i
  %v = load i32, ptr %i
  br label %test
test:
  %c = icmp slt i32 %v, 2
  br i1 %c, label %body, label %end
body:
  call void @use()
  %w = load i32, ptr %i
  %n = add i32 %w, 1
  store i32 %n, ptr %i
  br label %test
end:
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of cycles parses: " + error.message))
            return false;

        const auto runsOf = [&](llvm::StringRef name, llvm::StringRef blockName)
        { return countOf(blockRunsOf(*module, name, blockName)); };
        bool ok = true;
        ok = assertTrue(runsOf("straight", "if.then") == 1u && runsOf("straight", "if.end") == 1u,
                        "a block no cycle passes runs once") &&
             ok;
        ok = assertTrue(runsOf("loop_two", "for.body") == 2u,
                        "the body of a loop of two rounds runs twice") &&
             ok;
        ok = assertTrue(runsOf("goto_twice", "call") == 2u,
                        "a block entering a cycle goto builds before its test runs twice") &&
             ok;
        ok = assertTrue(runsOf("unrelated_cycle", "if.end2") == 1u,
                        "a block past a cycle runs once") &&
             ok;
        ok = assertTrue(runsOf("nested", "for.body3") == 2u,
                        "an inner loop of one round in two rounds runs twice") &&
             ok;
        ok = assertTrue(runsOf("never_reset", "for.body3") == 1u,
                        "an inner loop whose counter is never reset runs once in all") &&
             ok;
        ok = assertTrue(!runsOf("unknown", "for.body").has_value(),
                        "a bound a parameter gives bounds nothing") &&
             ok;
        ok = assertTrue(runsOf("break_reentered", "for.body3") == 3u,
                        "an inner loop a break leaves before its step runs in every outer round") &&
             ok;
        ok = assertTrue(runsOf("return_inside", "for.body3") == 1u,
                        "an inner loop a return leaves runs once in all") &&
             ok;
        ok = assertTrue(!runsOf("stale_read", "body").has_value(),
                        "a test comparing a value read before the cycle bounds nothing") &&
             ok;
        return ok;
    }

    /// The step of a counter raises the value read in its own block (#241): one read before the
    /// cycle and raised again and again leaves the counter where it is, and bounds nothing.
    bool testBlockRunsTakeTheStepFromAReadInItsBlock()
    {
        constexpr std::string_view kModule = R"(
@stale_calls = internal global i32 0

define void @stale_use() {
entry:
  %n = load i32, ptr @stale_calls
  %inc = add i32 %n, 1
  store i32 %inc, ptr @stale_calls
  ret void
}

; The step raises %saved, read before the cycle: the counter stays at 1, below 2, and only the
; third call stops the cycle.
define i32 @stale_main() {
entry:
  %i = alloca i32
  store i32 0, ptr %i
  %saved = load i32, ptr %i
  br label %test
test:
  %v = load i32, ptr %i
  %c = icmp slt i32 %v, 2
  br i1 %c, label %body, label %end
body:
  call void @stale_use()
  %calls = load i32, ptr @stale_calls
  %stop = icmp eq i32 %calls, 3
  br i1 %stop, label %end, label %inc
inc:
  %n = add i32 %saved, 1
  store i32 %n, ptr %i
  br label %test
end:
  %result = load i32, ptr @stale_calls
  ret i32 %result
}

@fresh_calls = internal global i32 0

define void @fresh_use() {
entry:
  %n = load i32, ptr @fresh_calls
  %inc = add i32 %n, 1
  store i32 %inc, ptr @fresh_calls
  ret void
}

; The step raises the value it reads itself: the test stays twice.
define i32 @fresh_main() {
entry:
  %i = alloca i32
  store i32 0, ptr %i
  %saved = load i32, ptr %i
  br label %test
test:
  %v = load i32, ptr %i
  %c = icmp slt i32 %v, 2
  br i1 %c, label %body, label %end
body:
  call void @fresh_use()
  %calls = load i32, ptr @fresh_calls
  %stop = icmp eq i32 %calls, 3
  br i1 %stop, label %end, label %inc
inc:
  %current = load i32, ptr %i
  %n = add i32 %current, 1
  store i32 %n, ptr %i
  br label %test
end:
  %result = load i32, ptr @fresh_calls
  ret i32 %result
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of steps parses: " + error.message))
            return false;

        bool ok = true;
        ok = assertTrue(!countOf(blockRunsOf(*module, "stale_main", "body")).has_value(),
                        "a step raising a value read before the cycle bounds nothing") &&
             ok;
        ok = assertTrue(countOf(blockRunsOf(*module, "fresh_main", "body")) == 2u,
                        "a step raising a value read in its block bounds the body to two runs") &&
             ok;
        return ok;
    }

    /// The dominance guard of a counter, which is conservative (#241). `blockRuns` bounds a cycle
    /// by its counter only when a store of a constant stands in a block dominating the entries of
    /// the cycle: every way in then follows one, whatever the branches before the cycle test. Here
    /// the store stands on one side of a branch, so it dominates nothing past it. No run enters
    /// the cycle without it, since a second branch tests the same flag, and the body runs once at
    /// most: one would be a right bound, and the most precise. The guard does not compare the two
    /// branches, so it gives none, which its callers take as any number of runs: a caller loses
    /// precision, never a run. This checks that the guard refuses, not that nothing better can be
    /// said: an analysis comparing the two branches may give one here, and nothing else.
    bool testBlockRunsRefuseACounterNotSetOnEveryWayIn()
    {
        constexpr std::string_view kModule = R"(
; There is no single initializing store dominating the cycle.
; The uninitialized path cannot enter it because the two branches use the same flag.
declare void @use()
define void @guarded(i1 noundef %ok) {
entry:
  %i = alloca i32
  br i1 %ok, label %init, label %guard
init:
  store i32 0, ptr %i
  br label %guard
guard:
  br i1 %ok, label %test, label %end
test:
  %v = load i32, ptr %i
  %c = icmp slt i32 %v, 1
  br i1 %c, label %body, label %end
body:
  call void @use()
  %w = load i32, ptr %i
  %n = add i32 %w, 1
  store i32 %n, ptr %i
  br label %test
end:
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of the guard parses: " + error.message))
            return false;

        return assertTrue(!countOf(blockRunsOf(*module, "guarded", "body")).has_value(),
                          "a counter set on one way in only bounds nothing");
    }

    /// The first call `module`'s function `name` makes.
    const llvm::CallBase* callIn(const llvm::Module& module, llvm::StringRef name)
    {
        for (const llvm::Instruction& instruction : llvm::instructions(*module.getFunction(name)))
        {
            if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction))
                return call;
        }
        return nullptr;
    }

    /// A run takes the values a call gives the parameters (#241): a goto cycle whose test compares
    /// its counter with a parameter, entered at the creation when the parameter is 0, runs it once
    /// for 0 and 1, twice for 2, the most over several calls, and unbounded otherwise.
    bool testBlockRunsTakeTheValuesOfTheirCalls()
    {
        constexpr std::string_view kModule = R"(
declare void @use()

; `int round = 0; if (count == 0) goto create; goto test; create: use();
; test: if (round++ < count) goto create;`
define void @start(i32 noundef %count) {
entry:
  %count.addr = alloca i32, align 4
  %round = alloca i32, align 4
  store i32 %count, ptr %count.addr, align 4
  store i32 0, ptr %round, align 4
  %0 = load i32, ptr %count.addr, align 4
  %cmp = icmp eq i32 %0, 0
  br i1 %cmp, label %if.then, label %if.end

if.then:
  br label %create

if.end:
  br label %test

create:
  call void @use()
  br label %test

test:
  %1 = load i32, ptr %round, align 4
  %inc = add nsw i32 %1, 1
  store i32 %inc, ptr %round, align 4
  %2 = load i32, ptr %count.addr, align 4
  %cmp1 = icmp slt i32 %1, %2
  br i1 %cmp1, label %if.then2, label %if.end3

if.then2:
  br label %create

if.end3:
  ret void
}

define void @call_zero() {
entry:
  call void @start(i32 noundef 0)
  ret void
}

define void @call_one() {
entry:
  call void @start(i32 noundef 1)
  ret void
}

define void @call_two() {
entry:
  call void @start(i32 noundef 2)
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of calls parses: " + error.message))
            return false;

        const llvm::CallBase* zero = callIn(*module, "call_zero");
        const llvm::CallBase* one = callIn(*module, "call_one");
        const llvm::CallBase* two = callIn(*module, "call_two");
        const llvm::CallBase* unknown = nullptr;
        const auto creations = [&](llvm::ArrayRef<const llvm::CallBase*> calls)
        { return countOf(blockRunsOf(*module, "start", "create", calls)); };
        bool ok = true;
        ok = assertTrue(creations({zero}) == 1u,
                        "start(0) enters at the creation and runs it once") &&
             ok;
        ok = assertTrue(creations({one}) == 1u,
                        "start(1) enters at the test and runs the creation once") &&
             ok;
        ok = assertTrue(creations({two}) == 2u, "start(2) runs the creation twice") && ok;
        ok = assertTrue(creations({one, two}) == 2u,
                        "calls of start(1) and start(2) run it twice at most") &&
             ok;
        ok = assertTrue(!creations({}).has_value(), "with no call known, the bound is unknown") &&
             ok;
        ok = assertTrue(!creations({one, unknown}).has_value(),
                        "a run whose values none tells bounds nothing") &&
             ok;
        return ok;
    }

    /// A condition of parameters holds throughout a run or not (#241): a break on `argc > 1` makes
    /// two runs either way, and once the block made them, only the inner test stays no more; two
    /// comparisons of argc with two constants stay apart.
    bool testBlockRunsSplitOnAConditionOfTheRun()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
declare void @use()

declare void @use_other()

; `int inner = 0; for (int outer = 0; outer < 2; ++outer) for (; inner < 2; ++inner)
; { use(); if (argc > 1) break; }`
define void @break_on_argc(i32 noundef %argc) {
entry:
  %argc.addr = alloca i32, align 4
  %inner = alloca i32, align 4
  %outer = alloca i32, align 4
  store i32 %argc, ptr %argc.addr, align 4
  store i32 0, ptr %inner, align 4
  store i32 0, ptr %outer, align 4
  br label %for.cond

for.cond:
  %0 = load i32, ptr %outer, align 4
  %cmp = icmp slt i32 %0, 2
  br i1 %cmp, label %for.body, label %for.end7

for.body:
  br label %for.cond1

for.cond1:
  %1 = load i32, ptr %inner, align 4
  %cmp2 = icmp slt i32 %1, 2
  br i1 %cmp2, label %for.body3, label %for.end.loopexit

for.body3:
  call void @use()
  %2 = load i32, ptr %argc.addr, align 4
  %cmp4 = icmp sgt i32 %2, 1
  br i1 %cmp4, label %if.then, label %if.end

if.then:
  br label %for.end

if.end:
  br label %for.inc

for.inc:
  %3 = load i32, ptr %inner, align 4
  %inc = add nsw i32 %3, 1
  store i32 %inc, ptr %inner, align 4
  br label %for.cond1

for.end.loopexit:
  br label %for.end

for.end:
  br label %for.inc5

for.inc5:
  %4 = load i32, ptr %outer, align 4
  %inc6 = add nsw i32 %4, 1
  store i32 %inc6, ptr %outer, align 4
  br label %for.cond

for.end7:
  ret void
}

; `int inner = 0; for (int outer = 0; outer < 3; ++outer) for (; inner < 1; ++inner)
; { use(); if (argc > 1) { if (argc > 2) continue; break; } }`
define void @break_on_two(i32 noundef %argc) {
entry:
  %argc.addr = alloca i32, align 4
  %inner = alloca i32, align 4
  %outer = alloca i32, align 4
  store i32 %argc, ptr %argc.addr, align 4
  store i32 0, ptr %inner, align 4
  store i32 0, ptr %outer, align 4
  br label %for.cond

for.cond:
  %0 = load i32, ptr %outer, align 4
  %cmp = icmp slt i32 %0, 3
  br i1 %cmp, label %for.body, label %for.end10

for.body:
  br label %for.cond1

for.cond1:
  %1 = load i32, ptr %inner, align 4
  %cmp2 = icmp slt i32 %1, 1
  br i1 %cmp2, label %for.body3, label %for.end.loopexit

for.body3:
  call void @use()
  %2 = load i32, ptr %argc.addr, align 4
  %cmp4 = icmp sgt i32 %2, 1
  br i1 %cmp4, label %if.then, label %if.end7

if.then:
  %3 = load i32, ptr %argc.addr, align 4
  %cmp5 = icmp sgt i32 %3, 2
  br i1 %cmp5, label %if.then6, label %if.end

if.then6:
  br label %for.inc

if.end:
  br label %for.end

if.end7:
  br label %for.inc

for.inc:
  %4 = load i32, ptr %inner, align 4
  %inc = add nsw i32 %4, 1
  store i32 %inc, ptr %inner, align 4
  br label %for.cond1

for.end.loopexit:
  br label %for.end

for.end:
  br label %for.inc8

for.inc8:
  %5 = load i32, ptr %outer, align 4
  %inc9 = add nsw i32 %5, 1
  store i32 %inc9, ptr %outer, align 4
  br label %for.cond

for.end10:
  ret void
}

; `int inner = 0; for (int outer = 0; outer < 2; ++outer) for (; inner < 1; ++inner)
; { use(); if (argc > 1) { for (int spin = 0; spin < 2; ++spin) use_other(); break; } }`
define void @spin_after(i32 noundef %argc) {
entry:
  %argc.addr = alloca i32, align 4
  %inner = alloca i32, align 4
  %outer = alloca i32, align 4
  %spin = alloca i32, align 4
  store i32 %argc, ptr %argc.addr, align 4
  store i32 0, ptr %inner, align 4
  store i32 0, ptr %outer, align 4
  br label %for.cond

for.cond:
  %0 = load i32, ptr %outer, align 4
  %cmp = icmp slt i32 %0, 2
  br i1 %cmp, label %for.body, label %for.end13

for.body:
  br label %for.cond1

for.cond1:
  %1 = load i32, ptr %inner, align 4
  %cmp2 = icmp slt i32 %1, 1
  br i1 %cmp2, label %for.body3, label %for.end10.loopexit

for.body3:
  call void @use()
  %2 = load i32, ptr %argc.addr, align 4
  %cmp4 = icmp sgt i32 %2, 1
  br i1 %cmp4, label %if.then, label %if.end

if.then:
  store i32 0, ptr %spin, align 4
  br label %for.cond5

for.cond5:
  %3 = load i32, ptr %spin, align 4
  %cmp6 = icmp slt i32 %3, 2
  br i1 %cmp6, label %for.body7, label %for.end

for.body7:
  call void @use_other()
  br label %for.inc

for.inc:
  %4 = load i32, ptr %spin, align 4
  %inc = add nsw i32 %4, 1
  store i32 %inc, ptr %spin, align 4
  br label %for.cond5

for.end:
  br label %for.end10

if.end:
  br label %for.inc8

for.inc8:
  %5 = load i32, ptr %inner, align 4
  %inc9 = add nsw i32 %5, 1
  store i32 %inc9, ptr %inner, align 4
  br label %for.cond1

for.end10.loopexit:
  br label %for.end10

for.end10:
  br label %for.inc11

for.inc11:
  %6 = load i32, ptr %outer, align 4
  %inc12 = add nsw i32 %6, 1
  store i32 %inc12, ptr %outer, align 4
  br label %for.cond

for.end13:
  ret void
}

; `int inner = 0; for (int outer = 0; outer < 2; ++outer) for (; inner < 2; ++inner)
; { use(); if (argc > 1) {} else break; }`
define void @break_unless_argc(i32 noundef %argc) {
entry:
  %argc.addr = alloca i32, align 4
  %inner = alloca i32, align 4
  %outer = alloca i32, align 4
  store i32 %argc, ptr %argc.addr, align 4
  store i32 0, ptr %inner, align 4
  store i32 0, ptr %outer, align 4
  br label %for.cond

for.cond:
  %0 = load i32, ptr %outer, align 4
  %cmp = icmp slt i32 %0, 2
  br i1 %cmp, label %for.body, label %for.end7

for.body:
  br label %for.cond1

for.cond1:
  %1 = load i32, ptr %inner, align 4
  %cmp2 = icmp slt i32 %1, 2
  br i1 %cmp2, label %for.body3, label %for.end.loopexit

for.body3:
  call void @use()
  %2 = load i32, ptr %argc.addr, align 4
  %cmp4 = icmp sgt i32 %2, 1
  br i1 %cmp4, label %if.then, label %if.else

if.then:
  br label %if.end

if.else:
  br label %for.end

if.end:
  br label %for.inc

for.inc:
  %3 = load i32, ptr %inner, align 4
  %inc = add nsw i32 %3, 1
  store i32 %inc, ptr %inner, align 4
  br label %for.cond1

for.end.loopexit:
  br label %for.end

for.end:
  br label %for.inc5

for.inc5:
  %4 = load i32, ptr %outer, align 4
  %inc6 = add nsw i32 %4, 1
  store i32 %inc6, ptr %outer, align 4
  br label %for.cond

for.end7:
  ret void
}

; `int spin = 0; for (int outer = 0; outer < 2; ++outer) { goto call;
; test: if (spin++ < 2) goto inbody; goto out; inbody: use_other(); if (k) goto call; goto test;
; call: use(); goto test; out:; }`
define void @enter_at_call(i32 noundef %k) {
entry:
  %k.addr = alloca i32, align 4
  %spin = alloca i32, align 4
  %outer = alloca i32, align 4
  store i32 %k, ptr %k.addr, align 4
  store i32 0, ptr %spin, align 4
  store i32 0, ptr %outer, align 4
  br label %for.cond

for.cond:
  %0 = load i32, ptr %outer, align 4
  %cmp = icmp slt i32 %0, 2
  br i1 %cmp, label %for.body, label %for.end

for.body:
  br label %call

test:
  %1 = load i32, ptr %spin, align 4
  %inc = add nsw i32 %1, 1
  store i32 %inc, ptr %spin, align 4
  %cmp1 = icmp slt i32 %1, 2
  br i1 %cmp1, label %if.then, label %if.end

if.then:
  br label %inbody

if.end:
  br label %out

inbody:
  call void @use_other()
  %2 = load i32, ptr %k.addr, align 4
  %tobool = icmp ne i32 %2, 0
  br i1 %tobool, label %if.then2, label %if.end3

if.then2:
  br label %call

if.end3:
  br label %test

call:
  call void @use()
  br label %test

out:
  br label %for.inc

for.inc:
  %3 = load i32, ptr %outer, align 4
  %inc4 = add nsw i32 %3, 1
  store i32 %inc4, ptr %outer, align 4
  br label %for.cond

for.end:
  ret void
}

define void @call_enter_at_call() {
entry:
  call void @enter_at_call(i32 noundef 0)
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of conditions parses: " + error.message))
            return false;

        bool ok = true;
        const std::optional<analysis::BlockRuns> split =
            blockRunsOf(*module, "break_on_argc", "for.body3");
        ok =
            assertTrue(countOf(split) == 2u, "a break on argc > 1 makes two runs either way") && ok;
        ok = assertTrue(endsOnly(split, "for.cond1"),
                        "past the two runs, only the inner test stays no more") &&
             ok;
        ok = assertTrue(countOf(blockRunsOf(*module, "break_on_two", "for.body3")) == 3u,
                        "a break when argc > 1 holds and argc > 2 does not makes three runs") &&
             ok;
        const std::optional<analysis::BlockRuns> spin =
            blockRunsOf(*module, "spin_after", "for.body3");
        ok = assertTrue(countOf(spin) == 2u &&
                            llvm::none_of(spin->tests, [](const auto& test)
                                          { return test.first->getName() == "for.cond5"; }),
                        "a test whose stay avoids the block does not end past its last run") &&
             ok;
        const std::optional<analysis::BlockRuns> mirrored =
            blockRunsOf(*module, "break_unless_argc", "for.body3");
        ok = assertTrue(countOf(mirrored) == 2u && endsOnly(mirrored, "for.cond1"),
                        "a break unless argc > 1 makes two runs, past which only the inner test "
                        "ends") &&
             ok;
        const llvm::CallBase* zero = callIn(*module, "call_enter_at_call");
        const std::optional<analysis::BlockRuns> entered =
            blockRunsOf(*module, "enter_at_call", "call", {zero});
        ok = assertTrue(countOf(entered) == 2u && endsOnly(entered, "for.cond"),
                        "a cycle entered at the block and turning past it without coming back ends "
                        "none of its tests") &&
             ok;
        return ok;
    }

    /// The keys of the invariant conditions `function` branches on, by the names of their blocks.
    std::map<std::string, ctrace::concurrency::internal::analysis::InvariantCondition>
    conditionsOf(llvm::Function& function)
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        const llvm::DominatorTree dominators(function);
        llvm::CycleInfo cycles;
        cycles.compute(function);
        std::map<std::string, analysis::InvariantCondition> conditions;
        for (const llvm::BasicBlock& block : function)
        {
            const auto* branch = llvm::dyn_cast<llvm::BranchInst>(block.getTerminator());
            if (branch == nullptr)
                continue;
            if (const std::optional<analysis::InvariantCondition> condition =
                    analysis::invariantCondition(*branch, dominators, cycles))
                conditions.emplace(block.getName().str(), *condition);
        }
        return conditions;
    }

    /// The key of a condition keeps the conversions its operands go through (#267): a value and
    /// its low byte, two widths, a sign and a zero extension, a slot and one byte of it are not
    /// tested as one. Conversions giving the value back leave the key as it is. A slot whose address
    /// is kept or handed to a call, or one read before it is stored, holds no invariant value.
    bool testInvariantConditionsKeepTheConversionsOfTheirOperands()
    {
        constexpr std::string_view kModule = R"(
define void @tested(i32 noundef %n) {
entry:
  %slot = alloca i32
  store i32 %n, ptr %slot
  br label %whole
whole:
  %v0 = load i32, ptr %slot
  %c0 = icmp sgt i32 %v0, 1
  br i1 %c0, label %whole.again, label %end
whole.again:
  %v1 = load i32, ptr %slot
  %c1 = icmp sgt i32 %v1, 1
  br i1 %c1, label %widened.back, label %end
widened.back:
  %v2 = load i32, ptr %slot
  %l2 = sext i32 %v2 to i64
  %i2 = trunc i64 %l2 to i32
  %c2 = icmp sgt i32 %i2, 1
  br i1 %c2, label %low.byte, label %end
low.byte:
  %v3 = load i32, ptr %slot
  %b3 = trunc i32 %v3 to i8
  %i3 = zext i8 %b3 to i32
  %c3 = icmp sgt i32 %i3, 1
  br i1 %c3, label %low.byte.again, label %end
low.byte.again:
  %v4 = load i32, ptr %slot
  %b4 = trunc i32 %v4 to i8
  %i4 = zext i8 %b4 to i32
  %c4 = icmp sgt i32 %i4, 1
  br i1 %c4, label %low.half, label %end
low.half:
  %v5 = load i32, ptr %slot
  %h5 = trunc i32 %v5 to i16
  %i5 = zext i16 %h5 to i32
  %c5 = icmp sgt i32 %i5, 1
  br i1 %c5, label %signed.byte, label %end
signed.byte:
  %v6 = load i32, ptr %slot
  %b6 = trunc i32 %v6 to i8
  %i6 = sext i8 %b6 to i32
  %c6 = icmp sgt i32 %i6, 1
  br i1 %c6, label %read.byte, label %end
read.byte:
  %b7 = load i8, ptr %slot
  %i7 = zext i8 %b7 to i32
  %c7 = icmp sgt i32 %i7, 1
  br i1 %c7, label %read.byte.again, label %end
read.byte.again:
  %b8 = load i8, ptr %slot
  %i8 = zext i8 %b8 to i32
  %c8 = icmp sgt i32 %i8, 1
  br i1 %c8, label %read.half, label %end
read.half:
  %h9 = load i16, ptr %slot
  %i9 = zext i16 %h9 to i32
  %c9 = icmp sgt i32 %i9, 1
  br i1 %c9, label %rounded, label %end
rounded:
  %va = load i32, ptr %slot
  %fa = sitofp i32 %va to float
  %ia = fptosi float %fa to i32
  %ca = icmp sgt i32 %ia, 1
  br i1 %ca, label %end, label %end
end:
  ret void
}

declare void @take(ptr)

define void @written_elsewhere(i32 noundef %n) {
entry:
  %kept = alloca i32
  %holder = alloca ptr
  %handed = alloca i32
  %late = alloca i32
  store ptr %kept, ptr %holder
  store i32 %n, ptr %handed
  %v0 = load i32, ptr %late
  store i32 %n, ptr %late
  %c0 = icmp sgt i32 %v0, 1
  br i1 %c0, label %of.kept, label %of.kept
of.kept:
  %v1 = load i32, ptr %kept
  %c1 = icmp sgt i32 %v1, 1
  br i1 %c1, label %of.handed, label %end
of.handed:
  call void @take(ptr %handed)
  %v2 = load i32, ptr %handed
  %c2 = icmp sgt i32 %v2, 1
  br i1 %c2, label %end, label %end
end:
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of conversions parses: " + error.message))
            return false;

        const auto conditions = conditionsOf(*module->getFunction("tested"));
        if (!assertTrue(conditions.size() == 11, "every branch tests an invariant condition"))
            return false;
        constexpr std::pair<const char*, const char*> kSame[] = {
            {"whole", "whole.again"},
            {"whole", "widened.back"},
            {"low.byte", "low.byte.again"},
            {"read.byte", "read.byte.again"},
        };
        constexpr std::pair<const char*, const char*> kApart[] = {
            {"whole", "low.byte"},    {"whole", "read.byte"},      {"whole", "rounded"},
            {"low.byte", "low.half"}, {"low.byte", "signed.byte"}, {"read.byte", "read.half"},
        };
        bool ok = assertTrue(conditionsOf(*module->getFunction("written_elsewhere")).empty(),
                             "a slot something else may write tests no invariant value");
        for (const auto& [first, second] : kSame)
        {
            ok = assertTrue(conditions.at(first) == conditions.at(second),
                            std::string(first) + " and " + second + " test one value") &&
                 ok;
        }
        for (const auto& [first, second] : kApart)
        {
            ok = assertTrue(conditions.at(first) != conditions.at(second),
                            std::string(first) + " and " + second + " may differ") &&
                 ok;
        }
        return ok;
    }

    /// A function whose block runs once in each of three outer rounds, its inner counter staying
    /// under one, when it leaves early: past it stand a test of `n > 1`, then one of `second`,
    /// which goes on or leaves. `before` stands in the entry.
    std::string loopLeftEarly(const std::string& name, const std::string& second,
                              const std::string& before = "")
    {
        return "define void @" + name + "(i32 noundef %n) {\n" + R"(entry:
  %outer = alloca i32
  %inner = alloca i32
  store i32 0, ptr %inner
  store i32 0, ptr %outer
)" + before +
               R"(  br label %outer.test
outer.test:
  %o = load i32, ptr %outer
  %more = icmp slt i32 %o, 3
  br i1 %more, label %inner.test, label %end
inner.test:
  %i = load i32, ptr %inner
  %stay = icmp slt i32 %i, 1
  br i1 %stay, label %block, label %outer.step
block:
  call void @use()
  %first = icmp sgt i32 %n, 1
  br i1 %first, label %held, label %inner.step
held:
)" + second +
               R"(  br i1 %second, label %inner.step, label %outer.step
inner.step:
  %j = load i32, ptr %inner
  %j1 = add i32 %j, 1
  store i32 %j1, ptr %inner
  br label %inner.test
outer.step:
  %p = load i32, ptr %outer
  %p1 = add i32 %p, 1
  store i32 %p1, ptr %outer
  br label %outer.test
end:
  ret void
}
)";
    }

    /// A run is split on the conditions its branches test, conversions included (#267): the second
    /// test of one value holds with the first and leaves the block one run; that of its low byte
    /// may not, and leaves it three. Past the four conditions a run is split on, those most
    /// branches around the block test are kept: five others beside leave the bound as it is. Nothing
    /// bounds a block a cycle repeats where the function calls one that returns twice: coming back
    /// there runs the block again. A block no run reaches makes none.
    bool testBlockRunsSplitOnTheConditionsBranchesTest()
    {
        const std::string whole = "  %second = icmp sgt i32 %n, 1\n";
        const std::string lowByte = "  %b = trunc i32 %n to i8\n  %z = zext i8 %b to i32\n"
                                    "  %second = icmp sgt i32 %z, 1\n";
        const auto fiveOthers = [](unsigned times)
        {
            std::string text;
            for (unsigned test = 0; test < 5 * times; ++test)
            {
                const std::string at = std::to_string(test);
                text += "  %t" + at + " = icmp sgt i32 %n, " + std::to_string(2 + test % 5) +
                        "\n  br i1 %t" + at + ", label %a" + at + ", label %b" + at + "\na" + at +
                        ":\n  br label %b" + at + "\nb" + at + ":\n";
            }
            return text;
        };
        const auto leftOnTheResultOf = [](const std::string& name, const std::string& call,
                                          const std::string& enter = "br label %test")
        {
            return "define void @" + name + "() {\n" + R"(entry:
  %round = alloca i32
  store i32 0, ptr %round
  %r = )" + call + "\n  " +
                   enter + R"(
test:
  %v = load i32, ptr %round
  %more = icmp slt i32 %v, 3
  br i1 %more, label %block, label %end
block:
  call void @use()
  %first = icmp eq i32 %r, 0
  br i1 %first, label %end, label %held
held:
  %second = icmp eq i32 %r, 0
  br i1 %second, label %step, label %end
step:
  %w = load i32, ptr %round
  %n = add i32 %w, 1
  store i32 %n, ptr %round
  br label %test
end:
  ret void
}
)";
        };
        const std::string text =
            "@env = internal global [64 x i64] zeroinitializer\ndeclare void @use()\n"
            "declare i32 @input()\ndeclare i32 @setjmp(ptr) returns_twice\n" +
            loopLeftEarly("whole", whole) + loopLeftEarly("low_byte", lowByte) +
            loopLeftEarly("whole_beside_five", whole, fiveOthers(1)) +
            loopLeftEarly("whole_beside_five_twice", whole, fiveOthers(2)) +
            loopLeftEarly("low_byte_beside_five", lowByte, fiveOthers(1)) +
            leftOnTheResultOf("past_a_call", "call i32 @input()") +
            leftOnTheResultOf("past_setjmp", "call i32 @setjmp(ptr @env) returns_twice") +
            leftOnTheResultOf("never", "call i32 @input()", "br i1 false, label %test, label %end");
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(text, context, error);
        if (!assertTrue(module != nullptr, "the module of split runs parses: " + error.message))
            return false;

        const auto runs = [&](llvm::StringRef name)
        { return countOf(blockRunsOf(*module, name, "block")); };
        bool ok = true;
        ok = assertTrue(runs("whole") == 1u, "two tests of one value agree: one run") && ok;
        ok = assertTrue(runs("low_byte") == 3u,
                        "tests of a value and of its low byte may not: three runs") &&
             ok;
        ok = assertTrue(runs("whole_beside_five") == 1u,
                        "five other conditions beside leave the one run") &&
             ok;
        ok = assertTrue(runs("whole_beside_five_twice") == 1u,
                        "five others tested as often, but not around the block, too") &&
             ok;
        ok = assertTrue(runs("low_byte_beside_five") == 3u,
                        "beside five others, a value and its low byte still leave three") &&
             ok;
        ok = assertTrue(runs("past_a_call") == 1u,
                        "a call's result holds throughout a run: one run whatever it is") &&
             ok;
        ok = assertTrue(
                 !runs("past_setjmp").has_value(),
                 "coming back to setjmp runs the block again, which no count of rounds tells") &&
             ok;
        ok = assertTrue(runs("never") == 0u, "a block no way of the run reaches makes none") && ok;
        return ok;
    }

    /// A call decides a parameter by a constant of its type, read back whole (#267): one of
    /// another type, as a call through another function type passes, an undefined one, a part of
    /// the slot, a volatile read of it, or a slot also handed to a call decides nothing.
    bool testConstantInCallIsOfTheTypeRead()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
define void @callee(i32 noundef %n) {
entry:
  %slot = alloca i32
  store i32 %n, ptr %slot
  %whole = load i32, ptr %slot
  %byte = load i8, ptr %slot
  %watched = load volatile i32, ptr %slot
  %above = icmp sgt i32 %whole, 1
  %loose = icmp sgt i32 undef, 1
  %handed = alloca i32
  store i32 %n, ptr %handed
  call void @take(ptr %handed)
  %given = load i32, ptr %handed
  ret void
}

declare void @take(ptr)

define void @undefined() {
entry:
  call void @callee(i32 undef)
  ret void
}

define void @same_type() {
entry:
  call void @callee(i32 256)
  ret void
}

define void @other_type() {
entry:
  call void @callee(i64 256)
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of typed calls parses: " + error.message))
            return false;

        llvm::Function& callee = *module->getFunction("callee");
        const llvm::DominatorTree dominators(callee);
        const auto decided = [&](llvm::StringRef name, llvm::StringRef caller)
        {
            const auto read =
                llvm::find_if(llvm::instructions(callee), [&](const llvm::Instruction& each)
                              { return each.getName() == name; });
            return llvm::dyn_cast_or_null<llvm::ConstantInt>(analysis::constantInCall(
                *read, callIn(*module, caller), dominators, module->getDataLayout()));
        };
        const llvm::ConstantInt* whole = decided("whole", "same_type");
        bool ok = true;
        ok = assertTrue(whole != nullptr && whole->getZExtValue() == 256,
                        "a constant of the parameter's type is read back") &&
             ok;
        const llvm::ConstantInt* above = decided("above", "same_type");
        ok =
            assertTrue(above != nullptr && above->isOne(), "and what compares it is decided") && ok;
        for (const char* read : {"above", "whole"})
            ok = assertTrue(decided(read, "undefined") == nullptr,
                            std::string("an undefined value leaves ") + read + " open") &&
                 ok;
        for (const char* read : {"watched", "loose", "given"})
            ok = assertTrue(decided(read, "same_type") == nullptr,
                            std::string(read) + " may be anything") &&
                 ok;
        ok = assertTrue(decided("byte", "same_type") == nullptr,
                        "a part of the slot is not what was stored") &&
             ok;
        ok = assertTrue(decided("whole", "other_type") == nullptr,
                        "a constant of another type decides nothing") &&
             ok;
        return ok;
    }

    /// A counter is followed as the program computes it (#241): through the conversions of its
    /// reads, its raise and its tests, wrapping where the addition does, with the bound on either
    /// side or kept in a local, and with the raise compared as it is stored. A counter written or
    /// read in part, raised twice or volatile, or a test of another sum than the one stored, is
    /// refused: such a loop gets no bound, though it may run its block a few times.
    bool testBlockRunsFollowACounterThroughItsConversions()
    {
        struct Loop
        {
            const char* name;
            const char* type;
            const char* start;
            const char* test;
            const char* step;
            std::optional<unsigned> runs;
        };
        constexpr const char* kStep = "  %r = load i32, ptr %i\n  %s = add i32 %r, 1\n"
                                      "  store i32 %s, ptr %i\n";
        constexpr const char* kByteStep = "  %r = load i8, ptr %i\n  %s = add i8 %r, 1\n"
                                          "  store i8 %s, ptr %i\n";
        const Loop loops[] = {
            {"a byte below 2", "i8", "0",
             "  %v = load i8, ptr %i\n  %w = zext i8 %v to i32\n  %c = icmp slt i32 %w, 2\n",
             kByteStep, 2},
            {"a byte raised as an int", "i8", "0",
             "  %v = load i8, ptr %i\n  %w = zext i8 %v to i32\n  %c = icmp slt i32 %w, 2\n",
             "  %r = load i8, ptr %i\n  %x = zext i8 %r to i32\n  %s = add nsw i32 %x, 1\n"
             "  %t = trunc i32 %s to i8\n  store i8 %t, ptr %i\n",
             2},
            {"an int below a size", "i32", "0",
             "  %v = load i32, ptr %i\n  %w = sext i32 %v to i64\n  %c = icmp ult i64 %w, 2\n",
             kStep, 2},
            {"a bound on the left", "i32", "0",
             "  %v = load i32, ptr %i\n  %c = icmp sgt i32 2, %v\n", kStep, 2},
            {"a bound in a local", "i32", "0",
             "  %v = load i32, ptr %i\n  %m = load i32, ptr %limit\n  %c = icmp slt i32 %v, %m\n",
             kStep, 2},
            {"the raise compared as stored", "i32", "0",
             "  %r = load i32, ptr %i\n  %s = add i32 %r, 1\n  store i32 %s, ptr %i\n"
             "  %c = icmp slt i32 %s, 3\n",
             "", 2},
            {"an int from 256 below 2 as a byte", "i32", "256",
             "  %v = load i32, ptr %i\n  %b = trunc i32 %v to i8\n  %w = zext i8 %b to i32\n"
             "  %c = icmp slt i32 %w, 2\n",
             kStep, 2},
            {"a signed byte from -2 below 0", "i8", "-2",
             "  %v = load i8, ptr %i\n  %w = sext i8 %v to i32\n  %c = icmp slt i32 %w, 0\n",
             kByteStep, 2},
            {"an unsigned byte from 254 wrapping to 0", "i8", "-2",
             "  %v = load i8, ptr %i\n  %w = zext i8 %v to i32\n  %c = icmp sgt i32 %w, 0\n",
             kByteStep, 2},
            {"an int raised from its low byte, never 257", "i32", "255",
             "  %v = load i32, ptr %i\n  %c = icmp ne i32 %v, 257\n",
             "  %r = load i32, ptr %i\n  %b = trunc i32 %r to i8\n  %x = zext i8 %b to i32\n"
             "  %s = add i32 %x, 1\n  store i32 %s, ptr %i\n",
             std::nullopt},
            {"an int raised in a byte past 127", "i32", "126",
             "  %v = load i32, ptr %i\n  %c = icmp ult i32 %v, 129\n",
             "  %r = load i32, ptr %i\n  %b = trunc i32 %r to i8\n  %s = add i8 %b, 1\n"
             "  %x = zext i8 %s to i32\n  store i32 %x, ptr %i\n",
             3},
            {"a byte raised as an int from 254 to 0", "i8", "-2",
             "  %v = load i8, ptr %i\n  %w = zext i8 %v to i32\n  %c = icmp ne i32 %w, 0\n",
             "  %r = load i8, ptr %i\n  %x = zext i8 %r to i32\n  %s = add nsw i32 %x, 1\n"
             "  %t = trunc i32 %s to i8\n  store i8 %t, ptr %i\n",
             2},
            {"a counter or-ed with one", "i32", "0",
             "  %v = load i32, ptr %i\n  %c = icmp slt i32 %v, 2\n",
             "  %r = load i32, ptr %i\n  %s = or i32 %r, 1\n  store i32 %s, ptr %i\n",
             std::nullopt},
            {"a counter raised twice", "i32", "0",
             "  %v = load i32, ptr %i\n  %c = icmp slt i32 %v, 2\n",
             "  %r = load i32, ptr %i\n  %s = add i32 %r, 1\n  store i32 %s, ptr %i\n"
             "  %q = load i32, ptr %i\n  %t = add i32 %q, 1\n  store i32 %t, ptr %i\n",
             std::nullopt},
            {"a volatile test", "i32", "0",
             "  %v = load volatile i32, ptr %i\n  %c = icmp slt i32 %v, 2\n", kStep, std::nullopt},
            {"a volatile step", "i32", "0", "  %v = load i32, ptr %i\n  %c = icmp slt i32 %v, 2\n",
             "  %r = load i32, ptr %i\n  %s = add i32 %r, 1\n  store volatile i32 %s, ptr %i\n",
             std::nullopt},
            {"another sum than the one stored", "i32", "0",
             "  %r = load i32, ptr %i\n  %s = add i32 %r, 1\n  store i32 %s, ptr %i\n"
             "  %o = add i32 %r, 5\n  %c = icmp slt i32 %o, 7\n",
             "", std::nullopt},
            {"a test reading one byte of the counter", "i32", "0",
             "  %v = load i8, ptr %i\n  %c = icmp slt i8 %v, 2\n", kStep, std::nullopt},
            {"a step writing one byte of the counter", "i32", "0",
             "  %v = load i32, ptr %i\n  %c = icmp slt i32 %v, 2\n",
             "  %r = load i32, ptr %i\n  %s = add i32 %r, 1\n  %b = trunc i32 %s to i8\n"
             "  store i8 %b, ptr %i\n",
             std::nullopt},
            {"a step raising one byte of the counter", "i32", "0",
             "  %v = load i32, ptr %i\n  %c = icmp slt i32 %v, 2\n",
             "  %r = load i8, ptr %i\n  %x = zext i8 %r to i32\n  %s = add i32 %x, 1\n"
             "  store i32 %s, ptr %i\n",
             std::nullopt},
            {"a counter set in part", "i8", "0",
             "  %v = load i32, ptr %i\n  %c = icmp slt i32 %v, 2\n", kStep, std::nullopt},
        };
        std::string text = "declare void @use()\n";
        for (const Loop& loop : loops)
        {
            text += "define void @\"" + std::string(loop.name) + "\"() {\nentry:\n" +
                    "  %i = alloca i64\n  %limit = alloca i32\n  store i32 2, ptr %limit\n" +
                    "  store " + loop.type + " " + loop.start + ", ptr %i\n  br label %test\n" +
                    "test:\n" + loop.test + "  br i1 %c, label %block, label %end\n" +
                    "block:\n  call void @use()\n" + loop.step + "  br label %test\n" +
                    "end:\n  ret void\n}\n";
        }
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(text, context, error);
        if (!assertTrue(module != nullptr, "the module of counters parses: " + error.message))
            return false;

        bool ok = true;
        for (const Loop& loop : loops)
        {
            const std::optional<unsigned> runs = countOf(blockRunsOf(*module, loop.name, "block"));
            ok = assertTrue(
                     runs == loop.runs,
                     std::string(loop.name) + " runs its block " +
                         (loop.runs.has_value() ? std::to_string(*loop.runs) + " times"
                                                : std::string("an unknown number of times")) +
                         ", not " +
                         (runs.has_value() ? std::to_string(*runs) : std::string("unknown"))) &&
                 ok;
        }
        return ok;
    }

    /// A `byval` parameter is the address of the callee's own copy (#267): the address a call passes
    /// for it decides nothing, where one passed as it is decides the parameter.
    bool testConstantInCallTakesNoCopyForTheAddressPassed()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Big = type { [8 x i64] }

@kept = internal global %struct.Big zeroinitializer

define void @callee(ptr noundef byval(%struct.Big) align 8 %copy, ptr noundef %address) {
entry:
  ret void
}

define void @caller() {
entry:
  call void @callee(ptr noundef byval(%struct.Big) align 8 @kept, ptr noundef @kept)
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr,
                        "the module of a by-value call parses: " + error.message))
            return false;

        llvm::Function& callee = *module->getFunction("callee");
        const llvm::DominatorTree dominators(callee);
        const auto decided = [&](unsigned parameter)
        {
            return analysis::constantInCall(*callee.getArg(parameter), callIn(*module, "caller"),
                                            dominators, module->getDataLayout());
        };
        bool ok = assertTrue(decided(0) == nullptr, "a copy does not lie where the call says");
        ok = assertTrue(decided(1) == module->getNamedValue("kept"),
                        "an address is what is passed") &&
             ok;
        return ok;
    }

    /// What a call leaves to the runtime alone, and what it keeps of the rest (#267). The object threads
    /// wait on is the runtime's, as the lock a wait on a condition takes is; a deadline and the place a
    /// call fills are the program's, which the call keeps no pointer to. A condition variable and a
    /// string of the C++ library go the same way, where a view gives back the text it was made from and
    /// the nodes of a list are kept. A function
    /// of the program's own may keep what it is handed, whether it bears the name of one of the library's
    /// that takes other parameters or one that starts as those on semaphores do.
    bool testWhatACallKeepsOfItsOperands()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
declare i32 @sem_getvalue(ptr, ptr)
declare i32 @pthread_cond_timedwait(ptr, ptr, ptr)
declare i64 @send(i32, ptr, i64, i32)
declare ptr @recv(ptr, ptr)
declare i64 @strtol(ptr, ptr, i32)
declare void @sem_take(ptr)
declare void @_ZNSt18condition_variable4waitERSt11unique_lockISt5mutexE(ptr, ptr)
declare void @_ZNSt8__detail15_List_node_base7_M_hookEPS0_(ptr, ptr)

define void @calls(ptr %object, ptr %lock, ptr %other) {
  %value = call i32 @sem_getvalue(ptr %object, ptr %other)
  %woken = call i32 @pthread_cond_timedwait(ptr %object, ptr %lock, ptr %other)
  %sent = call i64 @send(i32 0, ptr %other, i64 4, i32 0)
  %received = call ptr @recv(ptr %object, ptr %other)
  %number = call i64 @strtol(ptr %object, ptr %other, i32 10)
  call void @sem_take(ptr %object)
  call void @_ZNSt18condition_variable4waitERSt11unique_lockISt5mutexE(ptr %object, ptr %lock)
  call void @_ZNSt8__detail15_List_node_base7_M_hookEPS0_(ptr %object, ptr %other)
  ret void
}
)";
        // Of each operand: r, the runtime's alone; n, not kept; k, that may be; -, no pointer.
        const std::map<std::string, std::string> kExpected{
            {"sem_getvalue", "rn"},
            {"pthread_cond_timedwait", "rrn"},
            {"send", "-n--"},
            {"recv", "kk"},
            {"strtol", "kk-"},
            {"sem_take", "k"},
            {"_ZNSt18condition_variable4waitERSt11unique_lockISt5mutexE", "rr"},
            {"_ZNSt8__detail15_List_node_base7_M_hookEPS0_", "kk"}};
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of library calls parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        bool ok = true;
        for (const llvm::Instruction& instruction :
             llvm::instructions(*module->getFunction("calls")))
        {
            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
            if (call == nullptr)
                continue;
            std::string found;
            for (const llvm::Use& operand : call->args())
            {
                const unsigned number = call->getArgOperandNo(&operand);
                found += !operand->getType()->isPointerTy()            ? '-'
                         : classifier.usedByRuntimeOnly(*call, number) ? 'r'
                         : classifier.keepsNoPointer(*call, number)    ? 'n'
                                                                       : 'k';
            }
            const std::string name = call->getCalledFunction()->getName().str();
            ok = assertTrue(found == kExpected.at(name),
                            name + " keeps " + found + " of its operands") &&
                 ok;
        }
        return ok;
    }

    /// Which operands of a call the classifier holds to be only read, and whether what the call returns
    /// leads apart from them: a library function writes through those it fills, and one printing by a
    /// known format through what %n takes; any other function may write through all. The C++ library
    /// only reads what it takes as a const, and gives back the stream it prints on (#267).
    bool testWhatACallWritesThroughItsOperands()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
@plain = private constant [11 x i8] c"%5.1f%%n%s\00"
@counting = private constant [9 x i8] c"%-8s%hhn\00"
declare i32 @printf(ptr, ...)
declare i32 @sscanf(ptr, ptr, ...)
declare i64 @strtol(ptr, ptr, i32)
declare ptr @strcpy(ptr, ptr)
declare ptr @strchr(ptr, i32)
declare ptr @fopen(ptr, ptr)
declare ptr @elsewhere(ptr)
declare ptr @_ZStlsIcSt11char_traitsIcESaIcEERSt13basic_ostreamIT_T0_ES7_RKNSt7__cxx1112basic_stringIS4_S5_T1_EE(ptr, ptr)
declare ptr @_ZlsRSoRK4Task(ptr, ptr)
declare i64 @_ZNKSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE4sizeEv(ptr)
declare ptr @_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE6appendEPKc(ptr, ptr)
declare void @_ZStplIcSt11char_traitsIcESaIcEENSt7__cxx1112basic_stringIT_T0_T1_EERKS8_PKS5_(ptr sret(i64), ptr, ptr)
declare void @_ZSt4swapIiEvRT_S1_(ptr, ptr)

define void @calls(ptr %object, ptr %other) {
  %a = call i32 (ptr, ...) @printf(ptr @plain, ptr %object)
  %b = call i32 (ptr, ...) @printf(ptr @counting, ptr %object)
  %c = call i32 (ptr, ...) @printf(ptr %other, ptr %object)
  %d = call i32 (ptr, ptr, ...) @sscanf(ptr %object, ptr @plain, ptr %other)
  %e = call i64 @strtol(ptr %object, ptr %other, i32 10)
  %f = call ptr @strcpy(ptr %object, ptr %other)
  %g = call ptr @strchr(ptr %object, i32 47)
  %h = call ptr @fopen(ptr %object, ptr %other)
  %i = call ptr @elsewhere(ptr %object)
  %j = call ptr @_ZStlsIcSt11char_traitsIcESaIcEERSt13basic_ostreamIT_T0_ES7_RKNSt7__cxx1112basic_stringIS4_S5_T1_EE(ptr %object, ptr %other)
  %k = call ptr @_ZlsRSoRK4Task(ptr %object, ptr %other)
  %l = call i64 @_ZNKSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE4sizeEv(ptr %object)
  %m = call ptr @_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE6appendEPKc(ptr %object, ptr %other)
  %n = alloca i64
  call void @_ZStplIcSt11char_traitsIcESaIcEENSt7__cxx1112basic_stringIT_T0_T1_EERKS8_PKS5_(ptr sret(i64) %n, ptr %object, ptr %other)
  call void @_ZSt4swapIiEvRT_S1_(ptr %object, ptr %other)
  ret void
}
)";
        // Of each operand: r, only read; w, that may be written; -, no pointer. A capital when the
        // result leads apart from it.
        const std::vector<std::string> kExpected{"rr", "rw", "rw", "rrw", "rw-", "wr",  "r-", "RR",
                                                 "w",  "wR", "ww", "r",   "wr",  "wrr", "ww"};
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of library calls parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        std::vector<std::string> found;
        for (const llvm::Instruction& instruction :
             llvm::instructions(*module->getFunction("calls")))
        {
            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
            if (call == nullptr)
                continue;
            std::string& operands = found.emplace_back();
            for (const llvm::Use& operand : call->args())
            {
                const unsigned number = call->getArgOperandNo(&operand);
                const bool apart = classifier.returnsApart(*call, number);
                operands += !operand->getType()->isPointerTy()    ? '-'
                            : classifier.onlyReads(*call, number) ? (apart ? 'R' : 'r')
                                                                  : (apart ? 'W' : 'w');
            }
        }
        bool ok = assertTrue(found.size() == kExpected.size(), "every call is asked about");
        for (std::size_t index = 0; ok && index < found.size(); ++index)
            ok = assertTrue(found[index] == kExpected[index],
                            "call " + std::to_string(index) + " only reads " + found[index]) &&
                 ok;
        return ok;
    }

    /// Which functions are the C++ library's, by their mangled names, those on thread objects left out:
    /// the program's own, though named or placed alike, are not (#267).
    bool testTheStandardLibraryIsToldByItsNames()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        const std::map<std::string, bool> kExpected{
            {"_ZNSt6vectorIiSaIiEE9push_backERKi", true},
            {"_ZNKSt3mapIiiE4sizeEv", true},
            {"_ZNSt3__16vectorIiNS_9allocatorIiEEE5clearB8ne200100Ev", true},
            {"_ZSt4swapImEvRT_S1_", true},
            {"_ZNSolsEi", true},
            {"_ZNKRSt8optionalIiE5valueEv", true},
            {"_ZNOSt8optionalIiEdeEv", true},
            {"_ZN9__gnu_cxx17__normal_iteratorIPiSt6vectorIiSaIiEEEppEv", true},
            {"_ZZN9__gnu_cxx6__stoaIlicJiEEET0_PFT_PKT1_PPS3_DpT2_EPKcS5_PmS9_EN11_Save_errnoD2Ev",
             true},
            {"__clang_call_terminate", true},
            {"_ZZ4mainENK3$_0clEv", false},
            {"_ZNSt6thread4joinEv", false},
            {"_ZNSt3__16threadD1Ev", false},
            {"_ZNSt7jthreadC1Ev", false},
            {"_ZN4Task3runEv", false},
            {"_ZN6StTask3runEv", false},
            {"_Z5startP4Task", false},
            {"_ZlsRSoRK4Task", false},
            {"St_start", false},
            {"printf", false}};
        llvm::LLVMContext context;
        llvm::Module module("names", context);
        llvm::FunctionType* type = llvm::FunctionType::get(llvm::Type::getVoidTy(context), false);
        bool ok = true;
        for (const auto& [name, expected] : kExpected)
        {
            const llvm::Function* function =
                llvm::Function::Create(type, llvm::Function::ExternalLinkage, name, module);
            ok = assertTrue(analysis::ConcurrencySymbolClassifier::isStandardLibrary(*function) ==
                                expected,
                            name + (expected ? " is" : " is not") + " the C++ library's") &&
                 ok;
        }

        // Nothing of the program's in the name, as in one of a template it makes with its own class.
        const std::map<std::string, bool> kAlone{
            {"_ZNKSt5ctypeIcE5widenEc", true},
            {"_ZNKSt3__15ctypeIcE5widenB8ne200100Ec", true},
            {"_ZNKSt8functionIFvvEEclEv", true},
            {"_ZNSt16_Sp_counted_baseILN9__gnu_cxx12_Lock_policyE2EE10_M_releaseEv", true},
            {"_ZNKSt14default_deleteI4StepEclEPS0_", false},
            {"_ZNKSt3__114default_deleteIN12_GLOBAL__N_14StepEEclB8ne200100EPS2_", false},
            {"_ZSt8for_eachIPiZ4mainEUlRiE_ET0_T_S4_S3_", false}};
        for (const auto& [name, expected] : kAlone)
        {
            llvm::Function* function = module.getFunction(name);
            if (function == nullptr)
                function =
                    llvm::Function::Create(type, llvm::Function::ExternalLinkage, name, module);
            ok = assertTrue(analysis::ConcurrencySymbolClassifier::namesOnlyTheLibrary(*function) ==
                                expected,
                            name + (expected ? " names" : " does not name") +
                                " the library alone") &&
                 ok;
        }
        return ok;
    }

    /// A function in the namespace of the C++ library is the library's when its code comes from the
    /// library's headers, and the program's anywhere else, as a specialization the program writes (#241,
    /// #267).
    bool testCodeInTheLibraryNamespaceIsToldByItsFile()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
define void @_ZNSt6vectorIiSaIiEE5clearEv() !dbg !10 { ret void }
define void @_ZNSt3__16vectorIiNS_9allocatorIiEEE5clearEv() !dbg !11 { ret void }
define void @_ZNKSt4hashI3KeyEclERKS0_() !dbg !12 { ret void }
define void @_ZNKSt4hashI4NameEclERKS0_() !dbg !13 { ret void }
!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!2}
!0 = distinct !DICompileUnit(language: DW_LANG_C_plus_plus_14, file: !1, emissionKind: FullDebug)
!1 = !DIFile(filename: "main.cpp", directory: "/home/me/c++/project")
!2 = !{i32 2, !"Debug Info Version", i32 3}
!3 = !DISubroutineType(types: !4)
!4 = !{null}
!5 = !DIFile(filename: "/usr/lib/gcc/x86_64-linux-gnu/13/../../../../include/c++/13/bits/stl_vector.h", directory: "")
!6 = !DIFile(filename: "/usr/lib/llvm-20/bin/../include/c++/v1/__vector/vector.h", directory: "")
!7 = !DIFile(filename: "/home/me/project/include/key.hpp", directory: "")
!8 = !DIFile(filename: "/home/me/c++/project/include/name.hpp", directory: "")
!10 = distinct !DISubprogram(name: "clear", file: !5, type: !3, spFlags: DISPFlagDefinition, unit: !0)
!11 = distinct !DISubprogram(name: "clear", file: !6, type: !3, spFlags: DISPFlagDefinition, unit: !0)
!12 = distinct !DISubprogram(name: "call", file: !7, type: !3, spFlags: DISPFlagDefinition, unit: !0)
!13 = distinct !DISubprogram(name: "call", file: !8, type: !3, spFlags: DISPFlagDefinition, unit: !0)
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of definitions parses: " + error.message))
            return false;

        bool ok = true;
        for (const llvm::Function& function : *module)
        {
            const bool expected = function.getName().contains("vector");
            ok = assertTrue(analysis::ConcurrencySymbolClassifier::isStandardLibrary(function) ==
                                expected,
                            function.getName().str() + (expected ? " is" : " is not") +
                                " the C++ library's") &&
                 ok;
        }
        return ok;
    }

    /// The function pointers a call hands the C++ library are told by the types its name gives: handed
    /// as such, or in an object a reference leads to; any operand may be one where its place among the
    /// types is not told, as past a pair handed in two registers (#241, #267).
    bool testTheFunctionsHandedToTheStandardLibraryAreTold()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
declare ptr @_ZSt8for_eachIPiPFvRiEET0_T_S5_S4_(ptr, ptr, ptr)
declare void @_ZSt6invokeIRPFviEJiEENSt13invoke_resultIT_JDpT0_EE4typeEOS4_DpOS5_(ptr, ptr)
declare ptr @_ZNSolsEPFRSoS_E(ptr, ptr)
declare void @_ZNSt6vectorIPFviESaIS1_EE9push_backERKS1_(ptr, ptr)
declare i64 @_ZNKSt6vectorIPFviESaIS1_EE4sizeEv(ptr)
declare void @_ZSt9iter_swapIPiS0_EvT_T0_(ptr, ptr)
declare void @_ZSt4joinSt17basic_string_viewIcSt11char_traitsIcEES2_PFvvE(ptr, i64, ptr, i64, ptr)
declare void @_ZSt4joinSt4pairIPiS0_EPFvvE(ptr, ptr, ptr)
declare void @_Z4eachPFviE(ptr)

define void @calls(ptr %one) {
  %a = call ptr @_ZSt8for_eachIPiPFvRiEET0_T_S5_S4_(ptr %one, ptr %one, ptr %one)
  call void @_ZSt6invokeIRPFviEJiEENSt13invoke_resultIT_JDpT0_EE4typeEOS4_DpOS5_(ptr %one, ptr %one)
  %b = call ptr @_ZNSolsEPFRSoS_E(ptr %one, ptr %one)
  call void @_ZNSt6vectorIPFviESaIS1_EE9push_backERKS1_(ptr %one, ptr %one)
  %c = call i64 @_ZNKSt6vectorIPFviESaIS1_EE4sizeEv(ptr %one)
  call void @_ZSt9iter_swapIPiS0_EvT_T0_(ptr %one, ptr %one)
  call void @_ZSt4joinSt17basic_string_viewIcSt11char_traitsIcEES2_PFvvE(ptr %one, i64 1, ptr %one, i64 1, ptr %one)
  call void @_ZSt4joinSt4pairIPiS0_EPFvvE(ptr %one, ptr %one, ptr %one)
  call void @_Z4eachPFviE(ptr %one)
  ret void
}
)";
        // Of each pointer handed: f, a function; -, none.
        const std::vector<std::string> kExpected{"--f", "f-",  "-f",  "-f", "-",
                                                 "--",  "--f", "fff", "-"};
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of library calls parses: " + error.message))
            return false;

        std::vector<std::string> found;
        for (const llvm::Instruction& instruction :
             llvm::instructions(*module->getFunction("calls")))
        {
            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
            if (call == nullptr)
                continue;
            std::string& operands = found.emplace_back();
            for (const llvm::Use& operand : call->args())
                if (operand->getType()->isPointerTy())
                    operands += analysis::ConcurrencySymbolClassifier::takesFunction(
                                    *call, call->getArgOperandNo(&operand))
                                    ? 'f'
                                    : '-';
        }
        return assertTrue(found == kExpected, "each call hands the library the functions expected");
    }

    /// What a call hands the C++ library is told by the types its name gives: a const it only reads, an
    /// iterator, a view or references held together that lead it elsewhere, a class by value, characters
    /// and numbers, which are no address, the memory where it makes an object, which holds none yet, and
    /// bytes, which may be those of any object. So is where what it makes of that leads: to the operand
    /// itself, as an iterator to its container, or where the operand does (#241, #267).
    bool testWhatTheStandardLibraryTakesIsToldByItsTypes()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        using Classifier = analysis::ConcurrencySymbolClassifier;
        constexpr std::string_view kModule = R"(
declare void @_ZSt4fillIN9__gnu_cxx17__normal_iteratorIPlSt4spanIlLm18446744073709551615EEEElEvT_S6_RKT0_(i64, i64, ptr)
declare void @_ZNSt3__14fillB8ne200100INS_11__wrap_iterIPlEElEEvT_S4_RKT0_(i64, i64, ptr)
declare void @_ZSt4sortIN9__gnu_cxx17__normal_iteratorIPP4TaskSt6vectorIS3_SaIS3_EEEEPFbPKS2_SA_EEvT_SD_T0_(i64, i64, ptr)
declare void @_ZNSt3__14sortB8ne200100INS_11__wrap_iterIPP4TaskEEPFbPKS2_S7_EEEvT_SA_T0_(i64, i64, ptr)
declare i64 @_ZNSt6vectorIP4TaskSaIS1_EE6insertEN9__gnu_cxx17__normal_iteratorIPKS1_S3_EERS6_(ptr, i64, ptr)
declare void @_ZNSt6vectorIP4TaskSaIS1_EE9push_backERKS1_(ptr, ptr)
declare void @_ZNSt6vectorIiSaIiEE9push_backEOi(ptr, ptr)
declare ptr @_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE6appendEPKc(ptr, ptr)
declare ptr @_ZSt8exchangeIPvDnET_RS1_OT0_(ptr, ptr)
declare ptr @_ZNSt5tupleIJRiRlEEaSIilEENSt9enable_ifIXcl12__assignableIT_T0_EEERS2_E4typeEOS_IJS5_S6_EE(ptr, ptr)
declare void @_ZSt3tieIJilEESt5tupleIJDpRT_EES3_(ptr sret([16 x i8]), ptr, ptr)
declare ptr @_ZNSt10shared_ptrI4TaskEC1IS0_7NothingvEEPT_T0_(ptr, ptr)
declare void @_Z4fillPlS_RKl(ptr, ptr, ptr)
declare [2 x i64] @_ZNKSt6ranges9__copy_fnclITkNS_11input_rangeERSt6vectorIP4TaskSaIS4_EETkSt20weakly_incrementableN9__gnu_cxx17__normal_iteratorIPS4_St4spanIS4_Lm18446744073709551615EEEEQ19indirectly_copyableIDTclsr6ranges13__cust_accessE7__beginclsr3stdE7declvalIRT_EEEET0_EEENS_13in_out_resultINSt13__conditionalIX14borrowed_rangeISE_EEE4typeISG_NS_8danglingEEESH_EEOSE_SH_(ptr, ptr, i64)
declare void @_ZNSt6vectorIP4TaskSaIS1_EE6assignESt16initializer_listIS1_E(ptr, ptr, i64)
declare void @_ZSt4fillIN9__gnu_cxx17__normal_iteratorIPSt4pairIilESt4spanIS3_Lm18446744073709551615EEEES3_EvT_S8_RKT0_(i64, i64, ptr)
declare ptr @_ZSt13back_inserterISt6vectorIP4TaskSaIS2_EEESt20back_insert_iteratorIT_ERS6_(ptr)
declare void @_ZNSt10shared_ptrI4TaskEC1ERKS1_(ptr, ptr)
declare ptr @_ZSt6invokeIM4TasklJRS0_EENSt13invoke_resultIT_JDpT0_EE4typeEOS4_DpOS5_(ptr, ptr)
declare ptr @_ZSt6copy_nIPciS0_ET1_T_T0_S1_(ptr, i32, ptr)
declare ptr @_ZNSt6vectorIP4TaskSaIS1_EE5beginEv(ptr)
declare ptr @_ZSt3refIP4TaskESt17reference_wrapperIT_ERS3_(ptr)
declare void @_ZNSt6vectorIP4BaseSaIS1_EEC1IN9__gnu_cxx17__normal_iteratorIPP4MoreS_IS8_SaIS8_EEEEvEET_SD_RKS2_(ptr, ptr, ptr, ptr)
declare ptr @_ZNSt5tupleIJRP4TaskRlEEaSIS1_iEENSt9enable_ifIXcl12__assignableIT_T0_EEERS4_E4typeEOSt4pairIS7_S8_E(ptr, ptr)
declare ptr @_ZNSt3__15tupleIJRiS1_EEaSB8ne200100IJiiETnNS_9enable_ifIXsr4_AndINS_17integral_constantIbXeqsZT_sZT_EEEDpNS_13is_assignableIR_SUBSTPACK_T_EEEE5valueEiE4typeELi0EEERS2_ONS0_IJDpSA_EEE(ptr, ptr)
declare ptr @_ZNSt3__111__wrap_iterIPKiEC1B8ne200100IPiTnNS_9enable_ifIXsr4_AndINS_14is_convertibleIRKT_S2_EENS_7_OrImplIXaantcvbsr7is_sameIRS1_NS_15iterator_traitsIS8_E9referenceEEE5valuenesZT1_Li0EEE7_ResultINS_7is_sameISD_SG_EENSJ_ISD_RKu20__remove_reference_tISG_EEEEEEE5valueEiE4typeELi0EEERKNS0_IS8_EE(ptr, ptr)

define void @calls(ptr %one) {
  call void @_ZSt4fillIN9__gnu_cxx17__normal_iteratorIPlSt4spanIlLm18446744073709551615EEEElEvT_S6_RKT0_(i64 0, i64 0, ptr %one)
  call void @_ZNSt3__14fillB8ne200100INS_11__wrap_iterIPlEElEEvT_S4_RKT0_(i64 0, i64 0, ptr %one)
  call void @_ZSt4sortIN9__gnu_cxx17__normal_iteratorIPP4TaskSt6vectorIS3_SaIS3_EEEEPFbPKS2_SA_EEvT_SD_T0_(i64 0, i64 0, ptr %one)
  call void @_ZNSt3__14sortB8ne200100INS_11__wrap_iterIPP4TaskEEPFbPKS2_S7_EEEvT_SA_T0_(i64 0, i64 0, ptr %one)
  %a = call i64 @_ZNSt6vectorIP4TaskSaIS1_EE6insertEN9__gnu_cxx17__normal_iteratorIPKS1_S3_EERS6_(ptr %one, i64 0, ptr %one)
  call void @_ZNSt6vectorIP4TaskSaIS1_EE9push_backERKS1_(ptr %one, ptr %one)
  call void @_ZNSt6vectorIiSaIiEE9push_backEOi(ptr %one, ptr %one)
  %b = call ptr @_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE6appendEPKc(ptr %one, ptr %one)
  %c = call ptr @_ZSt8exchangeIPvDnET_RS1_OT0_(ptr %one, ptr %one)
  %d = call ptr @_ZNSt5tupleIJRiRlEEaSIilEENSt9enable_ifIXcl12__assignableIT_T0_EEERS2_E4typeEOS_IJS5_S6_EE(ptr %one, ptr %one)
  call void @_ZSt3tieIJilEESt5tupleIJDpRT_EES3_(ptr sret([16 x i8]) %one, ptr %one, ptr %one)
  %e = call ptr @_ZNSt10shared_ptrI4TaskEC1IS0_7NothingvEEPT_T0_(ptr %one, ptr %one)
  call void @_Z4fillPlS_RKl(ptr %one, ptr %one, ptr %one)
  %f = call [2 x i64] @_ZNKSt6ranges9__copy_fnclITkNS_11input_rangeERSt6vectorIP4TaskSaIS4_EETkSt20weakly_incrementableN9__gnu_cxx17__normal_iteratorIPS4_St4spanIS4_Lm18446744073709551615EEEEQ19indirectly_copyableIDTclsr6ranges13__cust_accessE7__beginclsr3stdE7declvalIRT_EEEET0_EEENS_13in_out_resultINSt13__conditionalIX14borrowed_rangeISE_EEE4typeISG_NS_8danglingEEESH_EEOSE_SH_(ptr %one, ptr %one, i64 0)
  call void @_ZNSt6vectorIP4TaskSaIS1_EE6assignESt16initializer_listIS1_E(ptr %one, ptr %one, i64 1)
  call void @_ZSt4fillIN9__gnu_cxx17__normal_iteratorIPSt4pairIilESt4spanIS3_Lm18446744073709551615EEEES3_EvT_S8_RKT0_(i64 0, i64 0, ptr %one)
  %g = call ptr @_ZSt13back_inserterISt6vectorIP4TaskSaIS2_EEESt20back_insert_iteratorIT_ERS6_(ptr %one)
  call void @_ZNSt10shared_ptrI4TaskEC1ERKS1_(ptr %one, ptr %one)
  %h = call ptr @_ZSt6invokeIM4TasklJRS0_EENSt13invoke_resultIT_JDpT0_EE4typeEOS4_DpOS5_(ptr %one, ptr %one)
  %i = call ptr @_ZSt6copy_nIPciS0_ET1_T_T0_S1_(ptr %one, i32 8, ptr %one)
  %j = call ptr @_ZNSt6vectorIP4TaskSaIS1_EE5beginEv(ptr %one)
  %k = call ptr @_ZSt3refIP4TaskESt17reference_wrapperIT_ERS3_(ptr %one)
  call void @_ZNSt6vectorIP4BaseSaIS1_EEC1IN9__gnu_cxx17__normal_iteratorIPP4MoreS_IS8_SaIS8_EEEEvEET_SD_RKS2_(ptr %one, ptr %one, ptr %one, ptr %one)
  %l = call ptr @_ZNSt5tupleIJRP4TaskRlEEaSIS1_iEENSt9enable_ifIXcl12__assignableIT_T0_EEERS4_E4typeEOSt4pairIS7_S8_E(ptr %one, ptr %one)
  %m = call ptr @_ZNSt3__15tupleIJRiS1_EEaSB8ne200100IJiiETnNS_9enable_ifIXsr4_AndINS_17integral_constantIbXeqsZT_sZT_EEEDpNS_13is_assignableIR_SUBSTPACK_T_EEEE5valueEiE4typeELi0EEERS2_ONS0_IJDpSA_EEE(ptr %one, ptr %one)
  %n = call ptr @_ZNSt3__111__wrap_iterIPKiEC1B8ne200100IPiTnNS_9enable_ifIXsr4_AndINS_14is_convertibleIRKT_S2_EENS_7_OrImplIXaantcvbsr7is_sameIRS1_NS_15iterator_traitsIS8_E9referenceEEE5valuenesZT1_Li0EEE7_ResultINS_7is_sameISD_SG_EENSJ_ISD_RKu20__remove_reference_tISG_EEEEEEE5valueEiE4typeELi0EEERKNS0_IS8_EE(ptr %one, ptr %one)
  ret void
}
)";
        // Of each operand: c, a const; v, what leads elsewhere, V when it leads to pointers only; r, a
        // class by value; m, where an object is made; b, characters a pointer or a reference leads to;
        // a, a pointer itself; i, a list between braces; t, what the call makes leads there; -, nothing
        // told. An empty class, as the deleter of the shared_ptr, is no operand. The last two bear names
        // that clang writes as no demangler reads them.
        const std::vector<std::string> kExpected{
            "vr vr c", "vr vr c",  "Vr Vr -", "Vr Vr -", "t r c", "t c",     "t -",
            "t cba",   "- -",      "v -",     "m t t",   "m a",   "- - -",   "c t Vr",
            "t ri ri", "vr vr c",  "t",       "m c",     "- -",   "ba - ba", "t",
            "t",       "mt r r c", "v -",     "v -",     "m c"};
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of library calls parses: " + error.message))
            return false;

        bool ok = true;
        std::vector<std::string> found;
        std::vector<std::size_t> ofNumbers;
        for (const llvm::Instruction& instruction :
             llvm::instructions(*module->getFunction("calls")))
        {
            const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
            if (call == nullptr)
                continue;
            std::string& operands = found.emplace_back();
            for (unsigned operand = 0; operand < call->arg_size(); ++operand)
            {
                std::string told;
                if (Classifier::takesConst(*call, operand))
                    told += 'c';
                if (Classifier::takesView(*call, operand))
                    told +=
                        Classifier::takesView(*call, operand, /*besidePointers=*/true) ? 'v' : 'V';
                if (Classifier::takesRecord(*call, operand, /*ifNotTold=*/true))
                    told += 'r';
                if (Classifier::makesObjectAt(*call, operand))
                    told += 'm';
                if (Classifier::takesBytes(*call, operand))
                    told += 'b';
                if (Classifier::takesPointer(*call, operand))
                    told += 'a';
                if (Classifier::takesBraces(*call, operand))
                    told += 'i';
                if (Classifier::leadsThere(*call, operand))
                    told += 't';
                operands += (operand == 0 ? "" : " ") + (told.empty() ? "-" : told);
            }
            if (Classifier::takesView(*call, 0) &&
                Classifier::viewsNumbers(*call, 0, /*orPointers=*/true))
                ofNumbers.push_back(found.size() - 1);
            ok = assertTrue(Classifier::takesMember(*call->getCalledFunction()) ==
                                (found.size() == 19),
                            "only std::invoke is handed a pointer to a member, not call " +
                                std::to_string(found.size() - 1)) &&
                 ok;
        }
        ok = assertTrue(
                 ofNumbers == std::vector<std::size_t>{0, 1, 9, 23, 24},
                 "iterators over numbers and references to some lead to numbers, not those to "
                 "tasks or to pairs") &&
             ok;
        const llvm::Function& bases =
            *module->getFunction("_ZNSt6vectorIP4BaseSaIS1_EEC1IN9__gnu_cxx17__normal_"
                                 "iteratorIPP4MoreS_IS8_SaIS8_EEEEvEET_SD_"
                                 "RKS2_");
        ok = assertTrue(Classifier::namesClass(bases, "Base") &&
                            Classifier::namesClass(bases, "More") &&
                            !Classifier::namesClass(bases, "Task"),
                        "the name of a function tells of the classes it converts, and no other") &&
             ok;
        for (std::size_t call = 0; call < std::min(found.size(), kExpected.size()); ++call)
            ok = assertTrue(found[call] == kExpected[call], "call " + std::to_string(call) +
                                                                " hands " + found[call] +
                                                                ", expected " + kExpected[call]) &&
                 ok;
        return assertTrue(found.size() == kExpected.size(), "each call is told of") && ok;
    }

    /// Where a pointer may lie: a constant distance past what it comes from; in the array an index picks
    /// an element of, or a pointer moves along, at the same place of each element; on each side of a
    /// choice; and nowhere known once it goes from an element back to what holds the array (#241, #267).
    bool testPlacesOfAPointerStayInTheirArray()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Item = type { i32, i32 }
%struct.Task = type { i32, [16 x i8], [4 x %struct.Item], ptr, [2 x [3 x i32]] }
@task = global %struct.Task zeroinitializer
@other = global %struct.Task zeroinitializer

define void @places(ptr %one, i64 %i, i1 %side) {
  %exact = getelementptr inbounds %struct.Task, ptr @task, i32 0, i32 3
  %letter = getelementptr inbounds %struct.Task, ptr @task, i32 0, i32 1, i64 %i
  %item = getelementptr inbounds %struct.Task, ptr @task, i32 0, i32 2, i64 %i
  %weight = getelementptr inbounds %struct.Item, ptr %item, i32 0, i32 1
  %before = getelementptr inbounds %struct.Item, ptr %weight, i64 -1
  %cell = getelementptr inbounds %struct.Task, ptr @task, i32 0, i32 4, i64 %i, i64 %i
  %own = getelementptr inbounds i32, ptr %one, i64 %i
  %text = getelementptr inbounds %struct.Task, ptr @task, i32 0, i32 1
  %either = select i1 %side, ptr %text, ptr @other
  %at = alloca ptr
  store ptr %text, ptr %at
  %moved = load ptr, ptr %at
  %next = getelementptr inbounds i8, ptr %moved, i64 1
  store ptr %next, ptr %at
  %start = getelementptr inbounds i8, ptr %item, i64 -20
  %holder = getelementptr inbounds %struct.Task, ptr %start, i32 0, i32 3
  %gone = getelementptr inbounds %struct.Task, ptr %one, i64 %i, i32 3
  ret void
}
)";
        // The base and the distance past it, then in brackets the array and its element, how far into it
        // and in how many bytes.
        const std::map<std::string, std::string> kExpected{{"exact", " task+56"},
                                                           {"letter", " task+4[16/1+0:0]"},
                                                           {"item", " task+20[32/8+0:0]"},
                                                           {"weight", " task+20[32/8+4:0]"},
                                                           {"before", " task+20[32/8+4:0]"},
                                                           {"cell", " task+64[24/12+0:12]"},
                                                           {"own", " one+0[*/4+0:0]"},
                                                           {"either", " task+4 other+0"},
                                                           {"moved", " task+4[16/1+0:0]"},
                                                           {"holder", " none"},
                                                           {"gone", " one+0[*/88+56:0]"}};
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of pointers parses: " + error.message))
            return false;

        bool ok = true;
        std::size_t asked = 0;
        for (const llvm::Instruction& pointer : llvm::instructions(*module->getFunction("places")))
        {
            const auto expected = kExpected.find(pointer.getName().str());
            if (expected == kExpected.end())
                continue;
            ++asked;
            const auto places =
                analysis::placesPointed(pointer, /*width=*/0, module->getDataLayout());
            std::string found = places.has_value() ? "" : " none";
            for (const analysis::PointedPlace& place :
                 places.value_or(std::vector<analysis::PointedPlace>{}))
            {
                found += " " + place.base->getName().str() + "+" + std::to_string(place.offset);
                if (place.array != 0)
                    found += "[" +
                             (place.array == analysis::PointedPlace::kUnbounded
                                  ? "*"
                                  : std::to_string(place.array)) +
                             "/" + std::to_string(place.element) + "+" +
                             std::to_string(place.within) + ":" + std::to_string(place.span) + "]";
            }
            ok = assertTrue(found == expected->second,
                            pointer.getName().str() + " lies at" + found) &&
                 ok;
        }
        ok = assertTrue(asked == kExpected.size(), "every pointer is asked about") && ok;

        // A field of each element, the array itself where the bytes go past the element, or anywhere.
        const analysis::PointedPlace weight{.offset = 20, .array = 32, .element = 8, .within = 4};
        const analysis::WrittenBytes each = weight.written(4);
        ok = assertTrue(each.offset == 24 && each.bytes == 4 && each.every == 8 && each.times == 4,
                        "four bytes of each element are written") &&
             ok;
        const analysis::WrittenBytes wide = weight.written(8);
        ok = assertTrue(wide.offset == 20 && wide.bytes == 32 && wide.times == 1,
                        "bytes past an element are written anywhere in the array") &&
             ok;
        const analysis::PointedPlace gone{.array = 32, .element = 8, .within = -20};
        return assertTrue(!gone.written(4).bytes.has_value(),
                          "a place before an element, and no other one, is out of the array") &&
               ok;
    }

    /// What a read of a static task's field finds for the rest of a run of a function no run of
    /// which overlaps another (#241): the function alone writes the field, each write leaving a
    /// pointer to a global or none, and none may follow the read. The read then finds what one of
    /// its runs left there last, or the initializer's pointer; a function not proven to run one
    /// run at a time, a write that may follow the read, a local's address, a pointer of unknown
    /// origin, a write by another function or a call returning twice leave nothing settled.
    bool testFieldReadIsSettledForTheRestOfARun()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Task = type { i64, i64, ptr }

@other = internal global %struct.Task zeroinitializer
@task = internal global %struct.Task zeroinitializer
@initialized = internal global %struct.Task { i64 0, i64 0, ptr @other }
@after = internal global %struct.Task zeroinitializer
@local = internal global %struct.Task zeroinitializer
@unknown = internal global %struct.Task zeroinitializer
@elsewhere = internal global %struct.Task zeroinitializer
@jumped = internal global %struct.Task zeroinitializer

declare i32 @setjmp(ptr) returns_twice

; What an earlier run left in the field is read, the task's address stored, then the field the
; earlier value leads to pointed at the other task.
define internal void @runs() {
entry:
  %previous = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @task, i32 0, i32 2)
  store ptr @task, ptr getelementptr inbounds (%struct.Task, ptr @task, i32 0, i32 2)
  %earlier = icmp ne ptr %previous, null
  br i1 %earlier, label %redirect, label %read
redirect:
  %field = getelementptr inbounds %struct.Task, ptr %previous, i32 0, i32 2
  store ptr @other, ptr %field
  br label %read
read:
  %self = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @task, i32 0, i32 2)
  ret void
}

; The field, which the initializer points at the other task, gets the task's address on one path.
define internal void @initialized_runs(i1 %c) {
entry:
  br i1 %c, label %write, label %read
write:
  store ptr @initialized, ptr getelementptr inbounds (%struct.Task, ptr @initialized, i32 0, i32 2)
  br label %read
read:
  %self = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @initialized, i32 0, i32 2)
  ret void
}

; The field pointed at the other task after the read.
define internal void @after_runs() {
  store ptr @after, ptr getelementptr inbounds (%struct.Task, ptr @after, i32 0, i32 2)
  %self = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @after, i32 0, i32 2)
  store ptr @other, ptr getelementptr inbounds (%struct.Task, ptr @after, i32 0, i32 2)
  ret void
}

; The task's address in the field, or on one path a local's.
define internal void @local_runs(i1 %c) {
entry:
  %slot = alloca %struct.Task
  store ptr @local, ptr getelementptr inbounds (%struct.Task, ptr @local, i32 0, i32 2)
  br i1 %c, label %write, label %read
write:
  store ptr %slot, ptr getelementptr inbounds (%struct.Task, ptr @local, i32 0, i32 2)
  br label %read
read:
  %self = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @local, i32 0, i32 2)
  ret void
}

; The task's address in the field, or on one path a pointer of unknown origin.
define internal void @unknown_runs(ptr %somewhere, i1 %c) {
entry:
  store ptr @unknown, ptr getelementptr inbounds (%struct.Task, ptr @unknown, i32 0, i32 2)
  br i1 %c, label %write, label %read
write:
  store ptr %somewhere, ptr getelementptr inbounds (%struct.Task, ptr @unknown, i32 0, i32 2)
  br label %read
read:
  %self = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @unknown, i32 0, i32 2)
  ret void
}

; The task's address in the field, which another function points at the other task.
define internal void @elsewhere_runs() {
  store ptr @elsewhere, ptr getelementptr inbounds (%struct.Task, ptr @elsewhere, i32 0, i32 2)
  %self = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @elsewhere, i32 0, i32 2)
  ret void
}

define internal void @points_elsewhere() {
  store ptr @other, ptr getelementptr inbounds (%struct.Task, ptr @elsewhere, i32 0, i32 2)
  ret void
}

; The task's address in the field, then a call returning twice before the read.
define internal void @jumped_runs(ptr %buffer) {
  store ptr @jumped, ptr getelementptr inbounds (%struct.Task, ptr @jumped, i32 0, i32 2)
  %again = call i32 @setjmp(ptr %buffer)
  %self = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @jumped, i32 0, i32 2)
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of runs parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        // The pointers the read named self in `name` may find in the task's self field, by object
        // name, the task itself as "task", when `oneAtATime` is proven to run one run at a time;
        // nothing when the field is not settled there.
        const auto settledIn =
            [&](llvm::StringRef name, llvm::StringRef task,
                llvm::StringRef oneAtATime) -> std::optional<std::vector<std::string>>
        {
            const llvm::Function* function = module->getFunction(name);
            const llvm::GlobalVariable* global =
                module->getGlobalVariable(task, /*AllowInternal=*/true);
            const llvm::Instruction* read = nullptr;
            for (const llvm::Instruction& instruction : llvm::instructions(*function))
                if (instruction.getName() == "self")
                    read = &instruction;
            analysis::GlobalAddressKeeping globals;
            globals.runningOneAtATime =
                oneAtATime.empty() ? nullptr : module->getFunction(oneAtATime);
            const analysis::FieldRead field =
                analysis::fieldRead(*global, 16, 8, *read, footprints, &globals);
            if (!field.settled.has_value())
                return std::nullopt;
            std::vector<std::string> found;
            for (const auto& [object, offset] : *field.settled)
                found.push_back((object == global ? std::string("task") : object->getName().str()) +
                                "+" + std::to_string(offset));
            std::sort(found.begin(), found.end());
            return found;
        };
        using Found = std::optional<std::vector<std::string>>;
        const Found both{std::vector<std::string>{"other+0", "task+0"}};
        bool ok = assertTrue(settledIn("runs", "task", "runs") == both,
                             "a function running one run at a time finds the task or the other "
                             "task, whichever run left it");
        ok = assertTrue(!settledIn("runs", "task", "").has_value(),
                        "the same read in a function not proven to run one run at a time is not "
                        "settled") &&
             ok;
        ok = assertTrue(!settledIn("runs", "task", "initialized_runs").has_value(),
                        "nor in one when another function is the one proven so") &&
             ok;
        ok = assertTrue(settledIn("initialized_runs", "initialized", "initialized_runs") == both,
                        "the pointer the initializer puts in the field counts among those found") &&
             ok;
        ok = assertTrue(!settledIn("after_runs", "after", "after_runs").has_value(),
                        "a write that may follow the read leaves nothing settled") &&
             ok;
        ok = assertTrue(
                 !settledIn("local_runs", "local", "local_runs").has_value(),
                 "a local's address, an earlier run's to a later one, leaves nothing settled") &&
             ok;
        ok = assertTrue(!settledIn("unknown_runs", "unknown", "unknown_runs").has_value(),
                        "a pointer of unknown origin leaves nothing settled") &&
             ok;
        ok = assertTrue(!settledIn("elsewhere_runs", "elsewhere", "elsewhere_runs").has_value(),
                        "a write by another function leaves nothing settled") &&
             ok;
        ok = assertTrue(!settledIn("jumped_runs", "jumped", "jumped_runs").has_value(),
                        "a call returning twice leaves nothing settled") &&
             ok;
        return ok;
    }

    /// pthread_equal compares two thread identifiers, which name threads, even where the C library
    /// makes them pointers, and designate no memory of the program's: a function handing its
    /// parameter to it neither reads nor writes through it, nor hands it on. A function without a
    /// body here, handed the same, may write past it.
    bool testThreadIdentifiersComparedAreOnlyNamed()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
declare i32 @pthread_equal(ptr, ptr)
declare i32 @compare_threads(ptr, ptr)

define internal i32 @same(ptr %first, ptr %second) {
  %equal = call i32 @pthread_equal(ptr %first, ptr %second)
  ret i32 %equal
}

define internal i32 @unknown(ptr %first, ptr %second) {
  %equal = call i32 @compare_threads(ptr %first, ptr %second)
  ret i32 %equal
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr,
                        "the module comparing identifiers parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        const auto firstCall = [&](llvm::StringRef name) -> const llvm::CallBase*
        {
            for (const llvm::Instruction& instruction :
                 llvm::instructions(*module->getFunction(name)))
                if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction))
                    return call;
            return nullptr;
        };
        bool ok = assertTrue(classifier.comparesThreadIdentifiers(*firstCall("same")),
                             "pthread_equal compares thread identifiers");
        ok = assertTrue(!classifier.comparesThreadIdentifiers(*firstCall("unknown")),
                        "a function without a body here does not") &&
             ok;
        const analysis::ParameterFootprint compared =
            footprints.of(*module->getFunction("same"), 0);
        ok = assertTrue(!compared.all.readsAnything() && !compared.all.writesAnything() &&
                            !compared.handedOn && !compared.publishes(),
                        "a parameter handed to pthread_equal is neither read, written nor handed "
                        "on") &&
             ok;
        const analysis::ParameterFootprint unknown =
            footprints.of(*module->getFunction("unknown"), 0);
        ok = assertTrue(unknown.all.writesAnything() || unknown.handedOn,
                        "one handed to a function without a body here may be written past") &&
             ok;
        return ok;
    }

    /// The code running beside a thread that copied an identifier read out of its object back into
    /// it writes no handle when it hands identifiers read out of that object to pthread_equal, even
    /// where identifiers are pointers, the object's address kept where it can be read back. Handed
    /// to a function without a body here, they may be written past, and the handle the object holds
    /// with them.
    bool testThreadIdentifiersComparedBesideAThreadAreNotWrittenPast()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
%struct.Task = type { ptr, ptr, ptr, ptr }

@compared = internal global %struct.Task zeroinitializer
@unknown = internal global %struct.Task zeroinitializer

declare i32 @pthread_create(ptr, ptr, ptr, ptr)
declare i32 @pthread_equal(ptr, ptr)
declare i32 @compare_threads(ptr, ptr)

; The thread copies the spare identifier, read out of its object, into the object's last one.
define internal ptr @writer(ptr %held) {
  %spare = getelementptr inbounds %struct.Task, ptr %held, i32 0, i32 1
  %identifier = load ptr, ptr %spare
  %last = getelementptr inbounds %struct.Task, ptr %held, i32 0, i32 2
  store ptr %identifier, ptr %last
  ret ptr null
}

; The task keeps its own address, starts the writer on itself into its handle, then compares its
; last and spare identifiers with pthread_equal.
define void @compares() {
  store ptr @compared, ptr getelementptr inbounds (%struct.Task, ptr @compared, i32 0, i32 3)
  %started = call i32 @pthread_create(ptr @compared, ptr null, ptr @writer, ptr @compared)
  %last = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @compared, i32 0, i32 2)
  %spare = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @compared, i32 0, i32 1)
  %equal = call i32 @pthread_equal(ptr %last, ptr %spare)
  ret void
}

; The same, the identifiers compared by a function without a body here.
define void @hands_unknown() {
  store ptr @unknown, ptr getelementptr inbounds (%struct.Task, ptr @unknown, i32 0, i32 3)
  %started = call i32 @pthread_create(ptr @unknown, ptr null, ptr @writer, ptr @unknown)
  %last = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @unknown, i32 0, i32 2)
  %spare = load ptr, ptr getelementptr inbounds (%struct.Task, ptr @unknown, i32 0, i32 1)
  %equal = call i32 @compare_threads(ptr %last, ptr %spare)
  ret void
}
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr,
                        "the module of compared identifiers parses: " + error.message))
            return false;

        const analysis::ConcurrencySymbolClassifier classifier;
        analysis::ParameterFootprints footprints(classifier, module->getDataLayout());
        const auto callsInto = [&](const llvm::Function& function)
        { return analysis::callsIntoLocal(function, classifier); };
        const auto never = [](const llvm::Instruction&) { return false; };
        const auto writesPast = [&](llvm::StringRef name) -> std::optional<bool>
        {
            const llvm::Function* function = module->getFunction(name);
            for (const llvm::Instruction& instruction : llvm::instructions(*function))
            {
                const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                if (call != nullptr &&
                    classifier.classify(*call) == analysis::CallKind::PThreadCreate)
                    return analysis::writesPastReadOut(*call, {function}, callsInto, never,
                                                       footprints)
                        .always;
            }
            return std::nullopt;
        };
        bool ok = assertTrue(writesPast("compares") == std::optional<bool>(false),
                             "identifiers read out of the object and compared with pthread_equal "
                             "are not written past");
        ok = assertTrue(writesPast("hands_unknown") == std::optional<bool>(true),
                        "handed to a function without a body here, they may be") &&
             ok;
        return ok;
    }

    /// The order the publication walk relies on, asked of the internal predicate directly: a
    /// write no path from the creation leads back to runs only before the thread starts, and may
    /// be left out; one a loop brings back after the creation, though written above it, may not.
    bool testWritesAroundACreationAreOrderedByItsPaths()
    {
        namespace analysis = ctrace::concurrency::internal::analysis;
        constexpr std::string_view kModule = R"(
declare i32 @pthread_create(ptr, ptr, ptr, ptr)

define ptr @worker(ptr %argument) {
  ret ptr null
}

define void @before(ptr %task, ptr %handle) {
  store i32 1, ptr %task
  %started = call i32 @pthread_create(ptr %handle, ptr null, ptr @worker, ptr %task)
  ret void
}

define void @looping(ptr %task, ptr %handle, i32 %rounds) {
entry:
  br label %round
round:
  %count = phi i32 [ 0, %entry ], [ %next, %round ]
  store i32 %count, ptr %task
  %started = call i32 @pthread_create(ptr %handle, ptr null, ptr @worker, ptr %task)
  %next = add i32 %count, 1
  %again = icmp slt i32 %next, %rounds
  br i1 %again, label %round, label %done
done:
  ret void
}

declare i32 @setjmp(ptr) #0

define void @jumping(ptr %task, ptr %handle, ptr %env) {
  %again = call i32 @setjmp(ptr %env)
  store i32 1, ptr %task
  %started = call i32 @pthread_create(ptr %handle, ptr null, ptr @worker, ptr %task)
  ret void
}

attributes #0 = { returns_twice }
)";
        llvm::LLVMContext context;
        ctrace::concurrency::CompileError error;
        const std::unique_ptr<llvm::Module> module =
            ctrace::concurrency::internal::LLVMIRLoader().parseLL(kModule, context, error);
        if (!assertTrue(module != nullptr, "the module of two writes parses: " + error.message))
            return false;

        const auto writtenOnlyBefore = [&](llvm::StringRef name) -> std::optional<bool>
        {
            llvm::Function* function = module->getFunction(name);
            if (function == nullptr)
                return std::nullopt;
            const llvm::StoreInst* write = nullptr;
            const llvm::CallBase* creation = nullptr;
            for (const llvm::Instruction& instruction : llvm::instructions(*function))
            {
                if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction))
                    write = store;
                else if (const auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction))
                    creation = call;
            }
            if (write == nullptr || creation == nullptr)
                return std::nullopt;
            const llvm::DominatorTree dominators(*function);
            const llvm::LoopInfo loops(dominators);
            return analysis::runsOnlyBeforeCreation(*write, *creation, dominators, loops);
        };

        bool ok = assertTrue(writtenOnlyBefore("before") == std::optional<bool>(true),
                             "a write no path from the creation leads back to runs only before it");
        ok = assertTrue(writtenOnlyBefore("looping") == std::optional<bool>(false),
                        "a write a loop brings back after the creation, though written above it, "
                        "runs after it too") &&
             ok;
        ok = assertTrue(writtenOnlyBefore("jumping") == std::optional<bool>(false),
                        "a write a call returning twice may bring back after the creation runs "
                        "after it too") &&
             ok;
        return ok;
    }

    /// What a function is summarised as joining (#195): a handle at a constant offset into the
    /// object a parameter points to is an entry of its own, offsets compose through the helpers a
    /// function calls, and a recursion stepping its parameter's offset stays bounded.
    bool testJoinSummariesKeepTheirOffsets()
    {
        llvm::LLVMContext context;
        CompileRequest request;
        request.inputFile = fixturePath("tests/fixtures/joined_offsets.cpp").string();
        request.extraCompileArgs = {"-std=c++20"};
        request.format = IRFormat::BC;
        CompileResult compiled = InMemoryIRCompiler().compile(request, context);
        if (!assertTrue(compiled.module != nullptr, "the joined offsets fixture compiles"))
            return false;

        const ctrace::concurrency::internal::analysis::JoiningHelpers helpers =
            ctrace::concurrency::internal::analysis::collectJoiningHelpers(
                *compiled.module,
                ctrace::concurrency::internal::analysis::ConcurrencySymbolClassifier{});
        const auto offsetsOf = [&](llvm::StringRef name)
        {
            std::vector<std::int64_t> offsets;
            const llvm::Function* function = compiled.module->getFunction(name);
            if (const auto found = helpers.find(function); found != helpers.end())
                for (const auto& parameter : found->second)
                    if (parameter.index == 0 && parameter.ended)
                        offsets.push_back(parameter.offset);
            std::sort(offsets.begin(), offsets.end());
            return offsets;
        };

        bool ok = true;
        ok = assertTrue(offsetsOf("joinBoth") == std::vector<std::int64_t>{0, 8},
                        "a function joining two members is summarised at both offsets") &&
             ok;
        ok = assertTrue(offsetsOf("joinSecond") == std::vector<std::int64_t>{8},
                        "a function joining the second member is summarised at its offset alone") &&
             ok;
        ok =
            assertTrue(offsetsOf("joinSecondThroughHelper") == std::vector<std::int64_t>{8},
                       "a helper's offset carries over to the function handing it its parameter") &&
            ok;
        ok = assertTrue(offsetsOf("joinSecondOfInner") == std::vector<std::int64_t>{16},
                        "a member's offset composes with the offset the helper joins it at") &&
             ok;
        const std::vector<std::int64_t> stepped = offsetsOf("joinFrom");
        ok = assertTrue(
                 stepped.size() > 1 && stepped.size() <= 8,
                 "a recursion stepping its parameter's offset is summarised within a bound") &&
             ok;
        return ok;
    }

    bool testClassDataRaceReportsGlobalCounter()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/data-race/cpp_data_race_class.cpp",
                           AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        return assertTrue(!report->diagnostics.empty(),
                          "cpp_data_race_class should report a race") &&
               assertTrue(hasDiagnosticForSymbol(*report, "global_counter"),
                          "cpp_data_race_class should report global_counter") &&
               assertTrue(report->diagnostics.front().location.function == "increment",
                          "cpp_data_race_class should point to increment") &&
               assertTrue(report->diagnostics.front().location.line == 13,
                          "cpp_data_race_class should report line 13");
    }

    bool testSharedObjectByRefReportsGlobalCounter()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/data-race/cpp_shared_object_by_ref.cpp",
                           AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        return assertTrue(!report->diagnostics.empty(),
                          "cpp_shared_object_by_ref should report a race") &&
               assertTrue(hasDiagnosticForSymbol(*report, "global_counter"),
                          "cpp_shared_object_by_ref should report global_counter");
    }

    bool testMutexProtectedFixtureHasNoDiagnostics()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/data-race/data_race_mutex_protected.c",
                           AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "mutex-protected fixture should not report a race") &&
               assertTrue(report->diagnosticsSummary.error == 0,
                          "mutex-protected fixture should not count error diagnostics");
    }

    bool testTwoGlobalFixtureOnlyReportsRacySymbol()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/data-race/data_race_split_symbols.c",
                           AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        return assertTrue(!report->diagnostics.empty(),
                          "split-symbol fixture should report at least one race") &&
               assertTrue(hasDiagnosticForSymbol(*report, "racy_counter"),
                          "split-symbol fixture should report racy_counter") &&
               assertTrue(!hasDiagnosticForSymbol(*report, "safe_counter"),
                          "split-symbol fixture should not report safe_counter");
    }

    bool testThreadLocalClassHasNoDiagnostics()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/data-race/cpp_thread_local_class.cpp",
                           AnalysisOptions{.enabledRules = {RuleId::MissingJoin}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "thread-local class fixture should not report missing join") &&
               assertTrue(report->diagnosticsSummary.error == 0,
                          "thread-local class fixture should not count error diagnostics") &&
               assertTrue(report->diagnosticsSummary.warning == 0,
                          "thread-local class fixture should not count warning diagnostics");
    }

    bool testMoveSemanticsRaceUsesUserLocations()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/data-race/cpp_move_semantics_race.cpp",
                           AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        bool allSharedResource = true;
        bool allPrimaryLocationsInFixture = true;
        bool hasLoweredRelatedLocation = false;

        for (const auto& diagnostic : report->diagnostics)
        {
            const std::optional<std::string> symbol = symbolOf(diagnostic);
            if (!symbol.has_value() || *symbol != "shared_resource")
                allSharedResource = false;

            if (!locationReferencesFixture(diagnostic.location, "cpp_move_semantics_race.cpp"))
                allPrimaryLocationsInFixture = false;

            for (const auto& related : diagnostic.relatedLocations)
            {
                if (related.label.starts_with("Lowered ") &&
                    !locationReferencesFixture(related.location, "cpp_move_semantics_race.cpp"))
                {
                    hasLoweredRelatedLocation = true;
                }
            }
        }

        return assertTrue(!report->diagnostics.empty(),
                          "cpp_move_semantics_race should report races") &&
               assertTrue(allSharedResource,
                          "cpp_move_semantics_race should only report shared_resource") &&
               assertTrue(!hasDiagnosticForSymbol(*report, "_ZNSt3__14coutE"),
                          "cpp_move_semantics_race should not report std::cout") &&
               assertTrue(allPrimaryLocationsInFixture,
                          "cpp_move_semantics_race should use fixture locations as primaries") &&
               assertTrue(hasLoweredRelatedLocation,
                          "cpp_move_semantics_race should preserve lowered related locations");
    }

    bool testCallsiteLockProtectedHelperHasNoRace()
    {
        const std::optional<DiagnosticReport> report = analyzeFixture(
            "tests/fixtures/concurrency/data-race/data_race_callsite_lock_protected.c",
            AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "callsite-protected helper fixture should not report a race") &&
               assertTrue(report->diagnosticsSummary.error == 0,
                          "callsite-protected helper fixture should not count error diagnostics");
    }

    bool testAliasGlobalPointerReportsLowConfidenceRace()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/data-race/"
                           "data_race_alias_global_pointer_reports_low_confidence.c",
                           AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        const Diagnostic* diagnostic = findFirstDiagnosticForRule(*report, RuleId::DataRaceGlobal);
        return assertTrue(diagnostic != nullptr,
                          "alias global pointer fixture should report a race") &&
               assertTrue(hasDiagnosticForSymbol(*report, "shared_counter"),
                          "alias global pointer fixture should resolve shared_counter") &&
               assertTrue(diagnostic->confidence == ConfidenceLevel::Low,
                          "may-alias race should produce low confidence") &&
               assertTrue(stringPropertyOf(*diagnostic, "firstAliasProvenance") == "may_alias",
                          "first aliased access should expose may_alias provenance") &&
               assertTrue(stringPropertyOf(*diagnostic, "secondAliasProvenance") == "may_alias",
                          "second aliased access should expose may_alias provenance") &&
               assertTrue(
                   stringVectorPropertyContains(*diagnostic, "variableAliasing", "may_alias"),
                   "may-alias race should expose may_alias variable aliasing");
    }

    bool testAliasAmbiguousPointerHasNoFalsePositive()
    {
        const std::optional<DiagnosticReport> report = analyzeFixture(
            "tests/fixtures/concurrency/data-race/data_race_alias_ambiguous_pointer_no_fp.c",
            AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "ambiguous alias fixture should not report an arbitrary race") &&
               assertTrue(report->diagnosticsSummary.error == 0,
                          "ambiguous alias fixture should not count error diagnostics");
    }

    bool testUnprotectedCallsiteHelperReportsRace()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/data-race/"
                           "data_race_callsite_unprotected_helper_reports_race.c",
                           AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        return assertTrue(!report->diagnostics.empty(),
                          "unprotected callsite helper fixture should report a race") &&
               assertTrue(hasDiagnosticForSymbol(*report, "shared_counter"),
                          "unprotected callsite helper fixture should report shared_counter");
    }

    bool testPartialCallsiteLockReportsRace()
    {
        const std::optional<DiagnosticReport> report = analyzeFixture(
            "tests/fixtures/concurrency/data-race/data_race_partial_callsite_lock_reports_race.c",
            AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        return assertTrue(!report->diagnostics.empty(),
                          "partial callsite lock fixture should report a race") &&
               assertTrue(hasDiagnosticForSymbol(*report, "shared_counter"),
                          "partial callsite lock fixture should report shared_counter");
    }

    bool testNestedCallsiteLockProtectedHelperHasNoRace()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/data-race/"
                           "data_race_nested_callsite_lock_protected_no_race.c",
                           AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "nested callsite-protected fixture should not report a race") &&
               assertTrue(report->diagnosticsSummary.error == 0,
                          "nested callsite-protected fixture should not count error diagnostics");
    }

    bool testPThreadJoinAllHasNoMissingJoin()
    {
        const std::optional<DiagnosticReport> report = analyzeFixture(
            "tests/fixtures/concurrency/missing-join/pthread_join_all_no_missing_join.c",
            AnalysisOptions{.enabledRules = {RuleId::MissingJoin}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "pthread_join_all should not report missing join") &&
               assertTrue(report->diagnosticsSummary.warning == 0,
                          "pthread_join_all should not count warning diagnostics");
    }

    bool testPThreadDetachAllHasNoMissingJoin()
    {
        const std::optional<DiagnosticReport> report = analyzeFixture(
            "tests/fixtures/concurrency/missing-join/pthread_detach_all_no_missing_join.c",
            AnalysisOptions{.enabledRules = {RuleId::MissingJoin}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "pthread_detach_all should not report missing join") &&
               assertTrue(report->diagnosticsSummary.warning == 0,
                          "pthread_detach_all should not count warning diagnostics");
    }

    bool testPThreadHandlePointerJoinHasNoMissingJoin()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/missing-join/"
                           "pthread_create_join_through_handle_pointer_no_missing_join.c",
                           AnalysisOptions{.enabledRules = {RuleId::MissingJoin}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "pthread handle pointer fixture should not report missing join") &&
               assertTrue(report->diagnosticsSummary.warning == 0,
                          "pthread handle pointer fixture should not count warning diagnostics");
    }

    bool testStdThreadJoinHasNoMissingJoin()
    {
        const std::optional<DiagnosticReport> report = analyzeFixture(
            "tests/fixtures/concurrency/missing-join/cpp_std_thread_join_no_missing_join.cpp",
            AnalysisOptions{.enabledRules = {RuleId::MissingJoin}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "joined std::thread fixture should not report missing join") &&
               assertTrue(report->diagnosticsSummary.warning == 0,
                          "joined std::thread fixture should not count warning diagnostics");
    }

    bool testStdThreadMoveJoinHasNoMissingJoin()
    {
        const std::optional<DiagnosticReport> report = analyzeFixture(
            "tests/fixtures/concurrency/missing-join/cpp_std_thread_move_join_no_missing_join.cpp",
            AnalysisOptions{.enabledRules = {RuleId::MissingJoin}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "moved-and-joined std::thread fixture should not report missing join") &&
               assertTrue(
                   report->diagnosticsSummary.warning == 0,
                   "moved-and-joined std::thread fixture should not count warning diagnostics");
    }

    bool testMissingJoinBasicReportsOutstandingPThread()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/missing-join/missing_join_basic.c",
                           AnalysisOptions{.enabledRules = {RuleId::MissingJoin}});
        if (!report.has_value())
            return false;

        const Diagnostic* diagnostic = findFirstDiagnosticForRule(*report, RuleId::MissingJoin);
        return assertTrue(diagnostic != nullptr,
                          "missing_join_basic should report a missing pthread join") &&
               assertTrue(countDiagnosticsForRule(*report, RuleId::MissingJoin) == 1,
                          "missing_join_basic should emit a single missing-join diagnostic") &&
               assertTrue(diagnostic->location.function == "main",
                          "missing_join_basic should point to main") &&
               assertTrue(stringPropertyOf(*diagnostic, "handleKind") == "pthread",
                          "missing_join_basic should classify the handle as pthread") &&
               assertTrue(intPropertyOf(*diagnostic, "outstandingCount") == 1,
                          "missing_join_basic should report one outstanding thread");
    }

    bool testMissingJoinDetachMixReportsOnlyOutstandingThread()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/missing-join/missing_join_detach_mix.c",
                           AnalysisOptions{.enabledRules = {RuleId::MissingJoin}});
        if (!report.has_value())
            return false;

        const Diagnostic* diagnostic = findFirstDiagnosticForRule(*report, RuleId::MissingJoin);
        return assertTrue(diagnostic != nullptr,
                          "missing_join_detach_mix should report one outstanding thread") &&
               assertTrue(countDiagnosticsForRule(*report, RuleId::MissingJoin) == 1,
                          "missing_join_detach_mix should emit one missing-join diagnostic") &&
               assertTrue(intPropertyOf(*diagnostic, "createCount") == 1,
                          "missing_join_detach_mix should report one unresolved thread creation") &&
               assertTrue(
                   intPropertyOf(*diagnostic, "detachCount") == 0,
                   "missing_join_detach_mix diagnostic should track only the unresolved handle") &&
               assertTrue(intPropertyOf(*diagnostic, "outstandingCount") == 1,
                          "missing_join_detach_mix should report one outstanding handle");
    }

    bool testPThreadJoinMixReportsOnlyUnresolvedHandle()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/missing-join/"
                           "pthread_join_mix_reports_only_unresolved_handle.c",
                           AnalysisOptions{.enabledRules = {RuleId::MissingJoin}});
        if (!report.has_value())
            return false;

        const Diagnostic* diagnostic = findFirstDiagnosticForRule(*report, RuleId::MissingJoin);
        return assertTrue(diagnostic != nullptr,
                          "pthread join mix should report one unresolved handle") &&
               assertTrue(countDiagnosticsForRule(*report, RuleId::MissingJoin) == 1,
                          "pthread join mix should emit one missing-join diagnostic") &&
               assertTrue(stringPropertyOf(*diagnostic, "handleKind") == "pthread",
                          "pthread join mix should classify the handle as pthread") &&
               assertTrue(intPropertyOf(*diagnostic, "outstandingCount") == 1,
                          "pthread join mix should report one outstanding handle");
    }

    bool testStdThreadMissingJoinReportsJoinableHandle()
    {
        const std::optional<DiagnosticReport> report = analyzeFixture(
            "tests/fixtures/concurrency/missing-join/cpp_std_thread_missing_join.cpp",
            AnalysisOptions{.enabledRules = {RuleId::MissingJoin}});
        if (!report.has_value())
            return false;

        const Diagnostic* diagnostic = findFirstDiagnosticForRule(*report, RuleId::MissingJoin);
        return assertTrue(diagnostic != nullptr,
                          "cpp_std_thread_missing_join should report a std::thread leak") &&
               assertTrue(countDiagnosticsForRule(*report, RuleId::MissingJoin) == 1,
                          "cpp_std_thread_missing_join should emit one missing-join diagnostic") &&
               assertTrue(
                   stringPropertyOf(*diagnostic, "handleKind") == "std::thread",
                   "cpp_std_thread_missing_join should classify the handle as std::thread") &&
               assertTrue(intPropertyOf(*diagnostic, "outstandingCount") == 1,
                          "cpp_std_thread_missing_join should report one outstanding handle");
    }

    bool testDetachedStdThreadFixtureHasNoMissingJoin()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/missing-join/cpp_missing_join.cpp",
                           AnalysisOptions{.enabledRules = {RuleId::MissingJoin}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "cpp_missing_join should not report missing join after detach") &&
               assertTrue(report->diagnosticsSummary.warning == 0,
                          "cpp_missing_join should not count warning diagnostics");
    }

    bool testDeadlockBasicReportsLockOrderCycle()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/deadlock/deadlock_basic.c",
                           AnalysisOptions{.enabledRules = {RuleId::DeadlockLockOrder}});
        if (!report.has_value())
            return false;

        const Diagnostic* diagnostic =
            findFirstDiagnosticForRule(*report, RuleId::DeadlockLockOrder);
        const std::optional<std::string> firstLock =
            diagnostic == nullptr ? std::nullopt : stringPropertyOf(*diagnostic, "firstLock");
        const std::optional<std::string> secondLock =
            diagnostic == nullptr ? std::nullopt : stringPropertyOf(*diagnostic, "secondLock");

        return assertTrue(diagnostic != nullptr,
                          "deadlock_basic should report a lock-order inversion") &&
               assertTrue(firstLock.has_value() && secondLock.has_value() &&
                              *firstLock != *secondLock,
                          "deadlock_basic should report two distinct locks") &&
               assertTrue(!diagnostic->relatedLocations.empty(),
                          "deadlock_basic should provide a conflicting lock-order location");
    }

    bool testRecursiveDeadlockReportsReacquiredLock()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/deadlock/recursive_deadlock.c",
                           AnalysisOptions{.enabledRules = {RuleId::DeadlockLockOrder}});
        if (!report.has_value())
            return false;

        const Diagnostic* diagnostic =
            findFirstDiagnosticForRule(*report, RuleId::DeadlockLockOrder);
        return assertTrue(diagnostic != nullptr,
                          "recursive_deadlock should report a self-deadlock") &&
               assertTrue(diagnostic->location.function == "helper_function",
                          "recursive_deadlock should point to helper_function") &&
               assertTrue(stringPropertyOf(*diagnostic, "firstLock") ==
                              stringPropertyOf(*diagnostic, "secondLock"),
                          "recursive_deadlock should report reacquiring the same lock");
    }

    bool testHelperOrderReportedWhereTaken()
    {
        const std::optional<DiagnosticReport> report = analyzeFixture(
            "tests/fixtures/concurrency/deadlock/deadlock_helper_order_kept_where_taken.c",
            AnalysisOptions{.enabledRules = {RuleId::DeadlockLockOrder}});
        if (!report.has_value())
            return false;

        const Diagnostic* diagnostic =
            findFirstDiagnosticForRule(*report, RuleId::DeadlockLockOrder);
        bool pointsToHelper = diagnostic != nullptr && diagnostic->location.function == "forward";
        if (diagnostic != nullptr)
        {
            for (const ctrace::concurrency::RelatedLocation& related : diagnostic->relatedLocations)
                pointsToHelper = pointsToHelper || related.location.function == "forward";
        }
        return assertTrue(pointsToHelper,
                          "an order its calls add no lock to should point to forward, where it is "
                          "taken (#136)");
    }

    /// The places a deadlock joins, as `function:line`, in order.
    std::vector<std::string> sortedPlaces(const Diagnostic& diagnostic)
    {
        std::vector<std::string> places = {diagnostic.location.function + ":" +
                                           std::to_string(diagnostic.location.line)};
        for (const ctrace::concurrency::RelatedLocation& related : diagnostic.relatedLocations)
            places.push_back(related.location.function + ":" +
                             std::to_string(related.location.line));
        std::sort(places.begin(), places.end());
        return places;
    }

    /// A thread on a handed entry, kept for lack of proof on the object its helper reads its own
    /// out of, takes its object's lock around first then second, and main takes the lock of the
    /// object passed around the opposite order. The lock named after the kept object is no gate:
    /// the inversion of first and second stays reported between writer and main, which a count
    /// alone would not tell from another cycle. Where the store is proven, the thread's lock is
    /// main's, and still gates the inversion (#242).
    bool testKeptObjectLockIsNoGate()
    {
        const AnalysisOptions deadlocks{.enabledRules = {RuleId::DeadlockLockOrder}};
        const std::optional<DiagnosticReport> kept = analyzeFixture(
            "tests/fixtures/concurrency/deadlock/deadlock_gate_of_object_read_from_handed_object.c",
            deadlocks);
        const std::optional<DiagnosticReport> proven =
            analyzeFixture("tests/fixtures/concurrency/deadlock/"
                           "deadlock_gate_of_proven_object_read_from_handed_object_no_diagnostic.c",
                           deadlocks);
        if (!kept.has_value() || !proven.has_value())
            return false;

        const Diagnostic* diagnostic = findFirstDiagnosticForRule(*kept, RuleId::DeadlockLockOrder);
        const std::vector<std::string> inversion = {"main:47", "writer:27"};
        return assertTrue(kept->diagnostics.size() == 1 && diagnostic != nullptr,
                          "a gate named after a kept object should hide no deadlock") &&
               assertTrue(stringPropertyOf(*diagnostic, "firstLock") == "first" &&
                              stringPropertyOf(*diagnostic, "secondLock") == "second",
                          "the deadlock should invert first and second") &&
               assertTrue(sortedPlaces(*diagnostic) == inversion,
                          "the deadlock should join writer and main") &&
               assertTrue(proven->diagnostics.empty(),
                          "the lock of the object a thread is proven to hold should gate");
    }

    /// A direct call runs an entry its spawns bind to an object on what the call passes: the call
    /// takes the entry's orders, and those of the entry's calls, on that object's locks, under the
    /// locks it holds and beside the threads running at the call. The thread takes its own orders
    /// on its object. A kept object names the locks its thread holds at its calls, and gates none
    /// of the orders taken there. Every order the entry takes reaches the call, however many, and
    /// so does every order a plain helper takes, and every order a recursion brings on the locks
    /// they name: only what a recursion brings on a lock of its own is bounded. Each deadlock is
    /// pinned by its locks and places, which a count alone would not tell from another cycle
    /// (#235, #242).
    bool testEachRunOfABoundEntryTakesItsOwnOrders()
    {
        struct Cycle
        {
            std::string fixture;
            std::string firstLock;
            std::string secondLock;
            std::vector<std::string> places;
        };
        const std::vector<Cycle> cycles = {
            {"deadlock_entry_called_directly_on_other_object.c",
             "gate",
             "other",
             {"main:51", "reverser:34"}},
            {"deadlock_handed_entry_called_directly_on_other_object.c",
             "gate",
             "other",
             {"main:52", "reverser:35"}},
            {"deadlock_handed_entry_called_directly_orders_in_helper.c",
             "gate",
             "other",
             {"main:57", "reverser:40"}},
            {"deadlock_handed_entry_called_directly_under_its_argument_lock.c",
             "first",
             "second",
             {"main:58", "reverser:41"}},
            {"deadlock_handed_entry_called_directly_keeps_thread_order.c",
             "gate",
             "task",
             {"reverser:36", "writer:26"}},
            {"deadlock_nested_order_through_kept_object.c",
             "gate",
             "task",
             {"main:50", "writer:34"}},
            {"deadlock_gate_of_kept_object_at_nested_call.c",
             "first",
             "second",
             {"main:53", "writer:36"}},
            {"deadlock_handed_entry_called_after_its_thread_takes_eleven_locks.c",
             "gate",
             "task",
             {"main:73", "reverse:60"}},
            {"deadlock_handed_entry_called_through_helper_takes_eleven_locks.c",
             "gate",
             "task",
             {"main:79", "reverse:61"}},
            {"deadlock_helper_takes_eleven_parameter_locks_before_gate.c",
             "gate",
             "task",
             {"main:69", "reverse:59"}},
            {"deadlock_handed_entry_recursion_under_recursive_lock_takes_first_lock_last.c",
             "outer",
             "task",
             {"main:85", "reverse:68"}},
        };

        bool ok = true;
        for (const Cycle& cycle : cycles)
        {
            const std::string path = "tests/fixtures/concurrency/deadlock/" + cycle.fixture;
            const std::optional<DiagnosticReport> report =
                analyzeFixture(path, AnalysisOptions{.enabledRules = {RuleId::DeadlockLockOrder}});
            if (!report.has_value())
            {
                ok = false;
                continue;
            }

            const Diagnostic* diagnostic =
                findFirstDiagnosticForRule(*report, RuleId::DeadlockLockOrder);
            ok = assertTrue(report->diagnostics.size() == 1 && diagnostic != nullptr,
                            cycle.fixture + " should report one deadlock") &&
                 assertTrue(stringPropertyOf(*diagnostic, "firstLock") == cycle.firstLock &&
                                stringPropertyOf(*diagnostic, "secondLock") == cycle.secondLock,
                            cycle.fixture + " should invert " + cycle.firstLock + " and " +
                                cycle.secondLock) &&
                 assertTrue(sortedPlaces(*diagnostic) == cycle.places,
                            cycle.fixture + " should join " + cycle.places.front() + " and " +
                                cycle.places.back()) &&
                 ok;
        }
        return ok;
    }

    /// A spawn binds an entry handed to its helper to the object the call hands only where
    /// nothing else in the unit may run the entry. A call through a copy of its address, a helper
    /// calling it, a table or a global holding it, code the unit does not define, a copy no call
    /// settles, a spawn on an object no call names, helpers handing it down past those followed,
    /// whichever shorter way down reaches the same helpers first, an object passed down past the
    /// callers followed, or a recursion handing the entry back with another object, with one no
    /// proof settles, or as it found it for one spawn only, run it on another object, under
    /// another lock: the entry is then bound to none, and its races with reader and with its other
    /// run, and its inversion under another lock, stay reported. A copy carrying the entry to its spawn, a comparison, as many helpers
    /// or callers as are followed along every way down, and a recursion passing the object back
    /// down leave it bound. Each race is pinned by its places, and the deadlock by its locks and
    /// places (#235).
    bool testHandedEntryRunElsewhereIsBoundToNothing()
    {
        struct ExpectedPlaces
        {
            std::string_view fixture;
            std::vector<std::string> places;
        };
        const std::vector<ExpectedPlaces> expectations = {
            {"data_race_handed_entry_also_run_through_local_pointer_race.c",
             {"reader:34 ~ writer:25"}},
            {"data_race_handed_entry_also_run_by_helper_parameter_race.c",
             {"reader:34 ~ writer:25"}},
            {"data_race_handed_entry_also_run_by_spawning_helper_race.c",
             {"reader:33 ~ writer:24"}},
            {"data_race_handed_entry_also_run_through_table_race.c", {"reader:34 ~ writer:25"}},
            {"data_race_handed_entry_also_started_on_unnamed_object_race.c",
             {"reader:34 ~ writer:25", "writer:25 ~ writer:25"}},
            {"data_race_handed_entry_also_started_through_five_helpers_race.c",
             {"reader:34 ~ writer:25", "writer:25 ~ writer:25"}},
            {"data_race_handed_entry_also_started_through_five_helpers_after_two_race.c",
             {"reader:34 ~ writer:25", "writer:25 ~ writer:25"}},
            {"data_race_handed_entry_also_started_through_five_helpers_before_two_race.c",
             {"reader:34 ~ writer:25", "writer:25 ~ writer:25"}},
            {"data_race_handed_entry_started_by_recursion_swapping_objects_race.c",
             {"reader:35 ~ writer:26"}},
            {"data_race_handed_entry_started_by_recursion_rereading_object_race.c",
             {"reader:35 ~ writer:26"}},
            {"data_race_handed_entry_started_by_recursion_changing_one_object_race.c",
             {"reader:36 ~ writer:27"}},
            {"data_race_handed_entry_also_started_on_object_from_five_frames_up_race.c",
             {"reader:34 ~ writer:25", "writer:25 ~ writer:25"}},
            {"data_race_handed_entry_also_run_through_global_pointer_race.c",
             {"reader:34 ~ writer:25"}},
            {"data_race_handed_entry_also_handed_to_undefined_code_race.c",
             {"reader:34 ~ writer:25"}},
            {"data_race_handed_entry_also_started_through_ambiguous_copy_race.c",
             {"reader:34 ~ writer:25"}},
            {"data_race_handed_entry_also_started_on_unnamed_object_a_helper_down_race.c",
             {"reader:34 ~ writer:25", "writer:25 ~ writer:25"}},
            {"data_race_handed_entry_handed_through_local_copy_no_fp.c", {}},
            {"data_race_handed_entry_also_compared_no_fp.c", {}},
            {"data_race_handed_entry_handed_through_four_helpers_no_fp.c", {}},
            {"data_race_handed_entry_handed_through_two_and_four_helpers_no_fp.c", {}},
            {"data_race_handed_entry_started_on_object_from_four_frames_up_no_fp.c", {}},
            {"data_race_handed_entry_started_on_object_passed_back_down_no_fp.c", {}},
        };
        bool passed = true;
        for (const ExpectedPlaces& expected : expectations)
        {
            const std::optional<std::vector<std::string>> places = racingPlacesIn(expected.fixture);
            passed = assertTrue(places.has_value() && *places == expected.places,
                                std::string(expected.fixture) +
                                    " should race exactly at its expected places") &&
                     passed;
        }

        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/deadlock/"
                           "deadlock_handed_entry_also_run_through_local_pointer_under_its_lock.c",
                           AnalysisOptions{.enabledRules = {RuleId::DeadlockLockOrder}});
        if (!report.has_value())
            return false;

        const Diagnostic* diagnostic =
            findFirstDiagnosticForRule(*report, RuleId::DeadlockLockOrder);
        const std::vector<std::string> inversion = {"reverser:39", "writer:27"};
        return assertTrue(report->diagnostics.size() == 1 && diagnostic != nullptr,
                          "a run through a copy of the entry's address should keep its deadlock") &&
               assertTrue(stringPropertyOf(*diagnostic, "firstLock") == "first" &&
                              stringPropertyOf(*diagnostic, "secondLock") == "second",
                          "the deadlock should invert first and second") &&
               assertTrue(sortedPlaces(*diagnostic) == inversion,
                          "the deadlock should join writer and reverser") &&
               passed;
    }

    /// A function is in several units only when two units show it, declared or defined: the
    /// same unit added again, as a reanalysis of it would be, is still one unit (#235).
    bool testProgramIndexCountsEachUnitOnce()
    {
        ctrace::concurrency::internal::analysis::TUFacts facts;
        facts.program.functionSymbolsById.emplace("writer", "writer");
        ctrace::concurrency::internal::analysis::ProgramSymbolIndex index;
        index.addUnit(0, facts);
        index.addUnit(0, facts);
        const bool oneUnit = !index.appearsInSeveralUnits("writer");
        index.addUnit(1, facts);
        return assertTrue(oneUnit, "a unit added twice should show writer in one unit") &&
               assertTrue(index.appearsInSeveralUnits("writer"),
                          "two units showing writer should show it in several") &&
               assertTrue(!index.appearsInSeveralUnits("reader"),
                          "a function no unit shows should be in no unit");
    }

    bool testConsistentLockOrderHasNoDeadlock()
    {
        const std::optional<DiagnosticReport> report = analyzeFixture(
            "tests/fixtures/concurrency/deadlock/deadlock_consistent_order_no_diagnostic.c",
            AnalysisOptions{.enabledRules = {RuleId::DeadlockLockOrder}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "consistent lock order should not report deadlock") &&
               assertTrue(report->diagnosticsSummary.error == 0,
                          "consistent lock order should not count error diagnostics");
    }

    bool testOppositeLockOrderOutsideThreadsHasNoDeadlock()
    {
        const std::optional<DiagnosticReport> report =
            analyzeFixture("tests/fixtures/concurrency/deadlock/"
                           "deadlock_opposite_order_not_concurrent_no_diagnostic.c",
                           AnalysisOptions{.enabledRules = {RuleId::DeadlockLockOrder}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "non-concurrent opposite lock order should not report deadlock") &&
               assertTrue(report->diagnosticsSummary.error == 0,
                          "non-concurrent opposite lock order should not count error diagnostics");
    }

    bool testIndependentLocksHaveNoDeadlock()
    {
        const std::optional<DiagnosticReport> report = analyzeFixture(
            "tests/fixtures/concurrency/deadlock/deadlock_independent_locks_no_diagnostic.c",
            AnalysisOptions{.enabledRules = {RuleId::DeadlockLockOrder}});
        if (!report.has_value())
            return false;

        return assertTrue(report->diagnostics.empty(),
                          "independent lock pairs should not report deadlock") &&
               assertTrue(report->diagnosticsSummary.error == 0,
                          "independent lock pairs should not count error diagnostics");
    }

    /// What two runs report, in order: identical for the same program.
    std::vector<std::string> describeDiagnostics(const DiagnosticReport& report)
    {
        std::vector<std::string> described;
        for (const Diagnostic& diagnostic : report.diagnostics)
        {
            std::string text = diagnostic.message + " @" +
                               std::to_string(diagnostic.location.line) + ":" +
                               std::to_string(diagnostic.location.column);
            for (const RelatedLocation& related : diagnostic.relatedLocations)
                text += " | " + related.label + " @" + std::to_string(related.location.line);
            described.push_back(std::move(text));
        }
        return described;
    }

    bool testLockOrderSearchLimitIsANoticeNotAFinding()
    {
        constexpr std::string_view fixture =
            "tests/fixtures/concurrency/deadlock/deadlock_cycle_search_reaches_exploration_limit.c";
        const AnalysisOptions options{.enabledRules = {RuleId::DeadlockLockOrder}};
        const std::optional<DiagnosticReport> first = analyzeFixture(fixture, options);
        const std::optional<DiagnosticReport> second = analyzeFixture(fixture, options);
        if (!first.has_value() || !second.has_value())
            return false;

        // The walks from two locks stop at the bound; the report says so once.
        const bool oneNotice =
            first->notices.size() == 1 &&
            first->notices.front().id == "cycle-search-limit-reached" &&
            first->notices.front().ruleId == RuleId::DeadlockLockOrder &&
            first->notices.front().message.starts_with("lock-order cycle search incomplete");

        return assertTrue(oneNotice, "a search stopped at its bound should give one notice") &&
               assertTrue(first->diagnostics.size() == 4 && first->diagnosticsSummary.error == 4 &&
                              first->diagnosticsSummary.warning == 0 &&
                              first->diagnosticsSummary.info == 0,
                          "the notice should count as no diagnostic") &&
               assertTrue(describeDiagnostics(*first) == describeDiagnostics(*second) &&
                              first->notices == second->notices,
                          "a search stopped at its bound should report the same twice");
    }

    bool testCompleteLockOrderSearchGivesNoNotice()
    {
        const AnalysisOptions options{.enabledRules = {RuleId::DeadlockLockOrder}};
        const std::optional<DiagnosticReport> cycle = analyzeFixture(
            "tests/fixtures/concurrency/deadlock/deadlock_three_lock_cycle.c", options);
        // Dense orders the search prunes: without either pruning, it would stop at its bound.
        const std::optional<DiagnosticReport> pruned = analyzeFixture(
            "tests/fixtures/concurrency/deadlock/deadlock_cycle_search_finishes_by_pruning.c",
            options);
        if (!cycle.has_value() || !pruned.has_value())
            return false;

        return assertTrue(cycle->diagnostics.size() == 1 && cycle->notices.empty(),
                          "a search that judged every cycle should give no notice") &&
               assertTrue(pruned->diagnostics.size() == 1 && pruned->notices.empty(),
                          "a search its prunings keep within bound should give no notice");
    }

    // -----------------------------------------------------------------------------------
    // Fixture expectation table
    //
    // One row per concurrency fixture, pinning the exact number of diagnostics each rule
    // produces. Counting rather than merely asserting presence catches both regression
    // directions with the same row: a false positive raises a count, a false negative lowers
    // one. Adding a case costs a line, which is what makes broad coverage affordable.
    // -----------------------------------------------------------------------------------

    constexpr std::string_view kCxx20Standard = "-std=c++20";

    /// A false missing join an open issue tracks, by where it is reported.
    struct TrackedMissingJoin
    {
        std::string_view issue;
        std::string_view function;
        unsigned line = 0;
        unsigned column = 0;
    };

    struct FixtureExpectation
    {
        /// Path relative to the project source directory.
        std::string_view path;
        /// Why this fixture exists; printed when the row fails.
        std::string_view intent;
        std::size_t dataRace = 0;
        std::size_t missingJoin = 0;
        std::size_t deadlock = 0;
        std::size_t conditionWait = 0;
        std::size_t forkAfterThread = 0;
        std::size_t unreapedChild = 0;
        std::size_t threadArgumentEscape = 0;
        std::size_t unsafeSignalHandler = 0;
        std::size_t weakPublication = 0;
        std::size_t threadArgumentFreed = 0;
        std::size_t threadLocalEscape = 0;
        /// Symbol the data-race diagnostics must name; empty when not asserted.
        std::string_view racingSymbol;
        bool requiresCxx20 = false;
        /// The fixture is kept to exercise the compiler error path and is never analyzed.
        bool expectCompileFailure = false;
        /// Counts are lower bounds rather than exact values. For fixtures whose diagnostics
        /// depend on how a standard library lowers its own templates: libc++ and libstdc++ expose
        /// a different number of intermediate accesses for the same source, and pinning one of
        /// them would fail the other. Also for fixtures that report, beside the races they pin, a
        /// false one an open issue tracks, which an exact count would pin: a test then names the
        /// pairs that must race and those that must not, so that the extra diagnostic cannot hide
        /// a wrong attribution. What must not regress is that the race is still found at all. And
        /// for a fixture whose race the analysis misses, which an exact count of zero would pin:
        /// the test then names the false race it must not report in its stead.
        bool countsAreMinimums = false;
        /// False missing joins open issues track, each excusing one diagnostic reported where it
        /// says. The missing-join count still covers every other one, and an entry no longer
        /// reported fails the row: the issue may be fixed, and the entry must go.
        std::vector<TrackedMissingJoin> trackedMissingJoins;
    };

    // clang-format off
    const std::vector<FixtureExpectation>& fixtureExpectations()
    {
        static const std::vector<FixtureExpectation> expectations = {
            // --- data race: conflicts that must be reported -------------------------------
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_and_thread_share_object.c",
             .intent = "the thread that hands the object over keeps using it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_object_owns_its_thread_race.cpp",
             .intent = "a constructor that starts a thread leaves it running for its caller",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_object_joins_its_thread_in_destructor_no_fp.cpp",
             .intent = "the destructor's call to the base one reaches the thread member only "
                       "(#99)",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_object_starts_thread_before_initializing_value_race.cpp",
             .intent = "a destructor joining the thread member declared first reaches that member "
                       "only; the initializer after it races (#110)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_object_assigns_its_thread_in_constructor_no_fp.cpp",
             .intent = "a thread assigned in the constructor body races with nothing the owner "
                       "touches (#99)",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_destructor_writes_before_join_race.cpp",
             .intent = "a destructor writing the thread's field before the join still races (#99)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_destructor_helper_reads_before_join_race.cpp",
             .intent = "a destructor reading the thread's field through a helper still races (#99)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_member_joined_while_detached_race.cpp",
             .intent = "joining and detaching one thread member through methods race (#99)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_owner_writes_local_object_race.cpp",
             .intent = "the owner of a local object running a member thread races with it (#103)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_owner_writes_global_object_race.cpp",
             .intent = "the owner of a global object running a member thread races with it (#103)",
             .dataRace = 1, .racingSymbol = "counter", .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_object_joined_in_method_then_read_no_fp.cpp",
             .intent = "a method's join ends the thread the constructor started (#99)",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_object_detached_in_method_then_read_race.cpp",
             .intent = "detaching the thread in a method ends nothing (#99)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_object_joined_on_one_branch_then_read_race.cpp",
             .intent = "a join on one branch leaves the thread running on the other (#99)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_object_joins_other_member_then_read_race.cpp",
             .intent = "joining one thread member leaves the other running (#99)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_object_joined_through_helper_then_read_no_fp.cpp",
             .intent = "a join two calls down still names the constructor's thread (#99)",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_object_join_throws_then_read_race.cpp",
             .intent = "a join that throws has not waited for the thread (#99)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_object_join_caught_in_method_then_read_race.cpp",
             .intent = "a method swallowing its join's exception has not waited for the thread "
                       "(#99)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_object_detached_then_given_another_thread_race.cpp",
             .intent = "a thread moved into the member is the one its join ends, not the "
                       "detached one (#99)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_object_join_caught_in_helper_then_read_race.cpp",
             .intent = "a helper swallowing the joining method's exception has not waited for "
                       "the thread (#99)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_two_objects_one_joined_then_read_race.cpp",
             .intent = "joining one object's thread leaves another object's running (#99)",
             .dataRace = 2, .racingSymbol = "_ZL4hits", .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_two_objects_both_joined_then_read_no_fp.cpp",
             .intent = "each object's join ends its own thread (#99): main's read races with "
                       "neither, but the two threads write hits together (#126)",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_service_started_and_stopped_then_read_no_fp.cpp",
             .intent = "a thread moved into a member is joined through that member (#99)",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_service_read_before_stop_race.cpp",
             .intent = "a read before the joining method still races with the thread (#99)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_thread_safe_global_object_no_fp.cpp",
             .intent = "a method guarding its member with the object's mutex is guarded at every "
                       "call (#103)",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_helper_joins_before_returning_no_fp.cpp",
             .intent = "a helper that waits for its thread hands nothing back",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_shared_object_member_method_race.cpp",
             .intent = "a method called on the object a thread holds reaches the same bytes",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/data_race_shared_heap_object.c",
             .intent = "heap state has no name, but both threads were handed the same pointer",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/data_race_basic.c",
             .intent = "two workers increment the same global",
             .dataRace = 1, .racingSymbol = "shared_counter"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_conditional_lock_wrapper.c",
             .intent = "a helper that locks on one branch only cannot protect its caller",
             .dataRace = 1, .racingSymbol = "shared_total"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_split_symbols.c",
             .intent = "only the unprotected global of the pair races",
             .dataRace = 1, .racingSymbol = "racy_counter"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_mixed_access.c",
             .intent = "writer and reader entries conflict on the shared flag and value",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callsite_unprotected_helper_reports_race.c",
             .intent = "helper reached from an unprotected call site still races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_partial_callsite_lock_reports_race.c",
             .intent = "one unprotected call site among several keeps the race",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_alias_global_pointer_reports_low_confidence.c",
             .intent = "alias-resolved global access is reported with low confidence",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/race_condition_check_then_use.c",
             .intent = "check-then-use on shared state; one join loop joins both spawn ranges "
                       "(#151)",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/cpp_data_race_class.cpp",
             .intent = "member function of a global object races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/cpp_shared_object_by_ref.cpp",
             .intent = "object shared by reference races on its global counter",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/cpp_atomic_vs_non_atomic.cpp",
             .intent = "non-atomic field of a partially atomic struct races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/cpp_move_semantics_race.cpp",
             .intent = "producer and consumer race on the moved-from resource",
             .dataRace = 1,
             .countsAreMinimums = true},

            // --- data race: regressions fixed, must stay silent ---------------------------
            {.path = "tests/fixtures/concurrency/data-race/atomic_wrapper_pure_helper_no_fp.c",
             .intent = "a helper touching no shared memory leaves an atomic wrapper atomic"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_mutex_protected.c",
             .intent = "a common mutex protects both accesses"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_member_mutex_no_fp.c",
             .intent = "the mutex guarding a shared object lives inside it and still counts"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_private_heap_object_no_fp.c",
             .intent = "the same body on two allocations of its own shares nothing"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_lock_wrapper_protected_no_fp.c",
             .intent = "a lock taken through a helper still protects the access"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_callsite_lock_protected.c",
             .intent = "the lock held at the call site protects the helper"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_nested_callsite_lock_protected_no_race.c",
             .intent = "nested call sites all hold the lock"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_alias_ambiguous_pointer_no_fp.c",
             .intent = "an ambiguous alias is dropped rather than guessed"},
            {.path = "tests/fixtures/concurrency/data-race/cpp_thread_local_class.cpp",
             .intent = "each worker owns its instance"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_disjoint_array_elements_no_fp.c",
             .intent = "workers own distinct elements of a global array"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_disjoint_struct_fields_no_fp.c",
             .intent = "workers write distinct fields of a global struct"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_field_through_local_pointer.c",
             .intent = "a field written through a local pointer keeps its offset (#102)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_field_through_local_pointer_sibling_no_fp.c",
             .intent = "a field written through a local pointer is not read as its neighbour (#102)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_field_through_two_local_pointers.c",
             .intent = "offsets taken before each of two local copies add up (#102)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_writes_sibling_field_no_fp.c",
             .intent = "a helper's write to the field it is handed stays at that field's offset (#99)"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_helper_writes_same_field.c",
             .intent = "a helper handed the field the worker writes still races (#99)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_opaque_call_on_sibling_field_no_fp.c",
             .intent = "a call without a body reaches only the field it is handed, not the whole global (#99)"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_opaque_call_on_same_field.c",
             .intent = "a call without a body handed the field the worker writes still races (#99)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_opaque_call_from_array_element.c",
             .intent = "an element pointer handed on reaches later elements of its array (#99)",
             .dataRace = 1, .racingSymbol = "values"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_opaque_call_reaches_earlier_element.c",
             .intent = "an element pointer handed on reaches earlier elements of its array (#99)",
             .dataRace = 1, .racingSymbol = "values"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_clears_member_array_tail.c",
             .intent = "a helper clearing from inside an array member reaches the rest of it (#99)",
             .dataRace = 1, .racingSymbol = "buffer"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_array_element_sibling_field_no_fp.c",
             .intent = "an element pointer reaches its array, not the field next to it (#99)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_opaque_call_from_array_element.c",
             .intent = "a call without a body handed an element pointer reaches its array (#99)",
             .dataRace = 1, .racingSymbol = "values"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_writes_array_element_no_fp.c",
             .intent = "a helper's sized write through an element pointer stays at it (#99)"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_helper_writes_array_element.c",
             .intent = "a helper handed the element the worker writes still races, once (#99)",
             .dataRace = 1, .racingSymbol = "values"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_helper_only_reads_no_fp.c",
             .intent = "a helper that only reads is a read at its call site (#99)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_writes_through_stored_pointer.c",
             .intent = "a helper writing through a pointer the global holds reaches the global "
                       "(#99)",
             .dataRace = 1, .racingSymbol = "list"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_writes_through_chosen_field.c",
             .intent = "a helper writing through a field chosen at run time may write either (#99)",
             .dataRace = 1, .racingSymbol = "pair"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_helper_under_global_lock_no_fp.c",
             .intent = "a helper's guarded update is guarded at its call sites too (#99)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_reads_through_stored_pointer_no_fp.c",
             .intent = "a helper reading through a pointer the global holds only reads it (#99)"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_helper_hands_on_stored_pointer.c",
             .intent = "a helper handing on a pointer the global holds reaches the global (#99)",
             .dataRace = 1, .racingSymbol = "list"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursion_advancing_pointer_under_locks_no_fp.c",
             .intent = "hand-over-hand locking by a recursion advancing its pointer terminates and "
                       "reports nothing (#117)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursion_advancing_pointer_race.c",
             .intent = "a recursion advancing its pointer terminates; its writes race at the first "
                       "element and at any element it reaches (#117)",
             .dataRace = 2, .racingSymbol = "counters"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_mutual_recursion_advancing_pointer_race.c",
             .intent = "a cycle of two functions advancing the pointer terminates and still races "
                       "(#117)",
             .dataRace = 2, .racingSymbol = "counters"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursion_same_pointer_other_field_no_fp.c",
             .intent = "a recursion handing on its pointer unchanged keeps each field apart "
                       "(#117)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_index_parameter_distinct_elements_no_fp.c",
             .intent = "a helper's store at the index each call passes: distinct elements (#159)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_index_parameter_distinct_elements_increment_no_fp.c",
             .intent = "a helper's increment at the index each call passes: distinct elements "
                       "(#159)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_index_parameter_same_element.c",
             .intent = "two calls passing the same index race on that element (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_index_parameter_unknown_at_calls.c",
             .intent = "indices unknown at both calls may name one element (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_index_parameter_known_against_unknown.c",
             .intent = "an unknown index may name the element a known one does (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_index_parameter_two_calls_below_main_no_fp.c",
             .intent = "a constant index passed two calls below main still places the access "
                       "(#159)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_index_parameter_forwarded_no_fp.c",
             .intent = "an index handed on unchanged by another helper still places the access "
                       "(#159)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_index_expression_same_element.c",
             .intent = "an index computed from the parameter is not the parameter (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_two_index_parameters_same_element.c",
             .intent = "two variable indices leave the element unknown (#159)",
             .dataRace = 1, .racingSymbol = "grid"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_index_parameter_negative_through_pointer.c",
             .intent = "a negative index is not read as a large unsigned one (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_pointer_and_index_parameters_no_fp.c",
             .intent = "a helper's access through its pointer at its index: distinct elements "
                       "(#159)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_pointer_and_index_parameters_same_element.c",
             .intent = "the pointer and the index together name one element (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_pointer_and_forwarded_index_no_fp.c",
             .intent = "an index handed on to a helper indexing a pointer still places it (#159)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_index_from_unknown_element.c",
             .intent = "a known index from an unknown element stays unknown (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_index_parameters_forwarded_twice.c",
             .intent = "two indices handed on from two parameters stay apart (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_opaque_call_at_index_parameter_reaches_earlier_element.c",
             .intent = "a call handed an element may reach any element, whatever the index "
                       "(#159, #99)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_memset_from_index_parameter_no_fp.c",
             .intent = "a memset from the element an index picks runs forward only (#159)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_index_too_large_stays_unknown.c",
             .intent = "an index whose offset overflows stays unknown (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_called_with_integers_by_three_contexts.c",
             .intent = "a call handing only integers leaves the callee's other accesses where "
                       "they were (#159)",
             .dataRace = 1, .racingSymbol = "total"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_main_indexes_with_its_argument.c",
             .intent = "an index no call passes stays unknown in the function (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursion_index_parameter_unchanged_no_fp.c",
             .intent = "an index a recursion hands on unchanged terminates and keeps its element "
                       "(#159)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursion_index_parameter_advancing.c",
             .intent = "an index a recursion moves terminates and stays unknown (#159, #117)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursion_index_advancing_from_main_and_thread.c",
             .intent = "two recursions moving their index up race once (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursion_pointer_advancing_from_main_and_thread.c",
             .intent = "two recursions moving their pointer race once (#159, #118)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursion_index_descending_from_main_and_thread.c",
             .intent = "two recursions moving their index down race once (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_mutual_recursion_index_from_main_and_thread.c",
             .intent = "two mutual recursions moving their index race once (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursion_constant_index_from_main_and_thread.c",
             .intent = "a recursive call passing a constant is widened too: one race (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursion_index_through_wrapper.c",
             .intent = "a recursion's widened accesses follow the index through a wrapper (#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_mutual_recursion_index_in_other_position.c",
             .intent = "around a cycle the index is followed from its parameter, not its position "
                       "(#159)",
             .dataRace = 1, .racingSymbol = "slots"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursion_index_from_pointer_caller.c",
             .intent = "a recursion's accesses never wait on a pointer its calls cannot name "
                       "(#159)",
             .dataRace = 1, .racingSymbol = "counts"},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_member_indexes_member_array_no_fp.cpp",
             .intent = "a method's access at its index in its object: distinct elements (#159)",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_member_indexes_member_array_same_element.cpp",
             .intent = "a method's access at the same index in one object races (#159)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_thread_started_on_index_function.cpp",
             .intent = "a thread started on the function passes no index a call shows (#159)",
             .dataRace = 1, .racingSymbol = "_ZL5slots", .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_joined_in_other_function_no_fp.c",
             .intent = "a join in another function ends the thread through the same field (#99)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_detached_in_other_function_race.c",
             .intent = "a detach in another function ends nothing (#99)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_read_after_failed_join_race.c",
             .intent = "on the branch a join failed the thread may still run (#99)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_read_after_successful_join_no_fp.c",
             .intent = "on the branch a join succeeded the thread has finished (#99)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_joined_on_one_branch_in_other_function_race.c",
             .intent = "a function joining on one branch only leaves the thread running (#99)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_join_failure_ignored_in_other_function_race.c",
             .intent = "a function returning past a failed join leaves the thread running (#99)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_stored_join_checked_no_fp.c",
             .intent = "a join result kept in a local and tested proves success past the test "
                       "(#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_stored_join_failed_race.c",
             .intent = "on the branch where a kept join result reports a failure the thread may "
                       "still run (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_stored_join_unread_no_fp.c",
             .intent = "a join result kept in a local never read is ignored, like an unused one "
                       "(#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_stored_join_printed_race.c",
             .intent = "a kept join result read but never tested proves nothing (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_stored_join_reported_no_fp.c",
             .intent = "printing a tested join result does not undo what the test proves (#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_stored_join_overwritten_race.c",
             .intent = "a local written again no longer holds the join result it tests (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_previous_join_status_race.c",
             .intent = "a kept join status tested before the next join is that earlier join's "
                       "(#121)",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_helper_join_status_success_no_fp.c",
             .intent = "a helper returning its join's status is tested like the join (#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_helper_join_status_failure_race.c",
             .intent = "on the branch where a helper's join status reports a failure the thread "
                       "may still run (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_local_helper_join_status_success_no_fp.c",
             .intent = "a helper returning the status of joining the handle it is given ends that "
                       "thread where the status reads as success (#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_nested_helper_join_status_success_no_fp.c",
             .intent = "a function returning a helper's join status is tested like the join "
                       "(#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_helper_join_status_negated_race.c",
             .intent = "a helper transforming its join's status is not tested like the join "
                       "(#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_helper_join_status_logged_no_fp.c",
             .intent = "a helper that also logs its join's status still returns that status "
                       "(#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_helper_join_status_recorded_no_fp.c",
             .intent = "a helper that also records its join's status still returns that status "
                       "(#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_helper_join_status_logged_on_failure_no_fp.c",
             .intent = "a status read back past a branch is still the one the helper kept (#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_helper_join_status_compared_race.c",
             .intent = "a helper returning a comparison of its join's status does not return the "
                       "status (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_helper_join_failure_swallowed_race.c",
             .intent = "a helper overwriting its kept status no longer returns it (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_helper_aborting_on_join_status_no_fp.c",
             .intent = "a function testing a helper's join status before every return joins like "
                       "the join (#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_helper_ignoring_join_status_race.c",
             .intent = "a function going on past a helper's failed join has not joined (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_failed_local_join_race.c",
             .intent = "a join proven to cover every return ends a local handle's thread only where "
                       "it succeeded (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_failed_global_join_race.c",
             .intent = "the failed-join read with a global handle, which no completion proof "
                       "covers (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_successful_local_join_no_fp.c",
             .intent = "past a local handle's successful join the thread has ended (#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_local_join_status_reported_no_fp.c",
             .intent = "a local handle's join status tested, printed and aborted on ends the "
                       "thread past the test (#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_failed_local_join_status_stored_race.c",
             .intent = "a kept join status reporting a failure leaves a local handle's thread "
                       "running (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_read_after_local_helper_join_status_failure_race.c",
             .intent = "a helper reporting a failed join has not ended the thread of the handle it "
                       "was given (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_started_after_failed_local_join_race.c",
             .intent = "a thread started where joining another failed runs beside it (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_started_after_failed_global_join_race.c",
             .intent = "the same with the first handle in a global (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_writer_after_join_loop_aborting_on_failure_no_fp.c",
             .intent = "a join loop that aborts on a failed join ends every thread it joins "
                       "(#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_writer_after_join_loop_ignoring_failure_race.c",
             .intent = "a join loop going on past a failed join joins every handle but ends "
                       "nothing (#121)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_writer_after_join_loop_checking_stored_status_no_fp.c",
             .intent = "a join loop that aborts on a failed kept status ends every thread it joins "
                       "(#121)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_restarted_in_other_function_race.c",
             .intent = "a join before a restart ends the earlier thread, not the restarted one "
                       "(#99)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_stopped_then_restarted_race.c",
             .intent = "a stop before the only start in a function does not end that start's "
                       "thread (#99)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_joined_then_restarted_race.c",
             .intent = "a join before the only start in a function does not end that start's "
                       "thread (#99)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_refilled_by_other_entry_then_stopped_race.c",
             .intent = "a callee's join through a field refilled by another thread ends that one "
                       "(#126)",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_started_twice_joined_once_race.c",
             .intent = "a join ends the thread its field holds, not the one it replaced (#99)",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_handle_first_started_twice_joined_once_race.c",
             .intent = "starting a task writes its handle, not the whole task, when the handle is "
                       "its first field (#110)",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_handle_array_first_started_twice_joined_once_race.c",
             .intent = "a handle in an array that is the task's first field reaches that array, "
                       "not the whole task (#110)",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_handle_first_started_through_local_pointer_race.c",
             .intent = "a local pointer to the handle, the task's first field, still designates "
                       "and names that field (#110)",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_started_again_in_other_function_race.c",
             .intent = "a function starting the task it received again joins only its own "
                       "thread (#99)",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_detached_then_run_again_in_other_function_race.c",
             .intent = "a function joining the thread it started leaves the detached one running "
                       "(#99)",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/data_race_owner_writes_local_object.c",
             .intent = "the owner of a local object handed to a thread still races with it (#103)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_owner_writes_local_object_through_pointer.c",
             .intent = "the owner's write through a local pointer to the object still races (#103)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/data_race_owner_writes_global_object.c",
             .intent = "the owner of a global object handed to a thread still races with it (#103)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_owner_writes_other_field_of_local_object_no_fp.c",
             .intent = "the owner's field of a local object is not the thread's field (#103)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_owner_writes_other_field_of_global_object_no_fp.c",
             .intent = "the owner's field of a global object is not the thread's field (#103)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_owner_writes_local_object_before_spawn_no_fp.c",
             .intent = "the owner's write before the spawn is ordered before the thread (#103)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_owner_writes_local_object_after_join_no_fp.c",
             .intent = "the owner's write after the join is ordered after the thread (#103)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_owner_reassigns_object_pointer_no_fp.c",
             .intent = "repointing the variable the object was read from is not writing it (#103)"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_owner_locks_local_object_no_fp.c",
             .intent = "a local object's mutex has one name on both sides (#103)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_owner_locks_global_object_no_fp.c",
             .intent = "a global object's mutex has one name on both sides (#103)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_locks_local_object_no_fp.c",
             .intent = "a helper's lock on its parameter's mutex is the local object's (#103)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_locks_global_object_no_fp.c",
             .intent = "a helper's lock on its parameter's mutex is the global object's (#103)"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_owner_locks_other_mutex.c",
             .intent = "a mutex of the owner's own does not guard the object's field (#103)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_owner_unlocked_while_thread_locks.c",
             .intent = "one side under the object's mutex does not guard the other (#103)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helpers_lock_different_objects.c",
             .intent = "helpers locking the mutexes of different objects share no lock (#103)",
             .dataRace = 1, .racingSymbol = "total"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_workers_lock_their_own_objects.c",
             .intent = "threads locking the mutex of their own objects share no lock (#103)",
             .dataRace = 1, .racingSymbol = "total"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_sequential_threads_no_fp.c",
             .intent = "a join separates the two spawns"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_read_after_helper_join_no_fp.c",
             .intent = "a helper's join orders the worker's write before main's read (#89)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_exclusive_branch_spawns_no_fp.c",
             .intent = "mutually exclusive branches never run two instances at once"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_rwlock_protected_no_fp.c",
             .intent = "a reader/writer lock protects the value, and is not data itself"},
            {.path = "tests/fixtures/concurrency/data-race/cpp_lock_guard_protected_no_fp.cpp",
             .intent = "std::lock_guard is a recognized acquisition"},
            {.path = "tests/fixtures/concurrency/data-race/cpp_scoped_lock_protected_no_fp.cpp",
             .intent = "std::scoped_lock acquires both mutexes safely"},
            {.path = "tests/fixtures/concurrency/data-race/cpp_atomic_operations_no_fp.cpp",
             .intent = "atomic operations never race with each other"},
            {.path = "tests/fixtures/concurrency/data-race/cpp_condition_variable_no_fp.cpp",
             .intent = "a textbook wait/notify pair is synchronized"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_alias_sole_global_untouched_no_fp.cpp",
             .intent = "an unresolved container element is not the module's only global"},

            // --- data race: regressions fixed, must be reported ---------------------------
            {.path = "tests/fixtures/concurrency/data-race/data_race_main_thread_vs_worker.c",
             .intent = "the initial thread writes between the spawn and the join",
             .dataRace = 1, .racingSymbol = "escaping_counter"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_mixed_atomic_and_plain.c",
             .intent = "an atomic RMW still races against a plain increment",
             .dataRace = 1, .racingSymbol = "mixed_counter"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_distinct_member_mutexes.c",
             .intent = "sibling mutexes are distinct locks, so the field is unprotected",
             .dataRace = 1, .racingSymbol = "state"},
            {.path = "tests/fixtures/concurrency/thread-escape/thread_escape_posix.c",
             .intent = "a helper called from main and from a worker races with itself, on the "
                       "index and on the element it writes (#155)",
             .dataRace = 2, .racingSymbol = "buffer_index"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_write_from_main_and_thread.c",
             .intent = "a helper's single write races between main's call and the thread's (#155)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_write_called_by_main_while_running.c",
             .intent = "an entry's single write races between main's call and its thread (#155)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_write_two_calls_below_main.c",
             .intent = "a helper main reaches two calls down races with the thread's call (#155)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_passes_global_from_main_and_thread.c",
             .intent = "a global a helper hands on races between main's call and the thread's "
                       "(#155)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_increment_from_main_and_thread.c",
             .intent = "a helper's increment from main and a thread is one race, not two (#155)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_increment_called_by_main_while_running.c",
             .intent = "an entry's increment called by main while its thread runs is one race "
                       "(#155)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_started_twice_and_called_by_main.c",
             .intent = "an entry started twice and called by main is one race (#155)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_called_by_main_on_its_thread_object.c",
             .intent = "the thread's object and the call's argument are two accesses, one race "
                       "(#155)",
             .dataRace = 1, .racingSymbol = "result"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_increment_called_by_main_on_its_thread_object.c",
             .intent = "the accesses bound by the spawn are the thread's alone, so the "
                       "increment is one race (#155)",
             .dataRace = 1, .racingSymbol = "result"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_write_from_two_threads.c",
             .intent = "a helper's single write races between two different threads (#155)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_write_from_two_threads_after_main_call.c",
             .intent = "two threads race on a helper main called before starting them (#155)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_write_from_thread_and_its_child.c",
             .intent = "a thread and the child it runs beside race on a helper's write (#155)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_write_called_by_other_thread.c",
             .intent = "an entry's single write races between its thread and another thread's "
                       "call (#155)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_called_by_other_thread_on_its_thread_object.c",
             .intent = "the access bound by the spawn is its thread's alone, even where another "
                       "thread calls the entry: one race (#155)",
             .dataRace = 1, .racingSymbol = "a"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_called_on_other_object_by_main_and_thread.c",
             .intent = "a copy of the spawn's access at a call stays the thread's: only the "
                       "calls' own object races (#155)",
             .dataRace = 1, .racingSymbol = "b"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_opaque_call_from_two_threads_beside_observed_race.c",
             .intent = "an inferred effect compared with itself is noise beside a seen race "
                       "(#155)",
             .dataRace = 1, .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_write_from_main_after_join_no_fp.c",
             .intent = "main's call after the join is ordered after the thread's (#155)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_write_called_by_main_after_join_no_fp.c",
             .intent = "main's call of the entry after the join is ordered after its thread "
                       "(#155)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_write_from_main_before_spawn_no_fp.c",
             .intent = "main's call before the spawn is ordered before the thread's (#155)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_write_under_lock_from_main_and_thread_no_fp.c",
             .intent = "a helper's write under its own lock is guarded in both callers (#155)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_read_from_main_and_thread_no_fp.c",
             .intent = "a helper's single read races with nothing (#155)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_atomic_store_from_main_and_thread_no_fp.c",
             .intent = "a helper's atomic store never races with itself (#155)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_write_from_sequenced_threads_no_fp.c",
             .intent = "a join between two threads orders their calls of a helper (#155)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_write_from_two_threads_under_lock_no_fp.c",
             .intent = "two threads calling a helper under one lock are ordered (#155)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_read_from_two_threads_no_fp.c",
             .intent = "a helper's single read races with nothing across threads (#155)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_lambda_trampoline_thread_entry.cpp",
             .intent = "a captureless lambda converted to a function pointer is a thread entry",
             .dataRace = 1, .racingSymbol = "shared_counter"},

            // --- imported data-race fixtures (Nihil, 91e7431; #4) ---
            {.path = "tests/fixtures/concurrency/data-race/c_bitfield_race.c",
             .intent = "distinct bitfields share a storage unit and race",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/cpp_iterator_invalidation_race.cpp",
             .intent = "vector insertion races with iteration; counts vary with standard-library lowering",
             .dataRace = 2,
             .requiresCxx20 = true,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/cpp_lambda_capture_race.cpp",
             .intent = "known gap #54: vector-emplaced closures sharing a stack counter are not resolved",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/cpp_race_shared_map.cpp",
             .intent = "map insertion and traversal race; counts vary with standard-library lowering",
             .dataRace = 2,
             .requiresCxx20 = true,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/cpp_shared_ptr_race.cpp",
             .intent = "the shared pointer object races despite its atomic reference count; library-dependent accesses",
             .dataRace = 5,
             .requiresCxx20 = true,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/data_race_lazy_init.c",
             .intent = "lazy global initialization races; the separate full join loop completes every worker",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/data_race_stats_counter.c",
             .intent = "three shared statistics race; full joins complete the workers, so their ids outlive them",
             .dataRace = 3},
            {.path = "tests/fixtures/concurrency/data-race/data_race_stop_flag.c",
             .intent = "the creator writes the stop flag while its worker reads it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/data_race_struct_fields.c",
             .intent = "only the common x field races, not the disjoint y and z fields",
             .dataRace = 1},

            // --- deadlock -----------------------------------------------------------------
            {.path = "tests/fixtures/concurrency/deadlock/deadlock_through_lock_wrappers.c",
             .intent = "an inversion expressed only through lock helpers is still a cycle",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/deadlock_basic.c",
             .intent = "two workers take the same pair of locks in opposite orders",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/recursive_deadlock.c",
             .intent = "a helper reacquires a lock its caller already holds",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/lock_order_violation.c",
             .intent = "a three-lock wait-for cycle",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/deadlock_three_lock_cycle.c",
             .intent = "cycles longer than a pair are found",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/deadlock_main_thread_vs_worker.c",
             .intent = "the initial thread participates in the lock order",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_consistent_order_no_diagnostic.c",
             .intent = "a single consistent order cannot deadlock"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_independent_locks_no_diagnostic.c",
             .intent = "independent lock pairs form no cycle"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_opposite_order_not_concurrent_no_diagnostic.c",
             .intent = "opposite orders outside any thread cannot interleave"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_sibling_member_mutexes_no_diagnostic.c",
             .intent = "two mutexes in one aggregate are distinct locks"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_pthread_recursive_mutex_no_diagnostic.c",
             .intent = "a recursive mutex may be reacquired by its owner"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_gate_lock_serializes_no_diagnostic.c",
             .intent = "a common outer lock serializes the inner orders"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_sequential_threads_no_diagnostic.c",
             .intent = "the two lock orders belong to threads with disjoint lifetimes"},
            {.path = "tests/fixtures/concurrency/deadlock/cpp_recursive_mutex_no_diagnostic.cpp",
             .intent = "std::recursive_mutex is designed to be relocked"},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_std_lock_adopted_by_guards_no_diagnostic.cpp",
             .intent = "guards adopting the mutexes std::lock took wait for nothing (#114)",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_deadlock_locks_adopted_by_guards.cpp",
             .intent = "locks taken in opposite orders deadlock, and adopting guards reacquire "
                       "nothing (#114)",
             .deadlock = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_locks_ordered_by_address_no_diagnostic.c",
             .intent = "an if/else taking the lower address first orders every thread alike "
                       "(#114)"},
            {.path = "tests/fixtures/concurrency/deadlock/deadlock_order_chosen_by_flag.c",
             .intent = "a flag choosing between opposite orders is no address order (#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_order_chosen_by_other_addresses.c",
             .intent = "comparing the addresses of anything but the locks orders nothing (#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_local_lock_order_chosen_by_other_addresses.c",
             .intent = "comparing the global lock with pointers other than the local lock's "
                       "object orders nothing (#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/deadlock_order_chosen_by_inequality.c",
             .intent = "testing two addresses for inequality says neither is lower (#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/deadlock_address_order_on_one_path.c",
             .intent = "an address order on one path still meets the fixed order of another "
                       "(#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_address_order_and_fixed_order_in_one_macro.c",
             .intent = "an order a macro takes twice, by address and in a fixed order, is not "
                       "address-ordered (#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/deadlock_opposite_address_orders.c",
             .intent = "taking the lower address first and taking the higher one first conflict "
                       "(#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_opposite_orders_inside_one_object.c",
             .intent = "comparing two locks of one object cannot tell which object is lower "
                       "(#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_opposite_orders.c",
             .intent = "a helper locks the accounts it is handed in the order it is given them "
                       "(#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_local_accounts.c",
             .intent = "the accounts a helper locks are fields of a local handed to the thread "
                       "(#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_deadlock_transfer_helper_lock_guards.cpp",
             .intent = "a helper guards the accounts it is handed with lock_guard (#114)",
             .deadlock = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_deadlock_transfer_helper_unique_locks.cpp",
             .intent = "a helper locks the accounts it is handed with unique_lock (#114)",
             .deadlock = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_deadlock_member_locks_other_account.cpp",
             .intent = "a member locks its own mutex, then the other object's (#114)",
             .deadlock = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_deadlock_member_calls_other_account.cpp",
             .intent = "a member holds its own mutex while a member of the other object locks "
                       "the other's (#114)",
             .deadlock = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_split_in_two_levels.c",
             .intent = "the two accounts are locked by two helpers, one calling the other (#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_ten_levels_down.c",
             .intent = "the locking helper is ten calls down, each caller defined first (#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_parameter_lock_under_global_two_callers.c",
             .intent = "a helper locks the account it is handed under the caller's global lock, "
                       "at one of two calls (#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_parameter_lock_two_levels_under_global.c",
             .intent = "the caller's global lock is held two calls above the account's lock "
                       "(#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/deadlock_named_lock_under_caller_lock.c",
             .intent = "a helper's named lock is taken under the lock one of its callers holds "
                       "(#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/deadlock_parameter_lock_reacquired.c",
             .intent = "a helper locks again the account lock its caller holds (#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/deadlock_mutexes_passed_to_helper.c",
             .intent = "a helper locks the two mutexes it is handed in the order it is given them "
                       "(#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_deadlock_method_reenters_mutex.cpp",
             .intent = "a method locks again through `this` the mutex its caller holds, once per "
                       "call to the caller (#114)",
             .deadlock = 2, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_consistent_order_no_diagnostic.c",
             .intent = "both threads hand the helper the accounts in the same order (#114)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_one_thread_no_diagnostic.c",
             .intent = "only one thread calls the helper in both orders (#114)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_settle_helper_own_accounts_no_diagnostic.c",
             .intent = "each thread hands the helper its own account (#114)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_same_account_guard_no_diagnostic.c",
             .intent = "one account passed for both parameters is no reacquisition: the helper "
                       "may test for it (#114)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_before_spawn_no_diagnostic.c",
             .intent = "the inverted call is over before the other thread exists (#114)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_address_order_no_diagnostic.c",
             .intent = "a helper taking the lower address first orders every call alike (#114)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_address_order_then_fixed_order.c",
             .intent = "a helper's fixed order stays apart from its address order on the same "
                       "locks at each call (#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_address_order_under_caller_lock_no_diagnostic.c",
             .intent = "a lock one caller holds before an address-ordered pair closes no cycle "
                       "(#114)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_address_ordered_pair_on_longer_cycle.c",
             .intent = "an address-ordered pair another order leaves may lie on a longer cycle "
                       "(#114)",
             .deadlock = 2},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_hand_over_hand_recursion_no_diagnostic.c",
             .intent = "hand-over-hand locking by a recursion moving its pointer, one direction "
                       "(#114)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_mutual_recursion_moving_pointer_no_diagnostic.c",
             .intent = "hand-over-hand locking by two functions calling each other on the next "
                       "node, one direction, ends (#242)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_helper_takes_eleven_parameter_locks_before_gate.c",
             .intent = "a helper outside a recursion keeps every order it takes on what it is "
                       "handed, however many (#242)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_gated_calls_no_diagnostic.c",
             .intent = "the gate held at both concurrent calls serializes the helper's orders "
                       "(#114)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_gated_pair_no_diagnostic.c",
             .intent = "the gate held at the only two inverted calls serializes them (#114)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_parameter_locks_held_around_inversion.c",
             .intent = "an account lock each thread holds through its own parameter is no common "
                       "gate (#114)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_escrow_account_no_diagnostic.c",
             .intent = "a lock the caller cannot name is not the caller's parameter in that "
                       "position (#114)"},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_transfer_helper_std_lock_adopted_no_diagnostic.cpp",
             .intent = "std::lock in a helper takes the mutexes it is handed without deadlocking "
                       "(#114)",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_recursive_mutex_reentered_by_method_no_diagnostic.cpp",
             .intent = "a recursive mutex locked again through `this` is no reacquisition (#114)",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_pair_taken_before_and_after_spawn.c",
             .intent = "an order taken before the worker exists hides none taken while it runs "
                       "(#127)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_pair_taken_before_and_after_spawn_other_names.c",
             .intent = "the same program, other lock names: the search starts from the other lock "
                       "(#127)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_before_and_after_spawn.c",
             .intent = "a transfer made before the worker exists hides none made while it runs "
                       "(#127)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_gated_section_before_ungated_section.c",
             .intent = "an order made under a common gate hides no order made without it (#127)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_ungated_section_before_gated_section.c",
             .intent = "the same two sections, the ungated one first (#127)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_longer_cycle_behind_one_thread_inversion.c",
             .intent = "an inversion one thread takes alone hides no longer cycle through its locks "
                       "(#127)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_longer_cycle_behind_one_thread_inversion_other_names.c",
             .intent = "the same program, other lock names: the search starts from the ring's "
                       "third lock (#127)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_gated_calls_ungated_worker.c",
             .intent = "main's gated transfer meets the worker's ungated one, behind a transfer "
                       "made before the worker exists (#127)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_ungated_worker_no_call_before_spawn.c",
             .intent = "the same gated transfer, without the one made before the worker exists "
                       "(#127)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_cycle_reported_from_lock_reached_first.c",
             .intent = "a cycle is reported from the lock the search reaches first; the fixture's "
                       "golden block pins its first order (#127)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_cycle_search_reaches_exploration_limit.c",
             .intent = "a search stopped at its bound keeps the cycles found before and after the "
                       "cut; the golden block pins them and the notice (#127)",
             .deadlock = 4},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_cycle_search_finishes_by_pruning.c",
             .intent = "orders that cannot run together, and locks that lead nowhere back, keep "
                       "the search within its bound: no notice (#127)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_address_ordered_pair_entered_and_left_no_diagnostic.c",
             .intent = "an address-ordered pair other orders both enter and leave closes no cycle "
                       "of its own (#138)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_address_ordered_pair_left_only_no_diagnostic.c",
             .intent = "an address-ordered pair other orders only leave (#138)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_address_ordered_pair_entered_and_left_direct_no_diagnostic.c",
             .intent = "the same pair entered and left, each thread locking it by address itself "
                       "(#138)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_ring_through_address_ordered_pair.c",
             .intent = "a ring through an address-ordered pair is reported, the pair alone is not "
                       "(#138)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_ring_through_address_ordered_pair_other_names.c",
             .intent = "the same ring, other lock names: the search starts from its third lock "
                       "(#138)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_address_ordered_pair_and_order_before_spawn_no_diagnostic.c",
             .intent = "an order closing a larger cycle before any worker exists keeps no report "
                       "on the pair (#138)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_three_locks_each_pair_by_address_no_diagnostic.c",
             .intent = "three locks, each pair taken lower address first by its own worker: no "
                       "ring closes (#138)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_address_ordered_pair_and_fixed_order_before_spawn_no_diagnostic.c",
             .intent = "an address-ordered choice stays rejected when a fixed order also joins the "
                       "pair (#138)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_address_order_on_one_path_fixed_order_reversed.c",
             .intent = "a cycle's order taken by address, followed by a fixed one, still deadlocks "
                       "(#138)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_two_pairs_by_address_third_fixed.c",
             .intent = "a ring whose orders are all taken by address but one still deadlocks "
                       "(#138)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_starts_worker_then_locks.c",
             .intent = "a worker the helper starts runs beside the orders it then takes (#124)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_joins_worker_then_locks_no_diagnostic.c",
             .intent = "a worker the helper joins has ended before the orders it then takes "
                       "(#124)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_helper_starts_worker_then_locks_named_accounts.c",
             .intent = "a helper starts the worker, then locks two accounts by name (#124)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_called_while_worker_runs.c",
             .intent = "the worker main started runs beside the helper's orders (#124)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_helper_joins_worker_then_locks_named_accounts_no_diagnostic.c",
             .intent = "a helper joins the worker, then locks two accounts by name (#124)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_called_after_worker_joined_no_diagnostic.c",
             .intent = "the worker main joined is over before the helper's orders (#124)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_called_by_helper_starting_worker.c",
             .intent = "a worker started one call above the locking helper runs beside its "
                       "orders (#124)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_called_by_helper_joining_worker_no_diagnostic.c",
             .intent = "a worker joined one call above the locking helper has ended before its "
                       "orders (#124)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_starts_worker_also_passed_in.c",
             .intent = "a worker the helper starts runs beside its orders even at a call no "
                       "worker runs at, though another call passes one in (#124)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_locks_before_and_after_starting_worker.c",
             .intent = "two acquisitions of the helper that give one order at the call keep the "
                       "threads beside either (#124)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_transfer_helper_after_call_starting_worker.c",
             .intent = "a worker a call of the helper leaves running runs beside the helper's "
                       "orders (#124)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_relayed_helper_locks_before_and_after_starting_worker.c",
             .intent = "an order a caller keeps open widens once a later round finds another "
                       "acquisition behind it, and its callers see it (#124)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_gate_taken_through_parameter_no_diagnostic.c",
             .intent = "the account lock both threads pass their helper is a gate around its "
                       "orders (#136)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_gate_taken_by_name_in_helpers_no_diagnostic.c",
             .intent = "the helpers take the gate by name (#136)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_gate_and_inversion_through_parameters_no_diagnostic.c",
             .intent = "the gate and the inverted locks are all passed to the helpers (#136)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_gate_held_at_concurrent_calls_only_no_diagnostic.c",
             .intent = "a gate held at the calls that can run together, not at one made before "
                       "the worker exists (#136)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_gate_held_at_every_call_no_diagnostic.c",
             .intent = "a gate held at every call to the helpers (#136)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_gate_of_object_read_from_handed_object.c",
             .intent = "a lock named after an object a thread is kept on for lack of proof is no "
                       "gate (#242)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_gate_of_proven_object_read_from_handed_object_no_diagnostic.c",
             .intent = "the lock of the object a thread is proven to hold is a gate (#242)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_gate_of_kept_object_at_nested_call.c",
             .intent = "a lock named after a kept object is no gate at the thread's calls either "
                       "(#242)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_gate_of_proven_object_at_nested_call_no_diagnostic.c",
             .intent = "the lock of a proven object is a gate at the thread's calls (#242)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_nested_order_through_kept_object.c",
             .intent = "a kept object names the locks its thread holds at its calls, for the "
                       "cycles they close (#242)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_entry_called_directly_on_other_object.c",
             .intent = "a direct call of a bound entry takes its orders on what it passes (#235)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_entry_called_directly_on_other_object_in_order_no_diagnostic.c",
             .intent = "a direct call of a bound entry taking its orders in another thread's "
                       "order closes no cycle (#235)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_handed_entry_called_directly_on_other_object.c",
             .intent = "a direct call of an entry a helper starts takes its orders on what it "
                       "passes (#235)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_handed_entry_called_directly_on_other_object_in_order_no_diagnostic"
                     ".c",
             .intent = "a direct call of an entry a helper starts, taking its orders in another "
                       "thread's order, closes no cycle (#235)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_handed_entry_called_directly_orders_in_helper.c",
             .intent = "a direct call of a bound entry takes its calls' orders on what it passes "
                       "(#235)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_handed_entry_called_directly_under_its_argument_lock.c",
             .intent = "a direct call of a bound entry holds the lock of what it passes, not the "
                       "thread's (#235)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_handed_entry_called_directly_under_thread_object_lock_no_diagnostic"
                     ".c",
             .intent = "a direct call passing a bound entry's object holds its lock, a gate the "
                       "thread shares (#235)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_handed_entry_called_directly_keeps_thread_order.c",
             .intent = "a bound entry's thread keeps its orders on its object beside the entry's "
                       "direct calls (#235)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_handed_entry_called_after_its_thread_takes_eleven_locks.c",
             .intent = "a direct call of a bound entry takes every order the entry takes, however "
                       "many, outside a recursion (#235, #242)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_handed_entry_called_through_helper_takes_eleven_locks.c",
             .intent = "a helper calling a bound entry outside a recursion passes on every order "
                       "it takes (#235, #242)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_handed_entry_recursion_under_recursive_lock_takes_first_lock_last"
                     ".c",
             .intent = "a recursion naming only the locks its function names brings every order "
                       "it takes, the last one too (#235, #242)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_entry_called_directly_after_its_thread_joined_no_diagnostic.c",
             .intent = "a bound entry's thread takes its orders alone, not main, which calls the "
                       "entry (#235)"},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_entry_called_directly_reacquires_lock_by_name.c",
             .intent = "a lock a bound entry reacquires by name, or hands on, is one "
                       "reacquisition, whichever runs take it (#235)",
             .deadlock = 2},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_handed_entry_also_run_through_local_pointer_under_its_lock.c",
             .intent = "a call through a copy of a handed entry's address holds the lock of what "
                       "it passes, not the thread's (#235)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_helper_order_kept_where_taken.c",
             .intent = "calls that add no lock leave the helper's order where it is taken (#136)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_ledger_reacquired_under_different_locks.c",
             .intent = "a reacquisition in a helper called under different locks is one, where it "
                       "is taken (#136)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_settle_run_directly_and_as_threads.c",
             .intent = "a function also started as a thread keeps its own orders for the threads "
                       "(#136)",
             .deadlock = 1},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_deadlock_default_delete_locks_resource.cpp",
             .intent = "a function of namespace std keeps its own orders, which no call takes "
                       "over (#136)",
             .deadlock = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/deadlock/"
                     "deadlock_gated_helper_starts_worker_then_locks.c",
             .intent = "an order judged at the call keeps the worker the helper starts before it "
                       "(#136)",
             .deadlock = 1},

            // --- imported deadlock fixtures (Nihil, 91e7431; #4) ---
            {.path = "tests/fixtures/concurrency/deadlock/cpp_deadlock_self_lock.cpp",
             .intent = "a nonrecursive mutex is acquired again through a nested helper",
             .deadlock = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/deadlock/cpp_future_mutex_deadlock.cpp",
             .intent = "known gap #54: future waits are not lock-order edges; std::async lowering varies by library",
             .requiresCxx20 = true, .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/deadlock/cpp_scoped_lock_order.cpp",
             .intent = "opposite lock_guard acquisition orders form a cycle",
             .deadlock = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/deadlock/deadlock_condvar_wrong_mutex.c",
             .intent = "negative control: wait releases mutex_b and notifier never acquires mutex_a"},

            // --- missing join --------------------------------------------------------------
            {.path = "tests/fixtures/concurrency/missing-join/missing_join_basic.c",
             .intent = "a created handle is never joined",
             .dataRace = 1, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/missing_join_detach_mix.c",
             .intent = "only the handle that is neither joined nor detached is reported",
             .dataRace = 2, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/missing_join_multiple.c",
             .intent = "loop-created handles joined once; the ids they read are main's own "
                       "locals, which the unjoined threads outlive",
             .dataRace = 1, .missingJoin = 1, .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_mix_reports_only_unresolved_handle.c",
             .intent = "only the unresolved handle of the pair is reported",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/cpp_std_thread_missing_join.cpp",
             .intent = "a std::thread destroyed while joinable",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/cpp_missing_join.cpp",
             .intent = "the worker races while its handle is left joinable",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_loop_create_single_join_reports_missing_join.c",
             .intent = "a loop creates one handle per iteration, joined only once",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "cpp_conditional_join_reports_missing_join.cpp",
             .intent = "a join on only one branch leaves a path without one",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/pthread_join_all_no_missing_join.c",
             .intent = "every handle is joined"},
            {.path = "tests/fixtures/concurrency/missing-join/pthread_detach_all_no_missing_join.c",
             .intent = "detaching resolves a handle as well as joining"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_create_join_through_handle_pointer_no_missing_join.c",
             .intent = "the handle is joined through a local pointer copy"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "cpp_std_thread_join_no_missing_join.cpp",
             .intent = "the std::thread is joined"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "cpp_std_thread_move_join_no_missing_join.cpp",
             .intent = "a moved-to handle carries the obligation"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_branch_creates_single_join_no_missing_join.c",
             .intent = "exclusive creation branches share the join that follows"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_detached_attribute_no_missing_join.c",
             .intent = "PTHREAD_CREATE_DETACHED resolves the handle at creation"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_thread_detaching_itself_no_missing_join.c",
             .intent = "a thread detaching itself resolves its handle"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_thread_detaching_itself_through_helper_no_missing_join.c",
             .intent = "a thread detaching itself through a helper it calls resolves its handle"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_thread_detaching_saved_identifier_no_missing_join.c",
             .intent = "a thread detaching its identifier kept in a local resolves its handle"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_thread_detaching_itself_on_one_path_reports_missing_join.c",
             .intent = "a thread detaching itself on one path only stays joinable on the other",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_thread_exiting_before_detaching_itself_reports_missing_join.c",
             .intent = "a thread ending through pthread_exit before detaching itself ends joinable",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_thread_detaching_another_thread_reports_missing_join.c",
             .intent = "a thread detaching another thread leaves its own handle unresolved",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_thread_detaching_identifier_it_overwrites_reports_missing_join.c",
             .intent = "a thread overwriting its identifier before detaching it stays joinable",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_helper_detaching_caller_on_one_path_reports_missing_join.c",
             .intent = "a helper detaching its caller on one path only leaves it joinable",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_thread_looping_for_ever_detaching_itself_on_one_path_reports_"
                     "missing_join.c",
             .intent = "a thread running for ever past its detach on one path stays joinable",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_threads_entering_recursion_that_never_detaches_report_missing_"
                     "join.c",
             .intent = "a recursion weighed while it is worked out detaches no thread entering it",
             .missingJoin = 2},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "cpp_thread_vector_join_no_missing_join.cpp",
             .intent = "handles moved into a container are joined through it"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "cpp_user_type_named_thread_no_missing_join.cpp",
             .intent = "a user type whose mangling contains \"thread\" is not a std::thread"},
            {.path = "tests/fixtures/concurrency-cxx20/cpp_jthread_auto_join_no_missing_join.cpp",
             .intent = "std::jthread joins in its destructor",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_over_consecutive_spawn_loops_no_missing_join.c",
             .intent = "one join loop over [0, 4) joins the spawn loops over [0, 2) and [2, 4) "
                       "(#151)"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_short_of_last_spawn_loop_reports_missing_join.c",
             .intent = "a join loop over [0, 3) leaves the last slot of [2, 4) unjoined (#151)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_over_other_row_reports_missing_join.c",
             .intent = "a join loop over row 0 joins none of row 1, a constant offset away (#151)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_down_column_reports_missing_join.c",
             .intent = "a join loop down a column misses the row the spawn loop filled (#151)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_unsigned_spawn_loop_signed_join_loop_reports_missing_join.c",
             .intent = "an unsigned spawn loop and a signed join loop to the same bound may part (#151)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_spawn_loop_slot_from_other_local_reports_missing_join.c",
             .intent = "handles stored at a slot another local picks overwrite each other (#151)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_spawn_loop_with_second_index_reports_missing_join.c",
             .intent = "a second varying index in the slot leaves the join loop's slots unproven (#151)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_from_huge_unsigned_start_reports_missing_join.c",
             .intent = "an unsigned join loop starting past its bound joins nothing (#151)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_other_spawn_hands_handle_array_to_its_thread_reports_missing_join.c",
             .intent = "another spawn handing the handle array to its threads leaves it unproven (#151)",
             .dataRace = 1, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_up_to_count_of_created_handles_no_missing_join.c",
             .intent = "a loop up to the count of created handles joins every one (#157)"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_up_to_count_raised_at_each_store_no_missing_join.c",
             .intent = "a count raised before each next store fills [0, count) (#157)"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_up_to_count_of_rounds_no_missing_join.c",
             .intent = "a count raised once a round ends at the number of rounds (#157)"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_count_of_stored_handles_joined_over_constant_range_no_missing_join.c",
             .intent = "handles stored at threads[started++] for four rounds fill [0, 4) (#157)"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_short_of_count_of_created_handles_reports_missing_join.c",
             .intent = "a join loop stopping short of the count leaves handles unjoined (#157)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_count_lowered_before_join_loop_reports_missing_join.c",
             .intent = "a count lowered before the join loop leaves handles unjoined (#157)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_count_of_created_handles_stored_by_round_reports_missing_join.c",
             .intent = "handles stored by round but counted by success are not all below the count (#157)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_count_raised_on_failed_creation_reports_missing_join.c",
             .intent = "a count raised on a failed creation names a slot no thread holds (#157)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_count_raised_on_some_successes_reports_missing_join.c",
             .intent = "a count raised on some successes only leaves handles past it (#157)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_count_raised_on_some_rounds_reports_missing_join.c",
             .intent = "a count raised on some rounds only stops short of the threads (#157)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_count_from_one_joined_over_constant_range_reports_missing_join.c",
             .intent = "a count from 1 fills [1, 4), which a loop over [0, 3) does not cover (#157)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_count_of_rounds_cut_by_break_reports_missing_join.c",
             .intent = "a break before the raise leaves the last thread uncounted (#157)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_count_reset_inside_spawn_loop_reports_missing_join.c",
             .intent = "a count reset inside the spawn loop lets handles be stored over (#157)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_spawn_loop_bound_lowered_inside_reports_missing_join.c",
             .intent = "a spawn loop whose bound changes fills no range a join loop can match (#157)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_count_of_rounds_of_breaking_loop_reports_missing_join.c",
             .intent = "a count of the rounds of a loop that may break is not its trip count (#157)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_count_of_rounds_of_nested_loop_reports_missing_join.c",
             .intent = "a count raised in a nested loop is not the inner loop's trip count (#157)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_count_lowered_each_round_reports_missing_join.c",
             .intent = "a count lowered each round is no count of rounds (#157)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_over_handles_created_one_by_one_no_missing_join.c",
             .intent = "a loop over threads created one by one into its slots joins them all (#161)"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_by_pointer_over_handles_no_missing_join.c",
             .intent = "a loop walking the handles by pointer joins them all (#161)"},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_short_of_created_slot_reports_missing_join.c",
             .intent = "a loop over [0, 1) leaves the handle created into threads[1] unjoined (#161)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_by_pointer_stopping_short_reports_missing_join.c",
             .intent = "a pointer loop stopping at threads + 1 leaves threads[1] unjoined (#161)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_by_pointer_two_slots_a_round_reports_missing_join.c",
             .intent = "a pointer loop moving two slots a round skips half the threads; the "
                       "thread left unjoined runs when main writes (#113)",
             .dataRace = 2, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_handle_created_twice_into_one_slot_reports_missing_join.c",
             .intent = "a thread created over a slot already filled is lost to the join loop (#161)",
             .dataRace = 1, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_down_column_misses_created_slot_reports_missing_join.c",
             .intent = "a handle between a column's slots is not one the column loop joins (#161)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_past_created_slot_reports_missing_join.c",
             .intent = "a loop from threads[1] leaves the handle created into threads[0] unjoined (#161)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_pointer_loop_while_equal_joins_nothing_reports_missing_join.c",
             .intent = "a pointer loop running while equal to its end joins nothing (#161)",
             .dataRace = 1, .missingJoin = 2},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_pointer_loop_joining_after_moving_reports_missing_join.c",
             .intent = "a pointer loop joining after it moves joins the next slot, not its own (#161)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_pointer_loop_joining_through_other_cursor_reports_missing_join.c",
             .intent = "a join through another local than the cursor joins no slot of the walk; "
                       "the thread left unjoined runs when main writes (#113)",
             .dataRace = 2, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_handle_array_reached_through_escaping_local_reports_missing_join.c",
             .intent = "the handle array kept in a local whose address escapes may be changed; "
                       "the thread left unjoined runs when main writes (#113)",
             .dataRace = 2, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_handle_array_handed_to_thread_through_local_reports_missing_join.c",
             .intent = "the handle array read back from a local and handed to a thread may be "
                       "changed; the thread left unjoined runs when main writes (#113)",
             .dataRace = 2, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_array_joined_by_range_for_no_fp.cpp",
             .intent = "a range-for joining a std::thread array ends every thread (#161)",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_array_joined_by_index_loop_no_fp.cpp",
             .intent = "an index loop joining a std::thread array ends every thread (#161)",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_array_written_before_range_for_join_race.cpp",
             .intent = "main's write before the range-for joins races with the threads (#161)",
             .dataRace = 1, .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_join_loop_up_to_count_of_created_handles_no_fp.c",
             .intent = "a loop up to the count of created handles ends every worker (#157)"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_join_loop_up_to_count_ignoring_failure.c",
             .intent = "the same loop going on past a failed join ends none (#157)",
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_past_first_spawn_slot_reports_missing_join.c",
             .intent = "a join loop over [1, 4) leaves the first slot of [0, 2) unjoined (#151)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_join_loop_over_consecutive_spawn_loops_breaking_early.c",
             .intent = "a join loop over the union that may break early joins none of it (#151)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_overlapping_spawn_loops_report_missing_join.c",
             .intent = "a second spawn loop over [1, 3) loses the first one's thread in slot 1 "
                       "(#151)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "pthread_spawn_loop_raising_counter_first_reports_missing_join.c",
             .intent = "a counter raised before the spawn reads it fills the slots one further "
                       "on (#151)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "cpp_thread_detached_through_member_pointer_no_missing_join.cpp",
             .intent = "a detach through a pointer-to-member naming detach resolves the thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "cpp_thread_member_pointer_detach_on_one_path_reports_missing_join.cpp",
             .intent = "that detach on one branch only leaves the other path abandoning it",
             .dataRace = 1,
             .missingJoin = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "cpp_thread_member_pointer_detaching_other_reports_missing_join.cpp",
             .intent = "it resolves the thread of the object it is called on, not another",
             .dataRace = 1,
             .missingJoin = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "cpp_thread_joined_through_member_pointer_no_missing_join.cpp",
             .intent = "a join through a pointer-to-member naming join resolves the thread",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/missing-join/"
                     "cpp_thread_member_pointer_naming_other_member_reports_missing_join.cpp",
             .intent = "a pointer naming another member of a thread's class resolves nothing",
             .dataRace = 1,
             .missingJoin = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},

            // --- imported missing-join fixtures (Nihil, 91e7431; #4) ---
            {.path = "tests/fixtures/concurrency/missing-join/cpp_missing_join_scope_exit.cpp",
             .intent = "an early return abandons a joinable C++ thread",
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/missing-join/missing_join_early_return.c",
             .intent = "the error return bypasses the pthread join",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/missing-join/missing_join_overwritten_handle.c",
             .intent = "reusing one handle loses earlier threads; unresolved array indices also report a race",
             .dataRace = 1,
             .missingJoin = 1},

            // --- signal handlers -----------------------------------------------------------
            {.path = "tests/fixtures/concurrency/signal/signal_handler_unsafe_call.c",
             .intent = "the handler prints and allocates, both of which it may interrupt",
             .unsafeSignalHandler = 1},
            {.path = "tests/fixtures/concurrency/signal/signal_handler_unsafe_via_helper.c",
             .intent = "a handler is no safer than the helper it calls",
             .unsafeSignalHandler = 1},
            {.path = "tests/fixtures/concurrency/signal/signal_handler_flag_only_no_fp.c",
             .intent = "writing a volatile sig_atomic_t flag is the shape the standard allows"},
            {.path = "tests/fixtures/concurrency/signal/signal_handler_strtok_r_no_fp.c",
             .intent = "strtok_r keeps its position in caller-owned state and is async-signal-safe"},

            // --- imported signal-handler fixtures (Nihil, 91e7431; #4) ---
            {.path = "tests/fixtures/concurrency/signal-handler/signal_handler_data_race_global.c",
             .intent = "handler printf is unsafe; global signal-state modeling remains outside this rule (#54)",
             .unsafeSignalHandler = 1},
            {.path = "tests/fixtures/concurrency/signal-handler/signal_handler_longjmp.c",
             .intent = "siglongjmp is not blanket-unsafe; interrupted-operation restrictions are not modeled (#54)"},
            {.path = "tests/fixtures/concurrency/signal-handler/signal_handler_non_safe_func.c",
             .intent = "unsafe allocation and stdio calls produce one aggregated handler diagnostic",
             .unsafeSignalHandler = 1},
            {.path = "tests/fixtures/concurrency/signal-handler/signal_mutex_deadlock.c",
             .intent = "mutex operations are not async-signal-safe",
             .unsafeSignalHandler = 1},
            {.path = "tests/fixtures/concurrency/signal-handler/signal_reentrant_function.c",
             .intent = "strtok resumes from hidden state the interrupted scan is still using",
             .unsafeSignalHandler = 1},
            {.path = "tests/fixtures/concurrency/signal-handler/signal_thread_mask.c",
             .intent = "main writes admin_state while the workers read it (#113); signal "
                       "delivery is not modeled (#54)",
             .dataRace = 1},

            // --- thread arguments ----------------------------------------------------------
            {.path = "tests/fixtures/concurrency/thread-escape/thread_argument_stack_escape.c",
             .intent = "a detached thread keeps reading a frame that is already gone",
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/thread_argument_joined_no_fp.c",
             .intent = "the join keeps the frame alive at least as long as the thread"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_static_storage_no_fp.c",
             .intent = "the argument outlives every frame, so detaching is fine"},
            {.path = "tests/fixtures/concurrency/thread-escape/thread_argument_join_loop_no_fp.c",
             .intent = "a join loop over the whole creation range keeps the frame alive"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_joined_by_helper_no_fp.c",
             .intent = "a helper joining the handle it is given on every path waits like a join (#89)"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_joined_by_nested_helper_no_fp.c",
             .intent = "a helper calling a joining helper on every path joins too (#89)"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_joined_by_helper_loop_no_fp.c",
             .intent = "a join loop through a helper over the whole creation range (#89)"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_join_loop_over_consecutive_spawn_loops_no_fp.c",
             .intent = "a join loop over the union of two spawn ranges ends every worker (#151)"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_join_loop_over_consecutive_spawn_loops_ignoring_failure.c",
             .intent = "the same loop going on past a failed join joins every worker but ends "
                       "none (#151)",
             .threadArgumentEscape = 2},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_helper_joins_one_branch.c",
             .intent = "a helper joining on one branch only cannot stand for a join (#89)",
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_helper_joins_other_handle.c",
             .intent = "a helper joining another parameter does not join this thread (#89)",
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/thread_argument_partial_join_loop.c",
             .intent = "a join loop one short of the creation range leaves a worker reading a gone frame",
             .missingJoin = 1,
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_returned_after_failed_join_in_branch.c",
             .intent = "a join every return passes has not kept the frame alive where it failed (#121)",
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_aborts_on_failed_join_in_branch_no_fp.c",
             .intent = "past a join's success on every return the frame outlives the thread (#121)"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_joined_by_status_helper_no_fp.c",
             .intent = "a helper's join status tested before every return keeps the frame alive (#121)"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_returned_after_status_helper_failure.c",
             .intent = "a helper reporting a failed join has not kept the frame alive (#121)",
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_returned_after_failed_join.c",
             .intent = "a join that failed has not kept the frame alive (#122)",
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_returned_after_failed_local_join.c",
             .intent = "a join of a local handle that failed has not kept the frame alive (#122)",
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_aborts_on_failed_join_no_fp.c",
             .intent = "returning only past a successful join keeps the frame alive (#122)"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_returned_without_join.c",
             .intent = "returning without a join leaves the thread reading a gone frame (#122)",
             .dataRace = 1, .missingJoin = 1, .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_joined_on_both_branches_no_fp.c",
             .intent = "joins on both branches keep the frame alive though neither dominates the "
                       "return (#122); the missing join is #143, the race is gone (#113)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/thread_argument_joined_once_no_fp.c",
             .intent = "one join before the return keeps the frame alive (#122)"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_joined_on_one_branch.c",
             .intent = "a join on one branch leaves the other returning while the thread runs "
                       "(#122)",
             .dataRace = 1, .missingJoin = 1, .threadArgumentEscape = 1},

            {.path = "tests/fixtures/concurrency/thread-escape/std_thread_ref_capture_joined_no_fp.cpp",
             .intent = "a by-reference capture is safe when the std::thread is joined before return"},
            {.path = "tests/fixtures/concurrency/thread-escape/std_thread_value_capture_detached_no_fp.cpp",
             .intent = "a by-value capture leaves nothing pointing into the frame"},
            {.path = "tests/fixtures/concurrency/thread-escape/std_thread_joined_by_helper_no_fp.cpp",
             .intent = "a helper joining the std::thread it is given by reference waits like a join (#89)"},
            {.path = "tests/fixtures/concurrency/thread-escape/std_thread_helper_detaches.cpp",
             .intent = "a helper given the std::thread by reference that detaches it joins nothing (#89)",
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/std_thread_pointer_arg_detached.cpp",
             .intent = "a detached std::thread handed a pointer to a local outlives the frame",
             .threadArgumentEscape = 1},

            // --- imported thread-escape fixtures (Nihil, 91e7431; #4) ---
            {.path = "tests/fixtures/concurrency/thread-escape/thread_escape_loop_variable.c",
             .intent = "workers receive the loop-counter address; with the counter escaped, no join range is provable, and the loop's increment races with their reads",
             .dataRace = 1,
             .missingJoin = 1,
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/thread_escape_stack_ptr.c",
             .intent = "a global handle survives the helper frame whose local it references",
             .threadArgumentEscape = 1},

            // --- process lifecycle ---------------------------------------------------------
            {.path = "tests/fixtures/concurrency/process/fork_after_thread_creation.c",
             .intent = "the child inherits a mutex no surviving thread can unlock",
             // The child returns without joining, which is right: its copy of the handle names
             // a thread that does not exist there. The join rule sees the path all the same.
             .missingJoin = 1, .forkAfterThread = 1, .unreapedChild = 1},
            {.path = "tests/fixtures/concurrency/process/fork_without_wait.c",
             .intent = "the pid is dropped, so every finished child stays in the table",
             .unreapedChild = 1},
            {.path = "tests/fixtures/concurrency/process/fork_then_exec_no_fp.c",
             .intent = "the child replaces its image at once and keeps nothing it inherited",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/process/fork_sigchld_ignored_no_fp.c",
             .intent = "handing SIGCHLD to SIG_IGN lets the system reap, so nothing is owed"},
            {.path = "tests/fixtures/concurrency/process/fork_reaped_no_fp.c",
             .intent = "no thread, and every child is collected"},

            // --- condition variables ------------------------------------------------------
            // The state around a condition variable is ordinary shared data, so the data-race
            // rule applies to it as well; the wait protocol itself is a separate question.
            {.path = "tests/fixtures/concurrency/condition-variable/"
                     "condition_variable_unprotected_predicate.c",
             .intent = "the predicate is published without the mutex the waiter holds",
             .dataRace = 2,
             .racingSymbol = "data_ready"},
            {.path = "tests/fixtures/concurrency/condition-variable/"
                     "condition_variable_predicate_loop_no_diagnostic.c",
             .intent = "rechecking the predicate in a loop is the correct protocol"},
            {.path = "tests/fixtures/concurrency/condition-variable/"
                     "cpp_condition_wait_predicate_no_fp.cpp",
             .intent = "every safe C++ spelling of a wait, including the bare one inside a loop",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/condition-variable/"
                     "cpp_condition_wait_without_predicate.cpp",
             .intent = "wait and wait_for that read waking up as proof the condition holds",
             .conditionWait = 2,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/condition-variable/"
                     "cpp_condition_wait_through_helper.cpp",
             .intent = "the loop belongs to the caller of a forwarding helper, not to the helper",
             .conditionWait = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/condition-variable/condition_variable_spurious.c",
             .intent = "checking the predicate with if instead of while leaves a wake-up "
                       "unverified",
             .conditionWait = 1},

            // --- imported condition-variable fixtures (Nihil, 91e7431; #4) ---
            {.path = "tests/fixtures/concurrency/condition-variable/condition_variable_destructor_race.cpp",
             .intent = "resetting the shared condition-variable pointer races; destruction safety is not modeled",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/condition-variable/condition_variable_lost_wakeup.c",
             .intent = "waiting without a predicate can lose a notification",
             .conditionWait = 1},
            {.path = "tests/fixtures/concurrency/condition-variable/condition_variable_no_predicate_recheck.c",
             .intent = "broadcast consumers must recheck the predicate after waking",
             .conditionWait = 1},

            // --- atomic publication (#47) ---
            {.path = "tests/fixtures/concurrency/atomic-ordering/publish_release_acquire_no_fp.cpp",
             .intent = "a release store observed by an acquire load orders the payload"},
            {.path = "tests/fixtures/concurrency/atomic-ordering/publish_int_flag_no_fp.cpp",
             .intent = "an integer flag publishes as a boolean one, whatever the library inlines"},
            {.path = "tests/fixtures/concurrency/atomic-ordering/publish_fences_no_fp.c",
             .intent = "release and acquire fences around relaxed flag operations order the payload"},
            {.path = "tests/fixtures/concurrency/atomic-ordering/publish_relaxed_nonatomic.cpp",
             .intent = "a relaxed flag orders nothing: the plain payload races, and the flag does not publish it",
             .dataRace = 1,
             .weakPublication = 1},
            {.path = "tests/fixtures/concurrency/atomic-ordering/publish_relaxed_store.cpp",
             .intent = "a relaxed store publishes nothing even to an acquiring reader",
             .weakPublication = 1},
            {.path = "tests/fixtures/concurrency/atomic-ordering/publish_relaxed_load.c",
             .intent = "a relaxed observing load with no acquire fence is not ordered after the release",
             .weakPublication = 1},
            {.path = "tests/fixtures/concurrency/atomic-ordering/publish_seq_cst_default_no_fp.cpp",
             .intent = "atomic assignment and conversion are sequentially consistent and publish"},
            {.path = "tests/fixtures/concurrency/atomic-ordering/publish_write_after_flag.cpp",
             .intent = "a payload written after the release store is not published by it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/atomic-ordering/publish_inverted_guard.cpp",
             .intent = "a read guarded by the flag still being unset observed no publication",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/atomic-ordering/publish_two_writers.cpp",
             .intent = "with a second writer, observing the flag does not prove whose store was read",
             .dataRace = 1},

            // --- imported atomic-ordering fixtures (Nihil, 91e7431; #47) ---
            {.path = "tests/fixtures/concurrency/atomic-ordering/cpp_aba_compare_exchange.cpp",
             .intent = "a value CAS on an int has value semantics; ABA needs reused identity (#47)"},
            {.path = "tests/fixtures/concurrency/atomic-ordering/cpp_relaxed_ordering_publish.cpp",
             .intent = "a relaxed flag does not publish its atomic payload",
             .weakPublication = 1},
            {.path = "tests/fixtures/concurrency/atomic-ordering/seqlock_missing_fence.cpp",
             .intent = "the non-atomic payload races whatever the sequence ordering; validated reads are outside #47",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/atomic-ordering/store_load_reorder.cpp",
             .intent = "relaxed Dekker lets both threads race on shared; store-load ordering is outside #47",
             .dataRace = 3},

            // --- once initialization (#48) ---
            {.path = "tests/fixtures/concurrency/once-init/magic_static_no_fp.cpp",
             .intent = "a function-local static is initialized once, before every thread reads it"},
            {.path = "tests/fixtures/concurrency/once-init/magic_static_mutated_after_init.cpp",
             .intent = "safe initialization does not protect what threads do with the object afterwards",
             .dataRace = 1,
             .racingSymbol = "_ZZL11next_ticketvE8instance"},
            {.path = "tests/fixtures/concurrency/once-init/pthread_once_no_fp.c",
             .intent = "pthread_once initializes once; the callback is not followed, so nothing pairs its writes"},
            {.path = "tests/fixtures/concurrency/once-init/call_once_no_fp.cpp",
             .intent = "std::call_once initializes once; the callable is not followed, so nothing pairs its writes"},

            // --- imported once-init fixtures (Nihil, 91e7431; #48) ---
            {.path = "tests/fixtures/concurrency/once-init/cpp_once_init_static_side_effects.cpp",
             .intent = "workers race on registry_count; initializing the local static is thread-safe",
             .dataRace = 1,
             .racingSymbol = "_ZL14registry_count"},
            {.path = "tests/fixtures/concurrency/once-init/once_init_dclp_no_barrier.c",
             .intent = "the unlocked first check races with the locked write of the pointer",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/once-init/once_init_double_checked_locking.c",
             .intent = "volatile is not atomic: the unlocked check races with the locked write",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/once-init/once_init_manual_flag_race.c",
             .intent = "a plain flag guards nothing: the flag, the pointer and the size race",
             .dataRace = 3},

            // --- imported use-after-free fixtures (Nihil, 91e7431; #49) ---
            {.path = "tests/fixtures/concurrency/use-after-free/cpp_detached_thread_dangling_ref.cpp",
             .intent = "a detached std::thread keeps a reference into the frame that created it",
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/use-after-free/use_after_free_callback.c",
             .intent = "the creator frees the thread's argument before joining the thread",
             .threadArgumentFreed = 1},
            {.path = "tests/fixtures/concurrency/use-after-free/heap_arg_joined_then_freed_no_fp.c",
             .intent = "freeing after the join leaves the thread done with the memory"},
            {.path = "tests/fixtures/concurrency/use-after-free/"
                     "heap_arg_joined_by_helper_then_freed_no_fp.c",
             .intent = "freeing after a helper has joined the thread (#89)"},
            {.path = "tests/fixtures/concurrency/use-after-free/heap_arg_freed_unused_no_fp.c",
             .intent = "a thread that never touches its argument cannot use it after the free"},
            {.path = "tests/fixtures/concurrency/use-after-free/heap_arg_reassigned_then_freed_no_fp.c",
             .intent = "the freed pointer is another allocation than the one the thread was given"},
            {.path = "tests/fixtures/concurrency/use-after-free/heap_arg_freed_after_failed_join.c",
             .intent = "a free on the branch where the join failed comes too early (#122)",
             .threadArgumentFreed = 1},
            {.path = "tests/fixtures/concurrency/use-after-free/"
                     "heap_arg_freed_after_failed_local_join.c",
             .intent = "the same with a local handle, which the completion proof covers (#122)",
             .threadArgumentFreed = 1},
            {.path = "tests/fixtures/concurrency/use-after-free/"
                     "heap_arg_freed_after_successful_join_no_fp.c",
             .intent = "a free on the branch where the join succeeded comes after the thread (#122)"},
            {.path = "tests/fixtures/concurrency/use-after-free/"
                     "heap_arg_joined_on_both_branches_then_freed_no_fp.c",
             .intent = "joins on both branches precede the free though neither dominates it "
                       "(#122); the missing join is #143, the race is gone (#113)",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/use-after-free/"
                     "heap_arg_joined_once_then_freed_no_fp.c",
             .intent = "one join precedes the free (#122)"},
            {.path = "tests/fixtures/concurrency/use-after-free/"
                     "heap_arg_joined_on_one_branch_then_freed.c",
             .intent = "a join on one branch leaves the other freeing while the thread runs (#122)",
             .dataRace = 1, .missingJoin = 1, .threadArgumentFreed = 1},
            {.path = "tests/fixtures/concurrency/use-after-free/"
                     "heap_arg_freed_before_join_after_branch.c",
             .intent = "a free before the join, past a branch, comes too early (#122)",
             .threadArgumentFreed = 1},
            {.path = "tests/fixtures/concurrency/use-after-free/use_after_free_concurrent.c",
             .intent = "freeing through a shared pointer another thread reads races on the pointer",
             .dataRace = 1,
             .racingSymbol = "shared_task"},

            // --- thread-local lifetime (#50) ---
            {.path = "tests/fixtures/concurrency/thread-local/tls_destructor_only_race.cpp",
             .intent = "thread-local destructors run at the end of their threads and race on a plain counter",
             .dataRace = 1,
             .racingSymbol = "_ZL8finished"},
            {.path = "tests/fixtures/concurrency/thread-local/tls_destructor_atomic_no_fp.cpp",
             .intent = "thread-local destructors updating an atomic counter do not race"},
            {.path = "tests/fixtures/concurrency/thread-local/tls_private_no_fp.c",
             .intent = "each thread updates its own thread-local copy"},
            {.path = "tests/fixtures/concurrency/thread-local/tls_published_while_alive_no_fp.c",
             .intent = "a thread-local address read while its owner still runs"},
            {.path = "tests/fixtures/concurrency/thread-local/tls_read_after_helper_join.c",
             .intent = "a helper's join ends the thread, and its thread-local with it (#89)",
             .threadLocalEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-local/tls_pointer_reassigned_no_fp.c",
             .intent = "a pointer that also receives heap memory is not known to reach a dead thread-local"},
            {.path = "tests/fixtures/concurrency/thread-local/"
                     "tls_read_after_joins_on_both_branches.c",
             .intent = "joins on both branches end the thread and its thread-local (#122); the "
                       "missing join is #143, the race is gone (#113)",
             .missingJoin = 1, .threadLocalEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-local/tls_read_after_failed_join_race.c",
             .intent = "where the join failed the thread and its thread-local may still live "
                       "(#122)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/thread-local/tls_read_after_successful_join.c",
             .intent = "where the join succeeded the thread-local has ended with its thread (#122)",
             .threadLocalEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-local/"
                     "tls_read_before_thread_started_no_fp.c",
             .intent = "a read before the thread starts is not after its end (#122)"},

            // --- imported thread-local fixtures (Nihil, 91e7431; #50) ---
            {.path = "tests/fixtures/concurrency/thread-local/c_tls_dangling_ptr.c",
             .intent = "main reads and writes a thread-local through the address its joined thread published",
             .threadLocalEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-local/cpp_tls_destructor_race.cpp",
             .intent = "thread-local constructors and main race on active_count",
             .dataRace = 2,
             .racingSymbol = "_ZL12active_count"},

            // --- rules that do not exist yet: pinned as silent -----------------------------
            {.path = "tests/fixtures/concurrency/memory-barrier/missing_memory_barrier.c",
             .intent = "no rule models memory ordering yet; the plain accesses still race",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/thread-escape/fork_thread_race.c",
             .intent = "forking while a thread runs, never collecting the child, and racing on "
                       "the global besides",
             .dataRace = 1, .forkAfterThread = 1, .unreapedChild = 1},
            {.path = "tests/fixtures/concurrency/data-race/cpp_race_std_async.cpp",
             // The race is real — the fixture exists for it — and whether it is seen depends on
             // how the standard library implements std::async. libstdc++ builds it on a
             // std::thread the analyzer recognizes, so the race surfaces there; libc++ does not.
             // Pinned as a minimum rather than split by platform, since neither answer is wrong.
             .intent = "std::async is only reachable through the thread some libraries build it "
                       "on",
             .countsAreMinimums = true},

            // --- contained thread phases (#39) ---
            {.path = "tests/fixtures/concurrency/data-race/data_race_seq_join_inside_helper.c",
             .intent = "two calls bind different entries and each joins before returning"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_seq_template_two_phases.cpp",
             .intent = "template trampoline entries are contained by their helper calls",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/data_race_joined_loop_phases.c",
             .intent = "join every array element before the next phase; retain both intra-phase races",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/data_race_joined_vector_phases.cpp",
             .intent = "join a fixed-size vector range before the next phase; retain intra-phase races",
             .dataRace = 2,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/data_race_unjoined_helper_phases.c",
             .intent = "a helper that returns with a live thread cannot sequence its callers",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/data_race_detached_helper_phases.c",
             .intent = "detach resolves ownership but does not complete the worker",
             .dataRace = 3},
            {.path = "tests/fixtures/concurrency/data-race/data_race_conditional_helper_join.c",
             .intent = "one unjoined path prevents a contained-entry summary",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/data_race_incomplete_join_loop.c",
             .intent = "a shortened join range leaves a worker concurrent with the next phase; "
                       "main's final read races with the workers left running (#113)",
             .dataRace = 4,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/data_race_conditional_join_loop.c",
             .intent = "a conditional join does not discharge every array element; main's final "
                       "read races with the workers left running (#113)",
             .dataRace = 4,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/data_race_overlapping_helper_context.c",
             .intent = "one sequential context cannot hide another live instance of the same entry",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/data_race_nested_joined_helpers.c",
             .intent = "entry bindings and completion propagate through nested helpers"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_early_break_join_loop.c",
             .intent = "an early break prevents full join-range coverage; main's final read races "
                       "with the workers left running (#113)",
             .dataRace = 4,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/data_race_replaced_handle_loop.c",
             .intent = "overwriting one handle invalidates an otherwise matching join range; "
                       "main's final read races with the workers left running (#113)",
             .dataRace = 4,
             .missingJoin = 1},

            {.path = "tests/fixtures/concurrency/data-race/data_race_helper_handle_mutation.c",
             .intent = "an opaque call can replace the handle before its join; containment is unknown",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/data_race_helper_dynamic_handle_index.c",
             .intent = "wildcard storage-group indices do not prove the same handle was joined",
             .dataRace = 1},

            // --- a std::thread moved into a vector and joined through it (#162) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_joined_no_fp.cpp",
             .intent = "the loop joining a vector ends the thread push_back moved into it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_member_thread_joined_no_fp.cpp",
             .intent = "a loop over a vector member of a local object ends its threads",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_member_after_other_member_joined_no_fp.cpp",
             .intent = "a vector member after another member is ended by its join loop",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_member_after_other_vector_member_joined_no_fp.cpp",
             .intent = "another vector member's uses leave the joined thread vector alone",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_member_threads_joined_race.cpp",
             .intent = "threads of a joined vector member still race with each other",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_member_thread_written_before_join_race.cpp",
             .intent = "main's write before the member's join loop races with its thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_member_thread_other_member_joined_race.cpp",
             .intent = "a loop joining the other vector member ends none of this one's threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_member_thread_taken_out_by_method_race.cpp",
             .intent = "a method taking the thread out of the member leaves it running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_member_thread_taken_out_through_returned_object_race.cpp",
             .intent = "a thread taken out through the object a method returns stays running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_joined_through_arrow_no_fp.cpp",
             .intent = "an iterator loop calling it->join() ends the threads of the vector",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_written_before_arrow_join_race.cpp",
             .intent = "main's write before the it->join() loop races with the thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_through_arrow_race.cpp",
             .intent = "threads joined through it->join() still race with each other",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_partly_joined_through_arrow_race.cpp",
             .intent = "an it->join() loop from begin() + 1 leaves the first thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_arrow_join_failure_caught_race.cpp",
             .intent = "a round going on past a failed it->join() leaves its thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_other_vector_joined_through_arrow_race.cpp",
             .intent = "an it->join() loop over another vector ends none of this one's threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_below_constant_no_fp.cpp",
             .intent = "a loop joining below the count of threads moved in ends them all",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_below_constant_race.cpp",
             .intent = "threads joined below their count still race with each other",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_written_before_join_below_constant_race.cpp",
             .intent = "main's write before the join below a constant races with the threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_below_smaller_constant_race.cpp",
             .intent = "a join loop below fewer than the threads moved in leaves one running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_appended_past_counted_loop_race.cpp",
             .intent = "a thread moved in past the counted loop is not joined below its count",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_join_below_constant_failure_caught_race.cpp",
             .intent = "a round going on past a failed join below a constant leaves its thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_built_from_other_vector_joined_below_constant_race.cpp",
             .intent = "a vector built from another holds more than its loop moves in",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_inserted_in_nested_loop_joined_below_constant_race.cpp",
             .intent = "a counted loop run twice moves in twice its count",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_joined_in_batches_no_fp.cpp",
             .intent = "each round of a loop joins the vector it fills before the next one",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_joined_and_cleared_in_batches_no_fp.cpp",
             .intent = "one vector filled, joined and cleared each round ends its threads",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_in_batches_race.cpp",
             .intent = "the threads of one round still race with each other",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_written_before_batch_join_race.cpp",
             .intent = "main's write before a round's join races with the round's thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_inserted_after_batch_join_race.cpp",
             .intent = "a thread moved in after a round's join loop runs past the last round",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_appended_during_join_loop_below_read_size_race.cpp",
             .intent = "threads appended past a size read before the join loop are not joined",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_joined_through_back_no_fp.cpp",
             .intent = "joining back() ends the only thread moved into the vector",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_joined_through_front_no_fp.cpp",
             .intent = "joining front() ends the only thread moved into the vector",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_back_joined_after_second_race.cpp",
             .intent = "back() joins the idle second thread moved in, not the first",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_front_joined_after_second_race.cpp",
             .intent = "front() joins the idle first thread moved in, not the second",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_written_before_back_join_race.cpp",
             .intent = "main's write before joining back() races with its thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_swapped_out_before_back_join_race.cpp",
             .intent = "a thread swapped out of back() is not the one its join ends",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_back_join_failure_caught_race.cpp",
             .intent = "going on past a failed join of back() leaves its thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_front_of_moved_in_vector_joined_race.cpp",
             .intent = "front() of a vector built from another is not the thread moved in",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_back_kept_swapped_before_join_race.cpp",
             .intent = "the element back() reads, swapped before its join, ends another thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_back_insertion_failure_caught_race.cpp",
             .intent = "a push_back that throws leaves back() on the thread moved in before",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_emplaced_temporary_joined_no_fp.cpp",
             .intent = "the loop joining a vector ends the thread emplace_back moved into it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_local_moved_in_joined_no_fp.cpp",
             .intent = "a local moved into the vector with std::move is ended by its loop",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_index_joined_no_fp.cpp",
             .intent = "an index loop below the size ends the threads moved into the vector",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_phases_no_fp.cpp",
             .intent = "a phase whose thread is joined through its vector precedes the next",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_written_before_join_race.cpp",
             .intent = "the thread moved into the vector runs until the loop joins it",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_partly_joined_race.cpp",
             .intent = "an index loop from 1 does not end the thread moved in at 0",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_detached_race.cpp",
             .intent = "a loop detaching the vector's threads ends none of them",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_join_failure_caught_race.cpp",
             .intent = "a join whose exception the round catches ends nothing past the loop",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_out_again_race.cpp",
             .intent = "a thread moved out of the vector again escapes its join loop",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_swapped_out_race.cpp",
             .intent = "a thread swapped out of the vector escapes its join loop",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_other_vector_joined_race.cpp",
             .intent = "a loop joining another vector ends none of this one's threads",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_on_one_path_race.cpp",
             .intent = "a thread moved into the vector on one path only is not ended by it",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_moved_in_loop_joined_race.cpp",
             .intent = "threads moved into the vector in a loop race with each other only",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_swapped_before_insertion_race.cpp",
             .intent = "a local whose thread was swapped out moves another thread in",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_insertion_failure_caught_race.cpp",
             .intent = "a push_back whose exception is caught may move nothing in",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_after_join_loop_race.cpp",
             .intent = "a thread moved in after the join loop is not ended by it",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_swapped_in_join_loop_race.cpp",
             .intent = "an element swapped before its join is not the thread moved in",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_into_derived_container_race.cpp",
             .intent = "a push_back of the program's own, hiding std::vector's, inserts nothing",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_into_vector_of_other_namespace_race.cpp",
             .intent = "a vector outside std, whose push_back detaches, inserts nothing",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_joined_below_other_bound_race.cpp",
             .intent = "an index loop below a bound other than the size may stop short",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_joined_below_helper_bound_race.cpp",
             .intent = "an index loop below a helper's count other than the size may stop short",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_aliased_parameter_race.cpp",
             .intent = "a vector the function does not own may lose its threads",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_exchanged_by_helper_race.cpp",
             .intent = "a helper swapping the local's thread out before push_back hides the writer",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_moved_in_join_loop_break_race.cpp",
             .intent = "a join loop that may break ends nothing past it",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_swapped_out_by_block_laid_out_after_insertion_race.cpp",
             .intent = "a swap laid out after push_back but run before it is a second taker",
             .dataRace = 1,
             .requiresCxx20 = true},
            // --- a vector of std::thread handed to a function joining every thread of it ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_by_helper_no_fp.cpp",
             .intent = "a helper joining every thread of the vector handed to it ends them",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_by_destructor_no_fp.cpp",
             .intent = "the destructor of the object holding the vector ends its threads",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_written_before_helper_join_race.cpp",
             .intent = "main's write before the helper's join races with the threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_inserted_after_helper_join_race.cpp",
             .intent = "a thread moved in after the helper's join is not joined by it",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_taken_out_by_helper_race.cpp",
             .intent = "a thread the helper takes out before its loop is not joined",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_taken_out_through_aliased_parameter_race.cpp",
             .intent = "a helper taking a thread out through a second reference to the vector",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_taken_out_through_returned_alias_race.cpp",
             .intent = "a helper taking a thread out through a returned reference to the vector",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_popped_beside_returned_alias_race.cpp",
             .intent = "a helper popping the vector empty detaches through a returned reference",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_by_helper_given_count_no_fp.cpp",
             .intent = "a constant handed beside the vector is no alias of it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_helper_join_failure_caught_race.cpp",
             .intent = "a helper going on past a failed join leaves its thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_helper_joins_on_one_path_race.cpp",
             .intent = "a helper returning early on one path joins nothing there",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_member_threads_joined_by_destructor_no_fp.cpp",
             .intent = "a destructor joining a vector lying past another member ends its threads",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_in_member_detached_by_destructor_race.cpp",
             .intent = "a destructor joining one member vector ends none of the other's threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_taken_out_before_helper_join_race.cpp",
             .intent = "a thread taken out of the vector before the helper's join is not joined",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_helper_joins_below_constant_race.cpp",
             .intent = "a helper joining below a constant may leave threads of the vector",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_started_after_helper_join_in_loop_race.cpp",
             .intent = "a thread started after the helper's join in each round outlives the loop",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_started_after_helper_join_in_round_race.cpp",
             .intent = "a thread started after the helper's join runs during its round",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_started_after_helper_join_in_round_race.cpp",
             .intent = "two threads started after the helper's join run together in their round",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_insertion_failure_caught_before_helper_join_race.cpp",
             .intent = "a push_back that throws leaves its thread out of the helper's join",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            // --- a vector's whole range handed to a function joining each element of it ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_by_for_each_no_fp.cpp",
             .intent = "std::for_each with a joining lambda over the whole vector ends its threads",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_by_range_template_no_fp.cpp",
             .intent = "a template joining each element of the whole range it is handed ends them",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_by_helper_for_each_no_fp.cpp",
             .intent = "a helper handing its vector's whole range to std::for_each ends its threads",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_written_before_for_each_join_race.cpp",
             .intent = "main's write before std::for_each joins the threads races with them",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_for_each_over_first_only_race.cpp",
             .intent = "std::for_each over the first element only leaves the second thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_for_each_over_other_vector_race.cpp",
             .intent = "std::for_each over another vector ends none of this one's threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_for_each_over_empty_range_race.cpp",
             .intent = "std::for_each from begin() to begin() joins none of the threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_for_each_join_failure_caught_race.cpp",
             .intent = "a lambda going on past a failed join leaves its thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_range_template_skipping_first_race.cpp",
             .intent = "a template stepping past the first element leaves its thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_range_template_returning_early_race.cpp",
             .intent = "a template returning early on one path joins nothing there",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_swapped_through_iterator_copy_race.cpp",
             .intent = "a template swapping a thread out through a copy of its iterator",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_swapped_through_begin_before_range_join_race.cpp",
             .intent = "a thread swapped out through begin() before the range is joined",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_swapped_through_vector_handed_with_range_race.cpp",
             .intent = "a function handed the vector with its range swaps a thread out",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            // --- a member function a pointer-to-member names, called on each thread (c03) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_by_for_each_mem_fn_no_fp.cpp",
             .intent = "std::for_each with std::mem_fn of join over the whole vector ends its threads",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_by_stored_mem_fn_no_fp.cpp",
             .intent = "a std::mem_fn of join kept in a variable ends the threads std::for_each hands it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_joined_through_member_pointer_helper_no_fp.cpp",
             .intent = "a helper calling the pointer-to-member it is handed joins with &std::thread::join",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_moved_joined_through_member_pointer_helper_no_fp.cpp",
             .intent = "a thread moved into its variable is joined through a pointer-to-member (#196)",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_moved_written_before_member_pointer_join_race.cpp",
             .intent = "a moved thread joined through a pointer-to-member after main writes races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_written_before_for_each_mem_fn_race.cpp",
             .intent = "main's write before std::for_each joins through std::mem_fn races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_detached_by_for_each_mem_fn_race.cpp",
             .intent = "std::mem_fn of detach applied to every thread leaves them running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_for_each_mem_fn_contexts_race.cpp",
             .intent = "each call of one std::for_each instantiation applies its own member",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_for_each_mem_fn_chosen_member_race.cpp",
             .intent = "a member chosen at run time between join and detach joins nothing for sure",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_for_each_mem_fn_reassigned_race.cpp",
             .intent = "a std::mem_fn object reassigned to detach before it is applied joins nothing",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_for_each_mem_fn_skipping_first_race.cpp",
             .intent = "std::mem_fn of join applied past the first element leaves its thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_for_each_mem_fn_join_failure_caught_race.cpp",
             .intent = "a join through std::mem_fn whose failure is caught may leave its thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_detached_through_member_pointer_helper_race.cpp",
             .intent = "a helper calling the pointer-to-member it is handed detaches with detach",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_joined_through_member_pointer_wrapper_no_fp.cpp",
             .intent = "a wrapper handing &std::thread::join to a pointer-to-member call joins",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_joined_through_two_member_pointer_wrappers_no_fp.cpp",
             .intent = "a wrapper of that wrapper joins too",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_detached_through_member_pointer_wrapper_race.cpp",
             .intent = "a wrapper handing &std::thread::detach to that call leaves the thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_pointer_retargeted_through_alias_race.cpp",
             .intent = "a pointer-to-member retargeted through a second reference names detach",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_pointer_retargeted_recursively_race.cpp",
             .intent = "a pointer-to-member a recursive helper retargets names detach",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_pointer_with_base_adjustment_race.cpp",
             .intent = "a pointer-to-member adjusted to another base joins that base's thread only",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_virtual_member_pointer_race.cpp",
             .intent = "a virtual member called through its pointer runs the override, which detaches",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            // --- a thread whose handle lies in a local's member, base or member array (#206) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_joined_through_member_pointer_no_fp.cpp",
             .intent = "a member moved in and joined through a pointer-to-member ends its thread",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_at_offset_joined_through_member_pointer_no_fp.cpp",
             .intent = "a member past its holder's start is joined through a pointer-to-member",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_base_joined_through_member_pointer_no_fp.cpp",
             .intent = "a std::thread base joined through a pointer-to-member ends its thread",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_array_joined_by_loop_no_fp.cpp",
             .intent = "a loop joining every slot of a member array ends the threads moved in",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_handed_off_after_join_no_fp.cpp",
             .intent = "a member swapped away only after its join was joined all the same",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_mutated_before_written_no_fp.cpp",
             .intent = "a swap of the member before its move leaves the moved thread to the join",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_written_before_join_race.cpp",
             .intent = "a member joined only after main writes races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_swapped_between_race.cpp",
             .intent = "a member swapped between its move and its join leaves the reader running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_handed_off_between_race.cpp",
             .intent = "a holder member function swapping the thread before the join races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_handed_off_on_branch_race.cpp",
             .intent = "a swap on one branch before the join leaves the reader running there",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_this_escaped_by_constructor_race.cpp",
             .intent = "a holder its constructor lets escape may change before the join",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_handed_to_unknown_function_race.cpp",
             .intent = "a holder handed to an undefined function may lose its thread first",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_mutated_through_pointer_copy_race.cpp",
             .intent = "a swap through a pointer copy of the holder before the join races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_array_mutated_at_loop_head_race.cpp",
             .intent = "a swap dominating each store but run again before the joins races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_array_member_handed_to_its_threads_race.cpp",
             .intent = "workers handed their holder may rewrite a handle main joins",
             .dataRace = 2,
             .missingJoin = 2,
             .threadArgumentEscape = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_joined_by_wrapper_swapping_first_race.cpp",
             .intent = "a wrapper swapping the member before calling join waits for another thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_pointer_with_base_adjustment_reordered_race.cpp",
             .intent = "the adjustment alone tells the join reaches the other base's thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_joined_by_forwarded_swapping_wrapper_race.cpp",
             .intent = "a wrapper reached through a forwarding function swaps the member first",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_joined_by_function_fixing_swapping_wrapper_race.cpp",
             .intent = "a function fixing join for a wrapper that swaps the member first races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_joined_by_wrapper_swapping_returned_alias_race.cpp",
             .intent = "a wrapper swapping the member through a returned alias races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_swapped_through_returned_alias_race.cpp",
             .intent = "a swap through the holder an identity function returns races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_swapped_through_alias_taken_before_move_race.cpp",
             .intent = "a swap through an alias of the holder taken before the move races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_joined_by_wrapper_swapping_aliased_parameter_race.cpp",
             .intent = "a wrapper swapping the member through another parameter races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_joined_by_forwarded_aliased_swapping_wrapper_race.cpp",
             .intent = "that alias forwarded to the wrapper by another function races too",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            // --- a member function joining a member, called through a pointer-to-member (#195) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_joined_through_member_pointer_no_fp.cpp",
             .intent = "a member function joining its object's thread ends it, called by pointer",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_at_offset_joined_through_member_pointer_no_fp.cpp",
             .intent = "a member past its object's start is joined by that member function",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_joined_through_forwarded_member_pointer_no_fp.cpp",
             .intent = "that pointer-to-member forwarded to the wrapper still joins",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_joining_through_helper_no_fp.cpp",
             .intent = "the member's offset composes with the join of a helper it is handed to",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_sub_object_member_function_joined_by_member_pointer_no_fp.cpp",
             .intent = "a sub-object's offset composes with the one its member function joins at",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_joining_sub_object_no_fp.cpp",
             .intent = "offsets compose through the member function of a sub-object it calls",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_joining_other_member_created_after_race.cpp",
             .intent = "a member function joining the other member leaves the reader's running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_joining_other_member_created_before_race.cpp",
             .intent = "so does it when the reader's member is the last stored before the join",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_written_before_member_pointer_join_race.cpp",
             .intent = "a member function joining only after main writes races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_joining_on_one_path_race.cpp",
             .intent = "a member function joining on one path only leaves the reader running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_swapping_before_join_race.cpp",
             .intent = "a member function swapping the thread away before its join races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_detaching_through_member_pointer_race.cpp",
             .intent = "a member function detaching the thread leaves it running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_other_base_member_function_joined_by_member_pointer_race.cpp",
             .intent = "the other base's member function joins that base's thread only",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_joining_variable_slot_race.cpp",
             .intent = "a member function joining a slot a member selects is not a known join",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_loop_joining_other_member_race.cpp",
             .intent = "a loop's member-function join at an offset is no join of the first threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_helper_swapping_after_its_join_race.cpp",
             .intent = "a swap past a helper's join still precedes the member function's own join",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_helper_swapping_before_its_join_race.cpp",
             .intent = "so does a swap before the helper's join",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_swapping_between_joins_race.cpp",
             .intent = "a swap between the member function's two joins races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_helper_joining_other_member_first_no_fp.cpp",
             .intent = "joining the other member in a helper, then its own, ends both threads",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_helper_swapping_in_catch_after_its_join_race.cpp",
             .intent = "a swap in a catch past a helper's join still precedes the own join",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_helper_catching_after_its_join_no_fp.cpp",
             .intent = "a catch past a helper's join that leaves the object alone ends both",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_restarting_after_join_race.cpp",
             .intent = "a member function starting its thread again past its join races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_restarting_other_after_join_race.cpp",
             .intent = "so does one starting another entry there",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_forwarded_restarting_after_join_race.cpp",
             .intent = "so does that pointer-to-member forwarded to the wrapper",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_restarting_through_helper_race.cpp",
             .intent = "so does a restart in a helper the member function hands its thread to",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_restarting_through_function_pointer_race.cpp",
             .intent = "so does a restart through a function pointer held in a local",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_calling_through_function_pointer_no_fp.cpp",
             .intent = "a function pointer to a function starting no thread keeps the join",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_restarting_through_reassigned_pointer_race.cpp",
             .intent = "so does a restart through a pointer whose callee is unknown",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_member_function_starting_pthread_through_pointer_race.cpp",
             .intent = "so does a start through a pointer to pthread_create",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            // --- a pthread_t joined through a pointer to it, or as a member (#213) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_member_joined_through_member_pointer_no_fp.cpp",
             .intent = "a member function joining a pthread_t member, called by pointer, ends it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_member_at_zero_joined_through_member_pointer_no_fp.cpp",
             .intent = "so does one joining the member at the start of its object",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_member_copied_then_joined_through_member_pointer_no_fp.cpp",
             .intent = "so does one joining a local copy of the member",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_helpers_joining_through_pointer_in_loop_no_fp.cpp",
             .intent = "a loop of helpers joining the pthread_t they point to ends every thread",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_member_pointer_joining_other_member_race.cpp",
             .intent = "a member function joining the other pthread_t member leaves the reader",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_member_pointer_overwriting_then_joining_race.cpp",
             .intent = "one overwriting the handle before joining it waits for another thread",
             .dataRace = 1,
             .missingJoin = 2,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_member_pointer_joining_on_one_path_race.cpp",
             .intent = "one joining on one path only may leave the reader running",
             .dataRace = 1,
             .missingJoin = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_helpers_by_pointer_loop_stopping_short_race.cpp",
             .intent = "that loop of helpers stopping one slot short leaves the last reader",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_member_pointer_joining_stale_copy_race.cpp",
             .intent = "a member function joining a copy of the other member leaves the reader",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_restarted_before_join_race.c",
             .intent = "a callee starting into the handle before its join joins another thread",
             .dataRace = 2,
             .missingJoin = 1,
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_member_rewritten_by_its_thread_before_join_race.cpp",
             .intent = "a member function joining a handle its thread may rewrite ends nothing",
             .dataRace = 3,
             .missingJoin = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            // --- two entries ordered in one place and run beside each other in another (#224) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_started_again_beside_other_race.c",
             .intent = "an entry started again beside another one ordered before it races with it",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_started_by_other_entry_race.c",
             .intent = "so does an entry the other entry starts itself",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entries_ordered_by_helpers_then_overlapping_race.c",
             .intent = "so do entries helpers order, once started at the same time",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_started_again_by_helper_beside_other_race.c",
             .intent = "so does an entry a helper starts again beside the other",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entries_ordered_once_no_fp.c",
             .intent = "entries ordered once and never started again never run at once"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entries_ordered_through_helpers_no_fp.c",
             .intent = "nor do entries helpers start and join one after another"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entries_ordered_by_worker_started_twice_race.c",
             .intent = "an order a worker gives holds in one worker, not across two",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entries_ordered_at_each_level_of_recursion_race.c",
             .intent = "nor across the levels of a recursion",
             .dataRace = 2,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_started_again_through_select_race.c",
             .intent = "an entry started again through a select is still weighed",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_started_again_through_entry_array_race.c",
             .intent = "so is one started again through an array of entries",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_started_by_recursive_thread_entry_race.c",
             .intent = "and one a recursive thread entry starts, which no caller expands",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entries_ordered_by_root_called_indirectly_race.c",
             .intent = "an order a function gives holds not where a pointer calls it",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entries_ordered_by_helper_also_called_indirectly_race.c",
             .intent = "even one also called directly, and so no root",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_thread_left_by_exception_caught_in_helper_race.cpp",
             .intent = "a call whose exception a helper catches does not end its thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared"},
            // --- a thread handed the storage holding its own handle (#201) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_handed_its_storage_writing_value_joined_no_fp.c",
             .intent = "a thread handed its handle's storage and writing elsewhere ends at its join"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_handed_pointer_away_from_handle_joined_no_fp.c",
             .intent = "so does one handed a pointer into that storage away from the handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_rewriting_handle_in_its_storage_race.c",
             .intent = "a thread replacing its own handle is not ended by a join of that handle",
             .dataRace = 3,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_child_rewriting_handle_in_parent_storage_race.c",
             .intent = "nor is one whose child replaces it, though its own accesses show nothing",
             .dataRace = 2,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_grandchild_rewriting_handle_in_storage_race.c",
             .intent = "nor one whose grandchild replaces it",
             .dataRace = 2,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_child_started_through_callee_rewriting_handle_race.c",
             .intent = "nor one whose child, started by a function it calls, replaces it",
             .dataRace = 2,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_rewriting_handle_through_callee_race.c",
             .intent = "nor one replacing it through a function it calls; main's join of spare "
                       "against the call's whole effect is not pinned",
             .dataRace = 3,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared",
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_handing_storage_to_unknown_function_race.c",
             .intent = "nor one handing the storage to a function the unit does not define",
             .dataRace = 3,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_letting_its_storage_escape_race.c",
             .intent = "nor one letting the storage's address escape",
             .dataRace = 2,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_handed_pointer_onto_handle_race.c",
             .intent = "nor one handed a pointer into the storage at the handle, writing there",
             .dataRace = 3,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_handed_pointer_chosen_at_run_time_race.c",
             .intent = "nor one handed a pointer whose place in the storage a condition picks",
             .dataRace = 2,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_child_of_handed_thread_on_unresolved_entry_race.c",
             .intent = "nor one handing it on to a child on an entry read from a variable",
             .dataRace = 2,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_join_result_written_into_handle_in_storage_race.c",
             .intent = "nor one making a join write its result over the handle",
             .dataRace = 2,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_handing_storage_to_declared_reader_race.c",
             .intent = "nor one handing the storage to a declared function that only reads it",
             .dataRace = 3,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_handed_on_to_detached_child.c",
             .intent = "a thread handing its handle's storage on may leave it in use past its join",
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_restarted_by_helper_read_before_second_join_race.c",
             .intent = "a helper's join before the thread it leaves running does not end it, and "
                       "ends the one main started (#201)",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_restarted_on_entry_parameter_rewriting_handle_race.c",
             .intent = "a restarted thread on a handed entry rewriting its handle races with main; "
                       "its race with run #233 tracks is not pinned",
             .dataRace = 2,
             .missingJoin = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_restarted_on_other_entry_parameter_race.c",
             .intent = "a restarted thread on a handed entry races with main, not the joined one; "
                       "its race with run #233 tracks is not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_handed_safe_and_rewriting_entries_race.c",
             .intent = "a helper handed an entry rewriting its handle leaves it running past its "
                       "join, whatever another call hands it",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restarted_thread_handed_pointer_chosen_at_run_time_race.c",
             .intent = "a thread handed a pointer a condition may point at its handle's storage is "
                       "not ended by a join of that handle",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_handed_its_storage_read_back_from_memory_race.c",
             .intent = "nor one handed the storage's address read back from memory",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_writing_its_storage_at_unknown_place_race.c",
             .intent = "nor one writing the storage at a place a variable picks",
             .dataRace = 3,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_restarted_by_external_helper_on_rewriting_entry_race.c",
             .intent = "a helper other units may call, handed an entry rewriting its handle, "
                       "leaves it running; its race with run #233 tracks is not pinned",
             .dataRace = 2,
             .missingJoin = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_external_helper_joined_no_fp.c",
             .intent = "a helper other units may call ends its thread at a join when it hands the "
                       "thread nothing of its handle's storage"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_handed_pointer_read_from_memory_joined_no_fp.c",
             .intent = "a pointer read from memory leads nowhere near a local the address of which "
                       "goes nowhere, so the join ends the thread"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_handed_storage_holding_handle_first_joined_no_fp.c",
             .intent = "a handle declared first has the first field's bytes, which a write of the "
                       "value leaves alone"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_replacing_handle_declared_first_in_its_storage_race.c",
             .intent = "a thread replacing its handle declared first is not ended by its join",
             .dataRace = 2,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_started_with_attributes_in_its_storage_no_fp.c",
             .intent = "the attributes a thread is started with, stored beside its handle, hand "
                       "it nothing: its join ends it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_started_with_attributes_in_its_local_storage_no_fp.c",
             .intent = "nor do they in a local object"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_handed_storage_holding_its_attributes_writing_value_no_fp.c",
             .intent = "a thread also handed that storage, writing only its value, is still ended "
                       "by its join"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_handed_storage_holding_its_attributes_replacing_handle_race.c",
             .intent = "one replacing its handle there is not, whatever attributes it is started "
                       "with",
             .dataRace = 3,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_starting_child_with_attributes_in_its_storage_no_fp.c",
             .intent = "a child started with the attributes of its parent's storage is handed "
                       "nothing of it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_child_started_with_attributes_in_parent_storage_rewriting_handle_"
                     "race.c",
             .intent = "a child also handed that storage, replacing its parent's handle, keeps "
                       "the parent running past its join",
             .dataRace = 2,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_joining_child_held_in_its_storage_no_fp.c",
             .intent = "a handle read out of the storage and joined by value names a thread, not "
                       "the storage"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_detaching_child_held_in_its_storage_no_fp.c",
             .intent = "nor does one detached by value"},
            // --- a thread whose handle a callee fills again, then has joined ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_refilled_in_callee_then_joined_by_nested_helper_race.c",
             .intent = "a join made once a callee has filled the handle again waits for the new "
                       "thread: the first runs on beside what follows that join; main outliving it, "
                       "unreported, is not pinned",
             .dataRace = 2,
             .missingJoin = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_refilled_in_callee_then_nested_helper_starts_handed_entry_race.c",
             .intent = "nor does that join order the first thread before one started past it",
             .dataRace = 1,
             .missingJoin = 1,
             .countsAreMinimums = true},
            // --- a thread a callee joins before starting another on its handle (#201) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_joined_then_restarted_by_callee_no_fp.c",
             .intent = "a callee joining the thread its caller started before starting another on "
                       "the handle ends the first at that join (#201)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_joined_then_restarted_through_outer_helper_no_fp.c",
             .intent = "so does a function the callee hands the object on to"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_writing_between_its_join_and_its_restart_no_fp.c",
             .intent = "what the callee writes between its join and its start runs beside neither "
                       "thread"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_joined_by_nested_helper_before_callee_restart_no_fp.c",
             .intent = "nor does what a function handed the object writes past its join, made before "
                       "the callee fills the handle again"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_writing_before_its_join_and_its_restart_race.c",
             .intent = "what the callee writes before its join runs beside the thread it then "
                       "joins; the race of run with itself, false (#252), is not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_overwriting_handle_before_its_join_and_restart_race.c",
             .intent = "a callee overwriting the handle before its join waits for another thread, "
                       "and the first runs on; main outliving it, unreported, is not pinned",
             .dataRace = 2,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_swapping_handle_before_its_join_and_restart_race.c",
             .intent = "so does one swapping it with another thread's",
             .dataRace = 2,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_rewriting_handle_through_alias_before_its_join_race.c",
             .intent = "so does one overwriting it through a second pointer to the object",
             .dataRace = 2,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_starting_into_handle_before_its_join_race.c",
             .intent = "a callee starting a thread into the handle before its join waits for that "
                       "thread, and the first runs on",
             .dataRace = 2,
             .missingJoin = 1,
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_refilling_handle_then_joining_by_nested_helper_race.c",
             .intent = "so does one handing the handle it filled again to a function that joins it",
             .dataRace = 2,
             .missingJoin = 1,
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_starting_another_thread_before_its_join_race.c",
             .intent = "a thread the callee starts before its join runs beside the one it then joins",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_joining_on_one_path_before_its_restart_race.c",
             .intent = "a callee joining on one path only leaves the first thread running on the "
                       "other; that thread, never joined there and outliving main, unreported, is "
                       "not pinned",
             .dataRace = 2,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_restarting_without_joining_race.c",
             .intent = "a callee starting into the handle without joining it leaves the first thread "
                       "running; main outliving it, unreported, is not pinned",
             .dataRace = 2,
             .missingJoin = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_rewriting_handle_joined_then_restarted_by_callee_race.c",
             .intent = "a thread replacing its own handle is not ended by the callee's join of it; "
                       "that thread never joined, unreported, is not pinned",
             .dataRace = 3,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_reporting_join_status_read_on_failure_race.c",
             .intent = "a callee's join that failed ended nothing: main's read on that branch races "
                       "with the thread; the race of run with itself, false (#253), is not pinned",
             .dataRace = 1,
             .threadArgumentEscape = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_swapped_and_joined_on_path_that_never_returns_race.c",
             .intent = "the thread is taken to end at the callee's join alone: a function "
                       "overwriting the handle and joining it on a path that exits waits for "
                       "another; the missing join of the spare thread, false (#255), is not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            // --- ... unless the callee may change the handle before a join of it has waited ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_exit_path_helper_overwriting_then_joining_handle_race.c",
             .intent = "a helper overwriting the handle on a path of the callee that exits joins "
                       "another thread: what it writes runs beside the first; the race of run with "
                       "itself (#256) and the spare's missing join (#255), false, are not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_exit_path_overwriting_handle_joined_by_helper_race.c",
             .intent = "so does a helper joining the handle the callee overwrote there; the same "
                       "two false diagnostics are not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_failed_join_path_helper_overwriting_then_joining_handle_race.c",
             .intent = "so does one overwriting it past the callee's own join that failed; the "
                       "same two false diagnostics are not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_exit_path_publishing_handle_overwritten_by_thread_race.c",
             .intent = "so does one joining a handle a thread overwrote through the address the "
                       "callee published there; the race of run with itself (#256) and the spare's "
                       "missing join, false, are not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_exit_path_helper_overwriting_handle_through_outer_helper_race.c",
             .intent = "nor is the thread followed through a function calling such a callee; the "
                       "same two false diagnostics are not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_exit_path_overwriting_handle_read_past_helper_join_race.c",
             .intent = "the callee's own write of the handle is enough, the helper changing nothing; "
                       "the same two false diagnostics are not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_exit_path_overwriting_handle_past_join_of_other_handle_race.c",
             .intent = "a join of another handle the object holds waited for another thread: a "
                       "change past it still comes while the first runs; the same two false "
                       "diagnostics are not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_exit_path_helper_joining_other_handle_overwriting_handle_race.c",
             .intent = "nor does a function joining that other handle before it overwrites this "
                       "one cover its change; the same two false diagnostics are not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_exit_path_helper_joining_other_handle_then_joining_this_one_race.c",
             .intent = "nor when that function itself calls the helper joining this handle, so "
                       "that nothing the callee does past it is left to weigh; the same two false "
                       "diagnostics are not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_exit_path_overwriting_handle_past_join_of_other_object_race.c",
             .intent = "nor does a join of another object's thread, made through another parameter "
                       "with the handle at the same place in it; the same two false diagnostics "
                       "are not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_exiting_on_path_changing_nothing_no_fp.c",
             .intent = "a callee exiting on a path where it changes nothing of the object still "
                       "ends the first thread at its join"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_changing_then_exiting_past_its_join_no_fp.c",
             .intent = "so does one writing the object and exiting once its join has waited"},
            // --- ... and taking a lock in that storage (#201) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_locking_first_field_of_its_storage_no_fp.c",
             .intent = "a typed lock declared first in its handle's storage leaves the handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_locking_field_after_its_handle_no_fp.c",
             .intent = "so does one past the handle, at a nonzero offset"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_trylocking_its_storage_no_fp.c",
             .intent = "so does a trylock"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_rwlocking_its_storage_no_fp.c",
             .intent = "so does a read-write lock, taken for writing and for reading"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_locking_its_storage_through_helper_no_fp.c",
             .intent = "so does a lock helpers take in the whole object they are handed"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_locking_its_storage_through_lock_helper_no_fp.c",
             .intent = "so does the typed lock handed to helpers locking what they are given"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_locking_nested_guard_through_helper_no_fp.c",
             .intent = "a helper's lock in a guard nested past the handle lies where the guard does"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_threads_locking_their_storage_through_helper_no_fp.c",
             .intent = "two threads taking the lock of the storage of both handles through a helper "
                       "race on neither the lock nor what it guards"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_locking_local_storage_joined_by_helper_no_fp.c",
             .intent = "a typed lock in a local storage joined through a helper leaves the handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_locking_its_storage_racing_on_value_race.c",
             .intent = "data written under the lock still races with an unlocked read",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_locking_in_its_storage_and_replacing_handle_race.c",
             .intent = "a thread taking a lock in its storage and replacing its handle there is not "
                       "ended by a join of that handle",
             .dataRace = 3,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_handing_its_lock_to_unknown_function_race.c",
             .intent = "nor is one handing its lock's address to code the unit does not define",
             .dataRace = 2,
             .threadArgumentEscape = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_thread_waiting_with_predicate_replacing_handle_race.cpp",
             .intent = "nor one whose wait runs a predicate, no lock operation, replacing the handle",
             .dataRace = 3,
             .racingSymbol = "_ZL6shared"},
            // --- ... and whatever its callers hand it (#241) ---
            // Each shape twice, every thread joined once: joining the identifier saved under a gate,
            // only the handle races; swapping the handles under a lock, only the read of shared
            // past the join races.
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_external_function_joining_on_aliasing_parameters_saved_id_race.c",
             .intent = "a function with external linkage starting and joining the thread on two "
                       "parameters its only call makes one object: the saved identifier joined, "
                       "only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_external_function_joining_on_aliasing_parameters_race.c",
             .intent = "a function with external linkage starting and joining the thread on two "
                       "parameters its only call makes one object: the handles swapped under the "
                       "lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_external_restart_hands_aliasing_parameter_saved_id_race.c",
             .intent = "a helper with external linkage restarting the thread on a parameter its "
                       "only call makes the handle's object: the saved identifier joined, only "
                       "the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_external_restart_hands_aliasing_parameter_race.c",
             .intent = "a helper with external linkage restarting the thread on a parameter its "
                       "only call makes the handle's object: the handles swapped under the lock, "
                       "only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_address_in_unread_local_aliasing_parameters_saved_id_race.c",
             .intent = "a function whose address a local never called through keeps, starting and "
                       "joining the thread on one object: the saved identifier joined, only the "
                       "handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_function_address_in_unread_local_aliasing_parameters_race.c",
             .intent = "a function whose address a local never called through keeps, starting and "
                       "joining the thread on one object: the handles swapped under the lock, "
                       "only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_starting_and_joining_on_aliasing_parameters_saved_id_race.c",
             .intent = "a function starting and joining the thread on two parameters its call "
                       "makes one object: the saved identifier joined, only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_function_starting_and_joining_on_aliasing_parameters_race.c",
             .intent = "a function starting and joining the thread on two parameters its call "
                       "makes one object: the handles swapped under the lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_handle_helper_hands_parameter_aliasing_it_saved_id_race.c",
             .intent = "a global's handle, the thread handed a parameter the caller makes that "
                       "global: the saved identifier joined, only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_global_handle_helper_hands_parameter_aliasing_it_race.c",
             .intent = "a global's handle, the thread handed a parameter the caller makes that "
                       "global: the handles swapped under the lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_through_global_pointer_handed_to_thread_saved_id_race.c",
             .intent = "a handle past a global pointer, the thread handed the pointer read again: "
                       "the saved identifier joined, only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_through_global_pointer_handed_to_thread_race.c",
             .intent = "a handle past a global pointer, the thread handed the pointer read again: "
                       "the handles swapped under the lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_through_global_pointer_read_again_after_a_call_saved_id_race.c",
             .intent = "a handle past a global pointer, read again after a call that may change "
                       "it: the saved identifier joined, only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_through_global_pointer_read_again_after_a_call_race.c",
             .intent = "a handle past a global pointer, read again after a call that may change "
                       "it: the handles swapped under the lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_heap_handle_through_global_pointer_handed_to_thread_saved_id_race.c",
             .intent = "a heap handle past a global pointer, the thread handed the pointer read "
                       "again: the saved identifier joined, only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_heap_handle_through_global_pointer_handed_to_thread_race.c",
             .intent = "a heap handle past a global pointer, the thread handed the pointer read "
                       "again: the handles swapped under the lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_handed_handle_and_its_object_thread_rewrites_handle_saved_id_race.c",
             .intent = "a helper handed a handle and the object it lies in apart: the saved "
                       "identifier joined, only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_helper_handed_handle_and_its_object_thread_rewrites_handle_race.c",
             .intent = "a helper handed a handle and the object it lies in apart: the handles "
                       "swapped under the lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_hands_thread_global_caller_passes_as_handle_object_saved_id_race.c",
             .intent = "a helper handing a global its caller passes as the handle's object: the "
                       "saved identifier joined, only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_helper_hands_thread_global_caller_passes_as_handle_object_race.c",
             .intent = "a helper handing a global its caller passes as the handle's object: the "
                       "handles swapped under the lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_two_frames_down_handed_handle_and_its_object_saved_id_race.c",
             .intent = "a helper two frames down handed a handle and its object apart: the saved "
                       "identifier joined, only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_helper_two_frames_down_handed_handle_and_its_object_race.c",
             .intent = "a helper two frames down handed a handle and its object apart: the "
                       "handles swapped under the lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_after_join_reads_pointer_joined_thread_rewrote_saved_id_race.c",
             .intent = "a pointer the helper reads after joining a thread that pointed it at the "
                       "task: the saved identifier joined, only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_restart_after_join_reads_pointer_joined_thread_rewrote_race.c",
             .intent = "a pointer the helper reads after joining a thread that pointed it at the "
                       "task: the handles swapped under the lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_hands_thread_parameter_aliasing_handle_object_saved_id_race.c",
             .intent = "a helper handing its thread a parameter its caller makes the handle's "
                       "object: the saved identifier joined, only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_restart_hands_thread_parameter_aliasing_handle_object_race.c",
             .intent = "a helper handing its thread a parameter its caller makes the handle's "
                       "object: the handles swapped under the lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_hands_thread_pointer_read_from_handle_object_saved_id_race.c",
             .intent = "a helper handing its thread a pointer read in the object, which holds its "
                       "own address: the saved identifier joined, only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_restart_hands_thread_pointer_read_from_handle_object_race.c",
             .intent = "a helper handing its thread a pointer read in the object, which holds its "
                       "own address: the handles swapped under the lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_hands_interior_pointer_to_handle_saved_id_race.c",
             .intent = "a helper handing its thread a pointer to its handle, the first of an array "
                       "of two: the saved identifier joined, only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_restart_hands_interior_pointer_to_handle_race.c",
             .intent = "a helper handing its thread a pointer to its handle, the first of an array "
                       "of two: the handles swapped under the lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_one_call_down_hands_aliasing_parameter_saved_id_race.c",
             .intent = "the restarting helper reached through one more function handing both "
                       "parameters on: the saved identifier joined, only the handle races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_restart_one_call_down_hands_aliasing_parameter_race.c",
             .intent = "the restarting helper reached through one more function handing both "
                       "parameters on: the handles swapped under the lock, only shared races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_reads_pointer_an_unjoined_thread_rewrites_saved_id_race.c",
             .intent = "a pointer a thread still running may point at the task, read by the "
                       "helper: the saved identifier joined, only the handle and the pointer race",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_restart_reads_pointer_an_unjoined_thread_rewrites_race.c",
             .intent = "a pointer a thread still running may point at the task, read by the "
                       "helper: the handles swapped under the lock, only shared and the pointer "
                       "race",
             .dataRace = 2},
            // --- ... and what the thread writes aside, the code without a body it runs, the copies
            // of its identifier, and the copies of the frame's address (#241) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_external_global_handle_thread_calls_library_function_no_fp.c",
             .intent = "a library function names no global of the program"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_external_global_handle_thread_calls_unknown_function_race.c",
             .intent = "a function without a body here may write a global another unit names",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_in_global_thread_writes_its_other_field_no_fp.c",
             .intent = "a write of another field of the global holding the handle misses its bytes"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_through_global_pointer_thread_counts_atomically_no_fp.c",
             .intent = "an atomic update through a global keeps no copy of its address"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_through_global_pointer_thread_handed_atomic_counter_no_fp.c",
             .intent = "an atomic update through the pointer a thread is handed keeps no copy of "
                       "it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_called_in_loop_returns_identifier_joined_once_race.c",
             .intent = "an identifier a call in a loop returns, read from a local only the helper "
                       "names, names the last thread only",
             .dataRace = 2,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_copying_identifier_in_loop_returns_last_copy_race.c",
             .intent = "an identifier copied in a loop right after each creation names the last "
                       "thread only",
             .dataRace = 2,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_handle_in_external_global_thread_calls_unknown_function_race.c",
             .intent = "callers are asked whether a parameter may be a global another unit names",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_returned_identifier_never_joined_race.c",
             .intent = "receiving the returned identifier ends no thread",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_returns_identifier_of_thread_it_starts_no_fp.c",
             .intent = "a join of the identifier a helper returns, read from a local only it "
                       "names, ends the thread"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_returns_identifier_thread_may_rewrite_race.c",
             .intent = "a copy of a local the thread is handed may name another thread",
             .dataRace = 2,
             .missingJoin = 2,
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_returns_last_identifier_of_loop_race.c",
             .intent = "an identifier of a thread started in a loop names the last one only",
             .dataRace = 2,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_starting_in_loop_returns_last_saved_identifier_race.c",
             .intent = "an identifier saved in a loop names the last thread only",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_local_handle_address_kept_thread_calls_unknown_function_race.c",
             .intent = "a function without a body here may write a local whose address another "
                       "one keeps",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_address_kept_by_recursive_helper_race.c",
             .intent = "an address a recursion stores at its end may come back",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_object_published_by_atomic_exchange_race.c",
             .intent = "an address an atomic exchange stores may come back",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_swapped_through_global_by_its_thread_race.c",
             .intent = "a thread replacing its handle through the global holding it, not what it "
                       "is handed",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_recursive_helper_hands_one_task_for_both_race.c",
             .intent = "a recursion handing one task for both still lets the thread replace its "
                       "handle",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursive_helper_bumps_handed_counter_no_fp.c",
             .intent = "a parameter met again through a recursion keeps no copy of the address"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_bumping_its_task_through_recursive_helper_no_fp.c",
             .intent = "a helper calling itself on the task it is handed writes no more of it than "
                       "its own accesses"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_recursive_helper_swapping_handle_at_its_end_race.c",
             .intent = "a helper calling itself on the task still swaps the handle at its end",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_recursive_helper_moving_to_task_holding_handle_race.c",
             .intent = "a helper calling itself on the next task reaches the handle that task holds",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_recursive_helper_swapping_its_parameters_race.c",
             .intent = "a helper calling itself with its tasks swapped writes the handle of the "
                       "second",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursive_helper_hands_other_task_no_fp.c",
             .intent = "a recursion handing two distinct tasks makes no thread write its own "
                       "handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursive_helper_starts_two_threads_in_turn_no_fp.c",
             .intent = "a question asked again through a recursion adds nothing to its callers' "
                       "answer"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_returning_saved_identifier_called_in_loop_race.c",
             .intent = "an identifier a call in a loop returns names the last thread only",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_returns_saved_identifier_shared_read_before_join_race.c",
             .intent = "a read of shared before the join of the returned identifier races",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_saved_identifier_join_failure_branch_race.c",
             .intent = "past a failed join of the returned identifier the thread may still run",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_saved_identifier_join_success_branch_race.c",
             .intent = "past a successful join of the returned identifier the thread has ended",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_saved_identifier_returned_through_wrapper_race.c",
             .intent = "the identifier a wrapper returns from the helper ends the thread at its "
                       "join",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_saved_identifier_handle_restarted_before_copy_race.c",
             .intent = "a creation into the handle between the first one and the copy spoils the "
                       "saved copy",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_saved_identifier_other_thread_rewrites_handle_race.c",
             .intent = "another thread writing the handle without the gate spoils the saved copy",
             .dataRace = 2,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_saved_identifier_other_thread_writes_other_field_no_fp.c",
             .intent = "another thread writing another field of the task leaves the saved copy"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_saved_identifier_thread_replaces_global_handle_without_gate_race.c",
             .intent = "the thread writing its handle through a global without the gate spoils the "
                       "saved copy",
             .dataRace = 2,
             .missingJoin = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_global_handle_thread_calls_unknown_function_no_fp.c",
             .intent = "a function of another unit cannot reach a global only this unit names"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_calls_helper_starting_into_global_holding_its_handle_race.c",
             .intent = "a helper the thread calls replaces its handle by starting a thread there",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_starts_another_into_global_holding_its_handle_race.c",
             .intent = "so does the thread starting one into the global holding its handle",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_external_global_handle_thread_sorts_with_unknown_comparator_race.c",
             .intent = "a comparator without a body here, which qsort runs on the thread, may "
                       "write a global another unit names",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_thread_calls_pointer_swapping_its_handle_race.c",
             .intent = "a function called through a pointer may be any of this unit whose address "
                       "is taken",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_thread_calls_weak_function_swapping_its_handle_race.c",
             .intent = "a weak function another unit may replace may still run as this unit has it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_thread_sorts_with_comparator_read_from_memory_race.c",
             .intent = "a comparator read from memory may be any function of this unit whose "
                       "address is taken",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_thread_sorts_with_comparator_swapping_its_handle_race.c",
             .intent = "the comparator qsort runs on the thread may replace its handle",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_global_handle_thread_sorts_with_unknown_comparator_no_fp.c",
             .intent = "a comparator without a body here cannot reach a global only this unit "
                       "names"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_calls_pointer_leaving_its_handle_no_fp.c",
             .intent = "a function called through a pointer that writes nothing leaves the handle "
                       "alone"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_sorts_with_comparator_leaving_its_handle_no_fp.c",
             .intent = "a comparator that only compares leaves the handle alone"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_storing_pointer_read_from_its_object_in_global_peer_swaps_"
                     "handles_race.c",
             .intent = "a pointer read out of the object and put in a global hands the object on",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_storing_its_object_in_itself_through_condition_peer_swaps_"
                     "handles_race.c",
             .intent = "the object's own address chosen by a condition is no pointer read out of it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_thread_moving_neighbours_spare_into_its_handle_no_fp.c",
             .intent = "a handle read out of the tasks and put back in them hands them to no one"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_copying_pointer_within_next_task_no_fp.c",
             .intent = "a pointer read out of the tasks and put back in them hands them to no one"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_publishing_pointer_within_its_object_peer_swaps_handles_race.c",
             .intent = "a peer replacing the handle through a pointer the thread published in its "
                       "object",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_publishing_pointer_through_helper_peer_swaps_handles_race.c",
             .intent = "so does one replacing it through a pointer a helper of the thread published",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_publishing_pointer_peer_started_by_helper_swaps_handles_"
                     "race.c",
             .intent = "so does a peer another function starts",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_publishing_pointer_peer_started_by_helper_writes_other_"
                     "field_no_fp.c",
             .intent = "a peer another function starts writing another field leaves the handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_swapping_handle_through_pointer_its_thread_published_race.c",
             .intent = "the creator replacing the handle through a pointer its thread published",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_caller_of_creator_swapping_handle_through_pointer_thread_published_"
                     "race.c",
             .intent = "the creator's caller replacing the handle through a published pointer it "
                       "keeps in a local",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_helper_swapping_handle_through_pointer_thread_published_"
                     "race.c",
             .intent = "a helper the creator hands the task replacing the handle through the "
                       "pointer published there",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_swapping_handle_through_pointer_helper_returns_race.c",
             .intent = "the creator replacing the handle through a published pointer a helper "
                       "returns",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_swapping_handle_through_copied_task_thread_published_race.c",
             .intent = "the creator replacing the handle through the published pointer its copy "
                       "of the task holds",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_reading_through_pointer_its_thread_published_no_fp.c",
             .intent = "the creator only reading through a pointer its thread published"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_joining_through_self_field_holding_its_task_no_fp.c",
             .intent = "a join through the field the task keeps its own address in waits for the "
                       "thread started through it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_redirecting_self_field_beside_publishing_thread_race.c",
             .intent = "the field pointed elsewhere after keeping the task's address leads the join "
                       "elsewhere",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_starting_thread_through_self_field_before_task_holds_itself_no_fp.c",
             .intent = "a thread started through the self field before the writer starts replaces "
                       "no handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_writing_through_self_field_before_starting_writer_no_fp.c",
             .intent = "what main writes through the self field before the writer starts replaces "
                       "no handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_replacing_writer_handle_through_self_field_race.c",
             .intent = "a thread started through the self field after the writer replaces its "
                       "handle",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_jumping_back_to_replace_writer_handle_race.c",
             .intent = "a start written before the writer's, run after it, replaces the writer's "
                       "handle",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_copying_self_field_before_task_holds_itself_no_fp.c",
             .intent = "copies taken before the task holds its own address do not lead back to it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_redirecting_self_field_through_copy_taken_after_own_address_race.c",
             .intent = "a copy of the field taken once it holds the task's address redirects the "
                       "join",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_redirecting_self_field_through_task_copy_taken_after_own_address_race.c",
             .intent = "a copy of the task taken once it holds its own address redirects the join",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_redirecting_self_field_through_copy_taken_in_loop_race.c",
             .intent = "a copy a loop takes after the field holds the task's address redirects the "
                       "join",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_redirecting_self_field_through_copy_before_starting_writer_race.c",
             .intent = "a copy of the field taken once it holds the task's address redirects the "
                       "start",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_redirecting_self_field_through_copy_a_loop_takes_before_starting_writer_race.c",
             .intent = "a copy a loop takes once the field holds the task's address redirects the "
                       "start",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_redirecting_self_field_through_task_copy_before_starting_writer_race.c",
             .intent = "a copy of the task taken once it holds its own address redirects the start",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_redirecting_self_field_on_one_path_race.c",
             .intent = "the field pointed elsewhere on one path leads the start elsewhere",
             .dataRace = 1, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_redirecting_self_field_on_one_path_race.c",
             .intent = "a helper pointing the field elsewhere on one path leads the start "
                       "elsewhere",
             .dataRace = 1, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_keeping_own_address_on_one_path_race.c",
             .intent = "the field keeping the task's address on one path only may lead the start "
                       "elsewhere",
             .dataRace = 1, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_keeping_own_address_through_choice_race.c",
             .intent = "the field given the task's address through a choice may lead the start "
                       "elsewhere",
             .dataRace = 1, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_keeping_own_address_at_two_offsets_in_turn_race.c",
             .intent = "the field given two addresses within the object in turn may lead the start "
                       "elsewhere",
             .dataRace = 1, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_joining_through_self_field_of_static_task_no_fp.c",
             .intent = "a static task whose every write keeps its own address in its self field "
                       "leads the join to the writer"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_keeping_static_task_address_on_one_path_race.c",
             .intent = "a static task's self field holding its address on one path only may lead "
                       "the start elsewhere",
             .dataRace = 1, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_redirecting_static_task_self_field_on_one_path_race.c",
             .intent = "a helper pointing a static task's self field elsewhere on one path leads "
                       "the start elsewhere",
             .dataRace = 1, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_redirecting_static_task_through_kept_address_on_one_path_race.c",
             .intent = "a static task's address kept aside lets main point its field elsewhere on "
                       "one path",
             .dataRace = 1, .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_copying_static_task_self_field_before_task_holds_itself_no_fp.c",
             .intent = "copies of a static task's field taken before main, running once, keeps its "
                       "address there lead nowhere back to the task"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_reading_static_task_self_field_before_holding_itself_no_fp.c",
             .intent = "a static task's field read before main, running once, keeps its address "
                       "there holds something else"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_run_twice_comparing_static_task_self_field_copy_no_fp.c",
             .intent = "a copy of a static task's field a function run twice only compares leaves "
                       "the field holding the task's address"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_comparing_self_field_copy_kept_in_local_no_fp.c",
             .intent = "a copy of the self field kept in a local and only compared leaves the field "
                       "holding the task's address"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_joining_through_self_field_moved_by_copy_before_writer_no_fp.c",
             .intent = "a self field moved to another task by a copy before the writer starts, "
                       "and settled, leads the join to the writer"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_joining_through_static_task_field_moved_by_copy_before_writer_no_fp.c",
             .intent = "a static task's field moved the same way in main, which runs once, leads "
                       "the join to the writer"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_run_twice_joining_its_first_writer_race.c",
             .intent = "a function run twice joins its first run's writer before its second starts one",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_returning_early_on_a_constant_between_two_runs_race.c",
             .intent = "a call returning early on a constant between two runs starts no writer",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_returning_early_on_a_global_then_run_again_race.c",
             .intent = "a first run returning early on a static flag starts no writer",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_run_in_two_rounds_of_a_loop_race.c",
             .intent = "a loop of two rounds joins the first round's writer before the second starts one",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_spare_writer_overlapping_a_second_call_race.c",
             .intent = "a spare writer started between two calls runs beside the second call's writer",
             .dataRace = 3},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_spare_writer_overlapping_two_rounds_of_a_loop_race.c",
             .intent = "a spare writer started before a loop of two rounds runs beside both rounds' writers",
             .dataRace = 3},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_starting_a_spare_writer_on_its_early_return_race.c",
             .intent = "a spare writer an early return starts runs beside the next call's writer",
             .dataRace = 3},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_run_three_times_joining_each_writer_race.c",
             .intent = "three runs of a function join each writer through a field rewritten between runs",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_run_in_three_rounds_joining_each_writer_race.c",
             .intent = "three rounds of a loop join each writer through a field rewritten between rounds",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_run_three_times_through_a_helper_race.c",
             .intent = "a function run three times through a helper joins each run's writer",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_run_two_helpers_deep_in_a_loop_race.c",
             .intent = "a function run two helpers deep, in a loop, joins each run's writer",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_run_three_times_joining_a_copy_of_its_writer_race.c",
             .intent = "three runs join a copy of the writer's handle taken after the creation",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_run_three_times_from_a_field_its_initializer_sets_race.c",
             .intent = "a field the initializer points at the other task leads each join to its writer",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_writer_copying_an_identifier_compared_after_two_runs_race.c",
             .intent = "identifiers pthread_equal compares after two runs keep each join on its writer",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_writer_copying_an_identifier_compared_after_three_runs_race.c",
             .intent = "identifiers pthread_equal compares after three runs keep each join on its writer",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_assigning_handle_through_pointer_a_call_returns_race.c",
             .intent = "the creator assigning the handle through what a call handed the published "
                       "pointer returns",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_handing_published_pointer_to_reading_thread_no_fp.c",
             .intent = "a peer started on the published pointer only reading through it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_started_into_handle_its_task_leads_to_no_fp.c",
             .intent = "the creation filling the handle a pointer in the task leads to is no "
                       "replacement"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_swapping_handle_through_self_field_of_published_pointer_"
                     "race.c",
             .intent = "the creator replacing the handle through a pointer read through the "
                       "published one",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_handing_on_local_holding_published_pointer_race.c",
             .intent = "a helper handed the local the published pointer is kept in replacing the "
                       "handle through it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_keeping_published_pointer_in_global_race.c",
             .intent = "the creator replacing the handle through the published pointer a global "
                       "keeps",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_handing_published_pointer_to_helper_assigning_handles_"
                     "race.c",
             .intent = "a helper handed the published pointer assigning the handle through it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_handing_on_local_holding_published_pointer_to_assigning_"
                     "helper_race.c",
             .intent = "a helper handed the local the published pointer is kept in assigning the "
                       "handle through it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_handing_self_field_of_published_pointer_to_assigning_"
                     "helper_race.c",
             .intent = "a helper handed a pointer read through the published one assigning the "
                       "handle through it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_creator_assigning_handle_of_holder_a_published_pointer_leads_to_"
                     "race.c",
             .intent = "the handle of a holder the published pointer leads to, assigned through a "
                       "pointer read through it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_moving_neighbours_spare_into_its_handle_without_lock_no_fp.c",
             .intent = "a handle moved within the tasks without the lock, no other thread writing "
                       "the thread's own"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_handle_rewritten_between_creation_and_helper_join.c",
             .intent = "a write of the handle between the creation and the helper's join",
             .missingJoin = 1,
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_helper_reads_task_address_back_before_its_join.c",
             .intent = "an address the helper reads back before its own join may rewrite the "
                       "handle",
             .missingJoin = 1,
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_joined_by_helper_returning_compared_identifier_no_fp.c",
             .intent = "an identifier a joining helper returns is not the frame's address"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_task_address_read_back_before_helper_join.c",
             .intent = "an address read back from memory before the helper's join may rewrite the "
                       "handle",
             .missingJoin = 1,
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_task_address_read_back_by_thread_before_join.c",
             .intent = "an address a thread reads back from a global may rewrite the handle "
                       "before the join",
             .missingJoin = 1,
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_thread_started_before_helper_join_rewrites_handle.c",
             .intent = "a thread handed the frame before the join may rewrite the handle",
             .dataRace = 1,
             .missingJoin = 1,
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_thread_started_before_helper_join_writes_other_field_no_fp.c",
             .intent = "a thread handed the frame that writes another field leaves the helper's "
                       "join"},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_thread_stores_task_address_and_rewrites_through_it.c",
             .intent = "a thread reading back the address it stored may rewrite the handle before "
                       "the join",
             .missingJoin = 1,
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/thread-escape/"
                     "thread_argument_thread_stores_task_address_main_reads_it_back.c",
             .intent = "an address a thread stores, read back before the join, may rewrite the "
                       "handle",
             .missingJoin = 1,
             .threadArgumentEscape = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_after_join_hands_pointer_read_from_object_no_fp.c",
             .intent = "a pointer read after joining a thread that writes nothing is what the "
                       "caller left there"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_after_join_reads_pointer_joined_thread_left_no_fp.c",
             .intent = "so is one read after joining a thread that writes elsewhere in the "
                       "object"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_join_result_written_into_field_read_next_no_fp.c",
             .intent = "but not one a join writes the thread's result into"},
            // --- a handle filled once on either branch of a recursion ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursion_starting_once_on_either_branch_no_fp.c",
             .intent = "a recursion either recursing or starting the thread fills its handle once"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursion_starting_again_after_its_recursive_call_race.c",
             .intent = "one starting the thread after its recursive call fills it twice",
             .dataRace = 2},
            // --- ... the handle under a lock, so that only the read past the join races ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_global_handle_thread_handed_pointer_read_from_global_race.c",
             .intent = "a global pointer to the handle's global hands the thread its own "
                       "handle",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_thread_handed_pointer_a_call_returns_race.c",
             .intent = "so does the pointer a call returns",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_in_global_object_through_local_pointer_race.c",
             .intent = "so does a global pointer to the object a local pointer reaches the "
                       "handle through",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_caller_keeps_address_in_global_race.c",
             .intent = "so does a global the caller keeps the handle's object in",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_function_caller_calls_keeps_address_race.c",
             .intent = "or a function the caller calls",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_callee_keeps_address_before_creation_race.c",
             .intent = "or the helper itself, before the creation",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_undefined_function_may_keep_address_race.c",
             .intent = "or a function this unit does not define",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_address_in_local_written_twice_race.c",
             .intent = "so does a local written twice, the handle's object on one path",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_address_returned_by_function_race.c",
             .intent = "or returned by a function",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_through_field_pointer_thread_handed_it_race.c",
             .intent = "so does the object a field pointer reaches the handle through",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_through_field_pointer_other_field_same_object_race.c",
             .intent = "or another field pointing to the same object",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_external_global_handle_address_read_from_memory_race.c",
             .intent = "so does a pointer read from memory to a global other units may name",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_global_handle_address_in_pointer_initializer_race.c",
             .intent = "or to a global whose address initialises a pointer",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_static_helper_one_call_of_two_with_one_object_race.c",
             .intent = "a static helper is judged on each of its calls, one handing one object",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_helper_called_through_address_with_one_object_race.c",
             .intent = "and on its calls through its address",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_function_called_through_global_pointer_with_one_object_race.c",
             .intent = "a call through an address kept in a global may hand it anything",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_read_in_parameter_thread_handed_global_pointer_race.c",
             .intent = "what a caller left in a parameter's object and a pointer read from a "
                       "global are one object when a caller makes them so",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_read_in_parameter_thread_handed_other_task_no_fp.c",
             .intent = "a pointer read from a global holds an address only where the unit stores "
                       "it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_global_read_twice_around_its_write_race.c",
             .intent = "two reads of a global around a write to it are two pointers",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_global_read_twice_around_a_local_write_no_fp.c",
             .intent = "two reads of a global around a write to a local are one pointer"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_callee_writes_parameter_object_before_reading_it_race.c",
             .intent = "a read of a parameter's object after the function writes it is not "
                       "what the caller left",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_caller_writes_parameter_object_before_the_call_race.c",
             .intent = "nor after the caller writes its own parameter's object before the call",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_callee_writes_other_object_before_reading_it_no_fp.c",
             .intent = "a write the bytes read lie apart from leaves what the caller left"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_caller_writes_other_object_before_the_call_no_fp.c",
             .intent = "so does such a write of the caller before the call"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_handle_weak_function_may_keep_address_race.c",
             .intent = "a weak function may be replaced by one keeping the address",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_weak_thread_entry_may_be_replaced_race.c",
             .intent = "a weak thread entry may be replaced by one rewriting the handle",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_hands_thread_another_object_no_fp.c",
             .intent = "the helper handing its thread another object leaves the handle alone"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_starting_and_joining_on_distinct_parameters_no_fp.c",
             .intent = "so does the function joining the thread itself, handed two objects"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_one_call_down_hands_another_object_no_fp.c",
             .intent = "so does the helper reached through one more function"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_handle_helper_hands_parameter_of_another_global_no_fp.c",
             .intent = "a global's handle is apart from another global a parameter brings"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_hands_thread_another_global_than_handle_object_no_fp.c",
             .intent = "a parameter's handle is apart from a global its caller does not pass"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_through_global_pointer_thread_handed_nothing_no_fp.c",
             .intent = "a thread handed nothing cannot reach its handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_handle_thread_handed_pointer_read_from_memory_no_fp.c",
             .intent = "a pointer read from memory designates no global whose address no code "
                       "keeps"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_hands_handle_object_to_thread_writing_nothing_no_fp.c",
             .intent = "a thread writing nothing through what it is handed leaves the handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_external_restart_hands_another_object_no_fp.c",
             .intent = "a unit analysed alone takes its own calls of a function with external "
                       "linkage for all"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_restart_whose_address_is_kept_hands_another_object_no_fp.c",
             .intent = "a thread a call starts runs on what that call hands, whatever else may "
                       "call the helper"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_handed_handle_object_thread_writing_value_no_fp.c",
             .intent = "a thread writing another field of the object its handle lies in leaves "
                       "the handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_two_frames_down_thread_writing_another_field_no_fp.c",
             .intent = "so does it two frames down"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_handed_handle_and_another_object_no_fp.c",
             .intent = "a handle and another object handed apart to a helper are two objects"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_caller_keeps_another_object_address_in_global_no_fp.c",
             .intent = "a pointer read from a global designates only an object whose address is "
                       "kept"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_called_by_caller_keeps_another_object_address_no_fp.c",
             .intent = "so it does when a function the caller calls keeps the address"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_pointer_handle_thread_writing_value_no_fp.c",
             .intent = "two reads of one global pointer give one object, whose handle the thread "
                       "leaves alone"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_reading_handle_object_thread_writing_value_no_fp.c",
             .intent = "a pointer a helper reads in the object it is handed is the one its caller "
                       "stored there"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_reading_handle_and_thread_objects_in_two_fields_no_fp.c",
             .intent = "two pointers read there are the two objects its caller stored"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_external_global_handle_thread_handed_pointer_read_no_fp.c",
             .intent = "a unit analysed alone takes its own code for all the code keeping a "
                       "global's address"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_handle_thread_handed_heap_object_no_fp.c",
             .intent = "a fresh allocation is no global"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_external_function_joining_on_distinct_parameters_no_fp.c",
             .intent = "the function with external linkage joining its thread, handed two objects "
                       "by its only call: the calls other units make are not runs of this unit"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_function_address_in_unread_local_distinct_parameters_no_fp.c",
             .intent = "so does the one whose address a local never called through keeps"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_thread_locking_std_mutex_in_its_storage_no_fp.cpp",
             .intent = "a std::mutex beside a pthread handle leaves the handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_thread_trying_shared_mutex_in_its_storage_no_fp.cpp",
             .intent = "so does a std::shared_mutex, tried and taken shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_locking_std_mutex_beside_its_std_thread_no_fp.cpp",
             .intent = "a std::mutex beside the std::thread joined through it leaves the thread"},
            // --- a handle a later run of its function replaces: no race where the function runs once,
            // one where it runs twice, three past that (#241) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_body_of_one_round_no_fp.c",
             .intent = "a loop of one round makes one run, in its body",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_body_of_two_rounds_race.c",
             .intent = "a loop of two rounds makes two runs, in its body",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_test_of_no_round_no_fp.c",
             .intent = "a loop of no round makes one run, in its test",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_test_of_one_round_race.c",
             .intent = "a loop of one round makes two runs, in its test",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_test_of_two_rounds_race.c",
             .intent = "a loop of two rounds makes three runs, in its test",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_step_of_two_rounds_race.c",
             .intent = "a loop of two rounds makes two runs, in its step",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_run_three_times_race.c",
             .intent = "a cycle goto builds, which no loop stands for, repeats its call",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_a_goto_cycle_enters_again_race.c",
             .intent = "a loop a goto cycle enters again repeats its call",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_one_of_two_exclusive_calls_no_fp.c",
             .intent = "two calls on two branches make one run",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_two_calls_in_turn_race.c",
             .intent = "two calls in a row make two runs",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_external_function_called_once_race.c",
             .intent = "an external function called once here may be called again elsewhere",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_cycle_of_one_block_raised_past_its_exit_race.c",
             .intent = "a counter raised as the test leaves on it stays the next time",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_started_lower_on_input_race.c",
             .intent = "the lower of two starting values, stored last, bounds the loop",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_started_higher_on_input_race.c",
             .intent = "the lower of two starting values, stored first, bounds the loop",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_cycle_of_one_block_raising_before_its_read_race.c",
             .intent = "a cycle of one block raising its counter before the read makes two runs",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_cycle_of_one_block_staying_on_one_race.c",
             .intent = "a cycle of one block staying on the value of its first raise makes two "
                       "runs",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_cycle_of_one_block_leaving_on_a_value_passed_race.c",
             .intent = "a cycle of one block leaving on a value its first raise passed bounds "
                       "nothing",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_do_while_loop_race.c",
             .intent = "a do-while loop makes one run more than its test stays",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_a_break_test_bounds_race.c",
             .intent = "a break on the counter bounds the loop below its own test",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_a_break_test_bounds_on_one_branch_race.c",
             .intent = "a break on the counter some rounds avoid bounds nothing",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_do_while_loop_entered_again_race.c",
             .intent = "a do-while loop entered again past the value it leaves on bounds nothing",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_branch_past_the_step_of_a_loop_race.c",
             .intent = "a call on a branch past the step makes no more runs than the two rounds",
             .dataRace = 1,
             .missingJoin = 1},
            // --- ... run from a cycle goto builds ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_of_one_round_past_an_unrelated_goto_cycle_no_fp.c",
             .intent = "a goto cycle elsewhere in main leaves the one run of a loop of one round",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_two_calls_past_an_unrelated_goto_cycle_race.c",
             .intent = "a goto cycle elsewhere in main leaves two calls their two runs",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_one_call_past_an_unrelated_goto_cycle_no_fp.c",
             .intent = "a goto cycle elsewhere in main leaves a call its one run",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_run_twice_race.c",
             .intent = "a goto cycle entered at the call, whose test lets one more follow, makes "
                       "two runs",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_raising_its_counter_past_the_call_race.c",
             .intent = "a goto cycle raising its counter past the call makes two runs",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_raising_its_counter_before_testing_it_race.c",
             .intent = "a goto cycle raising its counter in its test, before the read, makes two "
                       "runs",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_never_going_round_no_fp.c",
             .intent = "a goto cycle whose test never stays makes one run",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_raising_its_counter_past_three_calls_race.c",
             .intent = "a goto cycle raising its counter past the call up to three makes three "
                       "runs",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_raising_its_counter_on_one_branch_race.c",
             .intent = "a counter raised on one branch only bounds no goto cycle",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_resetting_its_counter_on_input_race.c",
             .intent = "a counter an input resets in a goto cycle makes one run more",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_handing_its_counter_to_unknown_code_race.c",
             .intent = "a counter handed to unknown code bounds no goto cycle",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_with_a_way_out_past_the_call_race.c",
             .intent = "a way out of a goto cycle past the call adds no run to its two",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_branch_in_a_goto_cycle_race.c",
             .intent = "a call on a branch of a goto cycle makes no more runs than its two rounds",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_left_before_its_step_race.c",
             .intent = "a goto cycle left before its step makes a run per outer round",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_left_through_its_test_no_fp.c",
             .intent = "a goto cycle left through its test alone makes one run in three outer "
                       "rounds",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_raised_before_its_first_test_race.c",
             .intent = "a goto cycle entered at its step tests a counter raised once",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_call_repeated_around_the_test_race.c",
             .intent = "a test a way back to the call avoids bounds nothing",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_step_repeated_between_two_tests_race.c",
             .intent = "a step repeated between two tests bounds nothing",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_reset_before_one_of_two_entries_race.c",
             .intent = "a counter set only where a goto enters the cycle, left before its step, "
                       "makes a run per round",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_reset_before_the_other_entry_race.c",
             .intent = "a counter set only where the loop enters the cycle, left before its step, "
                       "makes a run per round",
             .dataRace = 3,
             .missingJoin = 1},
            // --- ... run from loops in one another ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_of_two_rounds_in_a_loop_of_one_race.c",
             .intent = "a loop of two rounds in a loop of one makes two runs",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_of_one_round_in_a_loop_of_two_race.c",
             .intent = "a loop of one round in a loop of two makes two runs",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_inner_loop_never_started_over_no_fp.c",
             .intent = "an inner counter no outer round starts over makes one run in two rounds",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_inner_loop_started_over_on_input_race.c",
             .intent = "an inner counter an input starts over makes a run per outer round",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_of_two_rounds_in_a_loop_of_two_race.c",
             .intent = "a loop of two rounds in a loop of two makes four runs",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_goto_cycle_in_a_loop_of_one_round_race.c",
             .intent = "a goto cycle of two runs in a loop of one round makes two runs",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_of_two_rounds_two_loops_down_race.c",
             .intent = "a loop of two rounds two loops down makes two runs",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_of_one_round_in_an_unbounded_loop_race.c",
             .intent = "a loop of one round in one nothing bounds makes any number of runs",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_call_past_an_inner_loop_race.c",
             .intent = "an inner loop before the call adds no run to the two of the outer one",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_inner_loop_a_break_leaves_in_one_round_no_fp.c",
             .intent = "a break out of an inner loop makes one run in one outer round",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_inner_loop_a_break_leaves_in_two_rounds_race.c",
             .intent = "a break out of an inner loop leaves its counter for the second outer "
                       "round",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_inner_loop_a_break_leaves_in_three_rounds_race.c",
             .intent = "a break out of an inner loop makes a run per outer round",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_inner_loop_never_started_over_in_three_rounds_no_fp.c",
             .intent = "an inner counter that always rises makes one run in three outer rounds",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_inner_loop_a_goto_leaves_race.c",
             .intent = "a goto out of an inner loop makes a run per outer round",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_inner_loop_a_return_leaves_no_fp.c",
             .intent = "a return out of an inner loop comes back to it never",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_break_two_loops_down_in_three_rounds_race.c",
             .intent = "a break two loops down makes a run per round around",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_break_two_loops_down_in_two_rounds_race.c",
             .intent = "a break two loops down makes two runs in two rounds around",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_inner_loop_an_argument_leaves_race.c",
             .intent = "a break an argument decides at each round makes one run more",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_inner_loop_left_through_a_reset_race.c",
             .intent = "a way out that starts the inner counter over makes a run per outer round",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_inner_loop_a_switch_leaves_race.c",
             .intent = "a switch out of an inner loop leaves its counter for the second outer "
                       "round",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_pthread_handle_replaced_from_an_inner_loop_an_exception_leaves_race.cpp",
             .intent = "an exception out of an inner loop makes a run per outer round",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_inner_loop_an_argument_count_leaves_in_two_rounds_race.c",
             .intent = "a break one condition decides for the whole call makes two runs either "
                       "way",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_two_comparisons_of_one_value_leave_race.c",
             .intent = "two comparisons of one value with two constants may differ",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_a_flag_of_each_round_leaves_race.c",
             .intent = "a flag each round stores again is no fixed condition",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_an_inner_loop_a_return_leaves_on_a_changing_value_no_fp.c",
             .intent = "a return on a value each run changes comes back to the loop never",
             .missingJoin = 1},
            // --- an identifier or a global handle filled past, or in, a goto cycle (#241) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_identifier_returned_past_an_unrelated_goto_cycle_no_fp.c",
             .intent = "a goto cycle elsewhere in main leaves the one identifier a call returns"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_identifier_returned_by_a_function_holding_a_goto_cycle_no_fp.c",
             .intent = "a goto cycle before the creation leaves the one identifier a function "
                       "returns"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_handle_filled_past_an_unrelated_goto_cycle_no_fp.c",
             .intent = "a goto cycle before the creation leaves a global handle its one thread"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_handle_filled_by_a_goto_cycle_handed_zero_no_fp.c",
             .intent = "a goto cycle entered at the creation, handed zero, starts one thread"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_handle_filled_by_a_goto_cycle_handed_one_no_fp.c",
             .intent = "a goto cycle entered at its test, handed one, starts one thread"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_handle_filled_by_a_goto_cycle_of_one_value_no_fp.c",
             .intent = "the one value the only call hands over bounds the cycle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_writer_started_before_a_goto_cycle_starting_another_race.c",
             .intent = "a writer the cycle does not start still runs beside the one it does",
             .dataRace = 2,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_identifier_returned_into_a_goto_cycle_joined_once_race.c",
             .intent = "a goto cycle brings out an identifier per run, and one is joined",
             .dataRace = 2,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_identifier_returned_from_a_goto_cycle_joined_once_race.c",
             .intent = "a function returns the last identifier its goto cycle starts",
             .dataRace = 2,
             .missingJoin = 1},
            // --- ... run from a loop left, or a counter followed, through conversions (#267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_left_on_a_narrowed_value_race.c",
             .intent = "a value above one is not once narrowed to a byte: the loop is left, three "
                       "runs",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_kept_on_the_whole_value_no_fp.c",
             .intent = "two tests of the whole value agree: the loop runs the function once",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_left_on_a_byte_of_a_value_race.c",
             .intent = "a value above one has a low byte that is not: the loop is left, three "
                       "runs",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_kept_on_the_same_byte_no_fp.c",
             .intent = "two tests of the same byte agree: the loop runs the function once",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_beside_five_other_tests_no_fp.c",
             .intent = "five tests before the loop leave the two that agree within it their run",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_narrowed_loop_beside_five_other_tests_race.c",
             .intent = "five tests before the loop leave the narrowed one within it its three "
                       "runs",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_counting_in_a_byte_no_fp.c",
             .intent = "a byte counter below one runs the function once",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_counting_past_a_byte_race.c",
             .intent = "a counter from 256 whose low byte is below two runs the function twice",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_bounded_by_a_size_no_fp.c",
             .intent = "a loop over a table of one runs the function once",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_bounded_by_a_size_race.c",
             .intent = "a loop over a table of two runs the function twice",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_bounded_by_a_local_no_fp.c",
             .intent = "a loop bounded by a local holding one runs the function once",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_testing_its_raise_no_fp.c",
             .intent = "a loop comparing its raised counter with one runs the function once",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_do_while_loop_kept_on_one_value_race.c",
             .intent = "a loop raising its counter before a test that stays on one alone runs the "
                       "function twice a round",
             .dataRace = 3,
             .missingJoin = 1},
            // --- a thread started and joined under conditions of one value or of its low byte (#267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_joined_when_a_narrowed_value_holds_race.c",
             .intent = "a join when the value narrowed to a byte holds misses the thread it "
                       "started",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_joined_when_the_same_value_holds_no_fp.c",
             .intent = "a join under the condition of the start waits for the thread"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_joined_when_a_byte_of_a_value_holds_race.c",
             .intent = "a join when one byte of the value holds misses the thread it started",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_joined_when_the_same_byte_holds_no_fp.c",
             .intent = "a join under the condition of the start, one byte of a value, waits"},
            // --- ... run through the functions between it and main (#267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_call_two_helpers_deep_no_fp.c",
             .intent = "a function called once through two helpers runs once",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_in_a_helper_race.c",
             .intent = "two rounds in a helper called once run the function twice",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_over_a_helper_race.c",
             .intent = "three rounds over a helper run the function three times",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_helper_called_in_turn_race.c",
             .intent = "a helper called three times in turn runs the function three times",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_helper_calling_back_race.c",
             .intent = "two helpers calling each other run the function three times",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_three_helpers_race.c",
             .intent = "three helpers each calling it under a test of their own run the function "
                       "three times",
             .dataRace = 3,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_bounded_by_a_parameter_no_fp.c",
             .intent = "a loop up to the one its helper is handed runs the function once",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_replaced_from_a_loop_bounded_by_a_parameter_race.c",
             .intent = "a loop up to the two its helper is handed runs the function twice",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_writing_through_self_field_before_its_only_start_no_fp.c",
             .intent = "what a helper called once writes before it starts the writer replaces no "
                       "handle",
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_replacing_handle_through_self_field_in_its_second_run_race.c",
             .intent = "what a helper writes before the start, in a second run, replaces the "
                       "writer's handle",
             .dataRace = 1,
             .missingJoin = 2},
            // --- a thread started unless what a helper is handed lies where an object does (#267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_started_by_a_helper_handed_a_copy_race.c",
             .intent = "a copy lies elsewhere than the object handed: the writer starts",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_started_by_a_helper_handed_an_address_no_fp.c",
             .intent = "the object's own address handed, nothing starts"},
            // --- a thread a function cannot name, and the other joins it makes (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_recursive_helper_handing_its_task_for_both_race.c",
             .intent = "a recursion handing one task for both lets the writer replace its handle, "
                       "whatever main hands",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_recursive_helper_handing_its_other_task_on_no_fp.c",
             .intent = "a recursion handing both tasks on keeps the writer from its handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_writer_started_two_calls_down_beside_a_join_race.c",
             .intent = "a join of another thread does not end the writer a call leaves unnamed",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_writer_left_unnamed_beside_a_join_race.c",
             .intent = "nor one whose returned identifier main drops",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_writer_started_past_a_join_race.c",
             .intent = "nor a join made before the writer starts",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_writer_identifier_returned_beside_a_join_no_fp.c",
             .intent = "an identifier returned past a join of another thread still names the "
                       "writer"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_writer_asking_for_its_identifier_no_fp.c",
             .intent = "a writer asking for its own identifier writes nothing by it"},
            // --- a local task whose address is kept (#210, #241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_local_task_keeping_its_address_whose_thread_replaces_its_handle_race.c",
             .intent = "main's join may wait for idle where the writer replaces its handle in a "
                       "task keeping its address",
             .dataRace = 2,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_local_task_kept_by_another_whose_thread_replaces_its_handle_race.c",
             .intent = "or in one another task keeps",
             .dataRace = 2,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_local_task_keeping_its_address_whose_thread_writes_another_field_no_fp.c",
             .intent = "a writer of another field of the task ends at main's join"},
            // --- one task handed for two (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_one_task_handed_for_both_starts_two_threads_race.c",
             .intent = "the second start loses the first writer where one task is handed for both",
             .dataRace = 2,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_two_tasks_handed_for_both_starts_joined_race.c",
             .intent = "two tasks hold the two writers main joins",
             .dataRace = 1},
            // --- a handle at the address of its global (#249, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_starting_with_its_handle_written_by_name_no_fp.c",
             .intent = "a writer of another field of a global starting with its handle ends at "
                       "main's join"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_starting_with_its_handle_handed_to_its_thread_no_fp.c",
             .intent = "or one handed that global"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_starting_with_its_handle_exchanged_by_name_race.c",
             .intent = "not one exchanging the handle, which main's join reads",
             .dataRace = 3},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_first_of_two_global_handles_beside_the_one_its_thread_fills_no_fp.c",
             .intent = "a writer filling the second handle of an array leaves the first one"},
            // --- what a writer writes of its global through calls and pointers (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_whose_thread_fills_its_fields_through_calls_no_fp.c",
             .intent = "calls write the field they are handed, or what their body writes, not the "
                       "handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_whose_thread_exchanges_its_handle_through_a_call_race.c",
             .intent = "a call exchanging the handle of the task it is handed is one of the "
                       "writer's writes",
             .dataRace = 3},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_cleared_from_a_field_to_its_end_race.c",
             .intent = "clearing the bytes past a field clears the handle among them",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_written_through_a_static_pointer_no_fp.c",
             .intent = "a static pointer to the task leads to the field written through it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_whose_handle_a_static_pointer_leads_to_race.c",
             .intent = "or to the handle, back from the field it points to",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_handed_to_a_function_named_as_a_library_one_race.c",
             .intent = "a function named as a library one but taking other parameters is another "
                       "unit's",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_local_task_whose_thread_hands_its_fields_to_library_calls_no_fp.c",
             .intent = "library calls and a condition signalled keep nothing of the task and "
                       "write no handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_pointing_to_a_name_its_thread_prints_no_fp.c",
             .intent = "printing or measuring what a field leads to writes nothing"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_text_two_threads_print_no_fp.c",
             .intent = "so two threads may print one text"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_text_printed_while_main_fills_it_race.c",
             .intent = "but not while another one fills it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_count_a_print_stores_race.c",
             .intent = "and a print stores a count where its format says so",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_condition_signalled_through_a_call_beside_a_writer_no_fp.c",
             .intent = "a condition signalled through a call is no write of the task holding it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_written_by_the_call_signalling_its_condition_race.c",
             .intent = "what that call writes itself is",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_lock_destroyed_through_a_call_while_a_writer_takes_it_race.c",
             .intent = "destroying a lock through a call stays an access to the task",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_cleared_while_a_call_signals_its_condition_race.c",
             .intent = "and so does writing over a condition another thread signals",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_condition_handed_itself_through_two_calls_no_fp.c",
             .intent = "waking a condition two calls down touches the condition only"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_condition_handed_itself_through_two_calls_while_cleared_race.c",
             .intent = "which nothing may write over meanwhile",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_semaphore_posted_and_waited_on_through_calls_no_fp.c",
             .intent = "two threads may use one semaphore through calls"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_semaphore_destroyed_through_a_call_while_another_posts_it_race.c",
             .intent = "but not destroy it meanwhile",
             .dataRace = 1},
            // --- a handle one call fills twice, by two names of it (#267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_filled_twice_by_one_call_joined_once_in_a_helper_race.c",
             .intent = "the second start puts its identifier over the first one, which no join "
                       "waits for",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_filled_twice_two_calls_down_joined_once_race.c",
             .intent = "so it does two calls down, and the join still waits for the second thread",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_filled_twice_two_calls_down_then_joined_by_a_function_race.c",
             .intent = "also in the other order, where the function joining it returns before "
                       "main reads",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_filled_twice_by_one_call_beside_another_join_race.c",
             .intent = "a join of another thread does not wait for the first one",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_joined_before_the_same_call_fills_it_again_no_fp.c",
             .intent = "a thread joined before the second start is not put aside by it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_recursive_helper_starting_into_either_of_two_names_no_fp.c",
             .intent = "a recursion exchanging the two names starts one thread"},
            // --- a round longjmp repeats, and names the library shares (#267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_identifier_returned_in_a_round_longjmp_repeats_race.c",
             .intent = "longjmp comes back to the call in the only round: it starts two threads",
             .dataRace = 2,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_kept_by_a_function_named_send_race.c",
             .intent = "a function of another unit named send may keep what it is handed",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_calls_a_function_named_as_the_runtime_s_are_race.c",
             .intent = "and one named pthread_pool_step may write what other units name",
             .dataRace = 1},
            // --- tasks of the heap (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_heap_task_started_and_joined_by_functions_then_freed_no_fp.c",
             .intent = "code of another unit reaches no task that malloc gives and free takes "
                       "back"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_heap_task_keeping_its_own_address_then_freed_no_fp.c",
             .intent = "nor one that keeps its own address"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_heap_task_shown_to_other_units_then_freed_race.c",
             .intent = "but one a pointer other units read leads to",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_local_task_whose_handle_an_allocated_box_leads_to_race.c",
             .intent = "a box from malloc may lead a writer to its own handle",
             .dataRace = 1,
             .missingJoin = 1},
            // --- C++ tasks whose address is kept (#241, #267) ---
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_holding_a_condition_variable_whose_thread_calls_elsewhere_no_fp.cpp",
             .intent = "locks, conditions, guards, constructors and destructors take places in a "
                       "task and keep none",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_holding_a_string_whose_thread_calls_elsewhere_no_fp.cpp",
             .intent = "nor do the members of a std::string, which give some back",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_handed_through_an_inline_function_to_other_units_race.cpp",
             .intent = "an inline function may put the address where other units read it",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_given_back_by_an_inline_function_handed_elsewhere_race.cpp",
             .intent = "or give it back to whoever hands it to them",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_kept_by_name_in_a_map_other_units_read_race.cpp",
             .intent = "and a map of strings keeps the address it is handed beside one",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_address_a_string_carries_race.cpp",
             .intent = "a string filled with the bytes of an address carries it",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_task_whose_thread_prints_its_text_no_fp.cpp",
             .intent = "a print only reads the text a string of the task leads to",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_keeping_its_own_address_whose_thread_prints_its_text_no_fp.cpp",
             .intent = "and not the address the task keeps beside it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_taking_the_lock_of_its_task_with_a_guard_no_fp.cpp",
             .intent = "a guard the writer takes on its task writes the lock only",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_replacing_its_handle_under_a_guard_race.cpp",
             .intent = "and hides no write of the handle made under it",
             .dataRace = 2,
             .missingJoin = 1,
             .requiresCxx20 = true},
            // --- the C++ library held to the part it is handed (#241, #267) ---
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_tasks_whose_threads_print_and_fill_them_no_fp.cpp",
             .intent = "printing or filling parts of a task leaves its handle alone",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_started_by_a_function_whose_thread_prints_its_text_no_fp.cpp",
             .intent = "also where a function fills the handle of the task it is handed",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_kept_task_whose_thread_fills_containers_no_fp.cpp",
             .intent = "what a container gives back is no address of a task no one gave it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_callable_replaces_race.cpp",
             .intent = "but the library runs the code of the program it is handed",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_the_library_swaps_race.cpp",
             .intent = "changes the handle when that is the part",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_vector_leads_to_race.cpp",
             .intent = "keeps the address put in a vector",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_callable_handed_its_address_replaces_race.cpp",
             .intent = "hands the program what a vector holds",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_stream_buffer_replaces_race.cpp",
             .intent = "calls the virtual functions of a class deriving from its own, out of "
                       "sight",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_specialization_replaces_race.cpp",
             .intent = "and does not write the specializations bearing its names",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_call_made_once_replaces_race.cpp",
             .intent = "nor hides what it hands the runtime",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_wait_condition_replaces_race.cpp",
             .intent = "or the condition a wait checks",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_destructor_the_library_calls_replaces_race.cpp",
             .intent = "or the destructor of what it owns",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_caught_exception_replaces_race.cpp",
             .intent = "and an exception of the program runs the program's code",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_thrown_address_leads_to_race.cpp",
             .intent = "or leads to the task when its address is thrown",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            // --- what the C++ library keeps of an address, and where a view leads it (#241, #267) ---
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_listed_task_whose_thread_works_on_its_own_no_fp.cpp",
             .intent = "a list of tasks gives their addresses to no text and no number",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_listed_task_whose_thread_goes_through_the_list_no_fp.cpp",
             .intent = "it gives back those it was handed, to the start of a task",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_list_of_tasks_leads_to_race.cpp",
             .intent = "from which the thread may go to the handle",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_listed_between_braces_whose_thread_counts_no_fp.cpp",
             .intent = "also when it was handed them between braces",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_list_between_braces_leads_to_race.cpp",
             .intent = "where the thread may find the task and its handle",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_counts_a_span_leads_to_no_fp.cpp",
             .intent = "the library writes the counts a view leads to",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_span_leads_to_race.cpp",
             .intent = "and the handle one leads to",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_an_address_the_library_puts_leads_to_race.cpp",
             .intent = "and may put an address there, where no call shows it",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_an_exchanged_pointer_leads_to_race.cpp",
             .intent = "or take one from a pointer that tells no type",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_counts_tied_references_change_no_fp.cpp",
             .intent = "references it holds together lead it to counts",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_tied_references_replace_race.cpp",
             .intent = "or to the handle",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_a_tied_pointer_leads_to_no_fp.cpp",
             .intent = "or give a pointer the address of the task",
             .requiresCxx20 = true},
            // --- where the C++ library goes from an address it keeps (#241, #267) ---
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_list_of_its_bases_leads_to_race.cpp",
             .intent = "to the base of the task a list holds, where the handle lies",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_pointer_to_a_member_leads_to_race.cpp",
             .intent = "to any member a pointer names",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_view_of_its_bytes_leads_to_race.cpp",
             .intent = "to any field through bytes",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_its_owner_leads_to_race.cpp",
             .intent = "to the task its owner noted in it",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_function_called_once_replaces_race.cpp",
             .intent = "to the function it hands the task",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_listed_constant_task_whose_thread_changes_its_text_no_fp.cpp",
             .intent = "and nowhere else from the start of a task, constant or not",
             .requiresCxx20 = true},
            // --- an address that lies where another one leads (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_count_a_pointer_to_its_holder_leads_to_no_fp.c",
             .intent = "a pointer to what holds the task leads to the count written through both"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_a_pointer_to_its_holder_leads_to_race.c",
             .intent = "or to the handle",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_a_listed_holder_leads_to_no_fp.cpp",
             .intent = "also from a list of such objects",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_a_captured_list_leads_to_no_fp.cpp",
             .intent = "or from a lambda that captures the list",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_captured_list_leads_to_race.cpp",
             .intent = "where the thread may find its handle",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_a_registry_leads_to_no_fp.cpp",
             .intent = "or from the function that gives a registry",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_registry_leads_to_race.cpp",
             .intent = "where it may too",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_an_iterator_puts_in_reach_no_fp.cpp",
             .intent = "or where an iterator puts it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_an_iterator_puts_in_reach_race.cpp",
             .intent = "which the thread may read back",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_another_unit_finds_in_a_list_race.cpp",
             .intent = "and another unit too, in a list it names",
             .dataRace = 1,
             .requiresCxx20 = true},
            // --- a field its thread chooses in the task it is handed (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_count_its_thread_chooses_in_its_task_no_fp.c",
             .intent = "a choice of two counts is no handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_its_thread_chooses_in_its_task_race.c",
             .intent = "and one of two handles may be its own",
             .dataRace = 1,
             .missingJoin = 1},
            // --- code of another unit the C++ library runs, on a task that unit may name (#241, #267) ---
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_kept_task_whose_thread_catches_and_sorts_no_fp.cpp",
             .intent = "code of this unit alone runs where the library or a handler calls it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_task_whose_thread_has_the_library_call_another_unit_race.cpp",
             .intent = "the library calls the function of another unit it is handed",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_task_whose_thread_sorts_by_another_unit_race.cpp",
             .intent = "or the one a pointer leads to",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_task_whose_thread_sorts_a_range_by_another_unit_race.cpp",
             .intent = "as an algorithm on ranges is too",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_task_whose_thread_calls_another_unit_callable_race.cpp",
             .intent = "or what a std::function holds",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_task_whose_thread_releases_by_another_unit_race.cpp",
             .intent = "or what an object it owns was given",
             .dataRace = 1,
             .requiresCxx20 = true},
            // --- a pool of workers written by index (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_pool_whose_thread_writes_beside_the_handles_no_fp.c",
             .intent = "the field an index picks in a pool is that field in each worker, not its "
                       "handle"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_pool_whose_thread_replaces_the_handle_an_index_picks_race.c",
             .intent = "and a handle an index picks may be the writer's",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_pool_handed_to_its_thread_no_fp.c",
             .intent = "also where the thread is handed the pool, and a function the worker or "
                       "its name"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_pool_handed_to_its_thread_clearing_a_worker_race.c",
             .intent = "but a function clearing the worker clears its handle",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_pool_whose_thread_prints_and_names_its_workers_no_fp.cpp",
             .intent = "so is the string the library is handed there",
             .requiresCxx20 = true},
            // --- a task the call of the function filling its handle names (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_address_its_start_saves_no_fp.c",
             .intent = "the pointer a function saves of its task leads to the field written "
                       "through it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_a_saved_address_leads_to_race.c",
             .intent = "or to the handle",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_from_another_unit_whose_handle_a_saved_address_leads_to_race.c",
             .intent = "also in a function no call of the unit reaches",
             .dataRace = 1},
            // --- what a writer writes along a pointer it moves or picks (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_whose_thread_walks_its_text_no_fp.c",
             .intent = "a pointer moved along a text, or a copy of any length, keeps to its array"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_whose_thread_walks_all_its_bytes_race.c",
             .intent = "a pointer to the first byte of a task goes over its handle too",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_whose_thread_goes_back_from_an_element_race.c",
             .intent = "and one may go back from an element to the task holding it",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_one_of_two_tasks_counted_through_a_choice_no_fp.c",
             .intent = "a choice of two tasks leads to the same field of either"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_of_one_of_two_tasks_replaced_through_a_choice_race.c",
             .intent = "or to the handle of either",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_a_choice_with_its_argument_leads_to_race.c",
             .intent = "also when the other choice is what the thread is handed",
             .dataRace = 1,
             .missingJoin = 1},
            // --- a thread writing its own handle, whatever joins it (#210, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_local_task_whose_thread_replaces_its_handle_race.c",
             .intent = "main's direct join may wait for idle where the writer replaces its handle",
             .dataRace = 2,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_local_task_whose_thread_is_handed_the_handle_it_replaces_race.c",
             .intent = "also when the thread is handed the address of its handle, inside the task",
             .dataRace = 2,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_local_task_whose_thread_stores_its_identifier_race.c",
             .intent = "its own identifier leaves the handle as it is",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_local_task_whose_thread_stores_its_identifier_then_another_race.c",
             .intent = "another one stored after it does not",
             .dataRace = 2,
             .missingJoin = 1},
            // --- code without a body beside a task whose address is kept (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_keeping_its_address_whose_thread_calls_elsewhere_no_fp.c",
             .intent = "an address the task alone keeps stays out of another unit's reach"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_holding_an_empty_list_from_its_initializer_no_fp.c",
             .intent = "from its initial value on too"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_known_to_a_static_pointer_whose_thread_calls_elsewhere_no_fp.c",
             .intent = "or where a static pointer keeps it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_prepared_started_and_joined_by_functions_other_units_may_call_no_fp.c",
             .intent = "whatever functions other units may call do to the object they are handed"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_holding_a_lock_and_a_condition_whose_thread_calls_elsewhere_no_fp.c",
             .intent = "the runtime alone reads the address of a lock again"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_shown_to_other_units_whose_thread_calls_elsewhere_race.c",
             .intent = "a pointer other units read leads them to the handle",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_kept_for_the_thread_whose_thread_calls_elsewhere_race.c",
             .intent = "and so does a key they read it back with",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_known_to_a_static_pointer_other_units_read_race.c",
             .intent = "or a pointer to where the unit keeps its address",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_handing_its_kept_address_elsewhere_race.c",
             .intent = "or the address the task keeps, handed to them",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_handing_the_address_its_initializer_keeps_race.c",
             .intent = "be it from its initial value",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_handed_from_the_second_place_of_a_table_race.c",
             .intent = "or from a table that holds it from its initial value",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_beside_the_first_place_of_a_table_handed_no_fp.c",
             .intent = "where the first place holds another task"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_handing_the_second_list_one_function_emptied_race.c",
             .intent = "be it kept in the second of two places by one function",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_handing_its_kept_address_from_an_exchange_race.c",
             .intent = "be it read back by an atomic exchange",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_handing_a_record_of_its_address_by_value_race.c",
             .intent = "or handed by value in a record",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_handing_what_a_copy_into_it_returns_race.c",
             .intent = "or handed as what strcpy returns",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_sending_its_kept_address_race.c",
             .intent = "bytes written to a pipe hold the address among them",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_sending_its_text_beside_its_kept_address_no_fp.c",
             .intent = "not those of a text beside it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_copied_with_its_kept_address_race.c",
             .intent = "a copy of the task holds its address too",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_copied_byte_by_byte_with_its_kept_address_race.c",
             .intent = "whichever way it is made",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_kept_in_a_shown_object_through_its_field_race.c",
             .intent = "a field of the task may lead to an object other units name",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_kept_in_one_of_two_objects_race.c",
             .intent = "and a choice of two objects to either",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_shown_through_the_address_of_a_static_pointer_race.c",
             .intent = "a function handed where the address is kept may read it there",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_static_task_returned_by_a_thread_handed_elsewhere_race.c",
             .intent = "so may one handed what a thread brings back",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_whose_handle_a_callback_replaces_race.c",
             .intent = "code of another unit may run back a function this one hands it",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_global_task_whose_count_a_callback_writes_no_fp.c",
             .intent = "which leaves the handle alone where it writes another field"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_filled_by_another_thread_whose_writer_calls_elsewhere_no_fp.c",
             .intent = "but no entry of a thread, which goes to its creation only"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_local_task_known_to_a_static_pointer_joined_by_a_function_other_units_may_call_no_fp.c",
             .intent = "the identifier a join takes from the task is no address of it"},
            // --- storages filled again, and joins of others (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_filled_by_two_calls_joined_once_race.c",
             .intent = "a join of a handle filled twice waits for the second writer only",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_filled_twice_by_a_call_joined_past_it_race.c",
             .intent = "also past the call filling it twice",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_filled_by_two_calls_joined_each_time_no_fp.c",
             .intent = "a join before the handle is filled again ends the first writer"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_joined_then_filled_again_by_a_call_no_fp.c",
             .intent = "and main's the one the call leaves there"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handle_joined_on_one_way_past_the_call_race.c",
             .intent = "a join made on one way only leaves the writer running on the other",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_writer_restarted_past_a_join_of_its_handle_race.c",
             .intent = "a join of the handle made before the writer starts does not end it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_writer_left_unnamed_beside_a_join_of_another_task_race.c",
             .intent = "nor one of another task's handle",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_locked_writers_of_two_tasks_beside_a_join_of_one_race.c",
             .intent = "nor one of the other writer the call started",
             .dataRace = 2},
            // --- a task whose address a table, a queue or an atomic pointer holds (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_count_a_table_leads_to_no_fp.c",
             .intent = "the number telling that a slot is used is no part of the address beside "
                       "it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_a_table_leads_to_race.c",
             .intent = "that address still leads to the handle",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_count_a_queue_leads_to_no_fp.c",
             .intent = "nor is the name of a queue, or the numbers of its ends"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_count_an_atomic_pointer_leads_to_no_fp.c",
             .intent = "an atomic pointer holds the address the processor exchanges as a number"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_an_atomic_pointer_leads_to_race.c",
             .intent = "and leads to the handle",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_a_moved_atomic_pointer_leads_to_race.c",
             .intent = "also once an update moves it",
             .dataRace = 1,
             .missingJoin = 1},
            // --- an address moved in parts, or found past another pointer (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_copied_bytes_lead_to_race.c",
             .intent = "bytes copied one by one may be those of an address",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_halves_of_a_pointer_lead_to_race.c",
             .intent = "so may numbers a union lays over it",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_a_printed_address_leads_to_race.c",
             .intent = "and a text it is printed in",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_a_choice_past_a_pointer_leads_to_race.c",
             .intent = "a place chosen past a pointer the task holds is not known",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_a_function_choosing_twice_leads_to_race.c",
             .intent = "a function handed its own result gives each place it was handed",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_a_pointer_changed_aside_leads_to_race.c",
             .intent = "a static pointer may change through its own address",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_local_handles_a_table_gives_back_race.c",
             .intent = "a function may give back local handles past a pointer to the table that "
                       "holds their address",
             .dataRace = 1,
             .missingJoin = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_local_handles_a_table_leaves_alone_no_fp.c",
             .intent = "or others, which leaves these alone"},
            // --- what the C library runs (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_visible_task_whose_thread_calls_the_c_library_no_fp.c",
             .intent = "functions of the C library run no code of another unit"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_visible_task_whose_handle_a_search_replaces_race.c",
             .intent = "but the function of the program they are handed",
             .dataRace = 1,
             .missingJoin = 1},
            // --- what the C++ library runs, or keeps to run (#241, #267) ---
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_coroutine_replaces_race.cpp",
             .intent = "a thread runs the rest of the coroutine it goes on with",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_new_handler_replaces_race.cpp",
             .intent = "and the function the runtime keeps for an allocation that fails",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_task_whose_thread_works_on_its_values_no_fp.cpp",
             .intent = "tuples, lists and numbers run no code of another unit",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_task_whose_handle_an_assigned_tuple_replaces_race.cpp",
             .intent = "but the assignment of a class of the program",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_task_whose_thread_invokes_a_reference_race.cpp",
             .intent = "or a function another unit chooses, handed by reference",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_task_whose_thread_binds_a_function_no_fp.cpp",
             .intent = "what a call makes is no function it is handed",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_comparison_replaces_race.cpp",
             .intent = "a search runs the comparison of the program",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_an_order_replaces_race.cpp",
             .intent = "and the order it is handed",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            // --- other ways of the C++ library to a task (#241, #267) ---
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_an_optional_and_a_map_lead_to_no_fp.cpp",
             .intent = "a reference to what an optional holds leads to no more",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_an_optional_and_a_map_lead_to_race.cpp",
             .intent = "which leads to the handle",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_memory_resource_leads_to_race.cpp",
             .intent = "the library may keep an address where no operand holds it",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_a_reference_to_a_padded_class_leads_to_no_fp.cpp",
             .intent = "a destructor gives back what each call hands it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_reference_to_a_padded_class_leads_to_race.cpp",
             .intent = "the size a reference tells may leave out what pads its class",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_in_its_bytes_a_reference_leads_to_race.cpp",
             .intent = "bytes may hold what a reference of any size leads to",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_cast_to_its_class_leads_to_race.cpp",
             .intent = "the library converts a pointer to a base into one to the class derived "
                       "from it",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_constant_task_laid_out_as_another_whose_handle_a_cast_leads_to_race.cpp",
             .intent = "also where two classes are laid out alike",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_number_leads_to_race.cpp",
             .intent = "a number the library is handed may be an address",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_address_a_view_of_another_unit_takes_race.cpp",
             .intent = "a view another unit makes leads where it chooses",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_copied_view_leads_to_race.cpp",
             .intent = "the library goes through a view to what holds the address",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_address_a_pointer_of_another_unit_takes_race.cpp",
             .intent = "pointers tied together may be those of another unit",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_joined_task_whose_pointer_a_class_keeps_race.cpp",
             .intent = "a class of the program may keep the pointer it is made from",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_swapped_references_replace_race.cpp",
             .intent = "the library writes what references held together lead to",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_a_kept_exception_leads_to_no_fp.cpp",
             .intent = "the library keeps nothing of what it destroys at exit",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_a_named_holder_leads_to_no_fp.cpp",
             .intent = "the name of an object leads to nothing else it holds",
             .requiresCxx20 = true},
            // --- a table of C++, and what a variadic function is handed (#241, #267) ---
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_an_array_of_slots_leads_to_no_fp.cpp",
             .intent = "a slot as large as a task is none",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_an_array_of_slots_leads_to_race.cpp",
             .intent = "and still leads to the handle of the one it holds",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_a_vector_of_slots_leads_to_no_fp.cpp",
             .intent = "a destructor run at exit puts nothing in a vector",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_an_atomic_of_the_library_leads_to_no_fp.cpp",
             .intent = "that an exchange succeeds is no address",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_a_named_slot_leads_to_no_fp.cpp",
             .intent = "a function the library destroys slots by is handed no task",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_a_list_of_nodes_leads_to_no_fp.cpp",
             .intent = "the number of a node is no part of the address beside it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_numbered_task_whose_handle_a_shared_pointer_leads_to_race.cpp",
             .intent = "a number may end the name of a class",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_derived_task_whose_handle_a_shared_pointer_leads_to_race.cpp",
             .intent = "a class may be laid out as its base",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_derived_task_whose_count_a_list_leads_to_no_fp.cpp",
             .intent = "and a type with no name lay out a class and its base",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_handed_to_a_variadic_function_no_fp.c",
             .intent = "a named parameter of a variadic function is followed"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_a_variadic_function_replaces_race.c",
             .intent = "to the handle it may replace",
             .dataRace = 1,
             .missingJoin = 1},
            // --- a function the thread reaches through a pointer (#241, #267) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_visible_task_whose_thread_calls_through_pointers_no_fp.c",
             .intent = "a parameter, a choice, a table or a static pointer leads to the functions "
                       "it is given"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_a_function_of_a_table_replaces_race.c",
             .intent = "each of which the thread may run",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_a_function_past_its_record_replaces_race.c",
             .intent = "one may write past a pointer it finds in what it is handed",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_a_sort_through_a_pointer_replaces_race.c",
             .intent = "and one of the C library call what it is handed",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_task_whose_handle_the_destructor_of_a_key_replaces_race.c",
             .intent = "the runtime runs the destructor of a key, whichever function hands it "
                       "over",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_visible_task_whose_thread_calls_a_table_of_another_unit_race.c",
             .intent = "a table of another unit leads to any function",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_visible_task_whose_thread_calls_what_another_unit_sets_race.c",
             .intent = "so does a static pointer other units may set",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_chosen_callback_replaces_race.cpp",
             .intent = "the C++ library calls what a variable leads to",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_handle_a_copied_callback_replaces_race.cpp",
             .intent = "or what the bytes copied over it do",
             .dataRace = 1,
             .missingJoin = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_task_whose_thread_runs_code_once_no_fp.cpp",
             .intent = "what the library runs once, or keeps in a promise, is of this unit",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_visible_task_whose_thread_waits_for_a_future_no_fp.cpp",
             .intent = "so is what it runs for a future, and the thread it joins",
             .requiresCxx20 = true},
            // --- the place where the library keeps the address, shown to another unit (#241, #267) ---
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_address_a_reference_into_a_list_shows_race.cpp",
             .intent = "a reference into a list shows the address the list comes to hold",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_address_the_library_hands_elsewhere_race.cpp",
             .intent = "the library hands it to a function of another unit",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_address_a_constructor_shows_race.cpp",
             .intent = "an object the library makes may show itself",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_task_whose_count_a_reference_into_a_list_leads_to_no_fp.cpp",
             .intent = "a reference kept in this unit shows it to no one",
             .requiresCxx20 = true},
            // --- a thread whose entry reaches its spawn as a parameter (#123) ---
            {.path = "tests/fixtures/concurrency/data-race/data_race_entry_parameter.c",
             .intent = "a thread started on an entry handed as a parameter races with main",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/data_race_entry_parameter_two_frames.c",
             .intent = "an entry handed on through two helpers still names the thread",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_joined_no_fp.c",
             .intent = "a helper joining the thread it starts on a handed entry ends it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_emplaced_between_race.cpp",
             .intent = "threads emplace_back builds race with main's write before their joins",
             .dataRace = 2,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_emplaced_joined_no_fp.cpp",
             .intent = "a loop joining every thread emplace_back built ends them",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_emplaced_joined_through_back_no_fp.cpp",
             .intent = "joining back() ends the one thread emplace_back built",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_emplaced_joined_through_front_no_fp.cpp",
             .intent = "joining front() ends the one thread emplace_back built",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_emplaced_by_helper_no_fp.cpp",
             .intent = "threads a helper emplaces in the vector it is handed are ended by the join loop",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_emplaced_in_returned_vector_no_fp.cpp",
             .intent = "threads emplaced in a returned vector are ended by the caller's join loop",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_emplaced_with_allocator_starting_thread_race.cpp",
             .intent = "joining the element leaves running a thread its allocator started",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_emplaced_with_custom_allocator_joined_no_fp.cpp",
             .intent = "an allocator starting no thread keeps the element's join ending it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_emplaced_with_custom_allocator_written_before_join_race.cpp",
             .intent = "main's write before joining races beside an allocator of its own",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_emplaced_argument_copy_starts_thread_race.cpp",
             .intent = "joining the element leaves running a thread an argument's copy started",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_emplaced_with_allocator_building_another_thread_race.cpp",
             .intent = "joining the element leaves running a second thread its allocator built",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_emplaced_by_allocator_construct_loop_race.cpp",
             .intent = "joining the element leaves running a thread its construction loop detached",
             .dataRace = 2,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_emplaced_with_traits_specialization_starting_thread_race.cpp",
             .intent = "a thread an allocator_traits specialization starts outlives the element's join",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_emplaced_by_two_calls_race.cpp",
             .intent = "two threads emplace_back builds on one entry race with each other",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_two_joined_race.c",
             .intent = "two threads a helper joins on a handed entry race before it returns",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_joined_in_sequence_no_fp.c",
             .intent = "a helper joining each thread on a handed entry before the next runs none at once"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_beside_running_instance_race.c",
             .intent = "a helper's thread on a handed entry races with its caller's running one",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_handed_over_in_callee_no_fp.c",
             .intent = "a helper joining the caller's thread before starting another runs none at once"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_helper_writes_while_running_race.c",
             .intent = "a helper writing while its thread on a handed entry runs races with it",
             .dataRace = 1,
             .racingSymbol = "shared"},
            // --- the object a thread on an entry handed as a parameter is handed (#235) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_on_handed_object_race.c",
             .intent = "a thread on a handed entry reaches the object its call hands it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_two_entries_two_objects_race.c",
             .intent = "two calls of one helper keep each entry on the object they hand it",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_on_handed_object_two_frames_race.c",
             .intent = "an entry and an object handed on through two helpers stay together",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_on_global_object_race.c",
             .intent = "a thread on a handed entry reaches the global its helper hands it",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_helper_writes_handed_object_race.c",
             .intent = "a helper writing the object it hands its thread on a handed entry races",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_settled_by_two_launchers_race.c",
             .intent = "entries settled a frame above the spawn keep the objects of their calls",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_on_one_object_in_loop_race.c",
             .intent = "two threads a loop starts through a helper on one object race",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_handed_object_only_read_no_fp.c",
             .intent = "a thread only reading the object its call hands it races with no read"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_handed_object_joined_in_helper_no_fp.c",
             .intent = "a helper joining its thread on a handed entry ends its use of the object"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_started_directly_and_through_parameter_race.c",
             .intent = "a direct spawn keeps its object when a call settles its entry on another; "
                       "the self-race #239 tracks is not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_through_recursive_helper_race.c",
             .intent = "an entry handed on through a recursive helper is settled at the outer call",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_called_directly_under_its_argument_lock_race.c",
             .intent = "a direct call of a bound entry holds the lock of what it passes, which "
                       "excludes neither the thread nor reader",
             .dataRace = 2,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_run_through_local_pointer_race.c",
             .intent = "a call through a copy of a handed entry's address runs it where no spawn "
                       "names its object (#235)",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_run_by_helper_parameter_race.c",
             .intent = "a helper calling the entry it is handed runs it where no spawn names its "
                       "object (#235)",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_run_by_spawning_helper_race.c",
             .intent = "a helper starting the entry it is handed and calling it too runs it on "
                       "another object (#235)",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_run_through_table_race.c",
             .intent = "a handed entry kept in a table may run wherever the table is read (#235)",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_started_on_unnamed_object_race.c",
             .intent = "a handed entry also started on an object no call names is bound to none "
                       "(#235)",
             .dataRace = 2,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_started_through_five_helpers_race.c",
             .intent = "a handed entry also started past the helpers followed is bound to none "
                       "(#235)",
             .dataRace = 2,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_started_through_five_helpers_after_two_race.c",
             .intent = "a shorter way down to the same helpers, followed first, does not vouch "
                       "for a handed entry started past the helpers followed (#235)",
             .dataRace = 2,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_started_through_five_helpers_before_two_race.c",
             .intent = "a shorter way down to the same helpers, followed last, does not vouch for "
                       "a handed entry started past the helpers followed (#235)",
             .dataRace = 2,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_started_by_recursion_swapping_objects_race.c",
             .intent = "a recursion handing a handed entry back with another object settles it "
                       "there too (#235)",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_started_by_recursion_rereading_object_race.c",
             .intent = "a recursion handing itself the object it read settles a handed entry on "
                       "no proven object (#235)",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_started_by_recursion_changing_one_object_race.c",
             .intent = "a recursion handing a handed entry back as it found it for one spawn only "
                       "is a helper more for the other (#235)",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_run_through_global_pointer_race.c",
             .intent = "a handed entry's address stored in a global may be called wherever the "
                       "global is read (#235)",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_handed_to_undefined_code_race.c",
             .intent = "code the unit does not define may run a handed entry it is handed "
                       "(#235)",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_started_through_ambiguous_copy_race.c",
             .intent = "a copy that may hold a handed entry starts it where no call settles it "
                       "(#235)",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_started_on_unnamed_object_a_helper_down_race.c",
             .intent = "a helper handing an entry down to a spawn on an object no call names "
                       "binds it to none (#235)",
             .dataRace = 2,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_handed_through_local_copy_no_fp.c",
             .intent = "a copy carrying a handed entry to its spawn leaves it bound (#235)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_compared_no_fp.c",
             .intent = "comparing a handed entry runs nothing and leaves it bound (#235)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_handed_through_four_helpers_no_fp.c",
             .intent = "an entry handed down as many helpers as are followed stays bound (#235)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_handed_through_two_and_four_helpers_no_fp.c",
             .intent = "an entry handed down two ways, each within the helpers followed, stays "
                       "bound (#235)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_also_started_on_object_from_five_frames_up_race.c",
             .intent = "a handed entry also started on an object passed down past the callers "
                       "followed is bound to none (#235)",
             .dataRace = 2,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_started_on_object_from_four_frames_up_no_fp.c",
             .intent = "an object passed down as many callers as are followed binds the entry "
                       "(#235)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_handed_entry_started_on_object_passed_back_down_no_fp.c",
             .intent = "an object a recursion passes back down binds the entry (#235)"},
            // --- the object a thread reaches when its helper reads it out of the object the
            // helper is handed (#242) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_race.c",
             .intent = "a thread runs on the object its helper reads out of the one it is handed",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_object_read_from_handed_object_race.c",
             .intent = "a thread on a handed entry runs on the object read out of the handed one",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_pointing_to_itself_race.c",
             .intent = "a field pointing back at the handed object keeps the thread on it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_object_read_from_handed_object_pointing_to_itself_race.c",
             .intent = "a thread on a handed entry stays on the object its field points back at",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_last_store_race.c",
             .intent = "the last store before the call is what the helper reads",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_two_frames_race.c",
             .intent = "a read is settled through an outer helper that writes nothing first",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_store_after_call_race.c",
             .intent = "a store after the call leaves what the helper read",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_member_of_handed_object_race.c",
             .intent = "the field read is the member's own, not the outer object's",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_stored_on_one_path_race.c",
             .intent = "a store on one path keeps the object passed, and its race",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_address_copied_race.c",
             .intent = "a store through a copied address keeps the object passed",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_repointed_by_helper_race.c",
             .intent = "a helper repointing the field before the call keeps the object passed",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_repointed_by_spawning_helper_race.c",
             .intent = "a helper repointing the field before its read keeps the object passed",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_repointed_by_thread_race.c",
             .intent = "a thread repointing the field while it is read keeps the object passed",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_repointed_in_loop_race.c",
             .intent = "a helper repointing the field after its read, called in a loop, keeps "
                       "the object passed; the threads racing with each other or with the call "
                       "are not pinned",
             .dataRace = 1,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_repointed_by_outer_helper_race.c",
             .intent = "an outer helper repointing the field keeps the object passed",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_struct_copied_over_race.c",
             .intent = "a struct copied over the object keeps the object passed",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_store_not_on_every_path_race.c",
             .intent = "a store missing from one path keeps the object passed",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_own_address_read_back_race.c",
             .intent = "the object's own address read back keeps the object passed",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_own_address_copied_out_race.c",
             .intent = "the object copied out with its own address keeps the object passed",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_own_address_stored_at_unknown_place_race.c",
             .intent = "the object's address stored where only the run knows keeps the object "
                       "passed",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_written_at_unknown_place.c",
             .intent = "a write where only the run knows keeps the object passed; the race on "
                       "moved it misses is not pinned",
             .dataRace = 0,
             .countsAreMinimums = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_under_its_own_lock_race.c",
             .intent = "a thread kept on the object passed takes no lock named after it",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_entry_parameter_object_read_from_handed_object_under_its_own_lock_race.c",
             .intent = "a thread on a handed entry kept on the object passed two frames up takes "
                       "no lock named after it",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_handed_object_under_its_own_lock_no_fp.c",
             .intent = "a thread kept on the object passed accesses it under the lock named after "
                       "it"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_object_read_from_each_handed_element_race.c",
             .intent = "threads kept on the elements passed are not exempt from racing with each "
                       "other, a race attributed conservatively to the elements; their false "
                       "races with the elements' other users are not pinned",
             .dataRace = 2,
             .countsAreMinimums = true},
            // --- a thread the copy of a std::thread argument starts (#200) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_argument_copy_starts_thread_joined_race.cpp",
             .intent = "joining a std::thread leaves running a thread its argument's copy started",
             .dataRace = 2,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_array_argument_copy_joined_race.cpp",
             .intent = "the array's join loop leaves running threads the argument copies started",
             .dataRace = 4,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_argument_copy_pushed_joined_race.cpp",
             .intent = "the vector's join loop leaves running threads the argument copies started",
             .dataRace = 4,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_lambda_argument_copy_starts_thread_joined_race.cpp",
             .intent = "joining a std::thread on a lambda leaves running its argument copy's thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            // --- a vector filled by a function with every thread it leaves running ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_added_by_helper_joined_no_fp.cpp",
             .intent = "the loop joining the vector ends the threads a helper moved into it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_returned_by_function_joined_no_fp.cpp",
             .intent = "the loop joining a returned vector ends the threads its function started",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_added_through_nested_helper_joined_no_fp.cpp",
             .intent = "the loop ends the threads a helper's helper moved into the vector",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_added_by_helper_joined_by_helper_no_fp.cpp",
             .intent = "a helper joining the vector ends the threads another helper moved in",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_written_before_join_of_added_race.cpp",
             .intent = "main's write before joining the threads a helper moved in races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_added_after_join_loop_race.cpp",
             .intent = "a thread a helper moves in after the join loop still runs",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_helper_also_detaches_race.cpp",
             .intent = "a helper detaching a thread besides those it moves in leaves it running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_helper_adds_to_other_vector_race.cpp",
             .intent = "a helper filling another vector than the one joined leaves its thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_helper_takes_thread_out_race.cpp",
             .intent = "a helper swapping its thread out of the vector leaves it running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_added_by_helper_joined_below_constant_race.cpp",
             .intent = "a join loop below a constant may miss threads a helper moved in",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_added_by_helper_front_joined_race.cpp",
             .intent = "front() joins one of the threads a helper moved in, not the other",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_helper_detaches_on_one_path_race.cpp",
             .intent = "a helper detaching its thread on one path leaves it out of the vector",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_helper_calls_detaching_starter_race.cpp",
             .intent = "a helper calling a function that starts a detached thread leaves it",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_helper_fills_two_vectors_race.cpp",
             .intent = "a helper filling two vectors leaves a thread in the one not joined",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_helper_moves_thread_out_race.cpp",
             .intent = "a helper moving its thread back out of the vector leaves it running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_counted_and_added_joined_below_constant_race.cpp",
             .intent = "a counted loop and a helper both fill the vector a constant bounds",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_thread_added_then_taken_through_aliased_parameter_race.cpp",
             .intent = "a thread added through one reference and taken through another",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            // --- a std::list or std::deque of std::thread joined through it ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_list_threads_joined_no_fp.cpp",
             .intent = "the range-for joining a list ends the threads moved into it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_deque_threads_joined_no_fp.cpp",
             .intent = "the range-for joining a deque ends the threads moved into it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_deque_threads_joined_by_index_no_fp.cpp",
             .intent = "a loop below a deque's size ends the threads moved into it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_list_thread_joined_through_back_no_fp.cpp",
             .intent = "joining a list's back() ends the only thread moved into it",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_list_threads_written_before_join_race.cpp",
             .intent = "main's write before the list is joined races with its threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_deque_threads_written_before_join_race.cpp",
             .intent = "main's write before the deque is joined races with its threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_deque_thread_pushed_front_then_front_joined_race.cpp",
             .intent = "front() joins the thread pushed to the front, not the one before",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_list_thread_swapped_out_before_join_race.cpp",
             .intent = "a thread swapped out of the list before its join still runs",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_list_thread_popped_before_join_race.cpp",
             .intent = "a thread moved out of the list and popped still runs",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            // --- a sequence of std::thread joined from rbegin() to rend() ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_in_reverse_no_fp.cpp",
             .intent = "a loop from rbegin() to rend() ends the threads of the vector",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_deque_threads_joined_in_reverse_no_fp.cpp",
             .intent = "a loop from rbegin() to rend() ends the threads of the deque",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_written_before_reverse_join_race.cpp",
             .intent = "main's write before the reverse join loop races with the threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_reverse_join_stopping_early_race.cpp",
             .intent = "a reverse loop stopping before rend() leaves the first thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_reverse_join_over_other_vector_race.cpp",
             .intent = "a reverse loop over another vector ends none of this one's threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_reverse_join_over_empty_range_race.cpp",
             .intent = "a loop from rbegin() to rbegin() joins none of the threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_reverse_join_skipped_by_helper_race.cpp",
             .intent = "a helper stepping the reverse loop's iterator skips a thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_join_skipped_by_helper_race.cpp",
             .intent = "a helper stepping the loop's iterator skips a thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_join_end_moved_by_helper_race.cpp",
             .intent = "a helper moving the loop's end back leaves the last thread unjoined",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            // --- a sequence of std::thread joined and popped until it is empty ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_joined_and_popped_no_fp.cpp",
             .intent = "joining back() and popping it until empty ends the vector's threads",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_list_threads_joined_and_popped_no_fp.cpp",
             .intent = "joining back() and popping it until empty ends the list's threads",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_deque_threads_joined_and_popped_from_front_no_fp.cpp",
             .intent = "joining front() and popping it until empty ends the deque's threads",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_written_before_pop_join_race.cpp",
             .intent = "main's write before the loop popping the joined threads races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_pop_join_breaking_early_race.cpp",
             .intent = "a popping loop breaking out before empty leaves a thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_pop_join_failure_caught_race.cpp",
             .intent = "a popping loop going on past a failed join leaves its thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_pop_join_over_other_vector_race.cpp",
             .intent = "a popping loop over another vector ends none of this one's threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_deque_threads_front_joined_back_popped_race.cpp",
             .intent = "joining front() while popping back() leaves the back thread running",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_vector_threads_popped_while_other_vector_not_empty_race.cpp",
             .intent = "a loop testing another vector's empty() pops too few threads",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            // --- a member vector of std::thread popped empty beside sibling members (#190) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_popped_beside_sibling_no_fp.cpp",
             .intent = "popping a member vector empty beside a sibling member ends its threads",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_popped_beside_resized_sibling_no_fp.cpp",
             .intent = "resizing a sibling member to a count leaves the popped vector alone",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_popped_by_helper_beside_sibling_no_fp.cpp",
             .intent = "a helper popping a member vector empty beside a sibling ends its threads",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_written_before_pop_beside_sibling_race.cpp",
             .intent = "main's write before the member vector is popped empty races",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_thread_taken_by_helper_of_object_race.cpp",
             .intent = "a helper handed the whole object may take a thread out of the vector",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_sibling_of_same_type_filled_race.cpp",
             .intent = "the threads moved into a sibling vector of threads still run",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_swapped_into_sibling_race.cpp",
             .intent = "a sibling swapping contents with the vector takes its thread out",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_swapped_with_sibling_race.cpp",
             .intent = "the vector swapping contents with a sibling hands its thread over",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_swapped_with_aliasing_parameter_race.cpp",
             .intent = "a sibling swapping contents with an alias of the vector takes its thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_swapped_with_unknown_pointer_race.cpp",
             .intent = "a sibling swapping contents with an unknown pointer may take its thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_sibling_predicate_holding_alias_race.cpp",
             .intent = "a predicate holding an alias of the vector may take its thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_sibling_lambda_capturing_alias_race.cpp",
             .intent = "a lambda capturing an alias of the vector may take its thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_sibling_element_destroying_alias_race.cpp",
             .intent = "a sibling element's destructor may take a thread from the vector",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_member_threads_moved_with_object_race.cpp",
             .intent = "moving the object holding the vector takes its thread out",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},
            // --- a std::thread move-assigned into an array slot and joined through it (#162) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_array_move_assigned_joined_no_fp.cpp",
             .intent = "the range-for joining an array ends the thread move-assigned into its slot",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_array_move_assigned_in_loop_joined_no_fp.cpp",
             .intent = "a range-for ends each thread a loop move-assigned into its own slot",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_array_move_assigned_up_to_bound_joined_no_fp.cpp",
             .intent = "a loop below a bound ends each thread a loop below it move-assigned",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_array_move_assigned_at_count_joined_no_fp.cpp",
             .intent = "a loop up to the count ends the threads move-assigned at that count",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_array_two_slots_move_assigned_no_fp.cpp",
             .intent = "threads move-assigned into two slots are both ended by the range-for",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_array_move_assigned_written_before_join_race.cpp",
             .intent = "the thread move-assigned into the array runs until the loop joins it",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_array_move_assigned_slot_not_joined_race.cpp",
             .intent = "a loop joining slot 0 alone does not end the thread moved into slot 1",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_array_move_assigned_swapped_out_race.cpp",
             .intent = "a thread swapped out of the array escapes its join loop",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "cpp_thread_array_kept_by_helper_before_move_race.cpp",
             .intent = "an array whose address a helper keeps may lose its thread later",
             .dataRace = 1,
             .requiresCxx20 = true},
            // --- each thread of a spawn loop gets an element of its own (#108) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_local_array_no_fp.c",
             .intent = "each thread writes only the element of a local array it was handed"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_global_array_no_fp.c",
             .intent = "each thread writes only the element of a global array it was handed"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_read_modify_write_no_fp.c",
             .intent = "each thread reads and writes only its own element"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_struct_fields_no_fp.c",
             .intent = "main fills a field of the element before the spawn; the thread uses "
                       "its own"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_written_by_helper_no_fp.c",
             .intent = "the thread's helper writes the element the thread was handed"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_while_loop_no_fp.c",
             .intent = "a while loop raising its counter last hands each thread its own element"},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_per_thread_element_no_fp.cpp",
             .intent = "each std::thread writes only the element it was handed",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_constant_index_race.c",
             .intent = "every thread is handed the same element",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_half_index_race.c",
             .intent = "threads 2k and 2k + 1 are handed the same element",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_main_writes_after_spawn_race.c",
             .intent = "main writes the element of the thread it just started",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_previous_after_spawn_race.c",
             .intent = "main writes the previous thread's element after a spawn",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_whole_array_to_other_thread_race.c",
             .intent = "a thread handed the whole array writes every element",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_alias_pointer_in_main_race.c",
             .intent = "main writes an element through a pointer it kept",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_union_neighbour_race.c",
             .intent = "another thread writes a union member overlaying two elements",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_wider_write_race.c",
             .intent = "a thread writes past its 4-byte element through an 8-byte type",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_two_spawn_loops_race.c",
             .intent = "two spawn loops hand out the same elements",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_nested_rounds_race.c",
             .intent = "the spawn loop runs twice, handing every element out twice",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_nested_rounds_joined_race.c",
             .intent = "the nested rounds, joined; its join loop is missed",
             .dataRace = 1,
             .trackedMissingJoins = {{.issue = "#173", .function = "main", .line = 19, .column = 13}}},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_helper_called_twice_race.c",
             .intent = "a helper holding the spawn loop is called twice",
             .dataRace = 1,
             .missingJoin = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_helper_called_twice_joined_race.c",
             .intent = "the helper called twice, joined; its join loop is missed",
             .dataRace = 1,
             .trackedMissingJoins = {{.issue = "#173", .function = "start", .line = 17, .column = 9},
                                     {.issue = "#173", .function = "start", .line = 17, .column = 9}}},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_counter_rewound_race.c",
             .intent = "the counter is rewound in the loop",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_counter_rewound_through_address_race.c",
             .intent = "a callee rewinds the counter through its address",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_counter_rewound_through_pointer_race.c",
             .intent = "a pointer to the counter rewinds it in the loop",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_counter_rewound_after_increment_race.c",
             .intent = "the counter is rewound right after its increment",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_index_from_other_variable_race.c",
             .intent = "the element is picked by a variable other than the loop's counter",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_counter_every_other_round_race.c",
             .intent = "the counter advances every other round only",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_counter_recomputed_race.c",
             .intent = "the counter is recomputed from another count",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_zero_step_race.c",
             .intent = "a counter whose step is zero hands out one element twice",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_zero_step_joined_race.c",
             .intent = "step zero, joined; its join loop is missed",
             .dataRace = 1,
             .trackedMissingJoins = {{.issue = "#173", .function = "main", .line = 19, .column = 9}}},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_two_entries_race.c",
             .intent = "two entries are handed the same element each round",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_same_entry_twice_race.c",
             .intent = "one entry is started twice on the same element each round",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_main_called_again_race.c",
             .intent = "main calls itself, so its spawn loop runs twice",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_extra_spawn_through_helper_race.c",
             .intent = "a helper starts the entry on an element the loop hands out",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_base_moved_race.c",
             .intent = "the base pointer moves inside the loop",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_worker_publishes_race.c",
             .intent = "a thread publishes its element's address for an observer",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_worker_publishes_locked_race.c",
             .intent = "a thread publishes its element's address under a lock",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_main_publishes_race.c",
             .intent = "main publishes the element it hands over",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_indexes_past_element_race.c",
             .intent = "a thread indexes past its element into the next one",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_helper_stashes_race.c",
             .intent = "main hands the element to a helper that stashes it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_helper_stashes_before_loop_race.c",
             .intent = "a helper stashes an element before the loop: no thread runs at the call",
             .dataRace = 1},
            // --- the spawning thread's accesses to elements, with liveness by reach (#108) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_main_writes_between_loops_race.c",
             .intent = "main writes an element between the spawn loop and the join loop",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_previous_before_spawn_race.c",
             .intent = "main writes the previous thread's element before a spawn",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_main_writes_through_other_index_race.c",
             .intent = "main writes an element picked by another variable than the counter",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_write_after_break_race.c",
             .intent = "main writes the element of the thread the loop broke after",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_write_after_break_joined_race.c",
             .intent = "the write after a break, joined; its join loop is missed",
             .dataRace = 1,
             .trackedMissingJoins = {{.issue = "#173", .function = "main", .line = 20, .column = 9}}},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_spawn_after_increment_race.c",
             .intent = "a spawn after the increment hands out the next element",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_spawn_after_increment_joined_race.c",
             .intent = "a spawn after the increment, joined; its join loop is missed",
             .dataRace = 1,
             .trackedMissingJoins = {{.issue = "#173", .function = "main", .line = 22, .column = 9}}},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_shifted_base_race.c",
             .intent = "main writes through the same array shifted by one element",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_union_shifted_view_race.c",
             .intent = "main writes through a union view shifted by one element",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_union_narrower_view_race.c",
             .intent = "main writes through a narrower union view of the elements",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_decreasing_wide_write_race.c",
             .intent = "with a decreasing counter, main writes into the next element",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_decreasing_wide_write_joined_race.c",
             .intent = "the decreasing wide write, joined; its join loop is missed",
             .dataRace = 1,
             .trackedMissingJoins = {{.issue = "#173", .function = "main", .line = 20, .column = 9}}},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_decreasing_shifted_pointer_race.c",
             .intent = "with a decreasing counter, main writes the next element",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_decreasing_shifted_pointer_joined_race.c",
             .intent = "the decreasing shifted pointer, joined; its join loop is missed",
             .dataRace = 1,
             .trackedMissingJoins = {{.issue = "#173", .function = "main", .line = 21, .column = 9}}},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_reads_next_round_race.c",
             .intent = "a thread reads the element main writes in the next round",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_shared_round_race.c",
             .intent = "main writes a shared round while the previous reader runs",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_per_thread_element_ids_with_total_race.c",
             .intent = "the workers race on a total, not on their ids",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_join_loop_reads_joined_thread_element_no_fp.c",
             .intent = "the join loop reads the element of the thread it has just joined"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_join_loop_reads_next_thread_element_race.c",
             .intent = "the join loop reads the element of the next thread, still running",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_join_loop_reads_element_of_conditionally_joined_thread_race.c",
             .intent = "the join loop reads the element of a thread it skipped",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_join_loop_reads_element_after_failed_join_race.c",
             .intent = "the join loop reads an element whether or not its join succeeded",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_join_loop_reads_element_before_join_race.c",
             .intent = "the join loop reads an element before joining its thread",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_join_loop_reads_element_after_increment_race.c",
             .intent = "the join loop reads the next element after raising its counter",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_join_loop_writes_past_joined_thread_element_race.c",
             .intent = "the join loop writes past the joined element into a running thread's",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_join_loop_writes_across_joined_thread_element_race.c",
             .intent = "the join loop writes across the end of the joined element",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_join_loop_reads_element_of_handle_counted_apart_race.c",
             .intent = "handles counted apart from the elements do not tie a slot to an element",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_sets_element_before_spawn_no_fp.c",
             .intent = "a helper writes the element before the round's spawn hands it over"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_sets_element_after_spawn_race.c",
             .intent = "a helper writes the element after its thread started",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_sets_previous_element_race.c",
             .intent = "a helper writes the previous thread's element",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_writes_before_its_element_race.c",
             .intent = "a helper handed an element also writes the one before it",
             .dataRace = 1},
            // --- a thread runs wherever its start reaches without a certain end (#113) ---
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_started_on_one_branch_by_callee_race.c",
             .intent = "a callee starting a thread on one branch leaves it running",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_started_by_call_on_one_branch_race.c",
             .intent = "a call made on one branch leaves its thread running",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_callee_early_return_after_spawn_race.c",
             .intent = "a callee returning early after its spawn leaves the thread running",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_left_running_by_early_return_race.c",
             .intent = "an early return leaves the thread running; both writes race",
             .dataRace = 1,
             .missingJoin = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_joined_on_one_branch_race.c",
             .intent = "a thread joined on one branch only still runs after the branches",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_joined_on_both_branches_written_before_race.c",
             .intent = "joined with success on both branches: the write before the if races, "
                       "the one after does not (L3)",
             .dataRace = 1,
             .racingSymbol = "before_value",
             .trackedMissingJoins = {{.issue = "#143", .function = "main", .line = 24, .column = 5}}},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_started_by_helper_in_loop_race.c",
             .intent = "threads a helper starts in a loop run together (#126)",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_started_by_helper_twice_race.c",
             .intent = "threads a helper called twice starts run together (#126)",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_started_by_helper_joined_each_time_no_fp.c",
             .intent = "a helper's thread joined before the helper is called again (#126)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_started_by_helper_in_loop_joined_each_round_no_fp.c",
             .intent = "a join ends the thread a helper started into storage refilled each round "
                       "(#126)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_started_by_helper_after_joining_previous_no_fp.c",
             .intent = "each round joins the previous thread before the helper starts the next "
                       "(#126)"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_started_by_helper_after_failed_join_race.c",
             .intent = "a round going on past a failed join starts beside the previous thread "
                       "(#126)",
             .dataRace = 1,
             .racingSymbol = "shared"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_from_previous_round_race.c",
             .intent = "the previous round's thread runs while main writes",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_joined_in_its_own_round_no_fp.c",
             .intent = "each round joins its thread before main writes again"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_threads_running_inside_join_loop_race.c",
             .intent = "later threads run between and inside the join loop, not after it",
             .dataRace = 2},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_restarted_into_joined_handle_race.c",
             .intent = "a thread restarted into a joined handle runs beside main",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_thread_joined_by_callee_before_its_write_no_fp.c",
             .intent = "a callee joins the thread its caller started before writing"},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_started_on_one_branch_race.cpp",
             .intent = "a thread started on one branch runs until its guarded join",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_started_by_method_on_one_branch_race.cpp",
             .intent = "a method starting a thread on one branch leaves it running",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_started_in_switch_case_race.cpp",
             .intent = "a thread started in one case runs until the join of that case",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_started_on_one_branch_then_helper_race.cpp",
             .intent = "a helper called while the thread may run races with it",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_started_flag_race.cpp",
             .intent = "a flag set with the start guards the join",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_correlated_start_and_join_race.cpp",
             .intent = "the same test of argc guards the start and the join",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_correlated_bool_local_race.cpp",
             .intent = "a bool local stored once guards the start and the join",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_flag_changed_between_start_and_join_race.cpp",
             .intent = "a flag changed between the two tests does not tie them",
             .dataRace = 2,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_condition_varying_across_rounds_race.cpp",
             .intent = "a test computed anew each round does not tie the rounds",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_called_before_and_beside_thread_no_fp.c",
             .intent = "a helper's access is seen with the threads running at each of its calls"},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_called_beside_thread_on_its_data_race.c",
             .intent = "a helper called beside the thread on the thread's data races with it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency/data-race/"
                     "data_race_helper_chain_called_before_and_beside_thread_race.c",
             .intent = "through a chain of calls, only the call beside the thread races with it",
             .dataRace = 1},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_owning_objects_built_in_loop_no_fp.cpp",
             .intent = "a constructor builds an object no earlier thread of its class holds",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_constructor_starts_two_entries_on_object_race.cpp",
             .intent = "two entries a constructor starts on its object share it (#126)",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_constructor_started_run_called_by_main_race.cpp",
             .intent = "main calling the entry on the object races with the thread there (#126)",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_constructor_started_instances_write_global_race.cpp",
             .intent = "threads each constructor starts on its own object share a global (#126)",
             .dataRace = 1,
             .racingSymbol = "_ZL5total",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_constructor_counts_then_starts_race.cpp",
             .intent = "each thread races with the next one and with the next constructor (#126)",
             .dataRace = 2,
             .racingSymbol = "_ZL5total",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_built_in_place_by_helper_no_fp.cpp",
             .intent = "a constructor called from a helper builds an object no earlier thread holds",
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_built_in_place_by_helper_written_after_start_race.cpp",
             .intent = "a constructor called from a helper races with the thread it started",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_owning_objects_constructor_writes_global_race.cpp",
             .intent = "a constructor's write to a global races with earlier rounds' threads",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_owning_object_written_after_start_race.cpp",
             .intent = "a constructor races with the thread it started on its object",
             .dataRace = 1,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_started_twice_on_object_by_method_race.cpp",
             .intent = "a method started twice on one object races with its first thread, and "
                       "the two threads race with each other (#126)",
             .dataRace = 2,
             .requiresCxx20 = true},
            {.path = "tests/fixtures/concurrency-cxx20/"
                     "cpp_thread_joined_by_helper_catching_failure_race.cpp",
             .intent = "a helper returning past a failed join it caught has not ended the thread",
             .dataRace = 1,
             .racingSymbol = "_ZL6shared",
             .requiresCxx20 = true},

            // --- compiler error path -------------------------------------------------------
            {.path = "tests/fixtures/concurrency/data-race/cpp_double_checked_locking.cpp",
             .intent = "kept to exercise the compile failure path",
             .expectCompileFailure = true},
        };

        return expectations;
    }
    // clang-format on

    /// How many of the report's missing joins the expectation's tracked entries name, each entry
    /// taking one diagnostic reported where it says. An entry left without one fails the row.
    std::size_t matchTrackedMissingJoins(const DiagnosticReport& report,
                                         const FixtureExpectation& expectation, bool& ok)
    {
        std::vector<bool> taken(report.diagnostics.size(), false);
        std::size_t matched = 0;
        for (const TrackedMissingJoin& tracked : expectation.trackedMissingJoins)
        {
            bool found = false;
            for (std::size_t index = 0; index < report.diagnostics.size() && !found; ++index)
            {
                const Diagnostic& diagnostic = report.diagnostics[index];
                found = !taken[index] && diagnostic.ruleId == RuleId::MissingJoin &&
                        diagnostic.location.function == tracked.function &&
                        diagnostic.location.line == tracked.line &&
                        diagnostic.location.column == tracked.column;
                taken[index] = taken[index] || found;
            }
            if (found)
            {
                ++matched;
                continue;
            }

            std::cerr << "[FAIL] " << expectation.path << " (" << expectation.intent
                      << "): the false missing join " << tracked.issue << " tracks in "
                      << tracked.function << " at " << tracked.line << ":" << tracked.column
                      << " is no longer reported; remove its entry if " << tracked.issue
                      << " fixed it\n";
            ok = false;
        }
        return matched;
    }

    /// Analyzes a fixture once with every rule enabled, then compares each rule's diagnostic
    /// count. Running the rules separately would recompile the fixture three times, and the
    /// checkers are independent, so one pass gives the same counts.
    bool checkFixtureExpectation(const FixtureExpectation& expectation)
    {
        std::vector<std::string> compileArgs;
        if (expectation.requiresCxx20)
            compileArgs.emplace_back(kCxx20Standard);

        const AnalysisOptions options = AnalysisOptions::allAvailable();
        const std::optional<DiagnosticReport> report =
            analyzeFixture(expectation.path, options, std::move(compileArgs));
        if (!report.has_value())
            return false;

        struct RuleColumn
        {
            RuleId rule;
            std::size_t expected;
            std::string_view name;
        };

        const RuleColumn columns[] = {
            {RuleId::DataRaceGlobal, expectation.dataRace, "data-race"},
            {RuleId::MissingJoin, expectation.missingJoin, "missing-join"},
            {RuleId::DeadlockLockOrder, expectation.deadlock, "deadlock-lock-order"},
            {RuleId::ConditionWaitWithoutPredicate, expectation.conditionWait, "condition-wait"},
            {RuleId::ForkAfterThreadCreation, expectation.forkAfterThread, "fork-after-thread"},
            {RuleId::UnreapedChildProcess, expectation.unreapedChild, "unreaped-child"},
            {RuleId::ThreadArgumentEscapesFrame, expectation.threadArgumentEscape,
             "thread-arg-escape"},
            {RuleId::UnsafeSignalHandler, expectation.unsafeSignalHandler, "unsafe-signal-handler"},
            {RuleId::WeakPublicationOrdering, expectation.weakPublication, "weak-publication"},
            {RuleId::ThreadArgumentFreedEarly, expectation.threadArgumentFreed, "thread-arg-freed"},
            {RuleId::ThreadLocalOutlivesThread, expectation.threadLocalEscape,
             "thread-local-escape"},
        };

        bool ok = true;
        const std::size_t trackedMissingJoins = matchTrackedMissingJoins(*report, expectation, ok);
        for (const RuleColumn& column : columns)
        {
            const std::size_t actual =
                countDiagnosticsForRule(*report, column.rule) -
                (column.rule == RuleId::MissingJoin ? trackedMissingJoins : 0);
            const bool satisfied = expectation.countsAreMinimums ? actual >= column.expected
                                                                 : actual == column.expected;
            if (satisfied)
                continue;

            std::cerr << "[FAIL] " << expectation.path << " (" << expectation.intent
                      << "): " << column.name << " expected "
                      << (expectation.countsAreMinimums ? "at least " : "") << column.expected
                      << " diagnostic(s), got " << actual << "\n";
            ok = false;
        }

        if (!expectation.racingSymbol.empty() &&
            !hasDiagnosticForSymbol(*report, expectation.racingSymbol))
        {
            std::cerr << "[FAIL] " << expectation.path << " (" << expectation.intent
                      << "): expected a race on '" << expectation.racingSymbol << "'\n";
            ok = false;
        }

        return ok;
    }

    /// Selecting one rule must report exactly what an all-rules run reports for that rule —
    /// every field of every diagnostic, not just how many.
    ///
    /// The facts a unit analysis builds now depend on the selection, so "the checkers are
    /// independent" stopped being an observation about the checkers and became a claim about
    /// the fact selection: a rule that reads a fact nobody else asked for must still get it,
    /// and a fact left out must not be one it needed. This compares the eight selections
    /// against the single all-rules run the table above already performs.
    bool checkEveryRuleAloneMatchesAllRules(const FixtureExpectation& expectation)
    {
        std::vector<std::string> compileArgs;
        if (expectation.requiresCxx20)
            compileArgs.emplace_back(kCxx20Standard);

        // Compiled once; only the analysis is repeated per selection.
        const std::optional<CompiledFixture> compiled =
            compileFixture(expectation.path, std::move(compileArgs));
        if (!compiled.has_value())
            return false;

        const DiagnosticReport everything =
            SingleTUConcurrencyAnalyzer(AnalysisOptions::allAvailable()).analyze(*compiled->module);

        constexpr RuleId kRules[] = {
            RuleId::DataRaceGlobal,
            RuleId::MissingJoin,
            RuleId::DeadlockLockOrder,
            RuleId::ConditionWaitWithoutPredicate,
            RuleId::ForkAfterThreadCreation,
            RuleId::UnreapedChildProcess,
            RuleId::ThreadArgumentEscapesFrame,
            RuleId::UnsafeSignalHandler,
            RuleId::WeakPublicationOrdering,
            RuleId::ThreadArgumentFreedEarly,
            RuleId::ThreadLocalOutlivesThread,
        };

        bool ok = true;
        for (const RuleId rule : kRules)
        {
            const DiagnosticReport alone =
                SingleTUConcurrencyAnalyzer(AnalysisOptions{.enabledRules = {rule}})
                    .analyze(*compiled->module);

            const std::vector<std::string> expected = describedDiagnosticsForRule(everything, rule);
            const std::vector<std::string> actual = describedDiagnosticsForRule(alone, rule);
            if (expected == actual)
            {
                // And nothing belonging to another rule may appear in a run that excluded it.
                if (alone.diagnostics.size() == actual.size())
                    continue;

                std::cerr << "[FAIL] " << expectation.path << " (" << expectation.intent
                          << "): selecting one rule reported " << alone.diagnostics.size()
                          << " diagnostic(s), " << actual.size() << " of them its own\n";
                ok = false;
                continue;
            }

            std::cerr << "[FAIL] " << expectation.path << " (" << expectation.intent << "): rule "
                      << static_cast<int>(rule) << " alone reported " << actual.size()
                      << " diagnostic(s), the all-rules run " << expected.size() << "\n";
            for (const std::string& description : expected)
            {
                if (std::find(actual.begin(), actual.end(), description) == actual.end())
                    std::cerr << "         only in the all-rules run: " << description << "\n";
            }
            for (const std::string& description : actual)
            {
                if (std::find(expected.begin(), expected.end(), description) == expected.end())
                    std::cerr << "         only in the single-rule run: " << description << "\n";
            }
            ok = false;
        }

        return ok;
    }

    /// #111: the owner's own access to a local object it handed to a thread reads the way the
    /// thread's side of the pair does, as an object shared with a thread. It is never described
    /// as a global named after the object's internal storage label.
    bool testOwnerAccessToLocalObjectNamesSharedObjectNotGlobal()
    {
        constexpr std::string_view kSharedObjectMessage =
            "unsynchronized concurrent access to an object shared with a thread";
        constexpr std::string_view kFixtures[] = {
            "tests/fixtures/concurrency/data-race/data_race_owner_writes_local_object.c",
            "tests/fixtures/concurrency/data-race/"
            "data_race_owner_writes_local_object_through_pointer.c",
            "tests/fixtures/concurrency/data-race/data_race_owner_locks_other_mutex.c",
            "tests/fixtures/concurrency/data-race/data_race_owner_unlocked_while_thread_locks.c",
            // Reached through the pointer the thread was handed: named after the slot holding it.
            "tests/fixtures/concurrency/data-race/data_race_creator_and_thread_share_object.c",
        };

        bool ok = true;
        for (const std::string_view fixture : kFixtures)
        {
            ok = checkEveryDiagnosticMessage(fixture, RuleId::DataRaceGlobal,
                                             kSharedObjectMessage) &&
                 ok;
        }

        return checkEveryDiagnosticMessage(
                   "tests/fixtures/concurrency-cxx20/cpp_owner_writes_local_object_race.cpp",
                   RuleId::DataRaceGlobal, kSharedObjectMessage, {std::string(kCxx20Standard)}) &&
               ok;
    }

    /// The global-object neighbours of #111 must keep naming the global: the fix keys off
    /// whether the symbol names an object handed to a thread, not off dropping every global's
    /// name from the message.
    bool testOwnerAccessToGlobalObjectStillNamesGlobal()
    {
        const bool cOk = checkEveryDiagnosticMessage(
            "tests/fixtures/concurrency/data-race/data_race_owner_writes_global_object.c",
            RuleId::DataRaceGlobal, "unsynchronized concurrent access to global 'shared'");
        const bool cppOk = checkEveryDiagnosticMessage(
            "tests/fixtures/concurrency-cxx20/cpp_owner_writes_global_object_race.cpp",
            RuleId::DataRaceGlobal, "unsynchronized concurrent access to global 'counter'",
            {std::string(kCxx20Standard)});
        return cOk && cppOk;
    }

    /// An access count that was never taken is absent, and a count of zero means the accesses
    /// were examined and there were none. Reporting zero for both would answer a question
    /// nobody asked, and a reader cannot tell the two apart afterwards.
    /// The default analysis runs every rule. Rules used to be added to `allAvailable()` alone
    /// and left out of the default without anyone deciding so (#53); a rule meant to be opt-in
    /// has to change this test, which makes that a decision instead of an omission.
    bool testDefaultOptionsEnableEveryAvailableRule()
    {
        const std::vector<RuleId> byDefault = AnalysisOptions{}.enabledRules;
        const std::vector<RuleId> available = AnalysisOptions::allAvailable().enabledRules;
        if (byDefault == available)
            return true;

        std::cerr << "[FAIL] the default analysis enables " << byDefault.size()
                  << " rule(s), allAvailable() " << available.size() << "\n";
        return false;
    }

    bool testAccessCountsDistinguishNotComputedFromZero()
    {
        const std::optional<CompiledFixture> compiled =
            compileFixture("tests/fixtures/concurrency/deadlock/deadlock_basic.c");
        if (!compiled.has_value())
            return false;

        const DiagnosticReport withAccesses =
            SingleTUConcurrencyAnalyzer(AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}})
                .analyze(*compiled->module);
        const DiagnosticReport withoutAccesses =
            SingleTUConcurrencyAnalyzer(
                AnalysisOptions{.enabledRules = {RuleId::DeadlockLockOrder}})
                .analyze(*compiled->module);

        // Written as loops rather than std::any_of with a multi-line lambda: clang-format
        // releases disagree on how to break the latter, and the CI check is a different build
        // from the one on a developer's machine.
        const auto countedSomething = [](const DiagnosticReport& report)
        {
            for (const FunctionSummary& function : report.functions)
            {
                if (function.sharedAccessCount.value_or(0) > 0)
                    return true;
            }
            return false;
        };
        const auto everyCountAbsent = [](const DiagnosticReport& report)
        {
            for (const FunctionSummary& function : report.functions)
            {
                if (function.sharedAccessCount.has_value() ||
                    function.protectedAccessCount.has_value() ||
                    function.writeAccessCount.has_value())
                {
                    return false;
                }
            }
            return true;
        };
        // The fixture locks both mutexes around its accesses, so a genuine zero is available:
        // the accesses were counted, and every one of them was protected.
        const auto hasGenuineZero = [](const DiagnosticReport& report)
        {
            for (const FunctionSummary& function : report.functions)
            {
                if (!function.sharedAccessCount.has_value() ||
                    !function.writeAccessCount.has_value())
                {
                    continue;
                }
                if (*function.sharedAccessCount > 0 &&
                    *function.protectedAccessCount == *function.sharedAccessCount)
                {
                    return true;
                }
            }
            return false;
        };

        return assertTrue(!withAccesses.functions.empty() && !withoutAccesses.functions.empty(),
                          "both selections summarise the functions they know about") &&
               assertTrue(countedSomething(withAccesses),
                          "a selection that reads the accesses reports how many it found") &&
               assertTrue(hasGenuineZero(withAccesses),
                          "a count the analysis did take is reported even when it is not news") &&
               assertTrue(everyCountAbsent(withoutAccesses),
                          "a selection that never read the accesses reports no count at all, "
                          "rather than zero");
    }

    /// The optimization level a caller asks for must not change what is reported.
    ///
    /// This is a regression, not a hypothetical: a project whose compilation database said -O3
    /// reported nothing, because a lock helper had been inlined into its caller and a wait
    /// reached through a helper had collapsed into a library primitive. Nothing signalled the
    /// loss — the analysis simply described a program the user never wrote.
    bool testOptimizationRequestDoesNotChangeFindings()
    {
        constexpr std::string_view kStructuralFixtures[] = {
            "tests/fixtures/concurrency/condition-variable/cpp_condition_wait_through_helper.cpp",
            "tests/fixtures/concurrency/deadlock/deadlock_through_lock_wrappers.c",
            "tests/fixtures/concurrency/data-race/data_race_lock_wrapper_protected_no_fp.c",
        };

        bool ok = true;
        for (const std::string_view fixture : kStructuralFixtures)
        {
            std::vector<std::string> unoptimized;
            std::vector<std::string> optimized{"-O2"};
            if (fixture.ends_with(".cpp"))
            {
                unoptimized.emplace_back(kCxx20Standard);
                optimized.emplace_back(kCxx20Standard);
            }

            const std::optional<DiagnosticReport> plain =
                analyzeFixture(fixture, AnalysisOptions::allAvailable(), std::move(unoptimized));
            const std::optional<DiagnosticReport> requested =
                analyzeFixture(fixture, AnalysisOptions::allAvailable(), std::move(optimized));
            if (!plain.has_value() || !requested.has_value())
            {
                ok = false;
                continue;
            }

            ok = assertTrue(plain->diagnostics.size() == requested->diagnostics.size(),
                            std::string("asking for -O2 must not change what ") +
                                std::string(fixture) + " reports") &&
                 ok;
        }

        return ok;
    }

    /// The part of the suite one process runs, so that CTest can run the parts in parallel.
    /// Shard `index` of `count` runs the tests, then the fixture rows, whose position is `index`
    /// modulo `count`: the shards of one count run each of them exactly once between them.
    struct Shard
    {
        std::size_t index = 0;
        std::size_t count = 1;

        [[nodiscard]] bool runs(std::size_t position) const
        {
            return position % count == index;
        }
    };

    bool parseCount(std::string_view text, std::size_t& value)
    {
        const char* const end = text.data() + text.size();
        const auto [stop, error] = std::from_chars(text.data(), end, value);
        return error == std::errc{} && stop == end;
    }

    /// Reads `[<shard index> <shard count>]`; without them, the whole suite. Anything else, a
    /// count of zero or an index past the count included, is refused rather than run as a shard
    /// that would check nothing and pass.
    std::optional<Shard> parseShard(int argc, char** argv)
    {
        if (argc == 1)
            return Shard{};

        Shard shard;
        if (argc != 3 || !parseCount(argv[1], shard.index) || !parseCount(argv[2], shard.count) ||
            shard.index >= shard.count)
            return std::nullopt;
        return shard;
    }

    /// Checks the rows of the table `shard` runs, and counts them in `checkedRows`.
    bool testFixtureExpectationTable(const Shard& shard, std::size_t& checkedRows)
    {
        const std::vector<FixtureExpectation>& expectations = fixtureExpectations();
        bool ok = true;
        for (std::size_t row = 0; row < expectations.size(); ++row)
        {
            const FixtureExpectation& expectation = expectations[row];
            if (!shard.runs(row) || expectation.expectCompileFailure)
                continue;

            ok = checkFixtureExpectation(expectation) && ok;
            ok = checkEveryRuleAloneMatchesAllRules(expectation) && ok;
            ++checkedRows;
        }

        return ok;
    }

    /// A tracked false missing join excuses one diagnostic, reported where the entry says, and
    /// nothing else: the row still checks every other diagnostic, and fails, asking for the entry
    /// to go, once the tracked one is no longer reported.
    bool testTrackedMissingJoinsExcuseOnlyWhatTheyName()
    {
        const auto& expectations = fixtureExpectations();
        const auto row = std::find_if(
            expectations.begin(), expectations.end(), [](const FixtureExpectation& expectation)
            { return expectation.path.ends_with("helper_called_twice_joined_race.c"); });
        if (!assertTrue(row != expectations.end() && row->trackedMissingJoins.size() == 2,
                        "the helper row should track its two false missing joins"))
            return false;

        // The failures below are expected: keep their messages out of the test's output, and
        // read them.
        auto check = [](const FixtureExpectation& expectation, std::string& messages)
        {
            std::ostringstream captured;
            std::streambuf* const previous = std::cerr.rdbuf(captured.rdbuf());
            const bool passed = checkFixtureExpectation(expectation);
            std::cerr.rdbuf(previous);
            messages = captured.str();
            return passed;
        };

        bool ok = true;
        std::string messages;

        FixtureExpectation oneUntracked = *row;
        oneUntracked.trackedMissingJoins.pop_back();
        ok = assertTrue(!check(oneUntracked, messages) &&
                            messages.find("missing-join expected 0 diagnostic(s), got 1") !=
                                std::string::npos,
                        "a missing join no entry names should still be counted: " + messages) &&
             ok;

        FixtureExpectation stale = *row;
        stale.trackedMissingJoins.push_back(
            {.issue = "#173", .function = "start", .line = 17, .column = 9});
        ok =
            assertTrue(
                !check(stale, messages) && messages.find("no longer reported") != std::string::npos,
                "an entry naming no reported missing join should fail the row: " + messages) &&
            ok;

        FixtureExpectation otherRule = *row;
        ++otherRule.dataRace;
        ok = assertTrue(!check(otherRule, messages) &&
                            messages.find("data-race expected 2") != std::string::npos,
                        "the other rules should still be checked: " + messages) &&
             ok;

        return ok;
    }

    /// Guards against fixtures that exist but are asserted nowhere. Two real defects — the
    /// three-lock cycle and the helper shared between main and a worker — sat in the tree
    /// undetected precisely because their fixtures were never referenced.
    bool testEveryConcurrencyFixtureIsCovered()
    {
        static constexpr std::string_view kFixtureRoots[] = {
            "tests/fixtures/concurrency",
            "tests/fixtures/concurrency-cxx20",
        };

        std::vector<std::string> expectedPaths;
        expectedPaths.reserve(fixtureExpectations().size());
        for (const FixtureExpectation& expectation : fixtureExpectations())
            expectedPaths.emplace_back(expectation.path);
        std::sort(expectedPaths.begin(), expectedPaths.end());

        const std::filesystem::path projectRoot(CORETRACE_PROJECT_SOURCE_DIR);
        bool ok = true;

        for (const std::string_view root : kFixtureRoots)
        {
            const std::filesystem::path rootPath = projectRoot / root;
            if (!assertTrue(std::filesystem::is_directory(rootPath),
                            "fixture root " + std::string(root) + " should exist"))
            {
                ok = false;
                continue;
            }

            for (const std::filesystem::directory_entry& entry :
                 std::filesystem::recursive_directory_iterator(rootPath))
            {
                if (!entry.is_regular_file())
                    continue;

                const std::string extension = entry.path().extension().string();
                if (extension != ".c" && extension != ".cpp")
                    continue;

                const std::string relativePath =
                    entry.path().lexically_relative(projectRoot).generic_string();
                if (std::binary_search(expectedPaths.begin(), expectedPaths.end(), relativePath))
                    continue;

                std::cerr << "[FAIL] fixture " << relativePath
                          << " is not listed in the expectation table; add a row describing what "
                             "it pins\n";
                ok = false;
            }
        }

        return ok;
    }

    // A program linking the library describes a rule with the text the reports give it: every
    // rule, the compiler diagnostic included, has a title other than its id and a description,
    // the same as the catalog the SARIF report reads.
    bool testEveryRuleIsDescribedThroughThePublicApi()
    {
        bool ok = true;
        std::vector<RuleId> rules = AnalysisOptions::allAvailable().enabledRules;
        rules.push_back(RuleId::CompilerDiagnostic);
        for (const RuleId rule : rules)
        {
            const ctrace::concurrency::RuleDescription described = describeRule(rule);
            const auto& catalog =
                ctrace::concurrency::internal::diagnostics::lookupRuleMetadata(rule);
            const std::string name(toString(rule));
            ok = assertTrue(!described.title.empty() && described.title != name,
                            name + " has a title other than its id") &&
                 ok;
            ok = assertTrue(!described.description.empty(), name + " has a description") && ok;
            ok = assertTrue(described.title == catalog.title &&
                                described.description == catalog.shortDescription &&
                                described.defaultSeverity == catalog.defaultSeverity,
                            name + " is described as the reports describe it") &&
                 ok;
        }
        return ok;
    }
} // namespace

int main(int argc, char** argv)
{
    const std::optional<Shard> shard = parseShard(argc, argv);
    if (!shard.has_value())
    {
        std::cerr << "usage: coretrace_concurrency_analysis_tests [<shard index> <shard count>]\n";
        return 2;
    }

    using Test = bool (*)();
    constexpr Test kTests[] = {
        testDataRaceBasicIsReported,
        testEveryRuleIsDescribedThroughThePublicApi,
        testDataRaceBasicReportsDirectAliasHighConfidence,
        testAtomicVsNonAtomicReportsSharedState,
        testMemberPointerCallsKeepTheirOwnContext,
        testEntriesOrderedElsewhereStillRaceFirstAgainstSecond,
        testEntryParameterThreadsKeepTheObjectOfTheirCall,
        testThreadsOnAPointerReadOutOfAHandedObjectRunOnWhatItHolds,
        testRestartedThreadsRaceWithMainAndNotWithTheJoinedOne,
        testThreadWhoseHandleACalleeFillsAgainOutlivesLaterJoinsOfIt,
        testThreadJoinedByACalleeBeforeItsRestartEndsAtThatJoinAlone,
        testThreadOutlivesAJoinPastAChangeOfItsHandleOnAPathThatNeverReturns,
        testThreadsHandedTheirHandleStorageByTheirCallersOutliveTheJoin,
        testThreadHandedItsStorageStillRacesFirstAgainstSecond,
        testMemberPointerResolverRefusesAnAdjustment,
        testJoinSummariesKeepTheirOffsets,
        testArgumentEffectsTellWritesFromKeeping,
        testLocksInHandleStorageLeaveTheHandleOnlyWhenTyped,
        testTwoReadsOfOneCellAreOneObjectOnlyWhenPlain,
        testOwnAddressOfAStaticTaskCountsWhatAnEarlierRunLeft,
        testOwnAddressIsKeptOnlyByStoresComputedFromTheTask,
        testOwnAddressFollowsCopiesKeptInLocalSlots,
        testOwnAddressOfAStaticTaskFollowsTheOrderOfAnEntryRunningOnce,
        testFieldReadIsSettledOnlyWhenNoWriteMayFollow,
        testOwnAddressOfAGlobalOtherUnitsMayNameIsRefused,
        testOwnAddressRefusesCopiesReadFromASlotHoldingEither,
        testOwnAddressRefusesASlotReadAsAnIntegerHandedOn,
        testOwnAddressKeepsOrderOnlyInTheEntryRunningOnce,
        testOwnAddressOfAStaticTaskInTheFirstRunOfItsFunction,
        testBlockRunsOfLoopsLoweredFromALocalCounter,
        testBlockRunsOfCyclesNestedOrBuiltByGoto,
        testBlockRunsTakeTheStepFromAReadInItsBlock,
        testBlockRunsRefuseACounterNotSetOnEveryWayIn,
        testBlockRunsTakeTheValuesOfTheirCalls,
        testBlockRunsSplitOnAConditionOfTheRun,
        testConstantInCallTakesNoCopyForTheAddressPassed,
        testWhatACallKeepsOfItsOperands,
        testWhatACallWritesThroughItsOperands,
        testTheStandardLibraryIsToldByItsNames,
        testCodeInTheLibraryNamespaceIsToldByItsFile,
        testTheFunctionsHandedToTheStandardLibraryAreTold,
        testWhatTheStandardLibraryTakesIsToldByItsTypes,
        testPlacesOfAPointerStayInTheirArray,
        testInvariantConditionsKeepTheConversionsOfTheirOperands,
        testBlockRunsSplitOnTheConditionsBranchesTest,
        testConstantInCallIsOfTheTypeRead,
        testBlockRunsFollowACounterThroughItsConversions,
        testFieldReadIsSettledForTheRestOfARun,
        testThreadIdentifiersComparedAreOnlyNamed,
        testThreadIdentifiersComparedBesideAThreadAreNotWrittenPast,
        testWritesAroundACreationAreOrderedByItsPaths,
        testClassDataRaceReportsGlobalCounter,
        testSharedObjectByRefReportsGlobalCounter,
        testMutexProtectedFixtureHasNoDiagnostics,
        testTwoGlobalFixtureOnlyReportsRacySymbol,
        testThreadLocalClassHasNoDiagnostics,
        testMoveSemanticsRaceUsesUserLocations,
        testCallsiteLockProtectedHelperHasNoRace,
        testAliasGlobalPointerReportsLowConfidenceRace,
        testAliasAmbiguousPointerHasNoFalsePositive,
        testUnprotectedCallsiteHelperReportsRace,
        testPartialCallsiteLockReportsRace,
        testNestedCallsiteLockProtectedHelperHasNoRace,
        testPThreadJoinAllHasNoMissingJoin,
        testPThreadDetachAllHasNoMissingJoin,
        testPThreadHandlePointerJoinHasNoMissingJoin,
        testStdThreadJoinHasNoMissingJoin,
        testStdThreadMoveJoinHasNoMissingJoin,
        testMissingJoinBasicReportsOutstandingPThread,
        testMissingJoinDetachMixReportsOnlyOutstandingThread,
        testPThreadJoinMixReportsOnlyUnresolvedHandle,
        testStdThreadMissingJoinReportsJoinableHandle,
        testDetachedStdThreadFixtureHasNoMissingJoin,
        testDeadlockBasicReportsLockOrderCycle,
        testRecursiveDeadlockReportsReacquiredLock,
        testHelperOrderReportedWhereTaken,
        testKeptObjectLockIsNoGate,
        testEachRunOfABoundEntryTakesItsOwnOrders,
        testHandedEntryRunElsewhereIsBoundToNothing,
        testProgramIndexCountsEachUnitOnce,
        testConsistentLockOrderHasNoDeadlock,
        testOppositeLockOrderOutsideThreadsHasNoDeadlock,
        testIndependentLocksHaveNoDeadlock,
        testLockOrderSearchLimitIsANoticeNotAFinding,
        testCompleteLockOrderSearchGivesNoNotice,
        testOwnerAccessToLocalObjectNamesSharedObjectNotGlobal,
        testOwnerAccessToGlobalObjectStillNamesGlobal,
        testDefaultOptionsEnableEveryAvailableRule,
        testAccessCountsDistinguishNotComputedFromZero,
        testOptimizationRequestDoesNotChangeFindings,
        testTrackedMissingJoinsExcuseOnlyWhatTheyName,
        testEveryConcurrencyFixtureIsCovered,
    };

    bool ok = true;
    std::size_t testsRun = 0;
    for (std::size_t position = 0; position < std::size(kTests); ++position)
    {
        if (!shard->runs(position))
            continue;

        ok = kTests[position]() && ok;
        ++testsRun;
    }

    std::size_t fixturesChecked = 0;
    ok = testFixtureExpectationTable(*shard, fixturesChecked) && ok;

    if (!ok)
        return 1;

    std::cout << "[PASS] concurrency analysis tests, shard " << shard->index << " of "
              << shard->count << ": " << testsRun << " tests, " << fixturesChecked << " fixtures\n";
    return 0;
}
