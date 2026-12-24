#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/input_map.hpp"
#include "engine/core/run_options.hpp"
#include "engine/core/tick.hpp"
#include "engine/headless/headless_run.hpp"
#include "engine/headless/run_report.hpp"
#include "engine/playtest/agent_observation.hpp"
#include "engine/playtest/playtest_agent.hpp"

namespace engine {
class ILogSink;
class ISimulation;
class World;
} // namespace engine

namespace engine::playtest {

// The game one run plays: a World with the scene loaded, its systems and, usually, its physics.
class PlaytestGame {
public:
    virtual ~PlaytestGame() = default;
    [[nodiscard]] virtual World& world() = 0;
    [[nodiscard]] virtual ISimulation& simulation() = 0;
    // Of the scene as it was saved: findMapBounds().
    [[nodiscard]] virtual RunMapBounds mapBounds() const { return {}; }
};

// Makes the game of a run in its start state, always from the same content, after
// World::beginRun(seed). It must give a new one for every run (srs.fr.9.42).
using MakePlaytestGame = std::function<std::unique_ptr<PlaytestGame>(std::uint32_t seed)>;

struct PlaytestSessionConfig {
    std::string scene; // for the reports
    AgentStrategy strategy = AgentStrategy::RandomExploration;
    std::uint32_t baseSeed = 0;
    std::uint32_t runs = 1;
    Tick maxTicks = defaultHeadlessMaxTicks;
    InputMap inputMap = InputMap::defaults();
    // The bugs every run looks for (srs.fr.9.9).
    bool checkMissingCollider = true;
    bool checkOutOfBounds = true;
    // The project's Runs folder: each run gets a number, a report and an input recording there
    // (srs.fr.5.4, 7.12). Empty: none of them.
    std::filesystem::path runsFolder;
    ILogSink* logSink = nullptr; // not owned; gets the runs' errors
    std::function<void(std::uint32_t run, const headless::RunProgress&)> onProgress;
};

struct PlaytestRun {
    std::uint32_t index = 0; // k, from 0
    headless::RunReport report;

    friend bool operator==(const PlaytestRun&, const PlaytestRun&) = default;
};

// How a session ended (srs.fr.9.39).
enum class SessionOutcome : std::uint8_t {
    Completed, // every run ended with Max ticks or Objective reached
    Stopped,   // requestStop()
    Error,     // a run ended with Error or could not start
};

// "Completed", "Stopped", "Error".
[[nodiscard]] const char* sessionOutcomeName(SessionOutcome outcome);

struct PlaytestSessionReport {
    SessionOutcome outcome = SessionOutcome::Completed;
    std::uint32_t runsRequested = 0;
    std::uint32_t runsCompleted = 0;
    std::vector<PlaytestRun> runs; // those that started, an interrupted one included
    // Why a run could not start or a report could not be saved.
    std::optional<std::string> problem;
};

// "Session incomplete: k of n runs completed" for a Stopped or Error session (srs.fr.9.40).
[[nodiscard]] std::optional<std::string> sessionIncompleteText(const PlaytestSessionReport& report);

// Why the session cannot start with this scene, or nothing (srs.fr.9.30). A host asks before it
// starts one, with a game made from the saved scene; every run repeats the check on its own state
// at tick 0 (srs.fr.9.31).
[[nodiscard]] std::optional<std::string> sessionStartProblem(const PlaytestSessionConfig& config,
                                                             PlaytestGame& scene);

// The seed of run k: (base seed + k) modulo 2^32 (srs.fr.9.3).
[[nodiscard]] std::uint32_t playtestRunSeed(std::uint32_t baseSeed, std::uint32_t k);
// "run k + 1 of n" (srs.fr.9.3).
[[nodiscard]] std::string playtestRunName(std::uint32_t k, std::uint32_t runs);

// Lets the Playtest Agent play the runs one after the other, headless. A run ends at Max ticks or
// when an Objective is reached: Stop on objective is on and Stop on failure off (srs.fr.9.42).
class PlaytestSession {
public:
    PlaytestSession(PlaytestSessionConfig config, MakePlaytestGame makeGame);

    // Plays the session; called once. A run that ends with Error ends it (srs.fr.9.39).
    // `afterRun` hears of each run that started.
    [[nodiscard]] PlaytestSessionReport
    run(const std::function<void(const PlaytestRun&)>& afterRun = {});

    // Ends the running run after its tick and starts no further one. From any thread.
    void requestStop();

private:
    PlaytestSessionConfig config_;
    MakePlaytestGame makeGame_;
    std::atomic<bool> stopRequested_ = false;
    std::mutex runMutex_;
    headless::HeadlessRun* running_ = nullptr; // guarded by runMutex_
};

} // namespace engine::playtest
