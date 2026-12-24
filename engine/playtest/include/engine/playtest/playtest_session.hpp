#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/bridge/playtest_exchange.hpp"
#include "engine/core/application.hpp"
#include "engine/core/input_map.hpp"
#include "engine/core/run_options.hpp"
#include "engine/core/tick.hpp"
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
    [[nodiscard]] virtual std::vector<bridge::ObservedBounds> mapBounds() const { return {}; }
};

// Makes the game of a run in its start state, always from the same content, after
// World::beginRun(seed). It must give a new one for every run (srs.fr.9.42).
using MakePlaytestGame = std::function<std::unique_ptr<PlaytestGame>(std::uint32_t seed)>;

struct PlaytestSessionConfig {
    AgentStrategy strategy = AgentStrategy::RandomExploration;
    std::uint32_t baseSeed = 0;
    std::uint32_t runs = 1;
    Tick maxTicks = defaultHeadlessMaxTicks;
    InputMap inputMap = InputMap::defaults();
    ILogSink* logSink = nullptr; // not owned; gets the runs' errors
};

struct PlaytestRun {
    std::uint32_t index = 0; // k, from 0
    std::uint32_t seed = 0;
    RunOutcome outcome = RunOutcome::NotRun;
    Tick ticksExecuted = 0;
    std::vector<EntityId> reachedObjectives;

    friend bool operator==(const PlaytestRun&, const PlaytestRun&) = default;
};

// The seed of run k: (base seed + k) modulo 2^32 (srs.fr.9.3).
[[nodiscard]] std::uint32_t playtestRunSeed(std::uint32_t baseSeed, std::uint32_t k);
// "run k + 1 of n" (srs.fr.9.3).
[[nodiscard]] std::string playtestRunName(std::uint32_t k, std::uint32_t runs);

// Lets the Playtest Agent play the runs one after the other, headless, and returns those that
// started. A run that ends with Error ends the session (srs.fr.9.39). `afterRun` hears of each.
std::vector<PlaytestRun>
runPlaytestSession(const PlaytestSessionConfig& config, const MakePlaytestGame& makeGame,
                   const std::function<void(const PlaytestRun&)>& afterRun = {});

} // namespace engine::playtest
