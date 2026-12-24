// SPDX-License-Identifier: Apache-2.0
#include "coretrace_concurrency_analysis.hpp"
#include "coretrace_concurrency_analyzer.hpp"

#include <llvm/ADT/SmallString.h>
#include <llvm/Bitcode/BitcodeWriter.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace
{
    using ctrace::concurrency::AnalysisOptions;
    using ctrace::concurrency::CompileErrc;
    using ctrace::concurrency::CompileError;
    using ctrace::concurrency::CompileRequest;
    using ctrace::concurrency::CompileResult;
    using ctrace::concurrency::Diagnostic;
    using ctrace::concurrency::DiagnosticReport;
    using ctrace::concurrency::FunctionSummary;
    using ctrace::concurrency::InMemoryIRCompiler;
    using ctrace::concurrency::IRFormat;
    using ctrace::concurrency::LoadedUnit;
    using ctrace::concurrency::ProjectAnalysisReport;
    using ctrace::concurrency::ProjectConcurrencyAnalyzer;
    using ctrace::concurrency::ProjectUnitSource;
    using ctrace::concurrency::RelatedLocation;
    using ctrace::concurrency::RuleId;
    using ctrace::concurrency::SingleTUConcurrencyAnalyzer;
    using ctrace::concurrency::SourceLocation;

    constexpr std::string_view kProjectRoot = "tests/fixtures/concurrency-project";

    std::filesystem::path projectFixturePath(std::string_view relativePath)
    {
        return std::filesystem::path(CORETRACE_PROJECT_SOURCE_DIR) / kProjectRoot / relativePath;
    }

    bool assertTrue(bool condition, const std::string& message)
    {
        if (condition)
            return true;

        std::cerr << "[FAIL] " << message << "\n";
        return false;
    }

    /// Compiles the units of a project into the bitcode source the project analysis reads, and
    /// keeps the compiled modules alongside for the single-unit comparisons.
    class CompiledProject
    {
      public:
        [[nodiscard]] bool add(std::string_view relativePath,
                               std::vector<std::string> compileArgs = {})
        {
            CompileRequest request;
            request.inputFile = projectFixturePath(relativePath).string();
            request.extraCompileArgs = std::move(compileArgs);
            request.format = IRFormat::BC;

            CompileResult result = InMemoryIRCompiler().compile(request, context_);
            if (!result.success || result.module == nullptr)
            {
                std::cerr << "[FAIL] project fixture compile failed for " << relativePath << "\n";
                return false;
            }

            // parseBC keeps a non-owning view over the bitcode buffer, so the copy the module
            // reads stays alive here; the source gets its own copy to parse on demand.
            units_.add(request.inputFile, result.llvmBitcode);
            bitcodes_.push_back(std::move(result.llvmBitcode));
            modules_.push_back(std::move(result.module));
            return true;
        }

        [[nodiscard]] const ProjectUnitSource& units() const noexcept
        {
            return units_;
        }

        [[nodiscard]] const llvm::Module& moduleAt(std::size_t index) const
        {
            return *modules_.at(index);
        }

        [[nodiscard]] const std::string& bitcodeAt(std::size_t index) const
        {
            return bitcodes_.at(index);
        }

      private:
        llvm::LLVMContext context_;
        ProjectUnitSource units_;
        std::vector<std::string> bitcodes_;
        std::vector<std::unique_ptr<llvm::Module>> modules_;
    };

    std::optional<std::string> symbolOf(const Diagnostic& diagnostic)
    {
        const auto it = diagnostic.properties.find("symbol");
        if (it == diagnostic.properties.end())
            return std::nullopt;

        if (const auto* value = std::get_if<std::string>(&it->second))
            return *value;

        return std::nullopt;
    }

    std::size_t countRacesOn(const DiagnosticReport& report, std::string_view symbol)
    {
        std::size_t count = 0;
        for (const Diagnostic& diagnostic : report.diagnostics)
        {
            if (diagnostic.ruleId != RuleId::DataRaceGlobal)
                continue;

            const std::optional<std::string> reported = symbolOf(diagnostic);
            if (reported.has_value() && *reported == symbol)
                ++count;
        }

        return count;
    }

    std::string placeOf(const SourceLocation& location)
    {
        return std::filesystem::path(location.file).filename().string() + ':' + location.function +
               ':' + std::to_string(location.line);
    }

    /// Each race on a symbol as the accesses it joins, `file:function:line ~ ...`: which race is
    /// reported, which a count alone would not tell from another one.
    std::vector<std::string> racesOn(const DiagnosticReport& report, std::string_view symbol)
    {
        std::vector<std::string> races;
        for (const Diagnostic& diagnostic : report.diagnostics)
        {
            const std::optional<std::string> reported = symbolOf(diagnostic);
            if (diagnostic.ruleId != RuleId::DataRaceGlobal || !reported.has_value() ||
                *reported != symbol)
            {
                continue;
            }

            std::vector<std::string> places = {placeOf(diagnostic.location)};
            for (const RelatedLocation& related : diagnostic.relatedLocations)
                places.push_back(placeOf(related.location));
            std::sort(places.begin(), places.end());

            std::string race;
            for (const std::string& place : places)
                race += (race.empty() ? "" : " ~ ") + place;
            races.push_back(std::move(race));
        }
        std::sort(races.begin(), races.end());
        return races;
    }

    /// The acceptance case for the project mode: the spawn lives in `main.c`, the racing body in
    /// `worker.c`, and neither unit holds both halves of the proof.
    bool testSpawnInOneUnitRacesWithBodyInAnother()
    {
        CompiledProject project;
        if (!project.add("cross-tu-data-race/main.c") ||
            !project.add("cross-tu-data-race/worker.c"))
        {
            return false;
        }

        const ProjectAnalysisReport analysis =
            ProjectConcurrencyAnalyzer().analyze(project.units());

        return assertTrue(countRacesOn(analysis.report, "shared_counter") > 0,
                          "cross-TU project should report the race on shared_counter") &&
               assertTrue(analysis.skippedIncompatibleModules.empty(),
                          "units of one project share an ABI and none should be skipped");
    }

    /// The same worker unit alone must stay silent. Without this, the test above would pass even
    /// if the cross-unit reasoning did nothing.
    bool testWorkerUnitAloneReportsNothing()
    {
        CompiledProject project;
        if (!project.add("cross-tu-data-race/worker.c"))
            return false;

        const DiagnosticReport report = SingleTUConcurrencyAnalyzer().analyze(project.moduleAt(0));

        return assertTrue(countRacesOn(report, "shared_counter") == 0,
                          "worker.c alone proves no concurrency and must report no race");
    }

    /// Order of the units is a property of the build system, not of the program, so it must not
    /// change what is reported.
    bool testUnitOrderDoesNotChangeTheReport()
    {
        CompiledProject forward;
        CompiledProject reversed;
        if (!forward.add("cross-tu-data-race/main.c") ||
            !forward.add("cross-tu-data-race/worker.c") ||
            !reversed.add("cross-tu-data-race/worker.c") ||
            !reversed.add("cross-tu-data-race/main.c"))
        {
            return false;
        }

        const ProjectAnalysisReport first = ProjectConcurrencyAnalyzer().analyze(forward.units());
        const ProjectAnalysisReport second = ProjectConcurrencyAnalyzer().analyze(reversed.units());

        return assertTrue(countRacesOn(first.report, "shared_counter") ==
                              countRacesOn(second.report, "shared_counter"),
                          "reversing the unit order must not change the reported races");
    }

    /// A project is not a heap of files: passing the same unit twice describes one program, and
    /// the same conflict must not be reported twice.
    bool testRepeatedUnitIsNotReportedTwice()
    {
        CompiledProject project;
        if (!project.add("cross-tu-data-race/main.c") ||
            !project.add("cross-tu-data-race/worker.c"))
        {
            return false;
        }

        const ProjectAnalysisReport once = ProjectConcurrencyAnalyzer().analyze(project.units());

        ProjectUnitSource repeated = project.units();
        repeated.add(repeated.identifier(1), project.bitcodeAt(1));
        const ProjectAnalysisReport twice = ProjectConcurrencyAnalyzer().analyze(repeated);

        return assertTrue(countRacesOn(once.report, "shared_counter") ==
                              countRacesOn(twice.report, "shared_counter"),
                          "a unit listed twice must not duplicate its diagnostics");
    }

    /// The second half of the boundary: the conflict is entirely inside one unit, but the object
    /// it is about is defined in another. Without the whole-program view, `extern int` and an
    /// unresolved symbol are indistinguishable.
    bool testExternGlobalDefinedInAnotherUnitIsTracked()
    {
        CompiledProject project;
        if (!project.add("cross-tu-extern-global/app.c") ||
            !project.add("cross-tu-extern-global/state.c"))
        {
            return false;
        }

        const ProjectAnalysisReport analysis =
            ProjectConcurrencyAnalyzer().analyze(project.units());

        return assertTrue(countRacesOn(analysis.report, "g_shared_state") > 0,
                          "a global defined in another unit must still be tracked");
    }

    /// A second pass is owed to a unit only when the program-wide view can change a fact a
    /// selected rule reads. The mutable global defined in state.c changes what app.c's accesses
    /// mean, which matters to a rule reading accesses and to no other (#52).
    bool testExternGlobalReanalysisFollowsTheSelection()
    {
        CompiledProject project;
        if (!project.add("cross-tu-extern-global/app.c") ||
            !project.add("cross-tu-extern-global/state.c"))
        {
            return false;
        }

        const ProjectAnalysisReport races =
            ProjectConcurrencyAnalyzer(AnalysisOptions{.enabledRules = {RuleId::DataRaceGlobal}})
                .analyze(project.units());
        const ProjectAnalysisReport waits =
            ProjectConcurrencyAnalyzer(
                AnalysisOptions{.enabledRules = {RuleId::ConditionWaitWithoutPredicate}})
                .analyze(project.units());

        return assertTrue(races.reanalyzedUnitCount == 1,
                          "a rule reading accesses reanalyses the unit that declares the global") &&
               assertTrue(countRacesOn(races.report, "g_shared_state") > 0,
                          "and reports the race the second pass makes visible") &&
               assertTrue(waits.reanalyzedUnitCount == 0,
                          "a rule reading no access reanalyses nothing for that global");
    }

    /// A vtable and type information declared here and defined in another unit are constant
    /// data no thread writes. The program-wide view changes nothing about this unit, so it
    /// must not be analysed a second time (#52).
    bool testConstantDeclarationsTriggerNoSecondPass()
    {
        CompiledProject project;
        const std::vector<std::string> args = {"-std=c++20"};
        if (!project.add("cross-tu-vtable-declaration/widget.cpp", args) ||
            !project.add("cross-tu-vtable-declaration/main.cpp", args))
        {
            return false;
        }

        const ProjectAnalysisReport analysis =
            ProjectConcurrencyAnalyzer().analyze(project.units());
        return assertTrue(analysis.complete(), "both units are analysed") &&
               assertTrue(analysis.reanalyzedUnitCount == 0,
                          "declaring a vtable and type information defined elsewhere triggers no "
                          "second pass");
    }

    /// The same application unit alone must stay silent, or the test above would prove nothing.
    bool testUnresolvedExternIsNotTracked()
    {
        CompiledProject project;
        if (!project.add("cross-tu-extern-global/app.c"))
            return false;

        const DiagnosticReport report = SingleTUConcurrencyAnalyzer().analyze(project.moduleAt(0));

        return assertTrue(countRacesOn(report, "g_shared_state") == 0,
                          "an extern with no visible definition must not be reported");
    }

    std::size_t countDeadlocks(const DiagnosticReport& report)
    {
        std::size_t count = 0;
        for (const Diagnostic& diagnostic : report.diagnostics)
        {
            if (diagnostic.ruleId == RuleId::DeadlockLockOrder)
                ++count;
        }

        return count;
    }

    /// The third thing that crosses the boundary: what a helper does to the lock it is handed.
    /// `workers.c` holds the inversion and never names a lock primitive; `sync.c` holds the
    /// helpers and no ordering of its own.
    bool testLockWrapperDefinedInAnotherUnitClosesTheCycle()
    {
        CompiledProject project;
        if (!project.add("cross-tu-lock-wrapper/workers.c") ||
            !project.add("cross-tu-lock-wrapper/sync.c"))
        {
            return false;
        }

        const ProjectAnalysisReport analysis =
            ProjectConcurrencyAnalyzer().analyze(project.units());

        return assertTrue(countDeadlocks(analysis.report) > 0,
                          "an inversion through helpers defined elsewhere must be reported");
    }

    /// A unit whose lock-order search stops at its bound says so in the project's report, next
    /// to the units after it, and once however often it is listed.
    bool testCycleSearchLimitReachesTheProjectReport()
    {
        CompiledProject project;
        if (!project.add(
                "../concurrency/deadlock/deadlock_cycle_search_reaches_exploration_limit.c") ||
            !project.add("cross-tu-lock-wrapper/sync.c"))
        {
            return false;
        }

        const AnalysisOptions options{.enabledRules = {RuleId::DeadlockLockOrder}};
        const ProjectAnalysisReport once =
            ProjectConcurrencyAnalyzer(options).analyze(project.units());

        ProjectUnitSource repeated = project.units();
        repeated.add(repeated.identifier(0), project.bitcodeAt(0));
        const ProjectAnalysisReport twice = ProjectConcurrencyAnalyzer(options).analyze(repeated);

        return assertTrue(once.report.notices.size() == 1 &&
                              once.report.notices.front().id == "cycle-search-limit-reached",
                          "a unit's stopped search should reach the project's report") &&
               assertTrue(countDeadlocks(once.report) == 4,
                          "the notice should count as no diagnostic in a project") &&
               assertTrue(twice.report.notices == once.report.notices,
                          "a unit listed twice should give its notice once");
    }

    /// The same for a helper defined in another unit: what it does to the lock it is handed
    /// changes the lock state workers.c is judged under, which matters to a rule reading lock
    /// state and to no other (#52).
    bool testLockSummaryReanalysisFollowsTheSelection()
    {
        CompiledProject project;
        if (!project.add("cross-tu-lock-wrapper/workers.c") ||
            !project.add("cross-tu-lock-wrapper/sync.c"))
        {
            return false;
        }

        const ProjectAnalysisReport cycles =
            ProjectConcurrencyAnalyzer(AnalysisOptions{.enabledRules = {RuleId::DeadlockLockOrder}})
                .analyze(project.units());
        const ProjectAnalysisReport waits =
            ProjectConcurrencyAnalyzer(
                AnalysisOptions{.enabledRules = {RuleId::ConditionWaitWithoutPredicate}})
                .analyze(project.units());

        return assertTrue(cycles.reanalyzedUnitCount == 1,
                          "a rule reading lock state reanalyses the unit calling the helpers") &&
               assertTrue(countDeadlocks(cycles.report) > 0,
                          "and reports the cycle the second pass makes visible") &&
               assertTrue(waits.reanalyzedUnitCount == 0,
                          "a rule reading no lock state reanalyses nothing for those helpers");
    }

    /// The worker unit alone cannot see what the helpers do, and must not guess.
    bool testWorkerUnitWithoutTheHelpersReportsNoCycle()
    {
        CompiledProject project;
        if (!project.add("cross-tu-lock-wrapper/workers.c"))
            return false;

        const DiagnosticReport report = SingleTUConcurrencyAnalyzer().analyze(project.moduleAt(0));

        return assertTrue(countDeadlocks(report) == 0,
                          "opaque helpers must not produce a lock-order finding");
    }

    std::size_t countMissingJoins(const DiagnosticReport& report)
    {
        std::size_t count = 0;
        for (const Diagnostic& diagnostic : report.diagnostics)
        {
            if (diagnostic.ruleId == RuleId::MissingJoin)
                ++count;
        }

        return count;
    }

    /// A thread started in one unit and joined in another is not leaked. Only the program sees
    /// both halves, so this is a finding the project mode must remove rather than add.
    bool testHandleJoinedInAnotherUnitIsNotOutstanding()
    {
        CompiledProject project;
        if (!project.add("cross-tu-handle-lifecycle/start.c") ||
            !project.add("cross-tu-handle-lifecycle/stop.c") ||
            !project.add("cross-tu-handle-lifecycle/main.c"))
        {
            return false;
        }

        const ProjectAnalysisReport analysis =
            ProjectConcurrencyAnalyzer().analyze(project.units());

        return assertTrue(countMissingJoins(analysis.report) == 0,
                          "a handle joined in another unit must not be reported as outstanding");
    }

    /// The creating unit alone must still report it: it genuinely cannot know.
    bool testCreatingUnitAloneStillReportsTheHandle()
    {
        CompiledProject project;
        if (!project.add("cross-tu-handle-lifecycle/start.c"))
            return false;

        const DiagnosticReport report = SingleTUConcurrencyAnalyzer().analyze(project.moduleAt(0));

        return assertTrue(countMissingJoins(report) == 1,
                          "the creating unit alone has no evidence the handle is ever joined");
    }

    /// A thread started detached, or detaching itself, needs no join, but that resolves no other
    /// thread another unit starts into the same global handle and never joins.
    bool testDetachedCreationResolvesNoOtherUnitsThread()
    {
        const auto missingJoinsWith = [](const char* detaching)
        {
            CompiledProject project;
            if (!project.add("cross-tu-detached-creation-shared-handle/main.c") ||
                !project.add(std::string("cross-tu-detached-creation-shared-handle/") +
                             detaching) ||
                !project.add("cross-tu-detached-creation-shared-handle/other.c"))
            {
                return std::numeric_limits<std::size_t>::max();
            }
            return countMissingJoins(ProjectConcurrencyAnalyzer().analyze(project.units()).report);
        };

        return assertTrue(missingJoinsWith("self_detaching.c") == 1,
                          "only the other unit's thread is left joinable beside one detaching "
                          "itself") &&
               assertTrue(missingJoinsWith("attribute_detached.c") == 1,
                          "only the other unit's thread is left joinable beside one started "
                          "detached");
    }

    /// A weak entry detaching itself tells nothing of the strong one another unit defines, which
    /// is the one the program runs.
    bool testWeakEntryDetachingItselfLeavesTheStrongOneJoinable()
    {
        CompiledProject project;
        if (!project.add("cross-tu-weak-self-detaching-entry/main.c") ||
            !project.add("cross-tu-weak-self-detaching-entry/start.c") ||
            !project.add("cross-tu-weak-self-detaching-entry/worker.c"))
        {
            return false;
        }

        return assertTrue(
            countMissingJoins(ProjectConcurrencyAnalyzer().analyze(project.units()).report) == 1,
            "the strong entry never detaches itself and nobody joins its thread");
    }

    /// In a project, as alone, a thread main starts through its task's self field before the
    /// writer starts replaces no handle of the writer's, which publishes a pointer in the task:
    /// nothing else in the project names main.
    bool testStartThroughSelfFieldBeforeWriterInAProject()
    {
        CompiledProject project;
        if (!project.add("cross-tu-start-through-self-before-writer/main.c") ||
            !project.add("cross-tu-start-through-self-before-writer/report.c"))
        {
            return false;
        }

        return assertTrue(
            ProjectConcurrencyAnalyzer().analyze(project.units()).report.diagnostics.empty(),
            "the join waits for the writer before main reads shared");
    }

    /// In a project, a thread whose entry another unit defines is judged by what that unit tells
    /// it writes: one writing nothing leaves the writer's handle alone, and the join through the
    /// task's self field waits for the writer.
    bool testThreadDefinedElsewhereWritingNothingLeavesTheHandle()
    {
        CompiledProject project;
        if (!project.add("cross-tu-thread-elsewhere-writing-nothing/main.c") ||
            !project.add("cross-tu-thread-elsewhere-writing-nothing/idle.c"))
        {
            return false;
        }

        return assertTrue(
            ProjectConcurrencyAnalyzer().analyze(project.units()).report.diagnostics.empty(),
            "the join waits for the writer before main reads shared");
    }

    /// The same summary tells when such a thread starts another thread into the writer's handle:
    /// the join of that handle no longer waits for the writer, and main's read of shared races.
    bool testThreadDefinedElsewhereStartingIntoTheHandleReplacesIt()
    {
        CompiledProject project;
        if (!project.add("cross-tu-thread-elsewhere-replacing-handle/main.c") ||
            !project.add("cross-tu-thread-elsewhere-replacing-handle/replace.c"))
        {
            return false;
        }

        const DiagnosticReport report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(report.diagnostics.size() == 1 && countRacesOn(report, "shared") == 1,
                          "main's read of shared races with the writer, and nothing else");
    }

    /// In a project where no other unit calls main back, main runs once: the copy it takes of its
    /// static task's self field before keeping the task's address there holds what the field held
    /// before, and the join through the field waits for the writer. Only idle, never joined, is
    /// reported (#241).
    bool testStaticTaskFieldReadBeforeItsAddressInMainRunningOnce()
    {
        CompiledProject project;
        if (!project.add("cross-tu-static-task-main-runs-once/main.c") ||
            !project.add("cross-tu-static-task-main-runs-once/again.c"))
        {
            return false;
        }

        const DiagnosticReport report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        constexpr unsigned kIdleCreationLine = 45;
        return assertTrue(report.diagnostics.size() == 1 && countMissingJoins(report) == 1 &&
                              report.diagnostics.front().location.line == kIdleCreationLine,
                          "only idle's creation, never joined, is reported");
    }

    /// Existing single-unit fixtures, analysed as one-unit projects. The project mode adds
    /// knowledge; it must never subtract any. This is what catches a cross-unit change quietly
    /// losing a finding the single-unit path still makes.
    bool testProjectModeKeepsEverySingleUnitFinding()
    {
        constexpr std::string_view kFixtures[] = {
            "concurrency/data-race/data_race_basic.c",
            "concurrency/data-race/data_race_mutex_protected.c",
            "concurrency/deadlock/deadlock_basic.c",
            "concurrency/deadlock/deadlock_consistent_order_no_diagnostic.c",
            "concurrency/missing-join/missing_join_basic.c",
            "concurrency/missing-join/pthread_join_all_no_missing_join.c",
        };

        bool ok = true;
        for (const std::string_view fixture : kFixtures)
        {
            llvm::LLVMContext context;
            CompileRequest request;
            request.inputFile =
                (std::filesystem::path(CORETRACE_PROJECT_SOURCE_DIR) / "tests/fixtures" / fixture)
                    .string();
            request.format = IRFormat::BC;

            CompileResult compiled = InMemoryIRCompiler().compile(request, context);
            if (!assertTrue(compiled.success && compiled.module != nullptr,
                            std::string("fixture compiles: ") + std::string(fixture)))
            {
                ok = false;
                continue;
            }

            const DiagnosticReport alone = SingleTUConcurrencyAnalyzer().analyze(*compiled.module);
            ProjectUnitSource single;
            single.add(request.inputFile, compiled.llvmBitcode);
            const ProjectAnalysisReport asProject = ProjectConcurrencyAnalyzer().analyze(single);

            ok = assertTrue(asProject.report.diagnostics.size() >= alone.diagnostics.size(),
                            std::string("project mode keeps every finding of ") +
                                std::string(fixture)) &&
                 ok;

            // A fixture with no diagnostic alone must stay clean: that is where a new false
            // positive would show up.
            if (alone.diagnostics.empty())
            {
                ok = assertTrue(asProject.report.diagnostics.empty(),
                                std::string("project mode adds no finding to ") +
                                    std::string(fixture)) &&
                     ok;
            }
        }

        return ok;
    }

    std::size_t countRule(const DiagnosticReport& report, RuleId rule)
    {
        std::size_t count = 0;
        for (const Diagnostic& diagnostic : report.diagnostics)
        {
            if (diagnostic.ruleId == rule)
                ++count;
        }

        return count;
    }

    std::vector<std::string> idiomaticServiceArgs()
    {
        return {"-std=c++20", "-I" + projectFixturePath("idiomatic-cxx-service").string()};
    }

    /// A service written the way C++ services are written: synchronisation behind hand-rolled
    /// wrappers, shared state held as members, a thread started from a pointer-to-member, and a
    /// fork whose children keep running the same program.
    ///
    /// The fork is judged against the whole program: the unit that forks starts no thread of its
    /// own, and only the unit next to it does.
    bool testIdiomaticServiceReportsWhatCrossesTheProgram()
    {
        CompiledProject project;
        const std::vector<std::string> args = idiomaticServiceArgs();
        if (!project.add("idiomatic-cxx-service/worker.cpp", args) ||
            !project.add("idiomatic-cxx-service/supervisor.cpp", args) ||
            !project.add("idiomatic-cxx-service/main.cpp", args))
        {
            return false;
        }

        const ProjectAnalysisReport analysis =
            ProjectConcurrencyAnalyzer().analyze(project.units());

        return assertTrue(countRule(analysis.report, RuleId::ForkAfterThreadCreation) == 1,
                          "the fork is unsafe because another unit starts a thread") &&
               assertTrue(countRule(analysis.report, RuleId::UnreapedChildProcess) == 1,
                          "no unit of the program collects the children");
    }

    /// The forking unit alone starts no thread, so on its own it has no reason to object.
    /// Without this, the test above would pass even if the fork rule ignored the program.
    bool testForkingUnitAloneDoesNotSeeTheThreads()
    {
        CompiledProject project;
        if (!project.add("idiomatic-cxx-service/supervisor.cpp", idiomaticServiceArgs()))
            return false;

        const DiagnosticReport report = SingleTUConcurrencyAnalyzer().analyze(project.moduleAt(0));

        return assertTrue(countRule(report, RuleId::ForkAfterThreadCreation) == 0,
                          "a unit that starts no thread cannot call its own fork unsafe") &&
               assertTrue(countRule(report, RuleId::UnreapedChildProcess) == 1,
                          "the unreaped child is visible from the forking unit alone");
    }

    /// A child forked in one unit and reaped by a helper in another is collected. Reaping is
    /// judged against the whole program, like the threads a fork is judged against (#89).
    bool testChildReapedInAnotherUnitIsCollected()
    {
        CompiledProject project;
        if (!project.add("cross-tu-reaped-elsewhere/main.c") ||
            !project.add("cross-tu-reaped-elsewhere/reaper.c"))
        {
            return false;
        }

        const ProjectAnalysisReport analysis =
            ProjectConcurrencyAnalyzer().analyze(project.units());

        return assertTrue(countRule(analysis.report, RuleId::UnreapedChildProcess) == 0,
                          "a child reaped by a helper in another unit is not left a zombie");
    }

    /// The forking unit alone must still report the child: it genuinely cannot know. Without
    /// this, the test above would pass even if the rule never looked at the fork.
    bool testForkingUnitAloneStillReportsTheChild()
    {
        CompiledProject project;
        if (!project.add("cross-tu-reaped-elsewhere/main.c"))
            return false;

        const DiagnosticReport report = SingleTUConcurrencyAnalyzer().analyze(project.moduleAt(0));

        return assertTrue(countRule(report, RuleId::UnreapedChildProcess) == 1,
                          "the forking unit alone has no evidence the child is ever collected");
    }

    /// The reaping elsewhere changes what the forking unit concludes for unreaped-child, and
    /// for no other rule: fork-after-thread asks about threads, not about waits (#89).
    bool testReapingReanalysisFollowsTheSelection()
    {
        CompiledProject project;
        if (!project.add("cross-tu-reaped-elsewhere/main.c") ||
            !project.add("cross-tu-reaped-elsewhere/reaper.c"))
        {
            return false;
        }

        const ProjectAnalysisReport reaping =
            ProjectConcurrencyAnalyzer(
                AnalysisOptions{.enabledRules = {RuleId::UnreapedChildProcess}})
                .analyze(project.units());
        const ProjectAnalysisReport forking =
            ProjectConcurrencyAnalyzer(
                AnalysisOptions{.enabledRules = {RuleId::ForkAfterThreadCreation}})
                .analyze(project.units());

        return assertTrue(reaping.reanalyzedUnitCount == 1,
                          "unreaped-child reanalyses the unit that forks without reaping") &&
               assertTrue(countRule(reaping.report, RuleId::UnreapedChildProcess) == 0,
                          "and the second pass sees the child collected") &&
               assertTrue(forking.reanalyzedUnitCount == 0,
                          "fork-after-thread reanalyses nothing for a wait in another unit");
    }

    /// Threads joined by a helper defined in another unit are finished at the call: no local
    /// escapes, no memory is freed under a running thread, and the result read afterwards does
    /// not race. The thread-local read through the pointer the thread published is the one real
    /// defect, and it only becomes visible once the join is (#89).
    bool testThreadsJoinedByAHelperInAnotherUnitAreFinished()
    {
        CompiledProject project;
        if (!project.add("cross-tu-helper-join/workers.c") ||
            !project.add("cross-tu-helper-join/join.c"))
        {
            return false;
        }

        const ProjectAnalysisReport analysis =
            ProjectConcurrencyAnalyzer().analyze(project.units());
        const DiagnosticReport& report = analysis.report;

        return assertTrue(countRule(report, RuleId::ThreadArgumentEscapesFrame) == 0,
                          "a local outlives a thread joined by a helper in another unit") &&
               assertTrue(countRule(report, RuleId::ThreadArgumentFreedEarly) == 0,
                          "memory freed after that join is no longer in use") &&
               assertTrue(countRule(report, RuleId::DataRaceGlobal) == 0,
                          "a result read after that join does not race") &&
               assertTrue(countRule(report, RuleId::MissingJoin) == 0,
                          "a handle joined by that helper is resolved") &&
               assertTrue(countRule(report, RuleId::ThreadLocalOutlivesThread) == 1,
                          "the thread-local read after that join is reported");
    }

    /// The threading unit alone must keep its conclusions: it genuinely cannot see the join.
    /// Without this, the test above would pass even if the rules never looked at the threads.
    bool testThreadingUnitAloneCannotSeeTheHelperJoin()
    {
        CompiledProject project;
        if (!project.add("cross-tu-helper-join/workers.c"))
            return false;

        const DiagnosticReport report = SingleTUConcurrencyAnalyzer().analyze(project.moduleAt(0));

        return assertTrue(countRule(report, RuleId::ThreadArgumentEscapesFrame) == 1,
                          "alone, the local handed to a thread escapes") &&
               assertTrue(countRule(report, RuleId::ThreadArgumentFreedEarly) == 1,
                          "alone, the memory is freed under a running thread") &&
               assertTrue(countRule(report, RuleId::DataRaceGlobal) > 0,
                          "alone, the result races") &&
               assertTrue(countRule(report, RuleId::ThreadLocalOutlivesThread) == 0,
                          "alone, no join ends the thread that owns the thread-local") &&
               assertTrue(countRule(report, RuleId::MissingJoin) == 0,
                          "alone, a handle given to a function with no body here may be joined "
                          "there, whether pthread_t is a pointer or an integer");
    }

    /// An element a spawn loop hands to each of its threads is no longer that thread's own when
    /// another unit starts the same entry on it (#108).
    bool testElementHandedOutInAnotherUnitTooStillRaces()
    {
        CompiledProject project;
        if (!project.add("per-thread-element-spawned-elsewhere/main.c") ||
            !project.add("per-thread-element-spawned-elsewhere/extra.c"))
        {
            return false;
        }

        const DiagnosticReport& report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(countRule(report, RuleId::DataRaceGlobal) == 1,
                          "thread 0 and the other unit's thread write the same element") &&
               assertTrue(countRule(report, RuleId::MissingJoin) == 0, "every thread is joined");
    }

    /// An element whose address a function of another unit publishes may be written by any
    /// thread there, beside the thread it was handed to (#108).
    bool testElementKeptByAnotherUnitStillRaces()
    {
        CompiledProject project;
        if (!project.add("per-thread-element-kept-elsewhere/main.c") ||
            !project.add("per-thread-element-kept-elsewhere/keeper.c"))
        {
            return false;
        }

        const DiagnosticReport& report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(countRule(report, RuleId::DataRaceGlobal) == 1,
                          "the observer writes the element its thread writes") &&
               assertTrue(countRule(report, RuleId::MissingJoin) == 0, "every thread is joined");
    }

    /// A spawn binds an entry handed to its helper to the object the call hands only where no
    /// other unit refers to the entry: one that does may run it on what it passes, under another
    /// lock. Its run on other races with reader, which holds task's lock as the thread does
    /// (#235).
    bool testHandedEntryRunByAnotherUnitStillRaces()
    {
        CompiledProject project;
        if (!project.add("handed-entry-run-by-another-unit/main.c") ||
            !project.add("handed-entry-run-by-another-unit/runs_entry.c"))
        {
            return false;
        }

        const DiagnosticReport& report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(countRacesOn(report, "shared") == 1,
                          "reader races with writer's run in the other unit, under other's lock");
    }

    /// The control: another unit that refers to nothing of the entry leaves it bound to task, and
    /// every run of writer holds task's lock, as reader does (#235).
    bool testHandedEntryOtherUnitsLeaveAloneStaysBound()
    {
        CompiledProject project;
        if (!project.add("handed-entry-run-by-another-unit/main.c") ||
            !project.add("handed-entry-run-by-another-unit/runs_nothing.c"))
        {
            return false;
        }

        const DiagnosticReport& report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(countRule(report, RuleId::DataRaceGlobal) == 0,
                          "every run of writer holds task's lock, as reader does");
    }

    /// Another unit starting a handed entry on another object runs it under another lock: the
    /// thread it starts races with the one the helper starts on task, and with reader (#235).
    bool testHandedEntryStartedByAnotherUnitStillRaces()
    {
        CompiledProject project;
        if (!project.add("handed-entry-started-by-another-unit/main.c") ||
            !project.add("handed-entry-started-by-another-unit/starts_entry.c"))
        {
            return false;
        }

        const DiagnosticReport& report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(countRacesOn(report, "shared") == 2,
                          "the thread on other races with the thread on task and with reader");
    }

    /// Another unit calling a function that passes a handed entry's helper its object may pass
    /// another: startWriter, called there on other, starts writer under other's lock, which
    /// excludes nothing reader holds (#235).
    bool testHandedEntryObjectPassedByAnotherUnitStillRaces()
    {
        CompiledProject project;
        if (!project.add("handed-entry-object-passed-by-another-unit/main.c") ||
            !project.add("handed-entry-object-passed-by-another-unit/starts_through_helper.c"))
        {
            return false;
        }

        const DiagnosticReport& report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(countRacesOn(report, "shared") == 1,
                          "reader races with the thread the other unit starts on other");
    }

    /// The run of a handed entry by another unit must reach the entry's unit even when the two
    /// share no variable and no thread handle: only the other unit's reference to writer then
    /// sends main.c back to analysis with the program known, and writer, run on the other unit's
    /// own object, races with reader (#235).
    bool testHandedEntryRunByAnotherUnitSharingNoVariableStillRaces()
    {
        CompiledProject project;
        if (!project.add("handed-entry-run-by-another-unit-sharing-no-variable/main.c") ||
            !project.add("handed-entry-run-by-another-unit-sharing-no-variable/runs_entry.c"))
        {
            return false;
        }

        const DiagnosticReport& report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(racesOn(report, "shared") ==
                              std::vector<std::string>{"main.c:reader:34 ~ main.c:writer:25"},
                          "reader's read races with writer's write, run on the other unit's "
                          "object, and nothing else races on shared");
    }

    /// Likewise for a function passing a handed entry's helper its object: only the other unit's
    /// call to startWriter, on an object of its own, sends main.c back to analysis, and the thread
    /// it starts races with reader (#235).
    bool testHandedEntryObjectPassedByAnotherUnitSharingNoVariableStillRaces()
    {
        CompiledProject project;
        if (!project.add("handed-entry-object-passed-by-another-unit-sharing-no-variable/main.c") ||
            !project.add("handed-entry-object-passed-by-another-unit-sharing-no-variable/"
                         "starts_through_helper.c"))
        {
            return false;
        }

        const DiagnosticReport& report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(racesOn(report, "shared") ==
                              std::vector<std::string>{"main.c:reader:35 ~ main.c:writer:26"},
                          "reader's read races with the write of the thread the other unit "
                          "starts on its object, and nothing else races on shared");
    }

    /// The control of the two above: a unit sharing no variable that refers neither to writer
    /// nor to startWriter, the function passing its helper an object, leaves the binding to
    /// main's task, and every run of writer holds task's lock, as reader does (#235).
    bool testHandedEntryLeftAloneByUnitSharingNoVariableStaysBound()
    {
        CompiledProject project;
        if (!project.add("handed-entry-object-passed-by-another-unit-sharing-no-variable/main.c") ||
            !project.add("handed-entry-object-passed-by-another-unit-sharing-no-variable/"
                         "starts_nothing.c"))
        {
            return false;
        }

        const DiagnosticReport& report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(countRule(report, RuleId::DataRaceGlobal) == 0,
                          "every run of writer holds task's lock, as reader does, when the other "
                          "unit refers to nothing of the entry");
    }

    /// The control for a function local to another unit: a writer of its own there, run on an
    /// object of its own, is not main.c's writer, whatever its name, and leaves that one bound to
    /// main's task (#235).
    bool testHandedEntryNamesakeInAnotherUnitStaysBound()
    {
        CompiledProject project;
        if (!project.add("handed-entry-run-by-another-unit-sharing-no-variable/main.c") ||
            !project.add("handed-entry-run-by-another-unit-sharing-no-variable/runs_namesake.c"))
        {
            return false;
        }

        const DiagnosticReport& report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(countRule(report, RuleId::DataRaceGlobal) == 0,
                          "every run of main.c's writer holds task's lock, as reader does, beside "
                          "a writer local to the other unit");
    }

    std::vector<std::string> inlineEntryArgs()
    {
        return {"-std=c++20",
                "-I" + projectFixturePath("handed-entry-defined-inline-in-a-header").string()};
    }

    /// An entry defined inline is declared by no unit: each unit using it defines a copy of its
    /// own. A unit running it on an object of its own still runs it under another lock, and
    /// writer's race with reader stays reported (#235).
    bool testHandedEntryDefinedInlineInTwoUnitsStillRaces()
    {
        CompiledProject project;
        if (!project.add("handed-entry-defined-inline-in-a-header/main.cpp", inlineEntryArgs()) ||
            !project.add("handed-entry-defined-inline-in-a-header/runs_entry.cpp",
                         inlineEntryArgs()))
        {
            return false;
        }

        const DiagnosticReport& report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(racesOn(report, "shared") ==
                              std::vector<std::string>{"main.cpp:reader:20 ~ worker.hpp:writer:19"},
                          "reader's read races with writer's write, run by the other unit's copy "
                          "on its own object, and nothing else races on shared");
    }

    /// The control: a unit including the header without using writer defines no copy of it, and
    /// leaves writer bound to main's task (#235).
    bool testHandedEntryDefinedInlineInOneUnitStaysBound()
    {
        CompiledProject project;
        if (!project.add("handed-entry-defined-inline-in-a-header/main.cpp", inlineEntryArgs()) ||
            !project.add("handed-entry-defined-inline-in-a-header/includes_entry.cpp",
                         inlineEntryArgs()))
        {
            return false;
        }

        const DiagnosticReport& report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(countRule(report, RuleId::DataRaceGlobal) == 0,
                          "every run of writer holds task's lock, as reader does, when the other "
                          "unit only includes the header defining it");
    }

    /// Analyses the units of `fixture`, a project fixture directory, as one project.
    std::optional<DiagnosticReport> analyzeProject(std::string_view fixture,
                                                   const std::vector<std::string_view>& units,
                                                   const std::vector<std::string>& compileArgs = {})
    {
        CompiledProject project;
        for (const std::string_view unit : units)
        {
            if (!project.add(std::string(fixture) + "/" + std::string(unit), compileArgs))
                return std::nullopt;
        }
        return ProjectConcurrencyAnalyzer().analyze(project.units()).report;
    }

    /// A helper starts a thread into the handle of its first parameter on its second, joins it and
    /// reads shared; the thread swaps its handle and the spare's, under the lock every join reads
    /// the handles under, so neither handle races, and signals before the helper reads the handle.
    /// Another unit calls the helper, and only that unit shows what the call hands it: the unit
    /// defining the helper reads it from the facts the other one reports, and is analysed a second
    /// time with them. Handed one object for both parameters, the helper's join ends the spare, and
    /// its read races with the thread, which the caller joins last: that race is all that is
    /// reported. Handed two, the join ends the thread and nothing is (#241).
    bool testHelperCalledByAnotherUnitOnOneObjectOutlivesItsJoin()
    {
        const std::string_view fixture = "own-handle-helper-defined-in-another-unit";
        const std::optional<DiagnosticReport> oneObject =
            analyzeProject(fixture, {"main.c", "one_object.c"});
        const std::optional<DiagnosticReport> twoObjects =
            analyzeProject(fixture, {"main.c", "two_objects.c"});
        if (!assertTrue(oneObject.has_value() && twoObjects.has_value(),
                        "the units of " + std::string(fixture) + " compile"))
            return false;
        bool ok =
            assertTrue(oneObject->diagnostics.size() == 1 &&
                           racesOn(*oneObject, "shared") ==
                               std::vector<std::string>{"main.c:rewriting:32 ~ main.c:work:48"},
                       "the helper's read past its join races with the thread when another "
                       "unit hands it one object for both parameters, and nothing else");
        ok = assertTrue(twoObjects->diagnostics.empty(),
                        "nothing races when the other unit hands the helper two objects") &&
             ok;
        return ok;
    }

    /// The same helper, defined inline in a header both units use: each defines its own copy and
    /// judges it from its own calls, the copies being one code. main's unit hands its copy one
    /// object, the other unit two: the races are found in main's unit, the join's read of the
    /// handle and the read past it, both against the thread. When both hand two objects, nothing
    /// races (#241).
    bool testInlineHelperOnOneObjectOutlivesItsJoinWhereverItIsCopied()
    {
        const std::string_view fixture = "own-handle-inline-helper-in-two-units";
        const std::vector<std::string> args = {"-std=c++20"};
        const std::optional<DiagnosticReport> oneObject =
            analyzeProject(fixture, {"main_one_object.cpp", "helper.cpp"}, args);
        const std::optional<DiagnosticReport> twoObjects =
            analyzeProject(fixture, {"main_two_objects.cpp", "helper.cpp"}, args);
        if (!assertTrue(oneObject.has_value() && twoObjects.has_value(),
                        "the units of " + std::string(fixture) + " compile"))
            return false;
        bool ok = assertTrue(oneObject->diagnostics.size() == 2 &&
                                 countRule(*oneObject, RuleId::DataRaceGlobal) == 2,
                             "the join and the read past it both race with the thread, and "
                             "nothing else is reported");
        ok = assertTrue(
                 racesOn(*oneObject, "shared") ==
                     std::vector<std::string>{"entries.hpp:rewriting:16 ~ worker.hpp:work:21"},
                 "the read past the join races with the thread's write of shared") &&
             ok;
        ok = assertTrue(twoObjects->diagnostics.empty(),
                        "nothing races when both units hand their copy two objects") &&
             ok;
        return ok;
    }

    /// The handle lies in a global, and the thread is handed a pointer read from another global,
    /// which a function of another unit sets. The unit of the thread keeps no global's address:
    /// only the other unit tells, in the facts it reports, that the global of the handle has its
    /// address kept, so that the pointer may designate it and the thread swap its handle and the
    /// spare's, which it does under the lock main reads them under, signalling before main reads
    /// the handle. The race past main's join is then found, and nothing else; when the other unit
    /// keeps another global's address, nothing races (#241).
    bool testGlobalWhoseAddressAnotherUnitKeepsMayBeHandedToItsThread()
    {
        const std::string_view fixture = "own-handle-global-kept-by-another-unit";
        const std::optional<DiagnosticReport> holder =
            analyzeProject(fixture, {"main.c", "publish_holder.c"});
        const std::optional<DiagnosticReport> other =
            analyzeProject(fixture, {"main.c", "publish_other.c"});
        if (!assertTrue(holder.has_value() && other.has_value(),
                        "the units of " + std::string(fixture) + " compile"))
            return false;
        bool ok =
            assertTrue(holder->diagnostics.size() == 1 &&
                           racesOn(*holder, "shared") ==
                               std::vector<std::string>{"main.c:main:55 ~ main.c:rewriting:37"},
                       "main's read past its join races with the thread when another unit "
                       "keeps the address of the handle's global, and nothing else");
        ok = assertTrue(other->diagnostics.empty(),
                        "nothing races when the other unit keeps another global's address") &&
             ok;
        return ok;
    }

    /// The single-unit fixtures whose helper restarts the thread on the pointer a global holds,
    /// which a function the unit only declares, or defines as a weak symbol keeping nothing, may
    /// set to the handle's object, run with the unit defining both, which does: the program that
    /// runs. The thread then swaps its handle and the spare's, and the race past main's join is
    /// found, and nothing else (#241).
    bool testLocalWhoseAddressAnotherUnitKeepsMayBeHandedToItsThread()
    {
        struct Program
        {
            std::string unit;
            int read = 0;
            int write = 0;
        };
        bool ok = true;
        for (const Program& program : std::vector<Program>{
                 {"data_race_locked_handle_undefined_function_may_keep_address_race.c", 83, 45},
                 {"data_race_locked_handle_weak_function_may_keep_address_race.c", 87, 46},
             })
        {
            const std::string& unit = program.unit;
            const std::string singleUnitFixture = "../../concurrency/data-race/" + unit;
            const std::optional<DiagnosticReport> report = analyzeProject(
                "own-handle-local-kept-by-another-unit", {singleUnitFixture, "keeper.c"});
            if (!assertTrue(report.has_value(), unit + " and keeper.c compile"))
            {
                ok = false;
                continue;
            }
            const std::string expected = unit + ":main:" + std::to_string(program.read) + " ~ " +
                                         unit + ":rewriting:" + std::to_string(program.write);
            ok = assertTrue(
                     report->diagnostics.size() == 1 &&
                         racesOn(*report, "shared") == std::vector<std::string>{expected},
                     "main's read past its join in " + unit +
                         " races with the thread when another unit keeps the address of "
                         "main's task in the global the thread is handed, and nothing else") &&
                 ok;
        }
        return ok;
    }

    /// The handle lies in a global any unit may name, and the thread calls notify, which another
    /// unit defines: what that unit's notify writes decides whether the thread may replace its
    /// handle. Writing nothing, or a global of its own, it leaves the handle alone, the join ends
    /// the thread and nothing races. Swapping the handle and the spare's, itself, through a
    /// function a third unit defines, or through a pointer it keeps to the global, it makes main's
    /// join end the spare, and main's read past the join races with the thread, which is all that
    /// is reported; so does a thread notify starts and joins, swapping them. Without the unit
    /// defining notify, or one defining a function it calls, nothing tells, and the race is
    /// reported too.
    /// The same holds of a task in a global only another unit names, which main reaches through
    /// a pointer that unit sets: notify swapping that task's handles makes the read race, notify
    /// counting in a global of its own whose address it keeps nowhere leaves the handle alone; and
    /// of a task in a global main's unit does not name, though any unit may (#241).
    bool testGlobalHandleOfAThreadCallingAnotherUnitIsJudgedByWhatThatUnitWrites()
    {
        struct Program
        {
            std::vector<std::string_view> units;
            std::vector<std::string> races;
        };
        const std::string_view fixture = "own-handle-global-thread-calls-another-unit";
        const std::vector<std::string> race{"main.c:main:47 ~ main.c:writer:30"};
        const std::vector<std::string> registryRace{
            "registry_main.c:main:48 ~ registry_main.c:writer:30"};
        bool ok = true;
        for (const Program& program : std::vector<Program>{
                 {.units = {"main.c", "quiet.c"}},
                 {.units = {"main.c", "counter.c"}},
                 {.units = {"main.c", "swapping.c"}, .races = race},
                 {.units = {"main.c", "relay.c", "swapper.c"}, .races = race},
                 {.units = {"main.c", "pointer.c"}, .races = race},
                 {.units = {"main.c", "starting.c"}, .races = race},
                 {.units = {"main.c"}, .races = race},
                 {.units = {"main.c", "relay.c"}, .races = race},
                 {.units = {"registry_main.c", "registry_counting.c"}},
                 {.units = {"registry_main.c", "registry_swapping.c"}, .races = registryRace},
                 {.units = {"registry_main.c", "registry_external.c"}, .races = registryRace},
             })
        {
            std::string units;
            for (const std::string_view unit : program.units)
                units += (units.empty() ? "" : " + ") + std::string(unit);
            const std::optional<DiagnosticReport> report = analyzeProject(fixture, program.units);
            if (!assertTrue(report.has_value(), units + " compile"))
            {
                ok = false;
                continue;
            }
            ok = assertTrue(program.races.empty() ? report->diagnostics.empty()
                                                  : report->diagnostics.size() == 1 &&
                                                        racesOn(*report, "shared") == program.races,
                            program.races.empty()
                                ? "nothing races in " + units
                                : "main's read past its join races with the thread in " + units +
                                      ", and nothing else") &&
                 ok;
        }
        return ok;
    }

    /// A field of main's control block is read past a store through redirect, which another unit
    /// sets: the helper stores, then hands the thread the task the field points to or starts the
    /// thread into that task's handle, or the helper's caller stores before handing it the control
    /// block. Pointed at the control block, redirect makes the store set the field to the task
    /// whose handles the thread swaps: the helper's read past its first join races with the
    /// thread, and nothing else is reported. Pointed at a control block of the other unit, which
    /// names main's nowhere, nothing races (#241).
    bool testPointerReadPastStoreThroughPointerAnotherUnitSetsMayBeTheHandlesTask()
    {
        struct Program
        {
            std::vector<std::string_view> units;
            std::vector<std::string> races;
        };
        const std::string_view fixture = "own-handle-handed-pointer-another-unit-redirects";
        bool ok = true;
        for (const Program& program : std::vector<Program>{
                 {.units = {"hands_field.c", "to_control.c"},
                  .races = {"hands_field.c:rewriting:35 ~ hands_field.c:start:54"}},
                 {.units = {"hands_field.c", "elsewhere.c"}},
                 {.units = {"starts_into_field.c", "to_control.c"},
                  .races = {"starts_into_field.c:rewriting:35 ~ starts_into_field.c:start:54"}},
                 {.units = {"starts_into_field.c", "elsewhere.c"}},
                 {.units = {"caller_stores.c", "to_control.c"},
                  .races = {"caller_stores.c:rewriting:36 ~ caller_stores.c:start:53"}},
                 {.units = {"caller_stores.c", "elsewhere.c"}},
             })
        {
            const std::string units =
                std::string(program.units[0]) + " + " + std::string(program.units[1]);
            const std::optional<DiagnosticReport> report = analyzeProject(fixture, program.units);
            if (!assertTrue(report.has_value(), units + " compile"))
            {
                ok = false;
                continue;
            }
            ok = assertTrue(program.races.empty() ? report->diagnostics.empty()
                                                  : report->diagnostics.size() == 1 &&
                                                        racesOn(*report, "shared") == program.races,
                            program.races.empty()
                                ? "nothing races in " + units
                                : "the helper's read past its first join races with the thread "
                                  "in " +
                                      units + ", and nothing else") &&
                 ok;
        }
        return ok;
    }

    /// The handle lies in main's frame, whose address main publishes in a global any unit may
    /// read, and the thread calls notify, which another unit defines. Alone, main's unit takes
    /// notify for code that may write anything, the published task's handle included; once the
    /// unit defining it tells that notify writes nothing, or a global of its own, main's unit is
    /// analysed again, the join ends the thread and nothing races. Swapping the published task's
    /// handle and the spare's makes main's join end the spare, and main's read past the join races
    /// with the thread, which is all that is reported, as it is without the unit defining notify
    /// (#241).
    bool testLocalTaskPublishedToAnotherUnitIsJudgedByWhatTheThreadsCalleeWrites()
    {
        struct Program
        {
            std::vector<std::string_view> units;
            std::vector<std::string> races;
        };
        const std::string_view fixture = "own-handle-global-thread-calls-another-unit";
        const std::vector<std::string> race{
            "published_main.c:main:51 ~ published_main.c:writer:32"};
        bool ok = true;
        for (const Program& program : std::vector<Program>{
                 {.units = {"published_main.c", "quiet.c"}},
                 {.units = {"published_main.c", "counter.c"}},
                 {.units = {"published_main.c", "published_swapping.c"}, .races = race},
                 {.units = {"published_main.c"}, .races = race},
             })
        {
            std::string units;
            for (const std::string_view unit : program.units)
                units += (units.empty() ? "" : " + ") + std::string(unit);
            const std::optional<DiagnosticReport> report = analyzeProject(fixture, program.units);
            if (!assertTrue(report.has_value(), units + " compile"))
            {
                ok = false;
                continue;
            }
            ok = assertTrue(program.races.empty() ? report->diagnostics.empty()
                                                  : report->diagnostics.size() == 1 &&
                                                        racesOn(*report, "shared") == program.races,
                            program.races.empty()
                                ? "nothing races in " + units
                                : "main's read past its join races with the thread in " + units +
                                      ", and nothing else") &&
                 ok;
        }
        return ok;
    }

    /// main hands the task its thread publishes a pointer in to swap_published, which another unit
    /// defines: that unit tells what swap_published writes aside, but not what it writes through
    /// its parameter, and it reads the copy the thread left in the task there and swaps the
    /// thread's handle with the spare's through it. main's join then ends the spare, and main's
    /// read past it races with the thread, which is all that is reported, as it is without the
    /// unit defining swap_published (#241).
    bool testTaskHandedToAnotherUnitThatMayFollowThePublishedPointer()
    {
        const std::string_view fixture = "creator-hands-published-task-to-another-unit";
        const std::vector<std::string> race{"main.c:main:54 ~ main.c:writer:33"};
        bool ok = true;
        for (const std::vector<std::string_view>& units :
             std::vector<std::vector<std::string_view>>{{"main.c", "swapping.c"}, {"main.c"}})
        {
            std::string named;
            for (const std::string_view unit : units)
                named += (named.empty() ? "" : " + ") + std::string(unit);
            const std::optional<DiagnosticReport> report = analyzeProject(fixture, units);
            if (!assertTrue(report.has_value(), named + " compile"))
            {
                ok = false;
                continue;
            }
            ok = assertTrue(report->diagnostics.size() == 1 && racesOn(*report, "shared") == race,
                            "main's read past its join races with the thread in " + named +
                                ", and nothing else") &&
                 ok;
        }
        return ok;
    }

    /// A helper defined in a header races with the thread it starts, and both units run their own
    /// copy: main's initial thread one, the thread main starts the other. Each unit finds the race
    /// inside the helper, which the program has once: the project reports it once, beside main's
    /// own race on alpha. Each unit numbers its diagnostics on its own, so the numbers say nothing
    /// of which diagnostics are one.
    bool testRaceTwoUnitsReachThroughTheirCopiesIsReportedOnce()
    {
        const std::optional<DiagnosticReport> report =
            analyzeProject("cross-tu-duplicate-diagnostic", {"main.c", "worker.c"});
        if (!assertTrue(report.has_value(), "the units of cross-tu-duplicate-diagnostic compile"))
            return false;
        bool ok = assertTrue(report->diagnostics.size() == 2,
                             "the race inside the header's helper is reported once, beside "
                             "main's race on alpha");
        ok = assertTrue(racesOn(*report, "counter") ==
                            std::vector<std::string>{"race.h:bump:14 ~ race.h:race_here:22"},
                        "the race inside the helper is named exactly") &&
             ok;
        ok = assertTrue(racesOn(*report, "alpha") ==
                            std::vector<std::string>{"main.c:main:22 ~ main.c:poke:14"},
                        "main's race on alpha is named exactly") &&
             ok;
        return ok;
    }

    /// The inline helper again, its copy in the other unit handed one object for both parameters,
    /// while main's own copy is handed two or main has none: the other unit's copy runs on main's
    /// initial thread through run_helper, and the analysis of that unit sees it, with the threads
    /// main reports running at that call. The join's read of the handle and the read past the join
    /// both race with the thread. When the other unit hands two objects, nothing races (#241).
    bool testInlineHelperHandedOneObjectByTheOtherUnitOutlivesItsJoin()
    {
        const std::string_view fixture = "own-handle-inline-helper-in-two-units";
        const std::vector<std::string> args = {"-std=c++20"};
        const std::optional<DiagnosticReport> mainTwoObjects =
            analyzeProject(fixture, {"main_two_objects.cpp", "helper_one_object.cpp"}, args);
        const std::optional<DiagnosticReport> helperOnly =
            analyzeProject(fixture, {"main_calls_only_helper.cpp", "helper_one_object.cpp"}, args);
        const std::optional<DiagnosticReport> helperTwoObjects =
            analyzeProject(fixture, {"main_calls_only_helper.cpp", "helper.cpp"}, args);
        if (!assertTrue(mainTwoObjects.has_value() && helperOnly.has_value() &&
                            helperTwoObjects.has_value(),
                        "the units of " + std::string(fixture) + " compile"))
            return false;
        bool ok = true;
        for (const auto& [report, label] :
             {std::pair{&*mainTwoObjects, "with main's copy handed two objects"},
              std::pair{&*helperOnly, "with no copy in main's unit"}})
        {
            ok =
                assertTrue(report->diagnostics.size() == 2 &&
                               countRule(*report, RuleId::DataRaceGlobal) == 2,
                           std::string("the join and the read past it both race with the thread ") +
                               label + ", and nothing else") &&
                ok;
            ok = assertTrue(
                     racesOn(*report, "shared") ==
                         std::vector<std::string>{"entries.hpp:rewriting:16 ~ worker.hpp:work:21"},
                     std::string("the read past the join races with the thread's write of "
                                 "shared ") +
                         label) &&
                 ok;
        }
        ok = assertTrue(helperTwoObjects->diagnostics.empty(),
                        "nothing races when the other unit hands its copy two objects") &&
             ok;
        return ok;
    }

    /// A function only another unit's initial thread calls runs on that thread: no call of it shows
    /// in its own unit, and that unit learns from the other one the threads running at the call.
    /// run_other reads shared before joining the thread it starts, which writes shared: that read
    /// races, and nothing else does; read once the thread is joined, nothing races (#241).
    bool testFunctionAnotherUnitsInitialThreadCallsRunsOnThatThread()
    {
        const std::string_view fixture = "initial-thread-call-from-another-unit";
        const std::optional<DiagnosticReport> before =
            analyzeProject(fixture, {"main.c", "reads_before_join.c"});
        const std::optional<DiagnosticReport> after =
            analyzeProject(fixture, {"main.c", "reads_after_join.c"});
        if (!assertTrue(before.has_value() && after.has_value(),
                        "the units of " + std::string(fixture) + " compile"))
            return false;
        bool ok = assertTrue(before->diagnostics.size() == 1 &&
                                 racesOn(*before, "shared") ==
                                     std::vector<std::string>{"reads_before_join.c:run_other:21 ~ "
                                                              "reads_before_join.c:writer:13"},
                             "the read before the join races with the thread, and nothing else");
        ok = assertTrue(after->diagnostics.empty(),
                        "nothing races when the thread is joined before the read") &&
             ok;
        return ok;
    }

    /// run starts a writer that, in any run but the first, replaces the handle its join reads: a
    /// race on shared takes a second run. Where no other unit of the project names run, its runs
    /// are those of main's calls, external linkage or not. Called once, nothing races; called in
    /// two rounds of an outer loop, a break leaving the inner one before its counter rises, the
    /// second run's read races with its writer. idle, never joined, is reported in both (#241).
    bool testRunsOfAFunctionNoOtherUnitNamesAreThoseOfItsCalls()
    {
        const std::string_view fixture = "cross-tu-handle-replaced-by-a-later-run";
        const std::optional<DiagnosticReport> once =
            analyzeProject(fixture, {"main_calls_once.c", "unrelated.c"});
        const std::optional<DiagnosticReport> twice =
            analyzeProject(fixture, {"main_calls_twice.c", "unrelated.c"});
        if (!assertTrue(once.has_value() && twice.has_value(),
                        "the units of " + std::string(fixture) + " compile"))
            return false;
        bool ok =
            assertTrue(once->diagnostics.size() == 1 && countMissingJoins(*once) == 1,
                       "run once, run joins its writer: only idle, never joined, is reported");
        ok =
            assertTrue(twice->diagnostics.size() == 2 && countMissingJoins(*twice) == 1 &&
                           racesOn(*twice, "shared") ==
                               std::vector<std::string>{"main_calls_twice.c:run:47 ~ "
                                                        "main_calls_twice.c:writer:35"},
                       "run twice, run's read of shared races with its writer, and nothing else") &&
            ok;
        return ok;
    }

    /// run starts a writer that, in any run but the first, replaces the handle its join reads. main
    /// reaches run through serve, once: run runs once where no other unit of the project names serve,
    /// and twice where one calls serve again, at exit, the second run's read racing with its writer.
    /// idle, never joined, is reported in both (#241, #267).
    bool testRunsThroughAHelperAreThoseOfEveryUnitCallingIt()
    {
        const std::string_view fixture = "cross-tu-handle-replaced-by-a-later-run";
        const std::optional<DiagnosticReport> once =
            analyzeProject(fixture, {"main_calls_a_helper.c", "unrelated.c"});
        const std::optional<DiagnosticReport> again =
            analyzeProject(fixture, {"main_calls_a_helper.c", "calls_the_helper_at_exit.c"});
        if (!assertTrue(once.has_value() && again.has_value(),
                        "the units of " + std::string(fixture) + " compile"))
            return false;
        bool ok =
            assertTrue(once->diagnostics.size() == 1 && countMissingJoins(*once) == 1,
                       "called once through serve, run joins its writer: only idle is reported");
        ok = assertTrue(
                 again->diagnostics.size() == 2 && countMissingJoins(*again) == 1 &&
                     racesOn(*again, "shared") ==
                         std::vector<std::string>{"main_calls_a_helper.c:run:48 ~ "
                                                  "main_calls_a_helper.c:writer:36"},
                 "serve called again by the other unit, run's second read races with its writer, "
                 "and nothing else") &&
             ok;
        return ok;
    }

    /// start returns the identifier of the writer, read under the lock its thread takes to replace
    /// the handle, and main joins it. In a project, that identifier names the writer where main's
    /// task goes to no other unit; handed to a unit whose thread writes the handle without the lock,
    /// it may be another thread's, and main's read of shared races with the writer. So does it where
    /// that unit calls start on a task of its own (#241, #267).
    bool testAnIdentifierSavedUnderItsLockNamesItsThreadOutOfOtherUnitsReach()
    {
        const std::string_view fixture = "cross-tu-identifier-saved-under-its-lock";
        const std::optional<DiagnosticReport> kept =
            analyzeProject(fixture, {"main_keeps_its_task.c", "unrelated.c"});
        const std::optional<DiagnosticReport> shown =
            analyzeProject(fixture, {"main_shows_its_task.c", "watches_the_task.c"});
        const std::optional<DiagnosticReport> lent =
            analyzeProject(fixture, {"main_lends_its_start.c", "starts_on_its_task.c"});
        if (!assertTrue(kept.has_value() && shown.has_value() && lent.has_value(),
                        "the units of " + std::string(fixture) + " compile"))
            return false;
        bool ok = assertTrue(kept->diagnostics.empty(),
                             "main's own task: its join ends the writer, and nothing is reported");
        ok =
            assertTrue(racesOn(*shown, "shared") ==
                           std::vector<std::string>{"main_shows_its_task.c:main:44 ~ "
                                                    "main_shows_its_task.c:writer:25"},
                       "a task another unit's thread may write: the writer may outlive the join") &&
            ok;
        ok = assertTrue(racesOn(*lent, "shared") ==
                            std::vector<std::string>{"main_lends_its_start.c:main:39 ~ "
                                                     "main_lends_its_start.c:writer:21"},
                        "start called on another unit's task: the writer may outlive that join") &&
             ok;
        return ok;
    }

    /// The writer main starts calls step, which another unit defines. Where step writes a field of
    /// main's task beside the handle, main's join ends the writer; where it writes the handle, that
    /// join may wait for another thread, and main's read of shared races with the writer (#241,
    /// #267).
    bool testAWriteOfAnotherUnitReachesAHandleOnlyInItsBytes()
    {
        const std::string_view fixture = "cross-tu-global-task-written-by-another-unit";
        const std::optional<DiagnosticReport> beside =
            analyzeProject(fixture, {"main.c", "writes_another_field.c"});
        const std::optional<DiagnosticReport> handle =
            analyzeProject(fixture, {"main.c", "writes_the_handle.c"});
        if (!assertTrue(beside.has_value() && handle.has_value(),
                        "the units of " + std::string(fixture) + " compile"))
            return false;
        bool ok = assertTrue(beside->diagnostics.empty(),
                             "another field written: main's join ends the writer");
        ok = assertTrue(racesOn(*handle, "shared") ==
                            std::vector<std::string>{"main.c:main:31 ~ main.c:writer:23"},
                        "the handle written: the writer may outlive the join") &&
             ok;
        return ok;
    }

    /// The writer main starts hands a field of main's task to step, which another unit defines.
    /// What that unit tells of step bounds what it writes past the field: the field alone, by its
    /// name or by an index, and main's join ends the writer; the handle, reached back from the
    /// field; or nothing known, where step hands the field on to a third unit or to a thread. In
    /// all but the first two, main's read of shared races with the writer (#241, #267).
    bool testAFieldHandedToAnotherUnitIsWrittenAsThatUnitTells()
    {
        const std::string_view fixture = "cross-tu-global-task-written-by-another-unit";
        const std::optional<DiagnosticReport> field =
            analyzeProject(fixture, {"main_hands_a_field.c", "writes_the_field_it_is_handed.c"});
        const std::optional<DiagnosticReport> element =
            analyzeProject(fixture, {"main_hands_a_field.c", "fills_the_array_it_is_handed.c"});
        const std::optional<DiagnosticReport> handle =
            analyzeProject(fixture, {"main_hands_a_field.c", "goes_back_to_the_handle.c"});
        const std::optional<DiagnosticReport> further = analyzeProject(
            fixture, {"main_hands_a_field.c", "hands_the_field_on.c", "goes_back_further.c"});
        const std::optional<DiagnosticReport> started =
            analyzeProject(fixture, {"main_hands_a_field.c", "starts_a_thread_on_the_field.c"});
        if (!assertTrue(field.has_value() && element.has_value() && handle.has_value() &&
                            further.has_value() && started.has_value(),
                        "the units of " + std::string(fixture) + " compile"))
            return false;
        bool ok = assertTrue(field->diagnostics.empty(),
                             "the field alone written: main's join ends the writer");
        ok = assertTrue(element->diagnostics.empty(),
                        "written by an index, which keeps to it: main's join ends the writer") &&
             ok;
        const std::vector<std::string> race{
            "main_hands_a_field.c:main:32 ~ main_hands_a_field.c:writer:23"};
        ok =
            assertTrue(racesOn(*handle, "shared") == race,
                       "the handle written back from the field: the writer may outlive the join") &&
            ok;
        ok = assertTrue(racesOn(*further, "shared") == race,
                        "the field handed on: the writer may outlive the join") &&
             ok;
        ok = assertTrue(racesOn(*started, "shared") == race,
                        "the field handed to a thread: the writer may outlive the join") &&
             ok;
        return ok;
    }

    /// The writer main starts calls step, which another unit defines. Writing past a pointer, step
    /// reaches main's task where another unit keeps its address, and only there. Written in C++, step
    /// leaves the task alone where it prints and fills a vector of its own, and not where it has
    /// the library run code that names the handle. The writer may have the library call step, which
    /// then writes what it does otherwise; step may do so by the functions of a table, which a third
    /// unit defines. Where the handle is written, main's read of shared races with the writer (#241,
    /// #267).
    bool testAnotherUnitReachesATaskByItsNameOrItsKeptAddress()
    {
        const std::string_view fixture = "cross-tu-global-task-written-by-another-unit";
        const std::optional<DiagnosticReport> apart = analyzeProject(
            fixture, {"main.c", "writes_past_a_pointer.c", "points_at_another_task.c"});
        const std::optional<DiagnosticReport> kept =
            analyzeProject(fixture, {"main.c", "writes_past_a_pointer.c", "points_at_the_task.c"});
        const std::optional<DiagnosticReport> hidden =
            analyzeProject(fixture, {"main_keeping_its_task.c", "writes_past_a_pointer.c",
                                     "points_at_another_task.c"});
        const std::optional<DiagnosticReport> library =
            analyzeProject(fixture, {"main.c", "prints_and_fills_a_vector.cpp"});
        const std::optional<DiagnosticReport> callable =
            analyzeProject(fixture, {"main.c", "has_the_library_write_the_handle.cpp"});
        const std::optional<DiagnosticReport> through = analyzeProject(
            fixture, {"main_having_the_library_call_step.cpp", "writes_another_field.c"});
        const std::optional<DiagnosticReport> called = analyzeProject(
            fixture, {"main_having_the_library_call_step.cpp", "writes_the_handle.c"});
        const std::optional<DiagnosticReport> table =
            analyzeProject(fixture, {"main.c", "calls_a_table.c", "table_beside_the_handle.c"});
        const std::optional<DiagnosticReport> listed =
            analyzeProject(fixture, {"main.c", "calls_a_table.c", "table_on_the_handle.c"});
        if (!assertTrue(apart.has_value() && kept.has_value() && hidden.has_value() &&
                            library.has_value() && callable.has_value() && through.has_value() &&
                            called.has_value() && table.has_value() && listed.has_value(),
                        "the units of " + std::string(fixture) + " compile"))
            return false;
        const std::vector<std::string> race{"main.c:main:31 ~ main.c:writer:23"};
        bool ok = assertTrue(apart->diagnostics.empty(),
                             "no unit keeps the address of the task: main's join ends the writer");
        ok = assertTrue(racesOn(*kept, "shared") == race,
                        "a unit keeps it: the writer may outlive the join") &&
             ok;
        ok = assertTrue(hidden->diagnostics.empty(),
                        "main's unit keeps it to itself: main's join ends the writer") &&
             ok;
        ok = assertTrue(library->diagnostics.empty(),
                        "the library writes what it is handed: main's join ends the writer") &&
             ok;
        ok = assertTrue(racesOn(*callable, "shared") == race,
                        "it runs code writing the handle: the writer may outlive the join") &&
             ok;
        ok = assertTrue(through->diagnostics.empty(),
                        "the library calls step, which writes another field: main's join ends the "
                        "writer") &&
             ok;
        ok = assertTrue(
                 racesOn(*called, "_ZL6shared") ==
                     std::vector<std::string>{"main_having_the_library_call_step.cpp:main:30 ~ "
                                              "main_having_the_library_call_step.cpp:writer:22"},
                 "it calls a step writing the handle: the writer may outlive the join") &&
             ok;
        ok = assertTrue(table->diagnostics.empty(),
                        "the functions of a table write other fields: main's join ends the "
                        "writer") &&
             ok;
        ok = assertTrue(racesOn(*listed, "shared") == race,
                        "one of them writes the handle: the writer may outlive the join") &&
             ok;
        return ok;
    }

    /// Whether a helper calling a pointer-to-member joins its thread depends on the member each
    /// caller hands it: that conclusion stays in the helper's unit, and a caller of another unit
    /// handing it detach still races.
    bool testMemberPointerHelperOfAnotherUnitIsNoJoin()
    {
        CompiledProject project;
        const std::vector<std::string> args = {"-std=c++20"};
        if (!project.add("cross-tu-member-pointer/workers.cpp", args) ||
            !project.add("cross-tu-member-pointer/call.cpp", args))
        {
            return false;
        }

        const DiagnosticReport& report =
            ProjectConcurrencyAnalyzer().analyze(project.units()).report;
        return assertTrue(countRule(report, RuleId::DataRaceGlobal) == 1,
                          "the reader of a thread handed detach still races with main");
    }

    /// The helper's join changes what the threading unit concludes for the rules that ask
    /// whether a thread has ended, and for no other (#89).
    bool testHelperJoinReanalysisFollowsTheSelection()
    {
        CompiledProject project;
        if (!project.add("cross-tu-helper-join/workers.c") ||
            !project.add("cross-tu-helper-join/join.c"))
        {
            return false;
        }

        const ProjectAnalysisReport escapes =
            ProjectConcurrencyAnalyzer(
                AnalysisOptions{.enabledRules = {RuleId::ThreadArgumentEscapesFrame}})
                .analyze(project.units());
        const ProjectAnalysisReport waits =
            ProjectConcurrencyAnalyzer(
                AnalysisOptions{.enabledRules = {RuleId::ConditionWaitWithoutPredicate}})
                .analyze(project.units());

        return assertTrue(escapes.reanalyzedUnitCount == 1,
                          "thread-arg-escape reanalyses the unit calling the joining helper") &&
               assertTrue(countRule(escapes.report, RuleId::ThreadArgumentEscapesFrame) == 0,
                          "and the second pass sees the thread joined") &&
               assertTrue(waits.reanalyzedUnitCount == 0,
                          "condition-wait reanalyses nothing for a join in another unit");
    }

    /// Pins the frontier rather than a finding: two real defects in this fixture are invisible,
    /// and both need work that does not exist yet. When either becomes visible this test fails,
    /// which is the point — it is how the analyzer announces that it grew.
    bool testIdiomaticServiceKeepsItsKnownBlindSpots()
    {
        CompiledProject project;
        const std::vector<std::string> args = idiomaticServiceArgs();
        if (!project.add("idiomatic-cxx-service/worker.cpp", args) ||
            !project.add("idiomatic-cxx-service/supervisor.cpp", args) ||
            !project.add("idiomatic-cxx-service/main.cpp", args))
        {
            return false;
        }

        const ProjectAnalysisReport analysis =
            ProjectConcurrencyAnalyzer().analyze(project.units());

        // `Worker::stop` writes `_running` while `Worker::loop` reads it, neither under a lock.
        // Seeing it needs an identity for a field reached through `this`, and a thread entry
        // resolved through the pointer-to-member `std::thread` was handed.
        const bool sharedMemberRaceInvisible =
            countRule(analysis.report, RuleId::DataRaceGlobal) == 0;

        // `Worker::loop` wraps the bare wait in `while (_running)`, so the rule considers the
        // recheck done. That the loop tests something unrelated to the condition waited on is
        // beyond what it models.
        const bool loopIsTakenAtFaceValue =
            countRule(analysis.report, RuleId::ConditionWaitWithoutPredicate) == 0;

        return assertTrue(sharedMemberRaceInvisible,
                          "a race on a member reached through this is still invisible") &&
               assertTrue(loopIsTakenAtFaceValue,
                          "a loop around a bare wait is still taken at face value");
    }

    /// Everything a diagnostic says, in a form two reports can be compared by. With a rule,
    /// only that rule's diagnostics, so a narrow run can be compared against a full one.
    /// What a diagnostic reports, without its id: the id numbers the diagnostics of one report,
    /// so it moves when another rule's findings are added or removed.
    std::string describeFinding(const Diagnostic& diagnostic)
    {
        return diagnostic.location.file + ':' + std::to_string(diagnostic.location.line) + ':' +
               std::to_string(diagnostic.location.column) + '|' + diagnostic.message + '|' +
               symbolOf(diagnostic).value_or("");
    }

    std::vector<std::string> diagnosticLines(const DiagnosticReport& report,
                                             std::optional<RuleId> onlyRule = std::nullopt)
    {
        std::vector<std::string> lines;
        for (const Diagnostic& diagnostic : report.diagnostics)
        {
            if (onlyRule.has_value() && diagnostic.ruleId != *onlyRule)
                continue;

            lines.push_back(diagnostic.id + '|' + describeFinding(diagnostic));
        }
        std::sort(lines.begin(), lines.end());
        return lines;
    }

    /// A rule's findings in a report, comparable between reports made with different rules.
    std::vector<std::string> ruleFindings(const DiagnosticReport& report, RuleId rule)
    {
        std::vector<std::string> findings;
        for (const Diagnostic& diagnostic : report.diagnostics)
        {
            if (diagnostic.ruleId == rule)
                findings.push_back(describeFinding(diagnostic));
        }
        std::sort(findings.begin(), findings.end());
        return findings;
    }

    /// The functions a report summarises, comparable between reports.
    std::vector<std::string> summarisedFunctions(const DiagnosticReport& report)
    {
        std::vector<std::string> functions;
        for (const FunctionSummary& function : report.functions)
            functions.push_back(function.file + '|' + function.name);
        std::sort(functions.begin(), functions.end());
        return functions;
    }

    struct ProjectFixture
    {
        std::vector<std::string_view> units;
        std::vector<std::string> compileArgs;
    };

    /// Every project fixture, each exercising what one kind of cross-unit fact changes.
    std::vector<ProjectFixture> everyProjectFixture()
    {
        const std::vector<std::string> cxx = {"-std=c++20"};
        return {
            {.units = {"cross-tu-data-race/main.c", "cross-tu-data-race/worker.c"}},
            {.units = {"cross-tu-extern-global/app.c", "cross-tu-extern-global/state.c"}},
            {.units = {"cross-tu-handle-lifecycle/start.c", "cross-tu-handle-lifecycle/stop.c",
                       "cross-tu-handle-lifecycle/main.c"}},
            {.units = {"cross-tu-lock-wrapper/workers.c", "cross-tu-lock-wrapper/sync.c"}},
            {.units = {"cross-tu-reaped-elsewhere/main.c", "cross-tu-reaped-elsewhere/reaper.c"}},
            {.units = {"cross-tu-helper-join/workers.c", "cross-tu-helper-join/join.c"}},
            {.units = {"per-thread-element-spawned-elsewhere/main.c",
                       "per-thread-element-spawned-elsewhere/extra.c"}},
            {.units = {"per-thread-element-kept-elsewhere/main.c",
                       "per-thread-element-kept-elsewhere/keeper.c"}},
            {.units = {"cross-tu-vtable-declaration/widget.cpp",
                       "cross-tu-vtable-declaration/main.cpp"},
             .compileArgs = cxx},
            {.units = {"idiomatic-cxx-service/worker.cpp", "idiomatic-cxx-service/supervisor.cpp",
                       "idiomatic-cxx-service/main.cpp"},
             .compileArgs = idiomaticServiceArgs()},
            {.units = {"own-handle-helper-defined-in-another-unit/main.c",
                       "own-handle-helper-defined-in-another-unit/one_object.c"}},
            {.units = {"own-handle-inline-helper-in-two-units/main_one_object.cpp",
                       "own-handle-inline-helper-in-two-units/helper.cpp"},
             .compileArgs = cxx},
            {.units = {"own-handle-global-kept-by-another-unit/main.c",
                       "own-handle-global-kept-by-another-unit/publish_holder.c"}},
            {.units = {"../concurrency/data-race/"
                       "data_race_locked_handle_undefined_function_may_keep_address_race.c",
                       "own-handle-local-kept-by-another-unit/keeper.c"}},
            {.units = {"own-handle-inline-helper-in-two-units/main_calls_only_helper.cpp",
                       "own-handle-inline-helper-in-two-units/helper_one_object.cpp"},
             .compileArgs = cxx},
            {.units = {"initial-thread-call-from-another-unit/main.c",
                       "initial-thread-call-from-another-unit/reads_before_join.c"}},
        };
    }

    bool compileFixture(const ProjectFixture& fixture, CompiledProject& project)
    {
        for (const std::string_view unit : fixture.units)
        {
            if (!project.add(unit, fixture.compileArgs))
                return false;
        }
        return true;
    }

    /// The rules no fact from another unit can change: their project conclusions are the
    /// single-unit ones, so a project analysis owes them no program-wide work (#52).
    constexpr RuleId kUnitLocalRules[] = {
        RuleId::ConditionWaitWithoutPredicate,
        RuleId::UnsafeSignalHandler,
    };

    /// The rules that read which thread entries reach each function; every other rule leaves
    /// the function summaries to what it computed, as a single-unit run does.
    constexpr RuleId kEntryConcurrencyRules[] = {
        RuleId::DataRaceGlobal,
        RuleId::DeadlockLockOrder,
        RuleId::WeakPublicationOrdering,
    };

    /// Four units with findings that cross the program: enough to exercise a bound below the
    /// unit count, and a mix of rules.
    bool addFourUnitProject(CompiledProject& project)
    {
        return project.add("cross-tu-data-race/main.c") &&
               project.add("cross-tu-data-race/worker.c") &&
               project.add("cross-tu-lock-wrapper/sync.c") &&
               project.add("cross-tu-lock-wrapper/workers.c");
    }

    /// A unit that does not parse is named, its error kept, and the rest of the project is
    /// still analysed: the report says what it covers instead of failing as a whole.
    bool testUnreadableUnitIsReportedAndTheRestAnalysed()
    {
        CompiledProject project;
        if (!project.add("cross-tu-data-race/main.c") ||
            !project.add("cross-tu-data-race/worker.c"))
        {
            return false;
        }

        ProjectUnitSource units = project.units();
        const std::string& worker = project.bitcodeAt(1);
        units.add("truncated-worker.c", worker.substr(0, worker.size() / 2));
        units.add("not-bitcode.c", "this is not bitcode");

        const ProjectAnalysisReport analysis = ProjectConcurrencyAnalyzer().analyze(units);

        return assertTrue(analysis.failedUnits.size() == 2, "both unreadable units are reported") &&
               assertTrue(analysis.failedUnits.size() == 2 &&
                              analysis.failedUnits[0].identifier == "truncated-worker.c" &&
                              analysis.failedUnits[1].identifier == "not-bitcode.c",
                          "failed units are named by identifier, in unit order") &&
               assertTrue(analysis.failedUnits.size() == 2 &&
                              analysis.failedUnits[0].error.hasError() &&
                              analysis.failedUnits[1].error.hasError(),
                          "each failed unit carries the load error") &&
               assertTrue(!analysis.complete(), "a report missing a unit is not complete") &&
               assertTrue(countRacesOn(analysis.report, "shared_counter") > 0,
                          "the readable units are still analysed together");
    }

    /// Loading the same bytes twice yields the same program: same source file, same functions,
    /// same identities for local symbols. This is what lets the second pass trust the first.
    bool testReloadingAUnitYieldsTheSameProgram()
    {
        CompiledProject project;
        if (!project.add("cross-tu-lock-wrapper/sync.c"))
            return false;

        const auto identities = [](const LoadedUnit& unit)
        {
            std::vector<std::string> names;
            for (const llvm::Function& function : *unit.module)
                names.push_back(function.getGlobalIdentifier());
            std::sort(names.begin(), names.end());
            return names;
        };

        CompileError firstError;
        CompileError secondError;
        const LoadedUnit first = project.units().load(0, firstError);
        const LoadedUnit second = project.units().load(0, secondError);
        if (!assertTrue(first.ok() && second.ok(), "the unit loads twice"))
            return false;

        const ProjectAnalysisReport once = ProjectConcurrencyAnalyzer().analyze(project.units());
        const ProjectAnalysisReport again = ProjectConcurrencyAnalyzer().analyze(project.units());

        return assertTrue(first.module->getSourceFileName() == second.module->getSourceFileName(),
                          "the source file name survives a reload") &&
               assertTrue(first.module->getModuleIdentifier() == project.units().identifier(0),
                          "the unit identifier becomes the module identifier") &&
               assertTrue(identities(first) == identities(second),
                          "every function keeps its program identity across a reload") &&
               assertTrue(first.context.get() != second.context.get(),
                          "each load owns a context of its own") &&
               assertTrue(diagnosticLines(once.report) == diagnosticLines(again.report),
                          "analysing the same source twice yields the same report");
    }

    /// The bound is a ceiling on units in memory, observed rather than promised, and it does
    /// not change what the analysis finds.
    bool testLiveUnitBoundIsRespected()
    {
        CompiledProject project;
        if (!addFourUnitProject(project))
            return false;

        AnalysisOptions one;
        one.maxLiveUnits = 1;
        AnalysisOptions two;
        two.maxLiveUnits = 2;

        const ProjectAnalysisReport serial =
            ProjectConcurrencyAnalyzer(one).analyze(project.units());
        const ProjectAnalysisReport paired =
            ProjectConcurrencyAnalyzer(two).analyze(project.units());
        const ProjectAnalysisReport unbounded =
            ProjectConcurrencyAnalyzer().analyze(project.units());

        return assertTrue(serial.peakLiveUnits == 1, "a bound of one keeps one unit live") &&
               assertTrue(paired.peakLiveUnits >= 1 && paired.peakLiveUnits <= 2,
                          "a bound of two keeps at most two units live") &&
               assertTrue(unbounded.peakLiveUnits >= 1 && unbounded.peakLiveUnits <= 4,
                          "the default never exceeds the unit count") &&
               assertTrue(!serial.report.diagnostics.empty(), "the bounded run still reports") &&
               assertTrue(diagnosticLines(serial.report) == diagnosticLines(unbounded.report),
                          "the bound does not change the diagnostics");
    }

    /// A unit compiled for another target is set aside by name, whichever order it arrives
    /// in, and the rest of the project is analysed as before.
    bool testUnitWithAnotherAbiIsSkippedByName()
    {
        CompiledProject project;
        if (!project.add("cross-tu-data-race/main.c") ||
            !project.add("cross-tu-data-race/worker.c"))
        {
            return false;
        }

        // The same worker, re-targeted: valid bitcode whose ABI key differs from the rest.
        std::string foreignBitcode;
        {
            CompileError error;
            const LoadedUnit worker = project.units().load(1, error);
            if (!assertTrue(worker.ok(), "the worker loads"))
                return false;
            worker.module->setTargetTriple("mips64-unknown-linux-gnuabi64");
            llvm::raw_string_ostream stream(foreignBitcode);
            llvm::WriteBitcodeToFile(*worker.module, stream);
        }

        ProjectUnitSource last = project.units();
        last.add("foreign-worker.c", foreignBitcode);
        ProjectUnitSource first;
        first.add("foreign-worker.c", foreignBitcode);
        first.add(project.units().identifier(0), project.bitcodeAt(0));
        first.add(project.units().identifier(1), project.bitcodeAt(1));

        const ProjectAnalysisReport lastReport = ProjectConcurrencyAnalyzer().analyze(last);
        const ProjectAnalysisReport firstReport = ProjectConcurrencyAnalyzer().analyze(first);

        return assertTrue(lastReport.skippedIncompatibleModules ==
                              std::vector<std::string>{"foreign-worker.c"},
                          "the foreign unit is skipped and named") &&
               assertTrue(firstReport.skippedIncompatibleModules ==
                              lastReport.skippedIncompatibleModules,
                          "the choice does not depend on unit order") &&
               assertTrue(lastReport.complete() && firstReport.complete(),
                          "a skipped unit is not a failed one") &&
               assertTrue(countRacesOn(lastReport.report, "shared_counter") > 0 &&
                              diagnosticLines(lastReport.report) ==
                                  diagnosticLines(firstReport.report),
                          "the compatible units are analysed together either way");
    }

    /// How many units are analysed at once is a resource choice, not an analysis one.
    bool testConcurrencyDoesNotChangeTheReport()
    {
        CompiledProject project;
        if (!addFourUnitProject(project))
            return false;

        AnalysisOptions one;
        one.maxLiveUnits = 1;
        AnalysisOptions four;
        four.maxLiveUnits = 4;

        const ProjectAnalysisReport serial =
            ProjectConcurrencyAnalyzer(one).analyze(project.units());
        const ProjectAnalysisReport parallel =
            ProjectConcurrencyAnalyzer(four).analyze(project.units());

        return assertTrue(diagnosticLines(serial.report) == diagnosticLines(parallel.report),
                          "one worker and four workers report the same diagnostics") &&
               assertTrue(serial.report.functions.size() == parallel.report.functions.size(),
                          "and the same function summaries") &&
               assertTrue(serial.reanalyzedUnitCount == parallel.reanalyzedUnitCount,
                          "and re-analyse the same units");
    }

    /// Beyond the two rules above: every rule, on every project fixture, reports alone exactly
    /// what it reports among all the rules, whatever facts a narrow run leaves out (#52).
    bool everyRuleAloneMatchesTheFullRun()
    {
        bool ok = true;
        for (const ProjectFixture& fixture : everyProjectFixture())
        {
            CompiledProject project;
            if (!compileFixture(fixture, project))
                return false;

            const ProjectAnalysisReport full =
                ProjectConcurrencyAnalyzer().analyze(project.units());
            for (const RuleId rule : AnalysisOptions::allAvailable().enabledRules)
            {
                const ProjectAnalysisReport narrow =
                    ProjectConcurrencyAnalyzer(AnalysisOptions{.enabledRules = {rule}})
                        .analyze(project.units());
                const std::vector<std::string> findings = ruleFindings(narrow.report, rule);
                if (narrow.complete() && findings == ruleFindings(full.report, rule) &&
                    findings.size() == narrow.report.diagnostics.size())
                {
                    continue;
                }

                std::cerr << "[FAIL] " << fixture.units.front() << ": " << toString(rule)
                          << " alone does not report what the full run reports for it\n";
                ok = false;
            }
        }
        return ok;
    }

    /// A narrow `--rules` selection must reach the same conclusions about the program as a
    /// full run does. What crosses a unit boundary is not a rule's private business: the
    /// spawn in one unit and the worker body in another, or the handle created here and
    /// joined there, are established by the whole-program passes, which run whatever the
    /// rules select. Asserted through the conclusions, so that how the facts are arranged
    /// underneath stays free to change.
    bool testNarrowRuleSelectionKeepsCrossUnitConclusions()
    {
        CompiledProject race;
        CompiledProject lifecycle;
        if (!race.add("cross-tu-data-race/main.c") || !race.add("cross-tu-data-race/worker.c") ||
            !lifecycle.add("cross-tu-handle-lifecycle/start.c") ||
            !lifecycle.add("cross-tu-handle-lifecycle/stop.c") ||
            !lifecycle.add("cross-tu-handle-lifecycle/main.c"))
        {
            return false;
        }

        const AnalysisOptions raceOnly{.enabledRules = {RuleId::DataRaceGlobal}};
        const AnalysisOptions joinOnly{.enabledRules = {RuleId::MissingJoin}};

        // The spawn is in main.c and the racing body in worker.c: neither unit holds both
        // halves, so this race exists only for a reader of the whole program.
        const ProjectAnalysisReport raceNarrow =
            ProjectConcurrencyAnalyzer(raceOnly).analyze(race.units());
        const ProjectAnalysisReport raceFull = ProjectConcurrencyAnalyzer().analyze(race.units());

        // The handle is created in start.c and joined in stop.c: only the program resolves it,
        // and a unit analysis that lost that would report a join that is right there.
        const ProjectAnalysisReport joinNarrow =
            ProjectConcurrencyAnalyzer(joinOnly).analyze(lifecycle.units());
        const ProjectAnalysisReport joinFull =
            ProjectConcurrencyAnalyzer().analyze(lifecycle.units());

        return assertTrue(countRacesOn(raceNarrow.report, "shared_counter") ==
                              countRacesOn(raceFull.report, "shared_counter"),
                          "a data-race-only run reports the cross-unit race the full run does") &&
               assertTrue(countRacesOn(raceNarrow.report, "shared_counter") > 0,
                          "and that race is actually reported") &&
               assertTrue(diagnosticLines(raceNarrow.report) ==
                              diagnosticLines(raceFull.report, RuleId::DataRaceGlobal),
                          "with the same diagnostics, not merely the same count") &&
               assertTrue(countMissingJoins(joinNarrow.report) == 0,
                          "a missing-join-only run still sees the join in the other unit") &&
               assertTrue(countMissingJoins(joinFull.report) == 0, "as the full run does") &&
               assertTrue(joinNarrow.complete() && raceNarrow.complete(),
                          "a narrow selection analyses every unit of the project") &&
               everyRuleAloneMatchesTheFullRun();
    }

    /// A rule no fact from another unit can change owes the program nothing: on any project, no
    /// unit is analysed a second time for it (#52).
    bool testUnitLocalRulesReanalyseNothing()
    {
        bool ok = true;
        for (const ProjectFixture& fixture : everyProjectFixture())
        {
            CompiledProject project;
            if (!compileFixture(fixture, project))
                return false;

            for (const RuleId rule : kUnitLocalRules)
            {
                const ProjectAnalysisReport analysis =
                    ProjectConcurrencyAnalyzer(AnalysisOptions{.enabledRules = {rule}})
                        .analyze(project.units());
                if (analysis.reanalyzedUnitCount == 0)
                    continue;

                std::cerr << "[FAIL] " << fixture.units.front() << ": " << toString(rule)
                          << " reanalysed " << analysis.reanalyzedUnitCount << " unit(s)\n";
                ok = false;
            }
        }
        return ok;
    }

    /// A narrow project run summarises the functions its rules computed something about, as a
    /// single-unit run does (#52). A rule reading no entry concurrency lists no function merely
    /// because a thread reaches it: only functions carrying one of its diagnostics. For the
    /// rules no other unit can inform, those are the single-unit diagnostics, so the summaries
    /// are the single-unit ones. The rules that read a cross-unit fact are left out of that last
    /// comparison on purpose: another unit legitimately changes what they report.
    bool testNarrowFunctionsMatchWhatTheRulesComputed()
    {
        const auto readsEntryConcurrency = [](RuleId rule)
        {
            return std::find(std::begin(kEntryConcurrencyRules), std::end(kEntryConcurrencyRules),
                             rule) != std::end(kEntryConcurrencyRules);
        };
        const auto isUnitLocal = [](RuleId rule)
        {
            return std::find(std::begin(kUnitLocalRules), std::end(kUnitLocalRules), rule) !=
                   std::end(kUnitLocalRules);
        };

        bool ok = true;
        for (const ProjectFixture& fixture : everyProjectFixture())
        {
            CompiledProject project;
            if (!compileFixture(fixture, project))
                return false;

            for (const RuleId rule : AnalysisOptions::allAvailable().enabledRules)
            {
                if (readsEntryConcurrency(rule))
                    continue;

                const AnalysisOptions options{.enabledRules = {rule}};
                const DiagnosticReport report =
                    ProjectConcurrencyAnalyzer(options).analyze(project.units()).report;

                bool onlyDiagnosed = true;
                for (const FunctionSummary& function : report.functions)
                {
                    onlyDiagnosed = onlyDiagnosed && function.hasDiagnostics &&
                                    !function.threadReachable && function.threadEntries.empty();
                }
                if (!onlyDiagnosed)
                {
                    std::cerr << "[FAIL] " << fixture.units.front() << ": " << toString(rule)
                              << " summarises functions it computed nothing about\n";
                    ok = false;
                }

                if (!isUnitLocal(rule))
                    continue;

                std::vector<std::string> singleUnit;
                for (std::size_t index = 0; index < fixture.units.size(); ++index)
                {
                    const std::vector<std::string> unitFunctions = summarisedFunctions(
                        SingleTUConcurrencyAnalyzer(options).analyze(project.moduleAt(index)));
                    singleUnit.insert(singleUnit.end(), unitFunctions.begin(), unitFunctions.end());
                }
                std::sort(singleUnit.begin(), singleUnit.end());
                if (summarisedFunctions(report) != singleUnit)
                {
                    std::cerr << "[FAIL] " << fixture.units.front() << ": " << toString(rule)
                              << " summarises other functions than its single-unit runs\n";
                    ok = false;
                }
            }
        }
        return ok;
    }

    /// Bitcode files for one test, removed with it.
    class BitcodeFiles
    {
      public:
        BitcodeFiles()
        {
            llvm::SmallString<128> created;
            if (!llvm::sys::fs::createUniqueDirectory("coretrace-units", created))
                directory_ = std::string(created);
        }
        ~BitcodeFiles()
        {
            std::error_code ignored;
            if (!directory_.empty())
                std::filesystem::remove_all(directory_, ignored);
        }
        BitcodeFiles(const BitcodeFiles&) = delete;
        BitcodeFiles& operator=(const BitcodeFiles&) = delete;

        [[nodiscard]] bool ready() const
        {
            return !directory_.empty();
        }

        /// Writes `bytes` under `name`, replacing what was there; empty on failure.
        [[nodiscard]] std::filesystem::path write(std::string_view name,
                                                  std::string_view bytes) const
        {
            const std::filesystem::path path = directory_ / name;
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            out.close();
            return out ? path : std::filesystem::path{};
        }

      private:
        std::filesystem::path directory_;
    };

    /// The units of `project`, each reading its bitcode from a file of its own.
    std::optional<ProjectUnitSource> fileBacked(const CompiledProject& project,
                                                const BitcodeFiles& files)
    {
        ProjectUnitSource units;
        for (std::size_t index = 0; index < project.units().size(); ++index)
        {
            const std::filesystem::path path =
                files.write("unit-" + std::to_string(index) + ".bc", project.bitcodeAt(index));
            if (path.empty())
                return std::nullopt;
            units.addFile(project.units().identifier(index), path);
        }
        return units;
    }

    /// A report as a reader sees it: every diagnostic, then every function summary, in the order
    /// the report lists them.
    std::vector<std::string> reportInOrder(const DiagnosticReport& report)
    {
        std::vector<std::string> lines;
        for (const Diagnostic& diagnostic : report.diagnostics)
            lines.push_back(diagnostic.id + '|' + describeFinding(diagnostic));
        for (const FunctionSummary& function : report.functions)
            lines.push_back(function.file + '|' + function.name);
        return lines;
    }

    /// A unit read from a file is the unit read from memory: the same report, in the same
    /// order, under the same identifiers, for every project fixture, including one that goes
    /// through a second pass and so reads its file twice (#51).
    bool testFileBackedUnitsMatchMemoryBackedOnes()
    {
        bool ok = true;
        std::size_t reanalysed = 0;
        for (const ProjectFixture& fixture : everyProjectFixture())
        {
            CompiledProject project;
            const BitcodeFiles files;
            if (!compileFixture(fixture, project) ||
                !assertTrue(files.ready(), "a scratch directory is created"))
            {
                return false;
            }
            const std::optional<ProjectUnitSource> fromFiles = fileBacked(project, files);
            if (!assertTrue(fromFiles.has_value(), "the bitcode files are written"))
                return false;

            bool sameUnits = fromFiles->size() == project.units().size();
            for (std::size_t index = 0; sameUnits && index < fromFiles->size(); ++index)
                sameUnits = fromFiles->identifier(index) == project.units().identifier(index);

            const ProjectAnalysisReport memory =
                ProjectConcurrencyAnalyzer().analyze(project.units());
            const ProjectAnalysisReport file = ProjectConcurrencyAnalyzer().analyze(*fromFiles);
            reanalysed += file.reanalyzedUnitCount;
            if (sameUnits && file.complete() &&
                file.reanalyzedUnitCount == memory.reanalyzedUnitCount &&
                reportInOrder(file.report) == reportInOrder(memory.report))
            {
                continue;
            }

            std::cerr << "[FAIL] " << fixture.units.front()
                      << ": the file-backed source reports differently\n";
            ok = false;
        }
        return assertTrue(reanalysed > 0,
                          "some fixture reads a unit from its file again for a second pass") &&
               ok;
    }

    /// A file that no longer holds the bytes it held when its unit was added fails that unit, by
    /// name and with the reason, and the rest of the project is still analysed (#51).
    bool testChangedTruncatedOrRemovedFileFailsItsUnit()
    {
        CompiledProject project;
        const BitcodeFiles files;
        if (!project.add("cross-tu-data-race/main.c") ||
            !project.add("cross-tu-data-race/worker.c") || !files.ready())
        {
            return false;
        }

        const std::string& worker = project.bitcodeAt(1);
        std::optional<ProjectUnitSource> units = fileBacked(project, files);
        const std::filesystem::path changed = files.write("changed.bc", worker);
        const std::filesystem::path truncated = files.write("truncated.bc", worker);
        const std::filesystem::path removed = files.write("removed.bc", worker);
        if (!units.has_value() || changed.empty() || truncated.empty() || removed.empty())
            return false;
        units->addFile("changed-worker.c", changed);
        units->addFile("truncated-worker.c", truncated);
        units->addFile("removed-worker.c", removed);

        // Same size, one byte different: only the content says it changed.
        std::string flipped = worker;
        flipped[flipped.size() / 2] = static_cast<char>(flipped[flipped.size() / 2] ^ 0x01);
        std::error_code removeError;
        const bool edited =
            !files.write("changed.bc", flipped).empty() &&
            !files.write("truncated.bc", std::string_view(worker).substr(0, worker.size() / 2))
                 .empty() &&
            std::filesystem::remove(removed, removeError);
        if (!assertTrue(edited, "the files are edited after their units were added"))
            return false;

        const ProjectAnalysisReport analysis = ProjectConcurrencyAnalyzer().analyze(*units);
        const std::vector<ctrace::concurrency::FailedUnit>& failed = analysis.failedUnits;
        const bool named = failed.size() == 3 && failed[0].identifier == "changed-worker.c" &&
                           failed[1].identifier == "truncated-worker.c" &&
                           failed[2].identifier == "removed-worker.c";
        return assertTrue(named, "each unit whose file changed is named, in unit order") &&
               assertTrue(named && failed[0].error.code == CompileErrc::BitcodeReadFailed &&
                              failed[1].error.code == CompileErrc::BitcodeReadFailed &&
                              failed[2].error.code == CompileErrc::BitcodeReadFailed,
                          "each carries a read failure") &&
               assertTrue(named &&
                              failed[0].error.message.find("changed since") != std::string::npos &&
                              failed[1].error.message.find("changed since") != std::string::npos &&
                              failed[2].error.message.find("cannot read") != std::string::npos,
                          "with a message saying why") &&
               assertTrue(!analysis.complete(), "a report missing a unit is not complete") &&
               assertTrue(countRacesOn(analysis.report, "shared_counter") > 0,
                          "the units whose files are intact are still analysed together");
    }

    /// Bytes that are not bitcode fail the same way from a file as from memory (#51).
    bool testMalformedFileFailsLikeMalformedMemory()
    {
        const BitcodeFiles files;
        const std::filesystem::path path = files.write("not-bitcode.bc", "this is not bitcode");
        if (!files.ready() || path.empty())
            return false;

        ProjectUnitSource fromFile;
        fromFile.addFile("not-bitcode.c", path);
        ProjectUnitSource fromMemory;
        fromMemory.add("not-bitcode.c", "this is not bitcode");

        CompileError fileError;
        CompileError memoryError;
        const LoadedUnit file = fromFile.load(0, fileError);
        const LoadedUnit memory = fromMemory.load(0, memoryError);
        return assertTrue(!file.ok() && !memory.ok(), "neither loads") &&
               assertTrue(fileError.code == CompileErrc::BitcodeParseFailed &&
                              memoryError.code == CompileErrc::BitcodeParseFailed,
                          "both fail to parse") &&
               assertTrue(fileError.message == memoryError.message, "with the same explanation");
    }

    /// A file that cannot be read when its unit is added leaves nothing to compare a later read
    /// against, so the unit fails with that reason even if the file appears afterwards (#51).
    bool testFileUnreadableWhenAddedFailsItsUnit()
    {
        CompiledProject project;
        const BitcodeFiles files;
        if (!project.add("cross-tu-data-race/worker.c") || !files.ready())
            return false;

        const std::filesystem::path late = files.write("late.bc", "");
        std::error_code removeError;
        if (late.empty() || !std::filesystem::remove(late, removeError))
            return false;

        ProjectUnitSource units;
        units.addFile("late-worker.c", late);
        if (!assertTrue(!files.write("late.bc", project.bitcodeAt(0)).empty(),
                        "the file appears after its unit was added"))
            return false;

        CompileError error;
        const LoadedUnit unit = units.load(0, error);
        return assertTrue(!unit.ok(), "the unit does not load") &&
               assertTrue(error.code == CompileErrc::BitcodeReadFailed &&
                              error.message.find("cannot read") != std::string::npos,
                          "and fails for the read that failed when it was added");
    }

    /// Only bytes held in memory make the memory floor: a unit read from a file holds none
    /// between its loads (#51).
    bool testFileBackedUnitsHoldNoBitcode()
    {
        CompiledProject project;
        const BitcodeFiles files;
        if (!project.add("cross-tu-data-race/main.c") ||
            !project.add("cross-tu-data-race/worker.c") || !files.ready())
        {
            return false;
        }
        const std::filesystem::path worker = files.write("worker.bc", project.bitcodeAt(1));
        if (worker.empty())
            return false;

        ProjectUnitSource mixed;
        mixed.add(project.units().identifier(0), project.bitcodeAt(0));
        mixed.addFile(project.units().identifier(1), worker);

        return assertTrue(mixed.size() == 2, "both units are part of the source") &&
               assertTrue(mixed.bitcodeBytes() == project.bitcodeAt(0).size(),
                          "only the unit held in memory counts towards the bitcode held") &&
               assertTrue(countRacesOn(ProjectConcurrencyAnalyzer().analyze(mixed).report,
                                       "shared_counter") > 0,
                          "and the two units are still analysed together");
    }

    /// The bound on live units holds for units read from files, and does not change what the
    /// analysis finds (#51).
    bool testFileBackedUnitsRespectTheLiveBound()
    {
        CompiledProject project;
        const BitcodeFiles files;
        if (!addFourUnitProject(project) || !files.ready())
            return false;
        const std::optional<ProjectUnitSource> units = fileBacked(project, files);
        if (!assertTrue(units.has_value(), "the bitcode files are written"))
            return false;

        AnalysisOptions one;
        one.maxLiveUnits = 1;
        const ProjectAnalysisReport file = ProjectConcurrencyAnalyzer(one).analyze(*units);
        const ProjectAnalysisReport memory =
            ProjectConcurrencyAnalyzer(one).analyze(project.units());

        return assertTrue(file.peakLiveUnits == 1, "a bound of one keeps one unit live") &&
               assertTrue(!file.report.diagnostics.empty() &&
                              diagnosticLines(file.report) == diagnosticLines(memory.report),
                          "and finds what the memory-backed run finds");
    }

    /// An empty project is a valid input, not a crash.
    bool testEmptyProjectIsAnEmptyReport()
    {
        const ProjectAnalysisReport analysis =
            ProjectConcurrencyAnalyzer().analyze(ProjectUnitSource{});
        return assertTrue(analysis.report.diagnostics.empty(),
                          "an empty project reports nothing") &&
               assertTrue(analysis.skippedIncompatibleModules.empty(),
                          "an empty project skips nothing");
    }
} // namespace

int main()
{
    bool ok = true;
    ok = testSpawnInOneUnitRacesWithBodyInAnother() && ok;
    ok = testWorkerUnitAloneReportsNothing() && ok;
    ok = testUnitOrderDoesNotChangeTheReport() && ok;
    ok = testRepeatedUnitIsNotReportedTwice() && ok;
    ok = testExternGlobalDefinedInAnotherUnitIsTracked() && ok;
    ok = testUnresolvedExternIsNotTracked() && ok;
    ok = testIdiomaticServiceReportsWhatCrossesTheProgram() && ok;
    ok = testForkingUnitAloneDoesNotSeeTheThreads() && ok;
    ok = testChildReapedInAnotherUnitIsCollected() && ok;
    ok = testForkingUnitAloneStillReportsTheChild() && ok;
    ok = testReapingReanalysisFollowsTheSelection() && ok;
    ok = testThreadsJoinedByAHelperInAnotherUnitAreFinished() && ok;
    ok = testElementHandedOutInAnotherUnitTooStillRaces() && ok;
    ok = testElementKeptByAnotherUnitStillRaces() && ok;
    ok = testHandedEntryRunByAnotherUnitStillRaces() && ok;
    ok = testHandedEntryOtherUnitsLeaveAloneStaysBound() && ok;
    ok = testHandedEntryStartedByAnotherUnitStillRaces() && ok;
    ok = testHandedEntryObjectPassedByAnotherUnitStillRaces() && ok;
    ok = testHandedEntryRunByAnotherUnitSharingNoVariableStillRaces() && ok;
    ok = testHandedEntryObjectPassedByAnotherUnitSharingNoVariableStillRaces() && ok;
    ok = testHandedEntryLeftAloneByUnitSharingNoVariableStaysBound() && ok;
    ok = testHandedEntryNamesakeInAnotherUnitStaysBound() && ok;
    ok = testHandedEntryDefinedInlineInTwoUnitsStillRaces() && ok;
    ok = testHandedEntryDefinedInlineInOneUnitStaysBound() && ok;
    ok = testHelperCalledByAnotherUnitOnOneObjectOutlivesItsJoin() && ok;
    ok = testInlineHelperOnOneObjectOutlivesItsJoinWhereverItIsCopied() && ok;
    ok = testGlobalWhoseAddressAnotherUnitKeepsMayBeHandedToItsThread() && ok;
    ok = testLocalWhoseAddressAnotherUnitKeepsMayBeHandedToItsThread() && ok;
    ok = testGlobalHandleOfAThreadCallingAnotherUnitIsJudgedByWhatThatUnitWrites() && ok;
    ok = testPointerReadPastStoreThroughPointerAnotherUnitSetsMayBeTheHandlesTask() && ok;
    ok = testLocalTaskPublishedToAnotherUnitIsJudgedByWhatTheThreadsCalleeWrites() && ok;
    ok = testTaskHandedToAnotherUnitThatMayFollowThePublishedPointer() && ok;
    ok = testRaceTwoUnitsReachThroughTheirCopiesIsReportedOnce() && ok;
    ok = testInlineHelperHandedOneObjectByTheOtherUnitOutlivesItsJoin() && ok;
    ok = testFunctionAnotherUnitsInitialThreadCallsRunsOnThatThread() && ok;
    ok = testRunsOfAFunctionNoOtherUnitNamesAreThoseOfItsCalls() && ok;
    ok = testRunsThroughAHelperAreThoseOfEveryUnitCallingIt() && ok;
    ok = testAnIdentifierSavedUnderItsLockNamesItsThreadOutOfOtherUnitsReach() && ok;
    ok = testAWriteOfAnotherUnitReachesAHandleOnlyInItsBytes() && ok;
    ok = testAFieldHandedToAnotherUnitIsWrittenAsThatUnitTells() && ok;
    ok = testAnotherUnitReachesATaskByItsNameOrItsKeptAddress() && ok;
    ok = testThreadingUnitAloneCannotSeeTheHelperJoin() && ok;
    ok = testMemberPointerHelperOfAnotherUnitIsNoJoin() && ok;
    ok = testHelperJoinReanalysisFollowsTheSelection() && ok;
    ok = testIdiomaticServiceKeepsItsKnownBlindSpots() && ok;
    ok = testHandleJoinedInAnotherUnitIsNotOutstanding() && ok;
    ok = testCreatingUnitAloneStillReportsTheHandle() && ok;
    ok = testDetachedCreationResolvesNoOtherUnitsThread() && ok;
    ok = testWeakEntryDetachingItselfLeavesTheStrongOneJoinable() && ok;
    ok = testStartThroughSelfFieldBeforeWriterInAProject() && ok;
    ok = testThreadDefinedElsewhereWritingNothingLeavesTheHandle() && ok;
    ok = testThreadDefinedElsewhereStartingIntoTheHandleReplacesIt() && ok;
    ok = testStaticTaskFieldReadBeforeItsAddressInMainRunningOnce() && ok;
    ok = testLockWrapperDefinedInAnotherUnitClosesTheCycle() && ok;
    ok = testWorkerUnitWithoutTheHelpersReportsNoCycle() && ok;
    ok = testProjectModeKeepsEverySingleUnitFinding() && ok;
    ok = testNarrowRuleSelectionKeepsCrossUnitConclusions() && ok;
    ok = testExternGlobalReanalysisFollowsTheSelection() && ok;
    ok = testLockSummaryReanalysisFollowsTheSelection() && ok;
    ok = testCycleSearchLimitReachesTheProjectReport() && ok;
    ok = testUnitLocalRulesReanalyseNothing() && ok;
    ok = testNarrowFunctionsMatchWhatTheRulesComputed() && ok;
    ok = testConstantDeclarationsTriggerNoSecondPass() && ok;
    ok = testEmptyProjectIsAnEmptyReport() && ok;
    ok = testUnreadableUnitIsReportedAndTheRestAnalysed() && ok;
    ok = testReloadingAUnitYieldsTheSameProgram() && ok;
    ok = testLiveUnitBoundIsRespected() && ok;
    ok = testUnitWithAnotherAbiIsSkippedByName() && ok;
    ok = testConcurrencyDoesNotChangeTheReport() && ok;
    ok = testFileBackedUnitsMatchMemoryBackedOnes() && ok;
    ok = testChangedTruncatedOrRemovedFileFailsItsUnit() && ok;
    ok = testMalformedFileFailsLikeMalformedMemory() && ok;
    ok = testFileUnreadableWhenAddedFailsItsUnit() && ok;
    ok = testFileBackedUnitsHoldNoBitcode() && ok;
    ok = testFileBackedUnitsRespectTheLiveBound() && ok;

    if (!ok)
        return 1;

    std::cout << "[PASS] cross-TU analysis tests\n";
    return 0;
}
