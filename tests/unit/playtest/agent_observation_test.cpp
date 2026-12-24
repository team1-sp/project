// What the Playtest Agent sees (US-9.10, US-9.18; srs.fr.9.19, 9.41, 9.48, 9.51).
#include <algorithm>
#include <cmath>
#include <numbers>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "../ecs/ecs_test_helpers.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/game/standard_types.hpp"
#include "engine/playtest/agent_observation.hpp"

namespace {

using ecs_test::editorId;
using engine::Entity;
using engine::PositionComponent;
using engine::Vec2;
using engine::bridge::ObservedBodyType;
using engine::bridge::ObservedBounds;
using engine::bridge::ObservedColliderKind;
using engine::bridge::ObservedEntity;
using engine::playtest::findMapBounds;
using engine::playtest::observeEntities;
using engine::playtest::RunMapBounds;

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = engine::makeStandardTypes();
    return registry;
}

struct AgentObservation : testing::Test {
    engine::World world{types()};

    Entity entity(std::uint64_t id, PositionComponent at = {}) {
        const Entity e = world.createEntity(editorId(id));
        world.add(e, at);
        return e;
    }

    // A box collider, 2 m wide and 1 m high, on an entity tagged Obstacle.
    Entity obstacle(std::uint64_t id, PositionComponent at) {
        const Entity e = entity(id, at);
        world.get<engine::EntityInfoComponent>(e).tag = engine::obstacleTag;
        engine::BoxColliderComponent box;
        box.widthMeters = 2.0F;
        world.add(e, box);
        return e;
    }
};

struct ItemsEvent {
    static constexpr std::string_view typeName = "Items";
    engine::FixedArray<engine::AssetId, 3> items;
};

void expectBounds(const ObservedBounds& bounds, Vec2 min, Vec2 max) {
    EXPECT_NEAR(bounds.min.x, min.x, 1e-5F);
    EXPECT_NEAR(bounds.min.y, min.y, 1e-5F);
    EXPECT_NEAR(bounds.max.x, max.x, 1e-5F);
    EXPECT_NEAR(bounds.max.y, max.y, 1e-5F);
}

} // namespace

TEST_F(AgentObservation, Entities_AreInAscendingIdOrder_DisabledOnesToo) {
    entity(9);
    world.setEnabled(entity(4), false);
    world.get<engine::EntityInfoComponent>(*world.find(editorId(9))).tag = engine::obstacleTag;

    const std::vector<ObservedEntity> seen = observeEntities(world);

    ASSERT_EQ(seen.size(), 2U);
    EXPECT_EQ(seen[0].id, editorId(4));
    EXPECT_FALSE(seen[0].enabled);
    EXPECT_EQ(seen[1].id, editorId(9));
    EXPECT_TRUE(seen[1].enabled);
    EXPECT_EQ(seen[1].tag, 1U);
}

TEST_F(AgentObservation, Position_IsInTheWorld_AndMissingWithoutAPosition) {
    const Entity parent = entity(1, {10.0F, 5.0F, 0.0F, 2.0F, 2.0F});
    world.setParent(entity(2, {1.0F, 1.0F}), parent);
    world.createEntity(editorId(3));

    const std::vector<ObservedEntity> seen = observeEntities(world);

    ASSERT_EQ(seen.size(), 3U);
    EXPECT_EQ(seen[1].positionMeters, (Vec2{12.0F, 7.0F}));
    EXPECT_FALSE(seen[2].positionMeters);
}

TEST_F(AgentObservation, BoxBounds_FollowOffsetScaleAndRotation) {
    const Entity e = entity(1, {3.0F, 4.0F, std::numbers::pi_v<float> / 2.0F, -2.0F, 1.0F});
    engine::BoxColliderComponent box;
    box.widthMeters = 2.0F;
    box.heightMeters = 1.0F;
    box.offsetXMeters = 1.0F;
    world.add(e, box);

    const std::vector<ObservedEntity> seen = observeEntities(world);

    // Scaled: 4 x 1 around (-2, 0). Turned by 90 degrees: 1 x 4 around (0, -2).
    ASSERT_EQ(seen.at(0).colliders.size(), 1U);
    EXPECT_EQ(seen[0].colliders[0].kind, ObservedColliderKind::Box);
    expectBounds(seen[0].colliders[0].bounds, {2.5F, 0.0F}, {3.5F, 4.0F});
}

TEST_F(AgentObservation, BoxBounds_OfATiltedBox_ContainItsCorners) {
    world.add(entity(1, {0.0F, 0.0F, std::numbers::pi_v<float> / 4.0F}),
              engine::BoxColliderComponent{});
    const float half = std::sqrt(2.0F) / 2.0F;
    expectBounds(observeEntities(world).at(0).colliders.at(0).bounds, {-half, -half}, {half, half});
}

TEST_F(AgentObservation, CircleBounds_UseTheLargerScale) {
    engine::CircleColliderComponent circle;
    circle.radiusMeters = 0.5F;
    circle.offsetYMeters = 1.0F;
    world.add(entity(1, {0.0F, 0.0F, 0.0F, -3.0F, 2.0F}), circle);
    expectBounds(observeEntities(world).at(0).colliders.at(0).bounds, {-1.5F, 0.5F}, {1.5F, 3.5F});
}

TEST_F(AgentObservation, PolygonBounds_UseOnlyItsVertices) {
    engine::PolygonColliderComponent triangle;
    triangle.vertexCount = 3;
    triangle.vertex0 = {0.0F, 0.0F};
    triangle.vertex1 = {2.0F, 0.0F};
    triangle.vertex2 = {0.0F, 1.0F};
    triangle.vertex3 = {50.0F, 50.0F};
    world.add(entity(1, {1.0F, 1.0F}), triangle);
    expectBounds(observeEntities(world).at(0).colliders.at(0).bounds, {1.0F, 1.0F}, {3.0F, 2.0F});
}

TEST_F(AgentObservation, Colliders_ReportFlagsAndBodyType) {
    const Entity moving = entity(1);
    world.add(moving, engine::BoxColliderComponent{});
    engine::CircleColliderComponent sensor;
    sensor.isSensor = true;
    world.add(moving, sensor);
    world.setComponentEnabled<engine::CircleColliderComponent>(moving, false);
    world.add(moving, engine::RigidBodyComponent{});
    const Entity stopped = entity(2);
    world.add(stopped, engine::BoxColliderComponent{});
    world.add(stopped, engine::RigidBodyComponent{});
    world.setComponentEnabled<engine::RigidBodyComponent>(stopped, false); // srs.fr.3.31

    const std::vector<ObservedEntity> seen = observeEntities(world);

    ASSERT_EQ(seen.at(0).colliders.size(), 2U);
    EXPECT_FALSE(seen[0].colliders[0].sensor);
    EXPECT_TRUE(seen[0].colliders[0].enabled);
    EXPECT_EQ(seen[0].colliders[0].bodyType, ObservedBodyType::Dynamic);
    EXPECT_EQ(seen[0].colliders[1].kind, ObservedColliderKind::Circle);
    EXPECT_TRUE(seen[0].colliders[1].sensor);
    EXPECT_FALSE(seen[0].colliders[1].enabled);
    EXPECT_EQ(seen.at(1).colliders.at(0).bodyType, ObservedBodyType::Static);
}

TEST_F(AgentObservation, Roles_ReportTheirFieldsAndFlags) {
    const Entity e = entity(1);
    engine::PlayerInputComponent player;
    player.speedMetersPerSecond = 3.0F;
    world.add(e, player);
    world.setComponentEnabled<engine::PlayerInputComponent>(e, false);
    world.add(e, engine::CollectibleComponent{engine::AssetId{7}});
    world.add(e, engine::ObjectiveComponent{});
    engine::InventoryComponent inventory;
    ASSERT_TRUE(inventory.items.add(engine::AssetId{7}) && inventory.items.add(engine::AssetId{4}));
    world.add(e, inventory);
    world.setComponentEnabled<engine::InventoryComponent>(e, false);
    entity(2);

    const std::vector<ObservedEntity> seen = observeEntities(world);

    EXPECT_EQ(seen.at(0).playerInput, (engine::bridge::ObservedPlayerInput{false, 3.0F}));
    EXPECT_EQ(seen[0].collectible, (engine::bridge::ObservedCollectible{true, 7}));
    EXPECT_EQ(seen[0].objective, engine::bridge::ObservedObjective{});
    // A disabled Inventory keeps its items; that it counts as empty (srs.fr.9.45) is the agent's.
    EXPECT_EQ(seen[0].inventory, (engine::bridge::ObservedInventory{false, {7, 4}}));
    EXPECT_FALSE(seen[0].unlockable);
    EXPECT_FALSE(seen.at(1).playerInput || seen[1].inventory || seen[1].collectible ||
                 seen[1].objective);
}

// srs.fr.12.8: the colliders of an unlocked entity are sensors in effect.
TEST_F(AgentObservation, UnlockedEntity_HasSensorColliders) {
    const Entity door = entity(1);
    world.add(door, engine::BoxColliderComponent{});
    engine::UnlockableComponent lock;
    lock.requiredItem = engine::AssetId{5};
    lock.interactionRangeMeters = 1.5F;
    world.add(door, lock);
    EXPECT_FALSE(observeEntities(world).at(0).colliders.at(0).sensor);

    world.get<engine::UnlockableComponent>(door).isUnlocked = true;

    const ObservedEntity seen = observeEntities(world).at(0);
    EXPECT_TRUE(seen.colliders.at(0).sensor);
    EXPECT_EQ(seen.unlockable, (engine::bridge::ObservedUnlockable{true, 5, 1.5F, true}));
}

// srs.fr.9.51, 2.16: the Semantic Graph learns from the declaration what the agent reads.
TEST_F(AgentObservation, System_DeclaresWhatTheAgentReads_AndNoWrites) {
    const engine::SystemId system = world.systems().add<engine::playtest::AgentObservationSystem>();
    const engine::SystemDeclaration& declared = world.systems().declaration(system);

    EXPECT_EQ(declared.name, "AgentObservation");
    EXPECT_EQ(declared.phase, engine::TickPhase::TelemetryRecording);
    EXPECT_TRUE(declared.writes.empty() && declared.writesUntracked.empty());
    EXPECT_FALSE(declared.createsEntities || declared.destroysEntities || declared.togglesEnabled ||
                 declared.usesRandom);
    for (const std::string_view name :
         {"Name", "EntityInfo", "Hierarchy", "Position", "RigidBody", "BoxCollider",
          "CircleCollider", "PolygonCollider", "PlayerInput", "Inventory", "Collectible",
          "Unlockable", "Objective"}) {
        EXPECT_TRUE(std::ranges::any_of(declared.reads, [name](const engine::DeclaredType& type) {
            return type.name == name;
        })) << name;
    }
}

// srs.fr.9.19: the Map Bounds of the loaded scenes, which may overlap or be apart.
TEST_F(AgentObservation, MapBounds_AreTheScenesRectangles) {
    obstacle(1, {100.0F, 0.0F});
    const std::vector<engine::MapBounds> scenes{{{0.0F, 0.0F}, {4.0F, 3.0F}},
                                                {{10.0F, 0.0F}, {12.0F, 1.0F}}};

    EXPECT_EQ(
        findMapBounds(world, scenes),
        (RunMapBounds{{{{0.0F, 0.0F}, {4.0F, 3.0F}}, {{10.0F, 0.0F}, {12.0F, 1.0F}}}, false}));
}

TEST_F(AgentObservation, MapBounds_WithoutAny_AreInferredFromTheObstacles) {
    obstacle(1, {-5.0F, 0.0F});
    const Entity right = obstacle(2, {5.0F, 3.0F});
    engine::CircleColliderComponent circle;
    circle.radiusMeters = 2.0F;
    world.add(right, circle);
    world.setEnabled(obstacle(3, {50.0F, 0.0F}), false);
    world.setComponentEnabled<engine::BoxColliderComponent>(obstacle(4, {60.0F, 0.0F}), false);
    world.get<engine::BoxColliderComponent>(obstacle(5, {70.0F, 0.0F})).widthMeters = 0.0F;
    world.add(entity(6, {80.0F, 0.0F}), engine::BoxColliderComponent{}); // not an Obstacle

    EXPECT_EQ(findMapBounds(world, {}), (RunMapBounds{{{{-6.0F, -0.5F}, {7.0F, 5.0F}}}, true}));
}

// srs.fr.9.21.
TEST_F(AgentObservation, MapBounds_WithoutScenesBoundsOrObstacles_AreNone) {
    world.add(entity(1), engine::BoxColliderComponent{});
    EXPECT_EQ(findMapBounds(world, {}), RunMapBounds{});
    world.setEnabled(obstacle(2, {5.0F, 3.0F}), false);
    EXPECT_EQ(findMapBounds(world, {}), (RunMapBounds{{}, false, true}));
}

// A list in an event, such as the player's items, reaches the agent as its IDs.
TEST(AgentObservedEvent, ListField_IsItsIds) {
    engine::TypeRegistry registry;
    registry.event<ItemsEvent>()
        .describe("A test event.")
        .field("items", &ItemsEvent::items, engine::Unit::None, "Items");
    registry.finalize();
    ItemsEvent payload;
    ASSERT_TRUE(payload.items.add(engine::AssetId{8}) && payload.items.add(engine::AssetId{2}));
    engine::EventInfo info;
    info.type = engine::typeIdOf<ItemsEvent>();

    const engine::bridge::ObservedEvent seen =
        engine::playtest::observeEvent(registry, info, &payload);

    EXPECT_EQ(seen.fields.at(0).value,
              (engine::bridge::ObservedValue{std::vector<std::uint64_t>{8, 2}}));
}
