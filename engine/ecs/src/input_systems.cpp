#include "engine/ecs/input_systems.hpp"

#include <cstddef>
#include <cstdint>

#include "engine/core/tick_phase.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/type_registry.hpp"

namespace engine {

InputStateComponent inputStateOf(const InputActionState& state) {
    InputStateComponent component;
    for (std::size_t i = 0; i < inputActionCount; ++i) {
        const auto action = static_cast<InputAction>(i);
        const unsigned bit = inputActionBit(action);
        const auto withBit = [bit](std::uint8_t bits, bool on) {
            return static_cast<std::uint8_t>(on ? (bits | bit) : bits);
        };
        component.pressed = withBit(component.pressed, state.pressed(action));
        component.held = withBit(component.held, state.held(action));
        component.released = withBit(component.released, state.released(action));
    }
    const Vec2 move = movementVector(state);
    component.moveX = move.x;
    component.moveY = move.y;
    return component;
}

void registerInputComponents(TypeRegistry& types) {
    types.component<InputStateComponent>()
        .describe("The input actions of the running tick and the movement vector; one runtime "
                  "entity holds it.")
        .alwaysEnabled()
        .field("pressed", &InputStateComponent::pressed, Unit::None,
               "Actions pressed in this tick, one bit each: MoveUp, MoveDown, MoveLeft, MoveRight, "
               "Interact")
        .field("held", &InputStateComponent::held, Unit::None,
               "Actions held at the end of this tick, bits as in pressed")
        .field("released", &InputStateComponent::released, Unit::None,
               "Actions released in this tick, bits as in pressed")
        .field("moveX", &InputStateComponent::moveX, Unit::None,
               "Movement vector, right is positive; length 1 at most")
        .field("moveY", &InputStateComponent::moveY, Unit::None,
               "Movement vector, up is positive; length 1 at most");
    types.component<PlayerInputComponent>()
        .describe("Makes the entity a player that the input actions move.")
        .needs<PositionComponent, VelocityComponent, InventoryComponent>() // srs.fr.3.34
        .field("inputMap", &PlayerInputComponent::inputMap, Unit::None,
               "Input Map asset of this player; none uses the project's Input Map")
        .assetKind(AssetKind::InputMap)
        .field("speed", &PlayerInputComponent::speedMetersPerSecond, Unit::MetersPerSecond,
               "Speed of the player's moves");
}

void InputApplicationSystem::describe(SystemDescription& d) const {
    d.name("InputApplication")
        .purpose("Copies the tick's input actions and movement vector into the InputState "
                 "component (srs.fr.1.14).")
        .phase(TickPhase::InputApplication)
        .writes<InputStateComponent>()
        .createsEntities();
}

void InputApplicationSystem::update(SystemContext& ctx) {
    const InputStateComponent state = inputStateOf(ctx.tickInput());
    bool written = false;
    ctx.each<InputStateComponent>([&](InputStateComponent& component) {
        component = state;
        written = true;
    });
    if (!written) {
        // The first tick: the entity and its component appear at the end of this phase.
        CommandBuffer& commands = ctx.commands();
        commands.add(commands.createEntity(), state);
    }
}

void PlayerMovementSystem::describe(SystemDescription& d) const {
    d.name("PlayerMovement")
        .purpose("Sets the player's velocity from the movement vector times the Player Input "
                 "speed (srs.fr.6.6).")
        .phase(TickPhase::GameplayInput)
        .reads<InputStateComponent, PlayerInputComponent>()
        .writes<VelocityComponent>();
}

void PlayerMovementSystem::update(SystemContext& ctx) {
    const InputStateComponent& input = ctx.single<const InputStateComponent>();
    ctx.each<const PlayerInputComponent, VelocityComponent>(
        [&input](const PlayerInputComponent& player, VelocityComponent& velocity) {
            velocity.xMetersPerSecond = input.moveX * player.speedMetersPerSecond;
            velocity.yMetersPerSecond = input.moveY * player.speedMetersPerSecond;
        });
}

void addInputSystems(SystemScheduler& systems) {
    systems.add<InputApplicationSystem>();
    systems.add<PlayerMovementSystem>();
}

} // namespace engine
