// Physics properties changed during a run (US-3.16; srs.fr.3.57).
#include <optional>

#include <gtest/gtest.h>

#include "engine/ecs/core_components.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/world.hpp"
#include "physics_game.hpp"

namespace {

using engine::BoxColliderComponent;
using engine::Entity;
using engine::PositionComponent;
using engine::RigidBodyComponent;
using engine::RigidBodyType;
using engine::VelocityComponent;
using engine::physics_sync::testing::Game;

float massOf(const Game& game, Entity e) {
    return game.physics.bodyMassKilograms(*game.sync.bodyOf(game.world.idOf(e)));
}

float inertiaOf(const Game& game, Entity e) {
    return game.physics.bodyInertiaKilogramMetersSquared(*game.sync.bodyOf(game.world.idOf(e)));
}

RigidBodyComponent& rigidBody(Game& game, Entity e) {
    return game.world.get<RigidBodyComponent>(e);
}

// A wide floor at y = 0 and a crate that lies on it.
struct OnFloor {
    Game game;
    Entity floor = game.body({0, 0}, std::nullopt);
    Entity crate = game.body({0, 1}, RigidBodyType::Dynamic);
    OnFloor() { game.world.get<BoxColliderComponent>(floor).widthMeters = 200.0f; }
};

} // namespace

TEST(RuntimeProperties, Mass_IsKeptThroughEveryLaterChange) {
    Game game;
    const Entity e = game.body({0, 0}, RigidBodyType::Dynamic);
    game.tick();
    const float inertia = inertiaOf(game, e);

    rigidBody(game, e).massKilograms = 4.0f;
    game.tick();
    EXPECT_FLOAT_EQ(massOf(game, e), 4.0f);
    EXPECT_NEAR(inertiaOf(game, e), 4.0f * inertia, 1e-5f);

    game.world.get<BoxColliderComponent>(e).widthMeters = 3.0f;
    game.tick();
    EXPECT_FLOAT_EQ(massOf(game, e), 4.0f);
    game.world.get<PositionComponent>(e).scaleY = 2.0f;
    game.tick();
    EXPECT_FLOAT_EQ(massOf(game, e), 4.0f);
    rigidBody(game, e).bodyType = RigidBodyType::Kinematic;
    game.tick();
    rigidBody(game, e).bodyType = RigidBodyType::Dynamic;
    game.tick();
    EXPECT_FLOAT_EQ(massOf(game, e), 4.0f);
    game.world.setEnabled(e, false);
    game.tick();
    game.world.setEnabled(e, true);
    game.tick();
    EXPECT_FLOAT_EQ(massOf(game, e), 4.0f);
}

TEST(RuntimeProperties, RigidBodyAddedLater_BringsItsProperties) {
    Game game;
    const Entity e = game.body({0, 0}, std::nullopt);
    game.tick();
    game.world.add(e, RigidBodyComponent{RigidBodyType::Dynamic, 7.0f, 0.0f, 0.0f, false});
    game.tick(30);
    EXPECT_FLOAT_EQ(massOf(game, e), 7.0f);
    EXPECT_FLOAT_EQ(game.position(e).yMeters, 0.0f); // gravity scale 0
}

TEST(RuntimeProperties, GravityScale_WakesASleepingBody) {
    OnFloor scene;
    scene.game.tick(300); // long asleep
    rigidBody(scene.game, scene.crate).gravityScale = -1.0f;
    scene.game.tick(30);
    EXPECT_GT(scene.game.position(scene.crate).yMeters, 1.5f);
}

TEST(RuntimeProperties, LinearDamping_SlowsAMovingBody) {
    Game game{0.0f};
    const Entity e = game.body({0, 0}, RigidBodyType::Dynamic);
    game.world.get<VelocityComponent>(e).xMetersPerSecond = 6.0f;
    game.tick(10);
    ASSERT_FLOAT_EQ(game.velocity(e).xMetersPerSecond, 6.0f);
    rigidBody(game, e).linearDamping = 5.0f;
    game.tick(60);
    EXPECT_LT(game.velocity(e).xMetersPerSecond, 0.2f);
}

TEST(RuntimeProperties, FixedRotation_StopsTheTurning) {
    OnFloor scene;
    scene.game.world.get<PositionComponent>(scene.crate) = PositionComponent{0, 3, 0.5f, 1, 1};
    scene.game.tick(2);
    rigidBody(scene.game, scene.crate).fixedRotation = true;
    scene.game.tick(120);
    EXPECT_NEAR(scene.game.position(scene.crate).rotationRadians, 0.5f, 1e-3f);
}

TEST(RuntimeProperties, Friction_ChangesForAContactThatIsAlreadyThere) {
    OnFloor scene;
    scene.game.world.get<BoxColliderComponent>(scene.floor).friction = 0.0f;
    scene.game.world.get<VelocityComponent>(scene.crate).xMetersPerSecond = 5.0f;
    scene.game.tick(60);
    ASSERT_NEAR(scene.game.velocity(scene.crate).xMetersPerSecond, 5.0f, 0.05f);

    scene.game.world.get<BoxColliderComponent>(scene.floor).friction = 1.0f;
    scene.game.world.get<BoxColliderComponent>(scene.crate).friction = 1.0f;
    scene.game.tick(60);
    EXPECT_NEAR(scene.game.velocity(scene.crate).xMetersPerSecond, 0.0f, 0.05f);
}

TEST(RuntimeProperties, DisabledBody_TakesThemToo) {
    Game game;
    const Entity e = game.body({0, 0}, RigidBodyType::Dynamic);
    game.tick();
    game.world.setEnabled(e, false);
    game.tick();
    rigidBody(game, e).gravityScale = 0.0f;
    rigidBody(game, e).massKilograms = 3.0f;
    game.world.get<VelocityComponent>(e) = {};
    game.tick();
    game.world.setEnabled(e, true);
    const float y = game.position(e).yMeters;
    game.tick(60);
    EXPECT_FLOAT_EQ(massOf(game, e), 3.0f);
    EXPECT_NEAR(game.position(e).yMeters, y - 9.81f / 60.0f, 0.02f); // only its old speed
}

TEST(RuntimeProperties, ImpossibleValues_AreReportedAndReplaced) {
    engine::physics_sync::testing::LogCollector log;
    engine::physics_box2d::Box2DPhysicsAdapter physics{{}, &log};
    const auto body = physics.createBody(engine::EntityId{1}, {});
    engine::physics::BodyDesc desc;
    desc.linearDamping = -1.0f;
    physics.setBodyProperties(body, desc);
    const auto shape = physics.addShape(body, {});
    physics.setShapeMaterial(shape, -0.5f, 0.2f);
    EXPECT_EQ(log.entries.size(), 2u);
}
