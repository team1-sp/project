// The demo's mechanics, loaded as a project's scripts library and played with physics (US-12.2 to
// 12.4; srs.fr.12.2 to 12.8).
#include <algorithm>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/input_actions.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/event_observer.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/input_systems.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "engine/physics_sync/physics_sync.hpp"
#include "engine/playtest/agent_observation.hpp"
#include "engine/scripting/script_library.hpp"

namespace {

using engine::AssetId;
using engine::Entity;
using engine::EntityId;
using engine::Vec2;

constexpr AssetId brass{7};

const engine::scripting::GameTypes& scripts() {
    static const engine::scripting::GameTypes::LoadResult loaded =
        engine::scripting::GameTypes::load(AEGIS_TEST_SCRIPTS_DEMO_MECHANICS);
    if (!loaded.types) {
        throw std::runtime_error(loaded.problem);
    }
    return *loaded.types;
}

// Keeps the scripts' events as the agent and telemetry see them.
class EventLog final : public engine::IEventObserver {
public:
    explicit EventLog(const engine::TypeRegistry& types)
        : types_(types) {}
    void onPublished(const engine::EventInfo& info, const void* payload) override {
        engine::bridge::ObservedEvent event = engine::playtest::observeEvent(types_, info, payload);
        if (event.type != "Collision") {
            events.push_back(std::move(event));
        }
    }
    void onDispatched(const engine::EventInfo& /*info*/, engine::Tick /*tick*/) override {}
    void onDropped(const engine::EventInfo& /*info*/, engine::DropReason /*reason*/) override {}
    [[nodiscard]] std::vector<std::string> types() const {
        std::vector<std::string> names;
        for (const auto& event : events) {
            names.push_back(event.type);
        }
        return names;
    }
    std::vector<engine::bridge::ObservedEvent> events;

private:
    const engine::TypeRegistry& types_;
};

// A player at the origin that floats, 1 m wide.
class DemoMechanics : public ::testing::Test {
protected:
    DemoMechanics() {
        engine::addInputSystems(world.systems());
        scripts().addSystems(world.systems());
        engine::physics_sync::connectPhysics(world, simulation, sync, physics);
        world.events().addObserver(log);
        player = body(1, {0.0F, 0.0F});
        engine::RigidBodyComponent rigidBody;
        rigidBody.gravityScale = 0.0F;
        rigidBody.fixedRotation = true;
        world.add(player, rigidBody);
        world.add(player, engine::PlayerInputComponent{});
        world.add(player, engine::InventoryComponent{});
    }
    ~DemoMechanics() override { world.events().removeObserver(log); }

    Entity body(std::uint64_t id, Vec2 at, bool sensor = false) {
        const Entity e = world.createEntity(EntityId{id});
        world.add(e, engine::PositionComponent{at.x, at.y});
        world.add(e, engine::VelocityComponent{});
        engine::BoxColliderComponent collider;
        collider.isSensor = sensor;
        world.add(e, collider);
        return e;
    }
    Entity key(std::uint64_t id, Vec2 at, AssetId item = brass) {
        const Entity e = body(id, at, true);
        world.add(e, engine::CollectibleComponent{item});
        return e;
    }
    Entity door(std::uint64_t id, Vec2 at, float range) {
        const Entity e = body(id, at);
        engine::UnlockableComponent unlockable;
        unlockable.requiredItem = brass;
        unlockable.interactionRangeMeters = range;
        world.add(e, unlockable);
        return e;
    }
    void hold(engine::InputAction action, bool isDown) {
        pending.push_back(engine::InputTransition{action, isDown});
    }
    void tick(int count = 1) {
        for (int i = 0; i < count; ++i) {
            input.applyTick(pending);
            pending.clear();
            for (const engine::TickPhase phase : engine::tickPhases) {
                simulation.runPhase(phase, engine::TickContext{tickNumber, input});
            }
            ++tickNumber;
        }
    }
    void pressInteract() {
        hold(engine::InputAction::Interact, true);
        tick();
        hold(engine::InputAction::Interact, false);
        tick();
    }
    [[nodiscard]] std::vector<AssetId> items() const {
        const auto held = world.get<engine::InventoryComponent>(player).items.view();
        return {held.begin(), held.end()};
    }

    engine::physics_box2d::Box2DPhysicsAdapter physics;
    engine::physics_sync::PhysicsSync sync{physics};
    engine::World world{scripts().types()};
    engine::EcsSimulation simulation{world};
    EventLog log{scripts().types()};
    std::vector<engine::InputTransition> pending; // for the next tick
    engine::InputActionState input;
    engine::Tick tickNumber = 0;
    Entity player;
};

} // namespace

TEST_F(DemoMechanics, TouchedItem_GoesIntoTheInventory_AndIsDisabled) { // srs.fr.12.2
    const Entity item = key(2, {0.8F, 0.0F});
    const Entity far = key(3, {5.0F, 0.0F});
    tick(3);
    EXPECT_EQ(items(), std::vector<AssetId>{brass});
    EXPECT_FALSE(world.isEnabled(item));
    EXPECT_TRUE(world.isEnabled(far));
    ASSERT_EQ(log.types(), std::vector<std::string>{"ItemCollected"});
    EXPECT_EQ(log.events[0].fields,
              (std::vector<engine::bridge::ObservedField>{{"collector", std::uint64_t{1}},
                                                          {"item", std::uint64_t{2}},
                                                          {"itemId", std::uint64_t{7}}}));

    world.setEnabled(item, true); // it can be collected again
    tick(3);
    EXPECT_EQ(items(), (std::vector<AssetId>{brass, brass}));
}

TEST_F(DemoMechanics, FullInventory_LeavesTheItem) {
    engine::InventoryComponent full;
    while (full.items.add(brass)) {
    }
    world.get<engine::InventoryComponent>(player) = full;
    const Entity item = key(2, {0.8F, 0.0F});
    tick(3);
    EXPECT_TRUE(world.isEnabled(item));
    EXPECT_TRUE(log.events.empty());
}

TEST_F(DemoMechanics, InteractWithoutTheItem_KeepsItLocked) { // srs.fr.12.4
    const Entity gate = door(2, {2.0F, 0.0F}, 2.5F);
    pressInteract();
    EXPECT_FALSE(world.get<engine::UnlockableComponent>(gate).isUnlocked);
    ASSERT_EQ(log.types(), std::vector<std::string>{"UnlockFailed"});
    EXPECT_EQ(log.events[0].fields, (std::vector<engine::bridge::ObservedField>{
                                        {"player", std::uint64_t{1}},
                                        {"unlockable", std::uint64_t{2}},
                                        {"requiredItem", std::uint64_t{7}},
                                        {"inventory", std::vector<std::uint64_t>{}}}));
}

// srs.fr.12.3, 12.8: the player walks through the door once it is open, and not before.
TEST_F(DemoMechanics, InteractWithTheItem_UnlocksTheDoor_WhichLetsThePlayerThrough) {
    const Entity gate = door(2, {2.0F, 0.0F}, 2.5F);
    world.get<engine::InventoryComponent>(player).items.add(brass);
    hold(engine::InputAction::MoveRight, true);
    tick(60);
    EXPECT_LT(world.get<engine::PositionComponent>(player).xMeters, 1.1F);
    EXPECT_TRUE(log.events.empty());

    pressInteract();
    EXPECT_TRUE(world.get<engine::UnlockableComponent>(gate).isUnlocked);
    EXPECT_FALSE(world.get<engine::BoxColliderComponent>(gate).isSensor); // keeps its own value
    EXPECT_EQ(log.types(), std::vector<std::string>{"Unlocked"});
    tick(60);
    EXPECT_GT(world.get<engine::PositionComponent>(player).xMeters, 4.0F);

    pressInteract(); // srs.fr.12.7: out of range and unlocked
    EXPECT_EQ(log.events.size(), 1U);
}

TEST_F(DemoMechanics, Interact_ChoosesTheNearestLockedUnlockable_ThenTheLowestId) { // 12.6
    door(2, {0.0F, 3.0F}, 5.0F);
    door(3, {2.0F, 0.0F}, 5.0F);
    door(4, {-2.0F, 0.0F}, 5.0F);
    door(5, {0.0F, -1.5F}, 1.0F); // nearest, but not in its range
    world.get<engine::InventoryComponent>(player).items.add(brass);
    for (int i = 0; i < 4; ++i) {
        pressInteract();
    }
    std::vector<std::uint64_t> order;
    for (const auto& event : log.events) {
        EXPECT_EQ(event.type, "Unlocked");
        order.push_back(std::get<std::uint64_t>(event.fields[1].value));
    }
    EXPECT_EQ(order, (std::vector<std::uint64_t>{3, 4, 2}));
}

TEST_F(DemoMechanics, Objective_IsReachedOncePerRun) { // srs.fr.12.5
    const Entity goal = body(2, {0.8F, 0.0F}, true);
    world.add(goal, engine::ObjectiveComponent{});
    engine::CircleColliderComponent solid; // touches as a contact in the same step
    solid.radiusMeters = 0.5F;
    world.add(goal, solid);
    tick(5);
    EXPECT_EQ(log.types(), std::vector<std::string>{"ObjectiveReached"});
    world.get<engine::PositionComponent>(player) = engine::PositionComponent{-5.0F, 0.0F};
    world.markWritten<engine::PositionComponent>(player);
    tick(5);
    world.get<engine::PositionComponent>(player) = engine::PositionComponent{0.0F, 0.0F};
    world.markWritten<engine::PositionComponent>(player);
    tick(5);
    EXPECT_EQ(log.events.size(), 1U);
}

// srs.fr.12.8: the loaded value counts when the shape is made, and locking it again undoes it.
TEST_F(DemoMechanics, UnlockedFromTheStart_IsPassable_UntilItIsLocked) {
    const Entity gate = door(2, {2.0F, 0.0F}, 0.1F);
    world.get<engine::UnlockableComponent>(gate).isUnlocked = true;
    hold(engine::InputAction::MoveRight, true);
    tick(60);
    EXPECT_GT(world.get<engine::PositionComponent>(player).xMeters, 4.0F);
    world.get<engine::UnlockableComponent>(gate).isUnlocked = false;
    hold(engine::InputAction::MoveRight, false);
    hold(engine::InputAction::MoveLeft, true);
    tick(60);
    EXPECT_GT(world.get<engine::PositionComponent>(player).xMeters, 2.9F);
}
