// The Editor, the renderer and physics see the same world transforms (US-3.11; srs.fr.3.49).
#include <cmath>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/vec2.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/world_transform.hpp"
#include "engine/physics/physics_types.hpp"
#include "engine/rendering/scene_order.hpp"
#include "physics_game.hpp"

namespace {

using engine::Entity;
using engine::PositionComponent;
using engine::Vec2;
using engine::physics_sync::testing::Game;

} // namespace

TEST(WorldTransforms, ThreeLevelsWithMirroring_AreTheSameForEditorRendererAndPhysics) {
    Game game;
    const std::vector<PositionComponent> locals{
        {4, -2, 0.7f, -2, 1}, {1, 3, -1.1f, 0.5f, -1.5f}, {-2, 0.5f, 0.4f, -1, 3}};
    std::vector<Entity> chain;
    for (const PositionComponent& local : locals) {
        const Entity e = game.body({0, 0}, std::nullopt);
        game.world.get<PositionComponent>(e) = local;
        if (!chain.empty()) {
            game.world.setParent(e, chain.back());
        }
        chain.push_back(e);
    }
    game.tick();

    std::size_t visited = 0;
    engine::rendering::forEachInHierarchyOrder(
        game.world, {}, [&](const engine::rendering::OrderedEntity& drawn) {
            ++visited;
            // The Editor and telemetry ask the ECS.
            const engine::WorldTransform world = engine::worldTransformOf(game.world, drawn.entity);
            EXPECT_EQ(drawn.transform.position, world.position);
            EXPECT_EQ(drawn.transform.rotationRadians, world.rotationRadians);
            EXPECT_EQ(drawn.transform.scale, world.scale);

            const engine::physics::BodyState body = game.bodyState(drawn.entity);
            EXPECT_NEAR(body.positionMeters.x, world.position.x, 1e-5f);
            EXPECT_NEAR(body.positionMeters.y, world.position.y, 1e-5f);
            EXPECT_NEAR(std::remainder(body.angleRadians - world.rotationRadians, 6.2831853f), 0.0f,
                        2e-3f); // Box2D approximates angles to about 0.1 degrees
        });
    EXPECT_EQ(visited, locals.size());
}
