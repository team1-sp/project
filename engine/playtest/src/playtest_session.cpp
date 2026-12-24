#include "engine/playtest/playtest_session.hpp"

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

std::vector<PlaytestRun>
runPlaytestSession(const PlaytestSessionConfig& config, const MakePlaytestGame& makeGame,
                   const std::function<void(const PlaytestRun&)>& afterRun) {
    std::vector<PlaytestRun> runs;
    for (std::uint32_t k = 0; k < config.runs; ++k) {
        PlaytestRun run;
        run.index = k;
        run.seed = playtestRunSeed(config.baseSeed, k);
        const std::unique_ptr<PlaytestGame> game = makeGame(run.seed);
        game->world().systems().add<AgentObservationSystem>();

        PlaytestAgent agent(config.strategy, run.seed);
        bridge::InProcessAgentBridge bridge(
            [&agent](const bridge::Observation& observation) { return agent.decide(observation); });
        BridgedAgentConfig agentConfig;
        agentConfig.gameInstanceId = k;
        agentConfig.inputMap = config.inputMap;
        agentConfig.mapBounds = game->mapBounds();
        BridgedAgent player(game->world(), bridge, agentConfig);

        Application app(game->simulation());
        ApplicationConfig appConfig;
        appConfig.headless = true;
        appConfig.maxTicks = config.maxTicks;
        appConfig.inputSource = &player.inputSource();
        appConfig.logSink = config.logSink;
        if (app.init(appConfig)) {
            (void)app.run(); // the outcome tells the same
        }
        run.outcome = app.outcome();
        run.ticksExecuted = app.ticksExecuted();
        run.reachedObjectives = agent.reachedObjectives();
        runs.push_back(run);
        if (afterRun) {
            afterRun(run);
        }
        if (run.outcome != RunOutcome::MaxTicks) {
            break;
        }
    }
    return runs;
}

} // namespace engine::playtest
