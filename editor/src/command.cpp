#include "editor/command.hpp"

#include <array>
#include <cstddef>

namespace editor {

namespace {

// Indexed by Key, in the order of its enumerators.
constexpr std::array<const char*, 31> keyNames = {
    "A", "B", "C", "D", "E", "F", "G", "H", "N", "O", "P",  "Q",  "R",   "S",   "T",     "V",
    "W", "X", "Y", "Z", "1", "2", "3", "4", "5", "6", "F2", "F4", "Del", "Esc", "Space",
};

} // namespace

Platform currentPlatform() {
#if defined(__APPLE__)
    return Platform::MacOS;
#else
    return Platform::Windows;
#endif
}

std::string shortcutText(const Shortcut& shortcut, Platform platform) {
    std::string text;
    if (shortcut.ctrl) {
        text += platform == Platform::MacOS ? "Cmd+" : "Ctrl+";
    }
    if (shortcut.shift) {
        text += "Shift+";
    }
    if (shortcut.alt) {
        text += "Alt+";
    }
    text += keyNames.at(static_cast<std::size_t>(shortcut.key));
    return text;
}

bool Command::isEnabled() const {
    return enabled && run && enabled();
}

std::string Command::shownLabel() const {
    return labelSource ? labelSource() : label;
}

std::optional<Shortcut> Command::shortcutOn(Platform platform) const {
    if (platform == Platform::MacOS && macosShortcut) {
        return macosShortcut;
    }
    return shortcut;
}

bool shortcutActs(const Command& command, Platform platform, const ShortcutFocus& focus) {
    const std::optional<Shortcut> shortcut = command.shortcutOn(platform);
    if (!shortcut || focus.dialogOpen) {
        return false;
    }
    const bool plainKey = !shortcut->ctrl && !shortcut->alt;
    if (plainKey && (focus.gameHasKeyboard || focus.menuOpen)) {
        return false;
    }
    return (!command.actsOnFocusedPanel || command.actsOnFocusedPanel()) && command.isEnabled();
}

} // namespace editor
