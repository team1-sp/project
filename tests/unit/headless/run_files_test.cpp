// Run numbers and report files in the Runs folder (US-7.2; srs.fr.7.11, 7.12).
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include <gtest/gtest.h>

#include "engine/headless/run_files.hpp"
#include "engine/headless/run_report.hpp"
#include <nlohmann/json.hpp>

namespace {

using engine::RunOutcome;
using engine::headless::allocateRunNumber;
using engine::headless::RunReport;

class RunsFolder : public ::testing::Test {
protected:
    void SetUp() override {
        folder = std::filesystem::temp_directory_path() /
                 (std::string("aegis-runs-") +
                  ::testing::UnitTest::GetInstance()->current_test_info()->name());
        std::filesystem::remove_all(folder);
    }
    void TearDown() override { std::filesystem::remove_all(folder); }
    void write(const char* name, const std::string& text) const {
        std::filesystem::create_directories(folder);
        std::ofstream(folder / name, std::ios::binary) << text;
    }

    std::filesystem::path folder;
};

} // namespace

TEST_F(RunsFolder, Numbers_CountFromOne_AndAreNeverGivenAgain) {
    EXPECT_EQ(allocateRunNumber(folder).number, 1U);
    write("run-1.json", "{}");
    EXPECT_EQ(allocateRunNumber(folder).number, 2U);
    std::filesystem::remove(folder / "run-1.json"); // Delete run
    EXPECT_EQ(allocateRunNumber(folder).number, 3U);
}

TEST_F(RunsFolder, MissingCounter_GoesOnAfterTheHighestRunFile) {
    write("run-7.input", "");
    write("run-12.json", "{}");
    write("run-x.json", "{}");
    write("notes.txt", "");
    EXPECT_EQ(allocateRunNumber(folder).number, 13U);
}

TEST_F(RunsFolder, DamagedCounter_IsAProblem_AndStaysAsItIs) {
    for (const char* text : {"", "seven", "-1", "18446744073709551615"}) {
        write("run-counter.txt", text);
        const engine::headless::RunNumber number = allocateRunNumber(folder);
        EXPECT_EQ(number.number, 0U) << text;
        ASSERT_TRUE(number.problem) << text;
        EXPECT_NE(number.problem->find("run-counter.txt"), std::string::npos);
    }
}

TEST_F(RunsFolder, FolderThatCannotBeMade_IsAProblem) {
    write("file", "");
    EXPECT_TRUE(allocateRunNumber(folder / "file" / "Runs").problem);
}

TEST(RunReport, HoldsTheFieldsOfTheRequirement) {
    RunReport report;
    report.runNumber = 7;
    report.startedAt = "2026-12-24T18:30:05Z";
    report.outcome = RunOutcome::Failure;
    report.secondaryOutcomes = {RunOutcome::ObjectiveReached, RunOutcome::MaxTicks};
    report.reachedObjectives = {engine::EntityId{3}};
    report.checkedBugClasses = {engine::headless::BugClass::MissingCollider,
                                engine::headless::BugClass::OutOfBounds};
    report.bugs = {{engine::headless::BugClass::OutOfBounds, 12, {engine::EntityId{3}}}};
    report.notes = {"The bounds are inferred."};
    report.ticksExecuted = 600;
    report.wallClockSeconds = 0.5;
    report.settings.scene = "Scenes/Level.scene";
    report.settings.input = engine::headless::RunInput::Agent;
    report.settings.agentStrategy = "Random exploration";
    report.settings.seed = 4'294'967'295U;
    report.settings.maxTicks = 600;
    report.settings.stopOnObjective = true;
    const auto json = nlohmann::json::parse(engine::headless::runReportText(report));
    EXPECT_EQ(json, nlohmann::json::parse(R"({
        "format": "aegis-run-report", "version": 1, "run": 7,
        "startedAt": "2026-12-24T18:30:05Z",
        "outcome": "Failure", "secondaryOutcomes": ["Objective reached", "Max ticks"],
        "ticksExecuted": 600, "lastTick": 599, "wallClockSeconds": 0.5, "ticksPerSecond": 1200.0,
        "reachedObjectives": [3], "warnings": [], "notes": ["The bounds are inferred."], "checkedBugClasses": ["Missing collider", "Out of bounds"],
        "bugs": [{"class": "Out of bounds", "tick": 12, "entities": [3]}],
        "settings": {"scene": "Scenes/Level.scene", "inputSource": "Agent",
                     "agentStrategy": "Random exploration", "seed": 4294967295, "maxTicks": 600,
                     "stopOnObjective": true, "stopOnFailure": false, "recordTelemetry": false}
    })"));
}

// srs.fr.1.20: no tick completed, so there is no last tick; the message may hold any bytes.
TEST(RunReport, ErrorBeforeTheFirstTickCompletes) {
    RunReport report;
    report.outcome = RunOutcome::Error;
    report.error = "No player \xff";
    report.errorTick = 0;
    report.settings.input = engine::headless::RunInput::Recording;
    report.settings.inputRecording = "recording a.input sha256:1";
    const auto json = nlohmann::json::parse(engine::headless::runReportText(report));
    EXPECT_TRUE(json["lastTick"].is_null());
    EXPECT_EQ(json["ticksPerSecond"], 0.0);
    EXPECT_EQ(json["error"]["tick"], 0);
    EXPECT_EQ(json["settings"]["inputRecording"], "recording a.input sha256:1");
    EXPECT_FALSE(json["settings"].contains("agentStrategy"));
}
