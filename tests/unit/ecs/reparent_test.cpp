// A reparented entity keeps its place in the world (US-3.7; srs.fr.3.37, 3.41, 3.45).
#include <optional>

#include <gtest/gtest.h>

#include "engine/ecs/command_buffer.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/transform.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/ecs/world_transform.hpp"

namespace {

using engine::Entity;
using engine::PositionComponent;
using engine::World;
using engine::WorldTransform;

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = [] {
        engine::TypeRegistry r;
        engine::registerCoreComponents(r);
        r.finalize();
        return r;
    }();
    return registry;
}

Entity at(World& world, PositionComponent position) {
    const Entity e = world.createEntity();
    world.add(e, position);
    return e;
}

void expectSame(const WorldTransform& actual, const WorldTransform& expected) {
    EXPECT_NEAR(actual.position.x, expected.position.x, 1e-4f);
    EXPECT_NEAR(actual.position.y, expected.position.y, 1e-4f);
    EXPECT_NEAR(actual.rotationRadians, expected.rotationRadians, 1e-5f);
    EXPECT_NEAR(actual.scale.x, expected.scale.x, 1e-5f);
    EXPECT_NEAR(actual.scale.y, expected.scale.y, 1e-5f);
}

} // namespace

TEST(Reparent, UnderAMirroredTurnedParentAndBack_KeepsTheWorldTransform) {
    World world{types()};
    const Entity parent = at(world, {4, -1, 0.7f, -2, 0.5f});
    const Entity child = at(world, {1.5f, 3, 0.4f, 3, 1});
    const Entity grandchild = at(world, {1, 0, 0.1f, 1, 1});
    world.setParent(grandchild, child);
    const WorldTransform before = worldTransformOf(world, child);
    const WorldTransform below = worldTransformOf(world, grandchild);

    world.reparent(child, parent);
    EXPECT_NE(world.get<PositionComponent>(child).xMeters, 1.5f);
    expectSame(worldTransformOf(world, child), before);
    expectSame(worldTransformOf(world, grandchild), below);
    EXPECT_FALSE(world.hasPendingWrite<PositionComponent>(child));

    world.reparent(child, engine::nullEntity);
    expectSame(worldTransformOf(world, child), before);
}

TEST(Reparent, ReorderUnderTheSameParent_LeavesThePositionAlone) {
    World world{types()};
    const Entity parent = at(world, {4, -1, 0.7f, 3, 3});
    const Entity first = at(world, {0.1f, 0.2f, 0.3f, 1, 1});
    const Entity second = at(world, {});
    world.setParent(first, parent);
    world.setParent(second, parent);

    world.reparent(second, parent, first);
    world.reparent(first, parent);
    EXPECT_EQ(world.get<PositionComponent>(first).xMeters, 0.1f);
    EXPECT_EQ(world.get<PositionComponent>(first).rotationRadians, 0.3f);
}

TEST(Reparent, WithoutAPosition_OnlyMovesInTheHierarchy) {
    World world{types()};
    const Entity parent = at(world, {4, -1, 0, 1, 1});
    const Entity folder = world.createEntity();
    world.reparent(folder, parent);
    EXPECT_EQ(world.get<engine::HierarchyComponent>(folder).parent, world.idOf(parent));
}

TEST(Reparent, FromACommandBuffer_KeepsAnExistingEntityAndPlacesANewOne) {
    World world{types()};
    const Entity parent = at(world, {10, 0, 0, 2, 2});
    const Entity existing = at(world, {3, 0, 0, 1, 1});
    engine::CommandBuffer commands{world};
    commands.setParent(existing, parent);
    const Entity created = commands.createEntity();
    commands.add(created, PositionComponent{1, 0, 0, 1, 1});
    commands.setParent(created, parent);
    commands.playback();

    expectSame(worldTransformOf(world, existing), WorldTransform{{3, 0}, 0, {1, 1}});
    EXPECT_EQ(world.get<PositionComponent>(created).xMeters, 1.0f); // relative to its parent
    expectSame(worldTransformOf(world, created), WorldTransform{{12, 0}, 0, {2, 2}});
}
