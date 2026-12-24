// The physics of a game run (US-3.21; srs.fr.3.64 to 3.68): a built game and the Editor's Play
// mode create the physics world at start, step it every tick and destroy it at the end.
#include <memory>
#include <optional>

#include <gtest/gtest.h>

#include "engine/core/input_actions.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics/physics_adapter.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "engine/physics_sync/physics_runtime.hpp"

namespace {

using engine::BoxColliderComponent;
using engine::Entity;
using engine::PositionComponent;
using engine::RigidBodyComponent;
using engine::RigidBodyType;
using engine::TickPhase;
using engine::Vec2;
using engine::VelocityComponent;

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = [] {
        engine::TypeRegistry r;
        engine::registerCoreComponents(r);
        engine::registerPhysicsComponents(r);
        engine::registerRenderComponents(r);
        r.finalize();
        return r;
    }();
    return registry;
}

// A World run the way the Aegis player runs a built game: connected once, started at start.
struct GameRun {
    GameRun() { physics.connect(world, simulation); }

    void tick(int count = 1) {
        const engine::InputActionState input;
        for (int i = 0; i < count; ++i) {
            for (const TickPhase phase : engine::tickPhases) {
                simulation.runPhase(phase, engine::TickContext{tickNumber, input});
            }
            ++tickNumber;
        }
    }

    // A 1 m box at `at`; dynamic without gravity when `type` is Dynamic, static without a type.
    Entity box(Vec2 at, std::optional<RigidBodyType> type, Vec2 velocity = {}) {
        const Entity e = world.createEntity();
        world.add(e, PositionComponent{at.x, at.y, 0.0f, 1.0f, 1.0f});
        world.add(e, VelocityComponent{velocity.x, velocity.y});
        world.add(e, BoxColliderComponent{});
        if (type) {
            world.add(e, RigidBodyComponent{*type, 1.0f, 0.0f, 0.0f, true});
        }
        return e;
    }

    const PositionComponent& position(Entity e) const { return world.get<PositionComponent>(e); }

    int worldsMade = 0;
    engine::physics_sync::PhysicsRuntime physics{
        [this]() -> std::unique_ptr<engine::physics::IPhysicsAdapter> {
            ++worldsMade;
            return std::make_unique<engine::physics_box2d::Box2DPhysicsAdapter>();
        }};
    engine::World world{types()};
    engine::EcsSimulation simulation{world};
    engine::Tick tickNumber = 0;
};

TEST(PhysicsRuntime, OutsideARun_TicksRunNoPhysics) {
    GameRun run;
    const Entity mover = run.box({0.0f, 0.0f}, RigidBodyType::Dynamic, {6.0f, 0.0f});

    run.tick(10);

    EXPECT_FALSE(run.physics.isRunning());
    EXPECT_EQ(run.physics.adapter(), nullptr);
    EXPECT_EQ(run.worldsMade, 0);
    EXPECT_FALSE(run.physics.sync().bodyOf(run.world.idOf(mover)));
    EXPECT_EQ(run.position(mover).xMeters, 0.0f);
}

TEST(PhysicsRuntime, Start_CreatesTheWorldAndTheFirstTickCreatesEveryBody) {
    GameRun run;
    const Entity mover = run.box({0.0f, 0.0f}, RigidBodyType::Dynamic, {6.0f, 0.0f});
    const Entity wall = run.box({5.0f, 0.0f}, std::nullopt);

    run.physics.start();
    ASSERT_TRUE(run.physics.isRunning());
    EXPECT_EQ(run.worldsMade, 1);
    run.tick();

    // srs.fr.3.64: bodies for every entity with a collider; srs.fr.3.65: one 1/60 s step.
    EXPECT_TRUE(run.physics.sync().bodyOf(run.world.idOf(mover)));
    EXPECT_TRUE(run.physics.sync().bodyOf(run.world.idOf(wall)));
    EXPECT_NEAR(run.position(mover).xMeters, 6.0f / 60.0f, 1e-4f);
}

TEST(PhysicsRuntime, DefaultSettings_HaveGravity) {
    GameRun run;
    const Entity e = run.world.createEntity();
    run.world.add(e, PositionComponent{0.0f, 0.0f, 0.0f, 1.0f, 1.0f});
    run.world.add(e, VelocityComponent{});
    run.world.add(e, BoxColliderComponent{});
    run.world.add(e, RigidBodyComponent{}); // dynamic, gravity scale 1

    run.physics.start();
    run.tick(30);

    // srs.fr.27.43: the default gravity of (0, -10) m/s².
    EXPECT_LT(run.position(e).yMeters, -1.0f);
}

TEST(PhysicsRuntime, DynamicBody_StopsAtAStaticCollider) {
    GameRun run;
    const Entity player = run.box({0.0f, 0.0f}, RigidBodyType::Dynamic, {5.0f, 0.0f});
    run.box({3.0f, 0.0f}, std::nullopt); // its left side is at 2.5 m

    run.physics.start();
    run.tick(120); // 2 s, long enough to travel 10 m

    // srs.fr.3.68: the player's right side rests at the wall's left side.
    EXPECT_NEAR(run.position(player).xMeters, 2.0f, 0.02f);
    EXPECT_LE(run.position(player).xMeters, 2.0f + 0.01f);
}

TEST(PhysicsRuntime, Stop_DestroysTheWorldAndStartBuildsItAgain) {
    GameRun run;
    const Entity mover = run.box({0.0f, 0.0f}, RigidBodyType::Dynamic, {6.0f, 0.0f});
    run.physics.start();
    run.tick(5);

    run.physics.stop();

    EXPECT_FALSE(run.physics.isRunning());
    EXPECT_FALSE(run.physics.sync().bodyOf(run.world.idOf(mover)));
    const float stoppedAt = run.position(mover).xMeters;
    run.tick(5);
    EXPECT_EQ(run.position(mover).xMeters, stoppedAt); // no step without a physics world

    run.world.get<PositionComponent>(mover).xMeters = 0.0f;
    run.physics.start();
    EXPECT_EQ(run.worldsMade, 2);
    run.tick();
    EXPECT_TRUE(run.physics.sync().bodyOf(run.world.idOf(mover)));
    EXPECT_NEAR(run.position(mover).xMeters, 6.0f / 60.0f, 1e-4f);
}

TEST(PhysicsRuntime, EntityDestroyedOutsideARun_LeavesNothingForTheNextRun) {
    GameRun run;
    const Entity gone = run.box({0.0f, 0.0f}, std::nullopt);
    run.world.destroyEntity(gone);
    const Entity mover = run.box({0.0f, 0.0f}, RigidBodyType::Dynamic, {6.0f, 0.0f});

    run.physics.start();
    run.tick();

    EXPECT_TRUE(run.physics.sync().bodyOf(run.world.idOf(mover)));
}

TEST(PhysicsRuntime, AddSystems_AfterAWorldReset_RunsPhysicsAgain) {
    GameRun run;
    run.world.reset(types()); // a reload of the project's scripts removes every system
    run.physics.addSystems(run.world.systems());
    const Entity mover = run.box({0.0f, 0.0f}, RigidBodyType::Dynamic, {6.0f, 0.0f});

    run.physics.start();
    run.tick();

    EXPECT_NEAR(run.position(mover).xMeters, 6.0f / 60.0f, 1e-4f);
}

} // namespace
