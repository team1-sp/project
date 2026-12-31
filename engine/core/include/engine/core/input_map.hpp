#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "engine/core/input_actions.hpp"
#include "engine/core/keys.hpp"

namespace engine {

// The input actions of a game and the keys bound to each (srs.fr.5.1, 5.22). A project has one;
// the Input Map asset of the player's Player Input can replace it for a run (srs.fr.5.22), and the
// Editor's Input tab edits it. An action the map lacks never fires (srs.fr.5.26).
class InputMap {
public:
    // An empty map: no actions, no bindings.
    InputMap() = default;

    // The map of a new project: Move Up, Move Down, Move Left, Move Right and Interact
    // (srs.fr.5.2) with the default bindings of srs.fr.5.28: W and Up Arrow, S and Down Arrow,
    // A and Left Arrow, D and Right Arrow, E.
    [[nodiscard]] static InputMap defaults();

    void addAction(InputAction action);
    // Removes the action and its bindings (srs.fr.5.26).
    void removeAction(InputAction action);
    // Binds `key` to `action`, adding the action when the map lacks it. A key may be bound to
    // several actions (srs.fr.5.25); binding the same pair twice changes nothing.
    void bind(InputAction action, Key key);

    [[nodiscard]] bool hasAction(InputAction action) const;
    // The action's keys, in the order they were bound.
    [[nodiscard]] std::span<const Key> keysOf(InputAction action) const;

    friend bool operator==(const InputMap&, const InputMap&) = default;

private:
    std::array<bool, inputActionCount> actions_{};
    std::array<std::vector<Key>, inputActionCount> keys_{};
};

// Turns key changes into action transitions with an Input Map (srs.fr.5.1). A key that goes down
// while it is down, as operating-system key repeat reports it, and a key that goes up while it is
// up give nothing (srs.fr.5.24). An action goes down when the first of its bound keys goes down
// and up when the last of them goes up, so it is held while any of them is held; a key bound to
// several actions gives a transition for each, in action order (srs.fr.5.25).
class KeyTranslator {
public:
    explicit KeyTranslator(InputMap map = InputMap::defaults());

    // Appends the action transitions of one key change to `transitions`.
    void translate(KeyEvent event, std::vector<InputTransition>& transitions);
    // The keyboard is taken from the game (srs.fr.5.8): appends a focus-lost marker, and no up
    // transitions. Until listen(), keys give no transitions. Does nothing when not listening.
    void stopListening(std::vector<InputTransition>& transitions);
    // The keyboard is the game's again: a key that is down now gives no transitions until it has
    // gone up (srs.fr.5.9).
    void listen();
    // Every key up and no action held, as when a run starts. Gives no transitions.
    void reset(bool listening = true);

    [[nodiscard]] const InputMap& map() const { return map_; }

private:
    InputMap map_;
    bool listening_ = true;
    std::array<bool, keyCount> keyDown_{};
    std::array<bool, keyCount> ignored_{}; // until the key goes up: it went down unheard
    std::array<std::uint8_t, inputActionCount> keysHeld_{}; // bound keys of each action held now
};

} // namespace engine
