#include "engine/core/input_map.hpp"

#include <algorithm>
#include <utility>

namespace engine {

namespace {

std::size_t indexOf(InputAction action) {
    return static_cast<std::size_t>(action);
}

std::size_t indexOf(Key key) {
    return static_cast<std::size_t>(key);
}

constexpr auto keyNames = std::to_array<const char*>({
    "A",
    "B",
    "C",
    "D",
    "E",
    "F",
    "G",
    "H",
    "I",
    "J",
    "K",
    "L",
    "M",
    "N",
    "O",
    "P",
    "Q",
    "R",
    "S",
    "T",
    "U",
    "V",
    "W",
    "X",
    "Y",
    "Z",
    "0",
    "1",
    "2",
    "3",
    "4",
    "5",
    "6",
    "7",
    "8",
    "9",
    "Space",
    "Enter",
    "Tab",
    "Backspace",
    "Escape",
    "Up Arrow",
    "Down Arrow",
    "Left Arrow",
    "Right Arrow",
    "Left Shift",
    "Right Shift",
    "Left Control",
    "Right Control",
    "Left Alt",
    "Right Alt",
});
static_assert(keyNames.size() == keyCount, "one entry per engine::Key");

} // namespace

const char* keyName(Key key) {
    return indexOf(key) < keyNames.size() ? keyNames[indexOf(key)] : "Unknown";
}

InputMap InputMap::defaults() {
    InputMap map;
    map.bind(InputAction::MoveUp, Key::W);
    map.bind(InputAction::MoveUp, Key::Up);
    map.bind(InputAction::MoveDown, Key::S);
    map.bind(InputAction::MoveDown, Key::Down);
    map.bind(InputAction::MoveLeft, Key::A);
    map.bind(InputAction::MoveLeft, Key::Left);
    map.bind(InputAction::MoveRight, Key::D);
    map.bind(InputAction::MoveRight, Key::Right);
    map.bind(InputAction::Interact, Key::E);
    return map;
}

void InputMap::addAction(InputAction action) {
    actions_[indexOf(action)] = true;
}

void InputMap::removeAction(InputAction action) {
    actions_[indexOf(action)] = false;
    keys_[indexOf(action)].clear();
}

void InputMap::bind(InputAction action, Key key) {
    addAction(action);
    std::vector<Key>& keys = keys_[indexOf(action)];
    if (std::find(keys.begin(), keys.end(), key) == keys.end()) {
        keys.push_back(key);
    }
}

bool InputMap::hasAction(InputAction action) const {
    return actions_[indexOf(action)];
}

std::span<const Key> InputMap::keysOf(InputAction action) const {
    return keys_[indexOf(action)];
}

KeyTranslator::KeyTranslator(InputMap map)
    : map_(std::move(map)) {
}

void KeyTranslator::translate(KeyEvent event, std::vector<InputTransition>& transitions) {
    bool& down = keyDown_[indexOf(event.key)];
    if (down == event.down) {
        return; // key repeat, or a change the translator has already seen (srs.fr.5.24)
    }
    down = event.down;
    bool& ignored = ignored_[indexOf(event.key)];
    const bool unheard = event.down ? !listening_ : ignored;
    ignored = event.down && unheard;
    if (unheard) {
        return;
    }
    for (std::size_t i = 0; i < inputActionCount; ++i) {
        const auto action = static_cast<InputAction>(i);
        const std::span<const Key> keys = map_.keysOf(action);
        if (std::find(keys.begin(), keys.end(), event.key) == keys.end()) {
            continue;
        }
        std::uint8_t& held = keysHeld_[i];
        if (event.down) {
            if (held++ == 0) {
                transitions.push_back(InputTransition{action, true});
            }
        } else if (--held == 0) {
            transitions.push_back(InputTransition{action, false});
        }
    }
}

void KeyTranslator::stopListening(std::vector<InputTransition>& transitions) {
    if (!listening_) {
        return;
    }
    listening_ = false;
    ignored_ = keyDown_;
    keysHeld_.fill(0);
    transitions.push_back(InputTransition::focusLostMarker());
}

void KeyTranslator::listen() {
    listening_ = true;
}

void KeyTranslator::reset(bool listening) {
    listening_ = listening;
    keyDown_.fill(false);
    ignored_.fill(false);
    keysHeld_.fill(0);
}

} // namespace engine
