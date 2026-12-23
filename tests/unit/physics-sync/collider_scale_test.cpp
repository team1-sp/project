// Colliders in the entity's world scale (US-3.7; srs.fr.3.39, 3.40).
#include <optional>

#include <gtest/gtest.h>

#include "engine/core/vec2.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics/physics_types.hpp"
#include "physics_game.hpp"

namespace {

using engine::BoxColliderComponent;
using engine::CircleColliderComponent;
using engine::Entity;
using engine::PolygonColliderComponent;
using engine::PositionComponent;
using engine::RigidBodyType;
using engine::Vec2;
using engine::physics_sync::testing::Game;

// The x (or y) where a ray from far along `direction` first meets a collider.
std::optional<float> edge(const Game& game, Vec2 start, Vec2 direction) {
    const auto hit = game.physics.raycast(start, direction, 100.0f);
    if (!hit) {
        return std::nullopt;
    }
    return direction.x != 0.0f ? hit->pointMeters.x : hit->pointMeters.y;
}

} // namespace

TEST(ColliderScale, Box_SizeFollowsTheAbsoluteAndOffsetTheSignedScale) {
    Game game;
    const Entity box = game.body({0, 0}, std::nullopt);
    game.world.get<PositionComponent>(box) = PositionComponent{0, 0, 0, -2, 3};
    game.world.get<BoxColliderComponent>(box).offsetXMeters = 1.0f;
    game.tick();

    // 2 m wide around x = -2, 3 m high.
    EXPECT_NEAR(*edge(game, {-50, 0}, {1, 0}), -3.0f, 1e-3f);
    EXPECT_NEAR(*edge(game, {50, 0}, {-1, 0}), -1.0f, 1e-3f);
    EXPECT_NEAR(*edge(game, {-2, 50}, {0, -1}), 1.5f, 1e-3f);
}

TEST(ColliderScale, Circle_RadiusFollowsTheLargerAbsoluteScale) {
    Game game;
    const Entity ball = game.body({0, 0}, std::nullopt);
    game.world.remove<BoxColliderComponent>(ball);
    game.world.add(ball, CircleColliderComponent{}); // radius 0.5
    game.world.get<PositionComponent>(ball) = PositionComponent{0, 0, 0, 1, -4};
    game.tick();

    EXPECT_NEAR(*edge(game, {50, 0}, {-1, 0}), 2.0f, 1e-3f);
}

TEST(ColliderScale, MirroredPolygon_IsAcceptedAndMirrored) {
    Game game;
    const Entity wedge = game.body({0, 0}, std::nullopt);
    game.world.remove<BoxColliderComponent>(wedge);
    PolygonColliderComponent triangle; // right of the origin, counter-clockwise
    triangle.vertexCount = 3;
    triangle.vertex0 = Vec2{0, -1};
    triangle.vertex1 = Vec2{3, 0};
    triangle.vertex2 = Vec2{0, 1};
    game.world.add(wedge, triangle);
    game.world.get<PositionComponent>(wedge).scaleX = -1.0f;
    game.tick();

    EXPECT_TRUE(game.log.entries.empty());
    EXPECT_NEAR(*edge(game, {-50, 0}, {1, 0}), -3.0f, 1e-3f);
    EXPECT_NEAR(*edge(game, {50, 0}, {-1, 0}), 0.0f, 1e-3f);
}

TEST(ColliderScale, ChildOfAScaledParent_UsesTheWorldScale) {
    Game game;
    const Entity parent = game.world.createEntity();
    game.world.add(parent, PositionComponent{10, 0, 0, 2, 2});
    const Entity child = game.body({1, 0}, std::nullopt); // world (12, 0)
    game.world.get<PositionComponent>(child).scaleX = 3.0f;
    game.world.setParent(child, parent);
    game.tick();

    EXPECT_NEAR(*edge(game, {-50, 0}, {1, 0}), 9.0f, 1e-3f); // 6 m wide
}

TEST(ColliderScale, ReparentedStaticBody_StaysWhereItIs) {
    Game game;
    const Entity parent = game.world.createEntity();
    game.world.add(parent, PositionComponent{10, 5, 0.5f, 2, 2});
    const Entity wall = game.body({3, 0}, std::nullopt);
    game.tick();
    game.world.reparent(wall, parent);
    game.tick();

    EXPECT_NEAR(game.bodyState(wall).positionMeters.x, 3.0f, 1e-4f);
    EXPECT_NEAR(*edge(game, {-50, 0}, {1, 0}), 2.5f, 1e-3f);
    EXPECT_NEAR(game.bodyState(wall).angleRadians, 0.0f, 1e-5f);
}

// srs.fr.3.60: a new scale of an ancestor resizes the shapes of every body below it. A dynamic one
// keeps its place and its mass.
TEST(ColliderScale, AncestorRescaledDuringARun_ResizesDescendants) {
    Game game{0.0f};
    const Entity root = game.world.createEntity();
    game.world.add(root, PositionComponent{});
    const Entity wall = game.body({4, 0}, std::nullopt);
    const Entity crate = game.body({0, 5}, RigidBodyType::Dynamic);
    game.world.setParent(wall, root);
    game.world.setParent(crate, root);
    game.tick();

    game.world.get<PositionComponent>(root).scaleX = -2.0f;
    game.world.markWritten<PositionComponent>(root);
    game.tick();
    // The wall is mirrored to x = -8 and 2 m wide.
    EXPECT_NEAR(*edge(game, {-50, 0}, {1, 0}), -9.0f, 1e-3f);
    EXPECT_NEAR(*edge(game, {50, 0}, {-1, 0}), -7.0f, 1e-3f);
    // The crate stays at x = 0 and is 2 m wide too.
    EXPECT_NEAR(*edge(game, {-50, 5}, {1, 0}), -1.0f, 1e-3f);
    EXPECT_NEAR(*edge(game, {50, 5}, {-1, 0}), 1.0f, 1e-3f);
    EXPECT_FLOAT_EQ(game.physics.bodyMassKilograms(*game.sync.bodyOf(game.world.idOf(crate))),
                    1.0f);
}

// srs.fr.3.61
TEST(ColliderLayer, ChangedDuringARun_ReachesTheShape) {
    Game game;
    const Entity wall = game.body({0, 0}, std::nullopt);
    game.tick();
    game.world.get<engine::EntityInfoComponent>(wall).layer = 7;
    game.tick();
    const auto on = [&](int layer) {
        return game.physics.raycast({-5, 0}, {1, 0}, 10.0f, engine::physics::LayerMask{1} << layer)
            .has_value();
    };
    EXPECT_TRUE(on(7));
    EXPECT_FALSE(on(0));
}
