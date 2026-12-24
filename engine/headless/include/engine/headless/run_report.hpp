#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/application.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/core/run_options.hpp"
#include "engine/core/tick.hpp"
#include "engine/headless/bug_checks.hpp"

namespace engine::headless {

// The version of the report format this build writes (docs/design/run-report-format.md).
inline constexpr int runReportFormatVersion = 1;

// Where a headless run's input comes from (srs.fr.7.3).
enum class RunInput : std::uint8_t { None, Recording, Agent };

// "None", "Recording", "Agent".
[[nodiscard]] const char* runInputName(RunInput input);

// The settings of a headless run, as its report states them (srs.fr.7.11).
struct RunSettings {
    std::string scene;
    RunInput input = RunInput::None;
    // The played recording: "recording <file name> <content hash>" (playedRecordingSource()).
    std::string inputRecording;
    std::string agentStrategy; // with RunInput::Agent
    std::uint32_t seed = 0;
    Tick maxTicks = defaultHeadlessMaxTicks; // srs.fr.7.7
    bool stopOnObjective = false;            // srs.fr.7.8
    bool stopOnFailure = false;              // srs.fr.7.9
    bool recordTelemetry = false;

    friend bool operator==(const RunSettings&, const RunSettings&) = default;
};

// The test report of a headless run (srs.fr.7.11).
struct RunReport {
    std::uint64_t runNumber = 0; // 0: the run has no Runs folder
    std::string startedAt;       // UTC, "2026-12-24T18:30:05Z"
    RunOutcome outcome = RunOutcome::NotRun;
    // The other end conditions met in the final tick, in the order of srs.fr.7.16.
    std::vector<RunOutcome> secondaryOutcomes;
    // With the outcome Error, what went wrong and in which tick (srs.fr.9.52).
    std::string error;
    std::optional<Tick> errorTick;
    std::vector<EntityId> reachedObjectives; // in the order the game reported them
    std::vector<std::string> warnings;       // of a played recording (srs.fr.5.14, 5.20)
    // Which bugs were looked for, and those found (srs.fr.9.8).
    std::vector<BugClass> checkedBugClasses;
    std::vector<DetectedBug> bugs;
    // What a reader must know to judge the run, such as inferred map bounds (srs.fr.9.19, 9.48).
    std::vector<std::string> notes;
    Tick ticksExecuted = 0;
    double wallClockSeconds = 0.0;
    RunSettings settings;

    [[nodiscard]] double ticksPerSecond() const;

    friend bool operator==(const RunReport&, const RunReport&) = default;
};

// The report as JSON text.
[[nodiscard]] std::string runReportText(const RunReport& report);

} // namespace engine::headless
