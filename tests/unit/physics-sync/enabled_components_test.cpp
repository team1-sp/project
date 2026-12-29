// Disabled colliders and RigidBodies in the physics world (US-3.6; srs.fr.3.30 to 3.33).
#include <optional>

#include <gtest/gtest.h>

#include "engine/core/logging.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics/physics_types.hpp"
#include "physics_game.hpp"

namespace {

using engine::BoxColliderComponent;
using engine::CircleColliderComponent;
using engine::Entity;
using engine::PositionComponent;
using engine::RigidBodyComponent;
using engine::RigidBodyType;
using engine::Vec2;
using engine::VelocityComponent;
using engine::physics_sync::testing::Game;

bool isHit(const Game& game, Vec2 from) {
    return game.physics.raycast(from, {0, -1}, 5.0f).has_value();
}

float massOf(const Game& game, Entity e) {
    return game.physics.bodyMassKilograms(*game.sync.bodyOf(game.world.idOf(e)));
}

} // namespace

TEST(EnabledComponents, DisabledCollider_LosesOnlyItsOwnShape) {
    Game game;
    const Entity e = game.body({0, 0}, RigidBodyType::Kinematic);
    CircleColliderComponent circle;
    circle.offsetXMeters = 3.0f;
    game.world.add(e, circle);
    game.tick();
    ASSERT_TRUE(isHit(game, {0, 4}));
    ASSERT_TRUE(isHit(game, {3, 4}));

    game.world.setComponentEnabled<BoxColliderComponent>(e, false);
    game.tick();
    EXPECT_FALSE(isHit(game, {0, 4}));
    EXPECT_TRUE(isHit(game, {3, 4}));

    // A change made while it is disabled shows when it is enabled again (srs.fr.3.57).
    game.world.get<BoxColliderComponent>(e).offsetXMeters = -3.0f;
    game.world.setComponentEnabled<BoxColliderComponent>(e, true);
    game.tick();
    EXPECT_FALSE(isHit(game, {0, 4}));
    EXPECT_TRUE(isHit(game, {-3, 4}));
}

TEST(EnabledComponents, EveryColliderDisabled_StopsTheBodyUntilOneIsEnabled) {
    Game game{0.0f};
    const Entity e = game.body({0, 0}, RigidBodyType::Dynamic);
    game.world.get<BoxColliderComponent>(e).offsetXMeters = 1.0f; // the mass is off-centre
    game.world.get<VelocityComponent>(e).xMetersPerSecond = 6.0f;
    game.tick(10);
    const float x = game.position(e).xMeters;
    ASSERT_NEAR(x, 1.0f, 1e-3f);
    const auto body = game.sync.bodyOf(game.world.idOf(e));

    game.world.setComponentEnabled<BoxColliderComponent>(e, false);
    game.tick(10);
    EXPECT_FLOAT_EQ(game.position(e).xMeters, x);
    EXPECT_EQ(game.sync.bodyOf(game.world.idOf(e)), body);

    game.world.setComponentEnabled<BoxColliderComponent>(e, true);
    game.tick(10);
    EXPECT_NEAR(game.position(e).xMeters, x + 1.0f, 1e-3f);
    EXPECT_FLOAT_EQ(massOf(game, e), 1.0f);
}

TEST(EnabledComponents, EntityAndColliderDisabled_NeedsBothEnabledAgain) {
    Game game;
    const Entity e = game.body({0, 0}, std::nullopt);
    game.tick();
    game.world.setEnabled(e, false);
    game.world.setComponentEnabled<BoxColliderComponent>(e, false);
    game.tick();
    game.world.setEnabled(e, true);
    game.tick();
    EXPECT_FALSE(isHit(game, {0, 4}));
    game.world.setComponentEnabled<BoxColliderComponent>(e, true);
    game.tick();
    EXPECT_TRUE(isHit(game, {0, 4}));
}

TEST(EnabledComponents, DisabledRigidBody_IsStaticAndGetsItsTypeAndMassBack) {
    Game game;
    const Entity e = game.body({0, 10}, RigidBodyType::Dynamic);
    game.world.get<RigidBodyComponent>(e).massKilograms = 5.0f;
    game.world.setComponentEnabled<RigidBodyComponent>(e, false); // before it has a body
    game.tick(30);
    EXPECT_FLOAT_EQ(game.position(e).yMeters, 10.0f);
    EXPECT_TRUE(isHit(game, {0, 14}));

    game.world.setComponentEnabled<RigidBodyComponent>(e, true);
    game.tick(30);
    const float fallen = game.position(e).yMeters;
    EXPECT_LT(fallen, 9.0f);
    EXPECT_FLOAT_EQ(massOf(game, e), 5.0f);

    game.world.setComponentEnabled<RigidBodyComponent>(e, false);
    game.tick(30);
    EXPECT_FLOAT_EQ(game.position(e).yMeters, fallen);
}

TEST(EnabledComponents, KinematicRigidBodyEnabledAgain_MovesAtItsVelocity) {
    Game game;
    const Entity e = game.body({0, 0}, RigidBodyType::Kinematic);
    game.world.get<VelocityComponent>(e).xMetersPerSecond = 6.0f;
    game.tick(10);
    game.world.setComponentEnabled<RigidBodyComponent>(e, false);
    game.tick(10);
    EXPECT_NEAR(game.position(e).xMeters, 1.0f, 1e-3f);
    game.world.setComponentEnabled<RigidBodyComponent>(e, true);
    game.tick(10);
    EXPECT_NEAR(game.position(e).xMeters, 2.0f, 1e-3f);
}

// srs.fr.3.32, 3.56: switching a touching collider off and on publishes nothing by itself.
TEST(EnabledComponents, ColliderDisabledAndEnabledWhileTouching_PublishesNoEndEvent) {
    Game game{0.0f};
    const Entity floor = game.body({0, 0}, std::nullopt);
    game.body({0, 0.99f}, RigidBodyType::Dynamic);
    game.tick();
    ASSERT_EQ(game.physics.collisionEvents().size(), 1u);

    game.world.setComponentEnabled<BoxColliderComponent>(floor, false);
    game.tick();
    EXPECT_TRUE(game.physics.collisionEvents().empty());
    game.tick();
    EXPECT_TRUE(game.physics.collisionEvents().empty());
}
