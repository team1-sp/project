#pragma once

#include <cstddef>
#include <cstdint>

namespace engine {

// A keyboard key an Input Map can bind (srs.fr.5.22, 5.28). engine/core names keys itself; the
// window maps the graphics framework's key codes to these (R-4).
enum class Key : std::uint8_t {
    A,
    B,
    C,
    D,
    E,
    F,
    G,
    H,
    I,
    J,
    K,
    L,
    M,
    N,
    O,
    P,
    Q,
    R,
    S,
    T,
    U,
    V,
    W,
    X,
    Y,
    Z,
    Digit0,
    Digit1,
    Digit2,
    Digit3,
    Digit4,
    Digit5,
    Digit6,
    Digit7,
    Digit8,
    Digit9,
    Space,
    Enter,
    Tab,
    Backspace,
    Escape,
    Up,
    Down,
    Left,
    Right,
    LeftShift,
    RightShift,
    LeftControl,
    RightControl,
    LeftAlt,
    RightAlt,
};

inline constexpr std::size_t keyCount = static_cast<std::size_t>(Key::RightAlt) + 1;

// The key's name as the Input tab and logs show it: "W", "0", "Space", "Up Arrow", "Left Shift".
[[nodiscard]] const char* keyName(Key key);

// One change of a key in a render frame: it went down or up. Operating-system key repeat gives
// no change (srs.fr.5.24). The window losing and getting back keyboard focus (srs.fr.5.8, 5.9) are
// events of the same list, so that their place among the key changes is kept; they name no key.
enum class KeyEventKind : std::uint8_t { Key, FocusLost, FocusReturned };
struct KeyEvent {
    Key key = Key::A;
    bool down = false;
    KeyEventKind kind = KeyEventKind::Key;

    friend bool operator==(const KeyEvent&, const KeyEvent&) = default;
};

} // namespace engine
