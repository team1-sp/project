#pragma once

#include <functional>
#include <optional>
#include <string>

namespace editor {

// The operating systems the Editor runs on (DEC-029). Keyboard shortcuts read differently on
// each (srs.fr.14.6).
enum class Platform {
    Windows,
    MacOS,
};

// The platform this Editor was built for.
[[nodiscard]] Platform currentPlatform();

// The keys that Editor shortcuts use with or without modifiers.
enum class Key {
    // clang-format off
    A, B, C, D, E, F, G, H, N, O, P, Q, R, S, T, V, W, X, Y, Z,
    Digit1, Digit2, Digit3, Digit4, Digit5, Digit6,
    F2, F4, Delete, Escape, Space,
    // clang-format on
};

// A keyboard shortcut as the Windows Editor writes it. `ctrl` stands for Cmd on macOS
// (srs.fr.14.6).
struct Shortcut {
    Key key = Key::A;
    bool ctrl = false;
    bool shift = false;
    bool alt = false;
};

// The shortcut as menus show it on `platform`: "Ctrl+Shift+S" on Windows and "Cmd+Shift+S" on
// macOS (srs.fr.14.6).
[[nodiscard]] std::string shortcutText(const Shortcut& shortcut, Platform platform);

// Something the user can choose in a menu or on the toolbar.
struct Command {
    std::string label;
    // Empty when the command has no shortcut.
    std::optional<Shortcut> shortcut;
    // Replaces `shortcut` on macOS, where some commands use another key (File > Exit is Cmd+Q,
    // srs.fr.15.15).
    std::optional<Shortcut> macosShortcut;
    // The condition under which the command is enabled. Empty when the feature behind the
    // command is not built yet, which keeps it disabled.
    std::function<bool()> enabled;
    // What choosing the command does.
    std::function<void()> run;
    // For a command whose label changes, such as "Undo Move Player" (srs.fr.16.4): called each
    // time the label is shown, in place of `label`. `label` stays its stable name.
    std::function<std::string()> labelSource;
    // For a command that switches something on and off: whether it is on, which its menu item shows
    // with a check mark.
    std::function<bool()> checked;
    // For a command that says why it is disabled: the tooltip to show then, or an empty string.
    std::function<std::string()> disabledReason;
    // For a command whose shortcut acts on the panel that has the focus (srs.fr.14.39): whether
    // that is a panel it can act on. Menus and buttons don't ask. Empty: the shortcut acts in every
    // panel.
    std::function<bool()> actsOnFocusedPanel;

    // True when the command can be chosen now. A disabled command is drawn in muted text and
    // with no hover effect (srs.fr.14.5).
    [[nodiscard]] bool isEnabled() const;
    // The label to show now.
    [[nodiscard]] std::string shownLabel() const;
    // The shortcut on `platform`, if the command has one there.
    [[nodiscard]] std::optional<Shortcut> shortcutOn(Platform platform) const;
};

// Where the keyboard is when a shortcut is pressed. Text fields aren't here: Dear ImGui gives them
// plain keys and Ctrl+Z, Y, X, C, V and A before any shortcut (srs.fr.14.37, 14.38).
struct ShortcutFocus {
    bool dialogOpen = false;      // a modal dialog
    bool menuOpen = false;        // a menu or another popup
    bool gameHasKeyboard = false; // the Game view captures it in Play mode (srs.fr.20.8)
};

// Whether `command`'s shortcut acts now on `platform`: it has one, it is enabled, and
//   no modal dialog is open (srs.fr.14.40),
//   a key without Ctrl, Alt or Cmd is not the game's (srs.fr.14.41) and no menu is open,
//   the focused panel is one the command acts on (srs.fr.14.39).
[[nodiscard]] bool shortcutActs(const Command& command, Platform platform,
                                const ShortcutFocus& focus);

} // namespace editor
