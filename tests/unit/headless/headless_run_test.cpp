// The end conditions, progress and files of one headless run (US-7.2; srs.fr.7.7 to 7.13).
#include <chrono>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "../ecs/ecs_test_helpers.hpp"
#include "engine/core/run_error.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/headless/headless_run.hpp"
#include "engine/headless/run_files.hpp"

namespace {

using engine::RunOutcome;
using engine::headless::HeadlessRun;
using engine::headless::HeadlessRunConfig;
using engine::headless::HeadlessRunResult;
using engine::headless::RunProgress;

struct ObjectiveReachedEvent {
    static constexpr std::string_view typeName = "ObjectiveReached";
    engine::EntityId objective = engine::noEntity;
};

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = [] {
        engine::TypeRegistry r;
        engine::registerCoreComponents(r);
        r.event<ObjectiveReachedEvent>()
            .describe("The player reached an Objective.")
            .field("objective", &ObjectiveReachedEvent::objective, engine::Unit::None, "Which one");
        r.finalize();
        return r;
    }();
    return registry;
}

class HeadlessRunTest : public ::testing::Test {
protected:
    HeadlessRunTest() {
        config.settings.maxTicks = 10;
        config.log = &log;
        world.systems().add(ecs_test::testSystem(
            [](engine::SystemDescription& d) {
                ecs_test::named("Script", engine::TickPhase::GameplayRules)(d);
                d.publishes<ObjectiveReachedEvent>();
            },
            [this](engine::SystemContext& ctx) {
                if (onTick) {
                    onTick(ctx);
                }
            }));
    }
    HeadlessRunResult play() { return run.run(config); }
    void logError(const char* message) {
        log.write({engine::LogSeverity::Error, message, {}, {}, {}, {}});
    }

    ecs_test::RecordingLogSink entries;
    engine::headless::RunLog log{&entries};
    engine::World world{types()};
    engine::EcsSimulation simulation{world};
    HeadlessRun run{world, simulation};
    HeadlessRunConfig config;
    std::function<void(engine::SystemContext&)> onTick;
};

} // namespace

TEST_F(HeadlessRunTest, EndsAtMaxTicks) { // srs.fr.7.7
    const HeadlessRunResult result = play();
    EXPECT_FALSE(result.problem);
    EXPECT_EQ(result.report.outcome, RunOutcome::MaxTicks);
    EXPECT_EQ(result.report.ticksExecuted, 10U);
    EXPECT_EQ(result.report.runNumber, 0U);
    EXPECT_EQ(result.report.startedAt.size(), 20U);
}

TEST_F(HeadlessRunTest, StopOnObjective_EndsAtTheTickOfTheEvent) { // srs.fr.7.8
    config.settings.stopOnObjective = true;
    onTick = [](engine::SystemContext& ctx) {
        if (ctx.tick() == 4) {
            ctx.publish(ObjectiveReachedEvent{engine::EntityId{9}});
        }
    };
    const HeadlessRunResult result = play();
    EXPECT_EQ(result.report.outcome, RunOutcome::ObjectiveReached);
    EXPECT_EQ(result.report.reachedObjectives, std::vector{engine::EntityId{9}});
    EXPECT_EQ(result.report.ticksExecuted, 5U);
}

TEST_F(HeadlessRunTest, ConditionsThatAreOff_NeitherEndTheRunNorAreReported) {
    onTick = [this](engine::SystemContext& ctx) {
        ctx.publish(ObjectiveReachedEvent{});
        logError("broken");
    };
    const HeadlessRunResult result = play();
    EXPECT_EQ(result.report.outcome, RunOutcome::MaxTicks);
    EXPECT_TRUE(result.report.secondaryOutcomes.empty());
}

// srs.fr.7.9, 7.11, 7.16. The error before the run does not count.
TEST_F(HeadlessRunTest, StopOnFailure_EndsAtTheTickOfALoggedError) {
    config.settings.stopOnFailure = true;
    config.settings.stopOnObjective = true;
    config.settings.maxTicks = 4;
    logError("before the run");
    onTick = [this](engine::SystemContext& ctx) {
        if (ctx.tick() == 1) { // a warning is no failure
            log.write({engine::LogSeverity::Warning, "careful", {}, {}, {}, {}});
        }
        if (ctx.tick() == 3) {
            logError("broken");
            ctx.publish(ObjectiveReachedEvent{});
        }
    };
    const HeadlessRunResult result = play();
    EXPECT_EQ(result.report.outcome, RunOutcome::Failure);
    EXPECT_EQ(result.report.secondaryOutcomes,
              (std::vector{RunOutcome::ObjectiveReached, RunOutcome::MaxTicks}));
    EXPECT_EQ(entries.entries.size(), 3U);
}

TEST_F(HeadlessRunTest, RunError_IsInTheReport) { // srs.fr.9.52
    onTick = [](engine::SystemContext& ctx) {
        if (ctx.tick() == 2) {
            throw engine::RunError("broken");
        }
    };
    const HeadlessRunResult result = play();
    EXPECT_EQ(result.report.outcome, RunOutcome::Error);
    EXPECT_NE(result.report.error.find("broken"), std::string::npos);
    EXPECT_EQ(result.report.errorTick, 2U);
    EXPECT_EQ(result.report.ticksExecuted, 2U);
}

TEST_F(HeadlessRunTest, StopFromAnotherThread_EndsTheRun) { // srs.fr.7.10
    config.settings.maxTicks = engine::largestMaxTicks;
    std::thread stopper;
    onTick = [&](engine::SystemContext& ctx) {
        if (ctx.tick() == 3) {
            stopper = std::thread([this] { run.requestStop(); });
        }
    };
    const HeadlessRunResult result = play();
    stopper.join();
    EXPECT_EQ(result.report.outcome, RunOutcome::Stopped);
    EXPECT_GE(result.report.ticksExecuted, 4U);
}

TEST_F(HeadlessRunTest, StopBeforeTheRun_IsNotLost) {
    run.requestStop();
    const HeadlessRunResult result = play();
    EXPECT_EQ(result.report.outcome, RunOutcome::Stopped);
    EXPECT_EQ(result.report.ticksExecuted, 1U);
}

// srs.fr.7.11, 7.13: 60 ms a tick, so every fourth tick is due.
TEST_F(HeadlessRunTest, ProgressAndDuration_ComeFromTheClock) {
    std::chrono::steady_clock::time_point now{};
    config.clock = [&now] { return now; };
    onTick = [&now](engine::SystemContext&) { now += std::chrono::milliseconds(60); };
    std::vector<RunProgress> heard;
    config.onProgress = [&heard](const RunProgress& progress) { heard.push_back(progress); };
    const HeadlessRunResult result = play();
    ASSERT_EQ(heard.size(), 2U);
    EXPECT_EQ(heard[0].ticksExecuted, 4U);
    EXPECT_EQ(heard[1].ticksExecuted, 8U);
    EXPECT_EQ(heard[1].maxTicks, 10U);
    EXPECT_NEAR(heard[1].ticksPerSecond, 1000.0 / 60.0, 1e-6);
    EXPECT_NEAR(result.report.wallClockSeconds, 0.6, 1e-9);
    EXPECT_NEAR(result.report.ticksPerSecond(), 1000.0 / 60.0, 1e-6);
}

// srs.fr.7.12: the counter is saved before the first tick; the report is saved at the end.
TEST_F(HeadlessRunTest, RunsFolder_GetsTheCounterFirstAndTheReportLast) {
    config.runsFolder = std::filesystem::temp_directory_path() / "aegis-headless-run-folder";
    std::filesystem::remove_all(config.runsFolder);
    onTick = [this](engine::SystemContext&) {
        EXPECT_TRUE(std::filesystem::exists(config.runsFolder / "run-counter.txt"));
        EXPECT_FALSE(std::filesystem::exists(config.runsFolder / "run-1.json"));
    };
    const HeadlessRunResult result = play();
    EXPECT_FALSE(result.problem);
    EXPECT_EQ(result.report.runNumber, 1U);
    EXPECT_TRUE(std::filesystem::exists(config.runsFolder / "run-1.json"));
    EXPECT_FALSE(std::filesystem::exists(config.runsFolder / "run-1.input")); // no agent
    std::filesystem::remove_all(config.runsFolder);
}

// srs.fr.5.21: the run goes on without its recording, but the error counts like any other.
TEST_F(HeadlessRunTest, InputRecordingThatCannotBeWritten_IsAFailureOnlyWhenAskedFor) {
    const std::filesystem::path folder =
        std::filesystem::temp_directory_path() / "aegis-headless-run-no-recording";
    std::filesystem::remove_all(folder);
    // A folder is in the way of each run's recording.
    std::filesystem::create_directories(folder / "run-1.input");
    std::filesystem::create_directories(folder / "run-2.input");
    ASSERT_FALSE(engine::headless::replaceFile(folder / "run-counter.txt", "0"));
    config.runsFolder = folder;
    config.settings.input = engine::headless::RunInput::Agent;
    config.settings.stopOnFailure = true;
    EXPECT_EQ(play().report.outcome, RunOutcome::Failure);

    config.settings.stopOnFailure = false;
    engine::World world2{types()};
    engine::EcsSimulation simulation2{world2};
    EXPECT_EQ(HeadlessRun(world2, simulation2).run(config).report.outcome, RunOutcome::MaxTicks);
    std::filesystem::remove_all(folder);
}

TEST_F(HeadlessRunTest, NoRunNumber_NoRun) {
    const std::filesystem::path file =
        std::filesystem::temp_directory_path() / "aegis-headless-run-file";
    ASSERT_FALSE(engine::headless::replaceFile(file, "not a folder"));
    config.runsFolder = file / "Runs";
    onTick = [](engine::SystemContext&) { FAIL() << "a tick ran"; };
    const HeadlessRunResult result = play();
    EXPECT_TRUE(result.problem);
    EXPECT_EQ(result.report.outcome, RunOutcome::NotRun);
    std::filesystem::remove(file);
}
