#pragma once

#include <cstdint>
#include <string_view>

#include "engine/core/input_actions.hpp"
#include "engine/ecs/asset_id.hpp"

namespace engine {

class TypeRegistry;

// The input action state of the running tick, as a component every system can declare and read
// (design/ecs-design.md §2, srs.fr.1.14). One runtime entity holds it; the engine's
// InputApplication system writes it at the start of every tick. Gameplay systems read player
// input only from here (srs.fr.6.5). Bit i of `pressed`, `held` and `released` is the InputAction
// with value i: MoveUp, MoveDown, MoveLeft, MoveRight, Interact.
struct InputStateComponent {
    static constexpr std::string_view typeName = "InputState";
    std::uint8_t pressed = 0;  // went down in this tick (srs.fr.5.6)
    std::uint8_t held = 0;     // down at the end of this tick
    std::uint8_t released = 0; // went up in this tick
    float moveX = 0.0f;        // the movement vector (srs.fr.5.23)
    float moveY = 0.0f;
};

// Makes an entity a player that moves with the input actions (srs.fr.6.6, 22.41).
struct PlayerInputComponent {
    static constexpr std::string_view typeName = "PlayerInput";
    AssetId inputMap{};                // none: the project's Input Map (srs.fr.5.22)
    float speedMetersPerSecond = 5.0f; // the speed of a straight or diagonal move
};

[[nodiscard]] constexpr std::uint8_t inputActionBit(InputAction action) {
    return static_cast<std::uint8_t>(1u << static_cast<unsigned>(action));
}

[[nodiscard]] constexpr bool isPressed(const InputStateComponent& state, InputAction action) {
    return (state.pressed & inputActionBit(action)) != 0;
}
[[nodiscard]] constexpr bool isHeld(const InputStateComponent& state, InputAction action) {
    return (state.held & inputActionBit(action)) != 0;
}
[[nodiscard]] constexpr bool isReleased(const InputStateComponent& state, InputAction action) {
    return (state.released & inputActionBit(action)) != 0;
}

// The component of a tick's input action state.
[[nodiscard]] InputStateComponent inputStateOf(const InputActionState& state);

// Registers InputState and PlayerInput with their descriptions.
void registerInputComponents(TypeRegistry& types);

} // namespace engine
