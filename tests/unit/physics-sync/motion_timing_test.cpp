// When motion written by gameplay reaches the physics step (US-3.5; srs.fr.3.27, 3.28).
#include <memory>
#include <ostream>
#include <string>

#include <gtest/gtest.h>

#include "engine/core/tick_phase.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "physics_game.hpp"

namespace {

using engine::CollisionEvent;
using engine::Entity;
using engine::PositionComponent;
using engine::RigidBodyType;
using engine::SystemContext;
using engine::TickPhase;
using engine::Vec2;
using engine::VelocityComponent;
using engine::physics_sync::testing::Game;

// Moves one body in one tick, from its update or from an event handler dispatched at the end of
// its phase: a Position and a Velocity write, and an impulse on a second body.
struct Motion {
    Entity written{};
    Entity pushed{};
    engine::Tick atTick = 0;
    bool fromHandler = false;
};

class MotionWriter final : public engine::ISystem {
public:
    MotionWriter(Game& game, const Motion& motion, TickPhase phase)
        : game_(game)
        , motion_(motion)
        , phase_(phase) {}
    void describe(engine::SystemDescription& d) const override {
        d.name("MotionWriter")
            .purpose("Moves bodies in one phase of one tick.")
            .phase(phase_)
            .writes<PositionComponent, VelocityComponent>()
            .publishes<CollisionEvent>()
            .subscribes<CollisionEvent>();
    }
    void setup(SystemContext& ctx) override {
        ctx.subscribe<CollisionEvent>(&MotionWriter::onEvent);
    }
    void update(SystemContext& ctx) override {
        if (ctx.tick() != motion_.atTick) {
            return;
        }
        if (motion_.fromHandler) {
            ctx.publish(CollisionEvent{}); // any event: its handler runs at the end of this phase
        } else {
            move(ctx);
        }
    }
    void onEvent(const engine::EventInfo&, const CollisionEvent&, SystemContext& ctx) { move(ctx); }

private:
    void move(SystemContext& ctx) {
        ctx.get<PositionComponent>(motion_.written).yMeters = 20.0f;
        ctx.get<VelocityComponent>(motion_.written).xMetersPerSecond = 6.0f;
        game_.commands.applyImpulse(ctx.idOf(motion_.pushed), Vec2{6.0f, 0.0f});
    }

    Game& game_;
    const Motion& motion_;
    TickPhase phase_;
};

struct Case {
    std::string name;
    TickPhase phase;
    bool fromHandler;
    bool sameTick;
};

void PrintTo(const Case& c, std::ostream* out) {
    *out << c.name;
}

class MotionTiming : public ::testing::TestWithParam<Case> {};

} // namespace

TEST_P(MotionTiming, WriteAndCommand_TakeEffectInTheStepTheirPhaseGives) {
    Game game{0.0f};
    Motion motion;
    motion.written = game.body({0, 0}, RigidBodyType::Dynamic);
    motion.pushed = game.body({0, 5}, RigidBodyType::Dynamic);
    motion.atTick = 3;
    motion.fromHandler = GetParam().fromHandler;
    game.world.systems().add(
        [&] { return std::make_unique<MotionWriter>(game, motion, GetParam().phase); });
    game.tick(3);
    ASSERT_EQ(game.bodyState(motion.pushed).positionMeters.x, 0.0f);

    game.tick(); // the tick of the writes
    const float oneStep = 6.0f / 60.0f;
    const float moved = GetParam().sameTick ? oneStep : 0.0f;
    EXPECT_NEAR(game.bodyState(motion.written).positionMeters.x, moved, 1e-4f);
    EXPECT_NEAR(game.bodyState(motion.written).positionMeters.y, GetParam().sameTick ? 20.0f : 0.0f,
                1e-4f);
    EXPECT_NEAR(game.bodyState(motion.pushed).positionMeters.x, moved, 1e-4f);
    EXPECT_EQ(game.world.hasPendingWrite<PositionComponent>(motion.written), !GetParam().sameTick);
    EXPECT_NEAR(game.position(motion.written).yMeters, 20.0f, 1e-4f); // reads the written value

    game.tick();
    EXPECT_NEAR(game.bodyState(motion.written).positionMeters.x, moved + oneStep, 1e-4f);
    EXPECT_NEAR(game.bodyState(motion.written).positionMeters.y, 20.0f, 1e-4f);
    EXPECT_NEAR(game.bodyState(motion.pushed).positionMeters.x, moved + oneStep, 1e-4f);
}

INSTANTIATE_TEST_SUITE_P(
    Phases, MotionTiming,
    ::testing::Values(Case{"InputSystem", TickPhase::InputApplication, false, true},
                      Case{"InputHandler", TickPhase::InputApplication, true, true},
                      Case{"GameplayInputSystem", TickPhase::GameplayInput, false, true},
                      Case{"GameplayInputHandler", TickPhase::GameplayInput, true, true},
                      Case{"SyncOutHandler", TickPhase::PhysicsSyncOut, true, false},
                      Case{"GameplayRulesSystem", TickPhase::GameplayRules, false, false},
                      Case{"GameplayRulesHandler", TickPhase::GameplayRules, true, false},
                      Case{"TelemetrySystem", TickPhase::TelemetryRecording, false, false},
                      Case{"TelemetryHandler", TickPhase::TelemetryRecording, true, false}),
    [](const ::testing::TestParamInfo<Case>& test) { return test.param.name; });

TEST(KinematicVelocity, WrittenOnce_StaysUntilWrittenAgain) {
    Game game;
    const Entity platform = game.body({0, 0}, RigidBodyType::Kinematic);
    game.tick();
    const auto write = [&](float x) {
        game.world.get<VelocityComponent>(platform).xMetersPerSecond = x;
        game.world.markWritten<VelocityComponent>(platform);
    };
    write(3.0f);
    game.tick(120);
    EXPECT_NEAR(game.position(platform).xMeters, 6.0f, 1e-2f);
    EXPECT_EQ(game.velocity(platform).xMetersPerSecond, 3.0f);

    write(-3.0f);
    game.tick(60);
    EXPECT_NEAR(game.position(platform).xMeters, 3.0f, 1e-2f);
}
