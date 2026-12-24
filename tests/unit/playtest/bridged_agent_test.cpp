// The Playtest Agent's exchange with the run (US-9.18, US-9.19; srs.fr.5.3, 9.41, 9.51, 9.52).
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "../ecs/ecs_test_helpers.hpp"
#include "engine/bridge/in_process_agent_bridge.hpp"
#include "engine/core/application.hpp"
#include "engine/core/run_error.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/game/standard_types.hpp"
#include "engine/playtest/bridged_agent.hpp"

namespace {

using engine::InputAction;
using engine::InputTransition;
using engine::SystemContext;
using engine::SystemDescription;
using engine::Tick;
using engine::TickPhase;
using engine::bridge::ActionTransition;
using engine::bridge::ExchangeCancellation;
using engine::bridge::ExchangeResult;
using engine::bridge::InProcessAgentBridge;
using engine::bridge::Observation;
using engine::playtest::BridgedAgent;

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = engine::makeStandardTypes();
    return registry;
}

// Answers each exchange with a given result, and remembers the timeout.
class FixedBridge final : public engine::bridge::AgentBridge {
public:
    explicit FixedBridge(ExchangeResult result)
        : result_(std::move(result)) {}
    [[nodiscard]] ExchangeResult exchange(const Observation& /*observation*/,
                                          std::chrono::milliseconds timeout,
                                          ExchangeCancellation& cancellation) override {
        lastTimeout = timeout;
        if (onExchange) {
            onExchange(cancellation);
        }
        return result_;
    }
    [[nodiscard]] engine::bridge::HealthCheckResult
    checkHealth(std::chrono::milliseconds /*timeout*/) override {
        return {};
    }
    [[nodiscard]] engine::bridge::ModelListResult
    listModels(std::chrono::milliseconds /*timeout*/) override {
        return {};
    }
    [[nodiscard]] std::unique_ptr<engine::bridge::AssistantResponseStream>
    startAssistantResponse(const engine::bridge::AssistantRequest& /*request*/,
                           std::chrono::milliseconds /*timeout*/) override {
        return {};
    }

    std::chrono::milliseconds lastTimeout{};
    // Called during each exchange, for tests that stop the run while one is pending.
    std::function<void(ExchangeCancellation&)> onExchange;

private:
    ExchangeResult result_;
};

struct BridgedAgentTest : testing::Test {
    engine::World world{types()};
    engine::EcsSimulation simulation{world};
    std::vector<Observation> observations;

    void SetUp() override { world.beginRun(); }

    InProcessAgentBridge watching(std::vector<ActionTransition> answer = {}) {
        return InProcessAgentBridge([this, answer](const Observation& observation) {
            observations.push_back(observation);
            return answer;
        });
    }

    int run(BridgedAgent& agent, Tick ticks) {
        engine::Application app(simulation);
        running = &app;
        engine::ApplicationConfig config;
        config.headless = true;
        config.maxTicks = ticks;
        config.inputSource = &agent.inputSource();
        config.logSink = &log;
        EXPECT_TRUE(app.init(config));
        const int exitCode = app.run();
        ticksExecuted = app.ticksExecuted();
        outcome = app.outcome();
        running = nullptr;
        return exitCode;
    }

    ecs_test::RecordingLogSink log;
    engine::Application* running = nullptr;
    Tick ticksExecuted = 0;
    engine::RunOutcome outcome = engine::RunOutcome::NotRun;
};

std::vector<InputTransition> take(BridgedAgent& agent, Tick tick) {
    std::vector<InputTransition> transitions;
    agent.inputSource().takeTransitions(tick, transitions);
    return transitions;
}

} // namespace

TEST_F(BridgedAgentTest, Answer_BecomesTheTicksTransitionsInOrder) {
    InProcessAgentBridge bridge =
        watching({{"MoveRight", true}, {"Interact", true}, {"Interact", false}});
    BridgedAgent agent(world, bridge, {.gameInstanceId = 42});

    EXPECT_EQ(take(agent, 0), (std::vector<InputTransition>{{InputAction::MoveRight, true},
                                                            {InputAction::Interact, true},
                                                            {InputAction::Interact, false}}));
    ASSERT_EQ(observations.size(), 1U);
    EXPECT_EQ(observations[0].gameInstanceId, 42U);
    EXPECT_EQ(
        observations[0].inputActions,
        (std::vector<std::string>{"MoveUp", "MoveDown", "MoveLeft", "MoveRight", "Interact"}));
}

// srs.fr.9.41, 9.51: one exchange a tick, with the state the last tick left; before tick 0, the
// state the run starts with. Handlers' writes and command playback of the last phase are in it.
TEST_F(BridgedAgentTest, Observation_IsTheStateAfterTheLastCompletedTick) {
    world.add(world.createEntity(ecs_test::editorId(1)), engine::PositionComponent{});
    world.systems().add(ecs_test::testSystem(
        [](SystemDescription& d) {
            ecs_test::named("Last", TickPhase::TelemetryRecording)(d);
            d.writes<engine::PositionComponent>().createsEntities();
        },
        [](SystemContext& ctx) {
            ctx.get<engine::PositionComponent>(*ctx.find(ecs_test::editorId(1))).xMeters += 1.0F;
            if (ctx.tick() == 0) {
                ctx.commands().createEntity();
            }
        }));
    InProcessAgentBridge bridge = watching();
    BridgedAgent agent(world, bridge);

    EXPECT_EQ(run(agent, 3), 0);

    ASSERT_EQ(observations.size(), 3U);
    for (std::size_t tick = 0; tick < observations.size(); ++tick) {
        EXPECT_EQ(observations[tick].sequence, tick);
        EXPECT_EQ(observations[tick].entities.at(0).positionMeters,
                  (engine::Vec2{static_cast<float>(tick), 0.0F}));
        EXPECT_EQ(observations[tick].entities.size(), tick == 0 ? 1U : 2U);
    }
}

TEST_F(BridgedAgentTest, Events_AreThoseOfTheLastTickOnly) {
    world.systems().add(ecs_test::testSystem(
        [](SystemDescription& d) {
            ecs_test::named("Bump", TickPhase::GameplayRules)(d);
            d.publishes<engine::CollisionEvent>();
        },
        [](SystemContext& ctx) {
            if (ctx.tick() == 1) {
                ctx.publish(engine::CollisionEvent{ecs_test::editorId(3), ecs_test::editorId(8),
                                                   engine::CollisionPhase::End, true, 5});
            }
        }));
    InProcessAgentBridge bridge = watching();
    BridgedAgent agent(world, bridge);

    EXPECT_EQ(run(agent, 4), 0);

    ASSERT_EQ(observations.size(), 4U);
    EXPECT_TRUE(observations[0].events.empty());
    EXPECT_TRUE(observations[1].events.empty());
    EXPECT_TRUE(observations[3].events.empty());
    ASSERT_EQ(observations[2].events.size(), 1U);
    const engine::bridge::ObservedEvent& event = observations[2].events[0];
    EXPECT_EQ(event.type, "Collision");
    EXPECT_EQ(event.sequence, 1U);
    ASSERT_EQ(event.fields.size(), 5U);
    EXPECT_EQ(event.fields[0].value, engine::bridge::ObservedValue{std::uint64_t{3}});
    EXPECT_EQ(event.fields[2].value, engine::bridge::ObservedValue{std::string("End")});
    EXPECT_EQ(event.fields[3].value, engine::bridge::ObservedValue{true});
}

// srs.fr.9.19: read once when the run starts, and the same in every observation.
TEST_F(BridgedAgentTest, MapBounds_AreInEveryObservation) {
    const std::vector<engine::bridge::ObservedBounds> bounds{{{0.0F, 0.0F}, {4.0F, 3.0F}}};
    InProcessAgentBridge bridge = watching();
    BridgedAgent agent(world, bridge, {.mapBounds = bounds});

    EXPECT_EQ(run(agent, 2), 0);

    ASSERT_EQ(observations.size(), 2U);
    EXPECT_EQ(observations[0].mapBounds, bounds);
    EXPECT_EQ(observations[1].mapBounds, bounds);
}

TEST_F(BridgedAgentTest, Exchange_UsesTheContractsDeadline) {
    FixedBridge bridge({{0, 0, {}}, {}});
    BridgedAgent agent(world, bridge);
    EXPECT_TRUE(take(agent, 0).empty());
    EXPECT_EQ(bridge.lastTimeout, std::chrono::seconds{2});
}

TEST_F(BridgedAgentTest, FailedExchange_EndsTheRunBeforeTheTick) {
    FixedBridge bridge({{}, "connection refused"});
    BridgedAgent agent(world, bridge);

    EXPECT_NE(run(agent, 5), 0);

    EXPECT_EQ(outcome, engine::RunOutcome::Error);
    EXPECT_EQ(ticksExecuted, 0U);
    ASSERT_FALSE(log.entries.empty());
    EXPECT_NE(log.entries.back().message.find("connection refused"), std::string::npos);
}

TEST_F(BridgedAgentTest, AnswerToAnotherObservation_IsRefused) {
    FixedBridge otherTick({{0, 9, {}}, {}});
    BridgedAgent late(world, otherTick);
    EXPECT_THROW((void)take(late, 0), engine::RunError);
    FixedBridge otherGame({{8, 0, {}}, {}});
    BridgedAgent mixedUp(world, otherGame);
    EXPECT_THROW((void)take(mixedUp, 0), engine::RunError);
}

TEST_F(BridgedAgentTest, ActionTheInputMapLacks_IsRefused_AndNothingIsApplied) {
    engine::InputMap map = engine::InputMap::defaults();
    map.removeAction(InputAction::Interact);
    for (const char* name : {"Interact", "Jump", ""}) {
        InProcessAgentBridge bridge = watching({{"MoveUp", true}, {name, true}});
        BridgedAgent agent(world, bridge, {.inputMap = map});
        std::vector<InputTransition> transitions;
        EXPECT_THROW(agent.inputSource().takeTransitions(0, transitions), engine::RunError) << name;
        EXPECT_TRUE(transitions.empty());
    }
    EXPECT_EQ(observations.at(0).inputActions.size(), 4U);
}

// srs.fr.9.52: Stop while an exchange is pending cancels it and ends the run as a Stop between
// ticks does: the tick that waited does not run, and nothing is logged as an error.
TEST_F(BridgedAgentTest, StopDuringAnExchange_CancelsIt_AndEndsTheRunStopped) {
    FixedBridge bridge({{}, "cancelled", true});
    bool cancelled = false;
    bridge.onExchange = [&](ExchangeCancellation& cancellation) {
        EXPECT_FALSE(cancellation.isCancelled());
        EXPECT_TRUE(running->requestStop());
        cancelled = cancellation.isCancelled();
    };
    BridgedAgent agent(world, bridge);

    EXPECT_EQ(run(agent, 5), 0);

    EXPECT_TRUE(cancelled);
    EXPECT_EQ(outcome, engine::RunOutcome::Stopped);
    EXPECT_EQ(ticksExecuted, 0U);
    EXPECT_TRUE(log.entries.empty());
}

// The answer can win the race against the cancellation; the Stop still holds.
TEST_F(BridgedAgentTest, StopDuringAnExchangeThatStillAnswers_DoesNotRunTheTick) {
    FixedBridge bridge({{0, 0, {{"MoveUp", true}}}, {}});
    bridge.onExchange = [&](ExchangeCancellation&) { running->requestStop(); };
    BridgedAgent agent(world, bridge);

    EXPECT_EQ(run(agent, 5), 0);

    EXPECT_EQ(outcome, engine::RunOutcome::Stopped);
    EXPECT_EQ(ticksExecuted, 0U);
}

// srs.fr.7.16: Error comes before Stopped. A call that failed by itself is a failure.
TEST_F(BridgedAgentTest, ExchangeThatFailsWhileStopping_IsStillAnError) {
    FixedBridge bridge({{}, "DEADLINE_EXCEEDED: too late"});
    bridge.onExchange = [&](ExchangeCancellation&) { running->requestStop(); };
    BridgedAgent agent(world, bridge);

    EXPECT_NE(run(agent, 5), 0);

    EXPECT_EQ(outcome, engine::RunOutcome::Error);
}

// srs.fr.9.52: the message names the failure and the tick, and the tick does not run.
TEST_F(BridgedAgentTest, FailureInALaterTick_NamesTheTick_AndKeepsTheTicksBeforeIt) {
    int exchanges = 0;
    InProcessAgentBridge bridge([&](const Observation&) {
        std::vector<ActionTransition> transitions;
        if (++exchanges == 4) {
            transitions.push_back({"Fly", true});
        }
        return transitions;
    });
    BridgedAgent agent(world, bridge);

    EXPECT_NE(run(agent, 10), 0);

    EXPECT_EQ(outcome, engine::RunOutcome::Error);
    EXPECT_EQ(ticksExecuted, 3U);
    ASSERT_EQ(log.entries.size(), 1U);
    EXPECT_NE(log.entries[0].message.find("tick 3"), std::string::npos);
    EXPECT_NE(log.entries[0].message.find("Fly"), std::string::npos);
    EXPECT_EQ(log.entries[0].tick, std::optional<Tick>{3});
}
