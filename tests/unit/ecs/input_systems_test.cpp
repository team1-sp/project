// Gameplay input through input actions and Player Input (US-6.2; srs.fr.5.23, 6.5, 6.6, 22.41).
#include <cmath>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ecs_test_helpers.hpp"
#include "engine/core/input_actions.hpp"
#include "engine/core/run_error.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/input_systems.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/world.hpp"

namespace {

using engine::InputAction;
using engine::InputActionState;
using engine::InputStateComponent;
using engine::InputTransition;
using engine::PlayerInputComponent;
using engine::SystemContext;
using engine::SystemDescription;
using engine::TickPhase;
using engine::VelocityComponent;
using engine::World;

const float diagonal = 1.0f / std::sqrt(2.0f);

InputActionState stateAfter(std::vector<InputTransition> transitions, InputActionState state = {}) {
    state.applyTick(transitions);
    return state;
}

// Runs every phase of tick `tick` with `input` as the tick's input action state.
void runTick(World& world, engine::Tick tick, const InputActionState& input) {
    const engine::TickContext context{tick, input};
    for (const TickPhase phase : engine::tickPhases) {
        world.systems().runPhase(phase, context);
    }
}

engine::Entity player(World& world, float speed) {
    const engine::Entity e = world.createEntity();
    world.add(e, PlayerInputComponent{engine::noAsset, speed});
    world.add(e, VelocityComponent{});
    return e;
}

} // namespace

// srs.fr.5.23: (Right - Left, Up - Down), opposite actions cancel, diagonals have length 1.
TEST(MovementVector, FollowsTheHeldMovementActions) {
    EXPECT_EQ(engine::movementVector(InputActionState{}), (engine::Vec2{0.0f, 0.0f}));
    EXPECT_EQ(engine::movementVector(stateAfter({{InputAction::MoveRight, true}})),
              (engine::Vec2{1.0f, 0.0f}));
    EXPECT_EQ(engine::movementVector(
                  stateAfter({{InputAction::MoveRight, true}, {InputAction::MoveLeft, true}})),
              (engine::Vec2{0.0f, 0.0f}));
    EXPECT_EQ(engine::movementVector(stateAfter({{InputAction::MoveUp, true},
                                                 {InputAction::MoveDown, true},
                                                 {InputAction::MoveLeft, true}})),
              (engine::Vec2{-1.0f, 0.0f}));
    EXPECT_EQ(engine::movementVector(
                  stateAfter({{InputAction::MoveUp, true}, {InputAction::MoveRight, true}})),
              (engine::Vec2{diagonal, diagonal}));
}

// srs.fr.22.41: Player Input has an input map asset and a speed in meters per second.
TEST(PlayerInput, HasAnInputMapAssetAndASpeed) {
    const engine::ComponentTypeInfo& info = *ecs_test::types().find<PlayerInputComponent>();

    ASSERT_EQ(info.fields.size(), 2u);
    EXPECT_EQ(info.fields[0].name, "inputMap");
    EXPECT_EQ(info.fields[0].type, engine::FieldType::AssetRef);
    EXPECT_EQ(info.fields[1].name, "speed");
    EXPECT_EQ(info.fields[1].unit, engine::Unit::MetersPerSecond);
    // srs.fr.3.34.
    EXPECT_EQ(info.requiredComponents, (std::vector<std::vector<engine::TypeId>>{
                                           {engine::typeIdOf<engine::PositionComponent>()},
                                           {engine::typeIdOf<engine::VelocityComponent>()},
                                           {engine::typeIdOf<engine::InventoryComponent>()}}));
}

// srs.fr.1.14: InputApplication copies each tick's input action state into InputState; the
// entity that holds it appears at the end of the first tick's InputApplication phase.
TEST(InputSystems, InputApplication_WritesTheTicksInputState) {
    World world{ecs_test::types()};
    engine::addInputSystems(world.systems());
    const InputActionState first =
        stateAfter({{InputAction::Interact, true}, {InputAction::MoveLeft, true}});
    const InputActionState second = stateAfter({{InputAction::Interact, false}}, first);

    runTick(world, 0, first);
    const InputStateComponent afterFirst = world.single<InputStateComponent>();
    runTick(world, 1, second);
    const InputStateComponent afterSecond = world.single<InputStateComponent>();

    EXPECT_TRUE(engine::isPressed(afterFirst, InputAction::Interact));
    EXPECT_TRUE(engine::isHeld(afterFirst, InputAction::MoveLeft));
    EXPECT_EQ(afterFirst.moveX, -1.0f);
    EXPECT_FALSE(engine::isPressed(afterSecond, InputAction::Interact));
    EXPECT_TRUE(engine::isReleased(afterSecond, InputAction::Interact));
    EXPECT_FALSE(engine::isHeld(afterSecond, InputAction::Interact));
    EXPECT_TRUE(engine::isHeld(afterSecond, InputAction::MoveLeft));
    EXPECT_EQ(world.pool<InputStateComponent>().size(), 1u);
}

// srs.fr.6.6, 3.22: in GameplayInput, each enabled entity with an enabled Player Input gets the
// movement vector times its speed as a pending Velocity write.
TEST(InputSystems, PlayerMovement_SetsVelocityFromTheMovementVector) {
    World world{ecs_test::types()};
    engine::addInputSystems(world.systems());
    const engine::Entity fast = player(world, 4.0f);
    const engine::Entity slow = player(world, 1.0f);
    const engine::Entity off = player(world, 4.0f);
    world.setEnabled(off, false);
    const engine::Entity parked = player(world, 4.0f);
    world.setComponentEnabled<PlayerInputComponent>(parked, false);
    const InputActionState right = stateAfter({{InputAction::MoveRight, true}});

    runTick(world, 0, right);

    EXPECT_EQ(world.get<VelocityComponent>(fast).xMetersPerSecond, 4.0f);
    EXPECT_EQ(world.get<VelocityComponent>(fast).yMetersPerSecond, 0.0f);
    EXPECT_EQ(world.get<VelocityComponent>(slow).xMetersPerSecond, 1.0f);
    EXPECT_TRUE(world.hasPendingWrite<VelocityComponent>(fast));
    EXPECT_EQ(world.get<VelocityComponent>(off).xMetersPerSecond, 0.0f);
    EXPECT_EQ(world.get<VelocityComponent>(parked).xMetersPerSecond, 0.0f);

    runTick(world, 1, stateAfter({{InputAction::MoveUp, true}}, right));
    EXPECT_FLOAT_EQ(world.get<VelocityComponent>(fast).xMetersPerSecond, 4.0f * diagonal);
    EXPECT_FLOAT_EQ(world.get<VelocityComponent>(fast).yMetersPerSecond, 4.0f * diagonal);
}

// srs.fr.6.5: a gameplay system reads input only as the InputState of the current tick, never
// the tick's raw input.
TEST(InputSystems, GameplaySystem_ReadsInputOnlyFromInputState) {
    World world{ecs_test::types()};
    engine::addInputSystems(world.systems());
    world.systems().defineGroup("Rules", TickPhase::GameplayRules, "The game's rules.");
    bool interacted = false;
    world.systems().addGameplay(ecs_test::testSystem(
        [](SystemDescription& d) {
            d.name("Door")
                .purpose("Opens on Interact.")
                .group("Rules")
                .reads<InputStateComponent>();
        },
        [&interacted](SystemContext& ctx) {
            interacted =
                engine::isPressed(ctx.single<const InputStateComponent>(), InputAction::Interact);
        }));
    runTick(world, 0, stateAfter({{InputAction::Interact, true}}));
    EXPECT_TRUE(interacted);

    World other{ecs_test::types()};
    other.systems().defineGroup("Rules", TickPhase::GameplayRules, "The game's rules.");
    other.systems().addGameplay(ecs_test::testSystem(
        [](SystemDescription& d) { d.name("Peek").purpose("Reads raw input.").group("Rules"); },
        [](SystemContext& ctx) { (void)ctx.tickInput(); }));
    try {
        runTick(other, 0, InputActionState{});
        FAIL() << "a gameplay system read the tick's raw input";
    } catch (const engine::RunError& error) {
        EXPECT_NE(std::string(error.what()).find("reads input only from the InputState component"),
                  std::string::npos);
    }
}
