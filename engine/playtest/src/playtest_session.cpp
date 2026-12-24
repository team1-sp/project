#include "engine/playtest/playtest_session.hpp"

#include <utility>

#include "engine/bridge/in_process_agent_bridge.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"
#include "engine/playtest/agent_observation.hpp"
#include "engine/playtest/bridged_agent.hpp"

namespace engine::playtest {

std::uint32_t playtestRunSeed(std::uint32_t baseSeed, std::uint32_t k) {
    return baseSeed + k; // unsigned, so it wraps around
}

std::string playtestRunName(std::uint32_t k, std::uint32_t runs) {
    return "run " + std::to_string(std::uint64_t{k} + 1) + " of " + std::to_string(runs);
}

const char* sessionOutcomeName(SessionOutcome outcome) {
    switch (outcome) {
    case SessionOutcome::Completed:
        return "Completed";
    case SessionOutcome::Stopped:
        return "Stopped";
    case SessionOutcome::Error:
        return "Error";
    }
    return "Unknown";
}

std::optional<std::string> sessionIncompleteText(const PlaytestSessionReport& report) {
    if (report.outcome == SessionOutcome::Completed) {
        return std::nullopt;
    }
    return "Session incomplete: " + std::to_string(report.runsCompleted) + " of " +
           std::to_string(report.runsRequested) + " runs completed";
}

std::optional<std::string> sessionStartProblem(const PlaytestSessionConfig& config,
                                               PlaytestGame& scene) {
    return agentStartProblem(config.strategy, observeState(scene.world(), config.inputMap,
                                                           scene.mapBounds().rectangles));
}

PlaytestSession::PlaytestSession(PlaytestSessionConfig config, MakePlaytestGame makeGame)
    : config_(std::move(config))
    , makeGame_(std::move(makeGame)) {
}

void PlaytestSession::requestStop() {
    stopRequested_ = true;
    const std::scoped_lock lock(runMutex_);
    if (running_ != nullptr) {
        running_->requestStop();
    }
}

PlaytestSessionReport
PlaytestSession::run(const std::function<void(const PlaytestRun&)>& afterRun) {
    PlaytestSessionReport session;
    session.runsRequested = config_.runs;
    headless::RunLog log(config_.logSink);
    for (std::uint32_t k = 0; k < config_.runs; ++k) {
        if (stopRequested_) {
            session.outcome = SessionOutcome::Stopped;
            break;
        }
        headless::HeadlessRunConfig config;
        config.settings.scene = config_.scene;
        config.settings.input = headless::RunInput::Agent;
        config.settings.agentStrategy = agentStrategyName(config_.strategy);
        config.settings.seed = playtestRunSeed(config_.baseSeed, k);
        config.settings.maxTicks = config_.maxTicks;
        config.settings.stopOnObjective = true;
        config.runsFolder = config_.runsFolder;
        config.log = &log;
        if (config_.onProgress) {
            config.onProgress = [this, k](const headless::RunProgress& progress) {
                config_.onProgress(k, progress);
            };
        }

        const std::unique_ptr<PlaytestGame> game = makeGame_(config.settings.seed);
        game->world().systems().add<AgentObservationSystem>();
        PlaytestAgent agent(config_.strategy, config.settings.seed);
        bridge::InProcessAgentBridge bridge(
            [&agent](const bridge::Observation& observation) { return agent.decide(observation); });
        BridgedAgentConfig agentConfig;
        agentConfig.gameInstanceId = k;
        agentConfig.inputMap = config_.inputMap;
        const RunMapBounds mapBounds = game->mapBounds();
        agentConfig.mapBounds = mapBounds.rectangles;
        BridgedAgent player(game->world(), bridge, agentConfig);
        config.inputSource = &player.inputSource();
        config.bugChecks.emplace();
        config.bugChecks->missingCollider = config_.checkMissingCollider;
        config.bugChecks->outOfBounds = config_.checkOutOfBounds;
        for (const bridge::ObservedBounds& bounds : mapBounds.rectangles) {
            config.bugChecks->mapBounds.push_back({bounds.min, bounds.max});
        }
        config.notes = [&] {
            std::vector<std::string> notes = agent.notes();
            if (config_.checkOutOfBounds && mapBounds.rectangles.empty()) { // srs.fr.9.21
                notes.emplace_back(mapBounds.uselessObstacles
                                       ? "No map bounds: Obstacle entities have no usable colliders"
                                       : "No map bounds");
            }
            if (mapBounds.inferred) { // srs.fr.9.19
                notes.emplace_back("No scene has Map Bounds: the map bounds are inferred from the "
                                   "entities tagged Obstacle.");
            }
            return notes;
        };

        headless::HeadlessRun headlessRun(game->world(), game->simulation());
        const auto setRunning = [this](headless::HeadlessRun* running) {
            const std::scoped_lock lock(runMutex_);
            running_ = running;
        };
        setRunning(&headlessRun);
        headless::HeadlessRunResult result = headlessRun.run(config);
        setRunning(nullptr);

        if (result.problem && !session.problem) {
            session.problem = std::move(result.problem);
        }
        const RunOutcome outcome = result.report.outcome;
        if (outcome != RunOutcome::NotRun) {
            session.runs.push_back({k, std::move(result.report)});
            if (afterRun) {
                afterRun(session.runs.back());
            }
        }
        if (outcome == RunOutcome::MaxTicks || outcome == RunOutcome::ObjectiveReached) {
            ++session.runsCompleted;
            continue;
        }
        session.outcome =
            outcome == RunOutcome::Stopped ? SessionOutcome::Stopped : SessionOutcome::Error;
        break;
    }
    return session;
}

} // namespace engine::playtest
