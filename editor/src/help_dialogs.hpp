#pragma once

#include <array>
#include <string>
#include <vector>

#include "editor/shortcut_reference.hpp"

namespace editor {

// Draws `groups` as a table per menu: the commands on the left and their keys on the right. A
// command that is not built yet is muted, as in the menus (srs.fr.14.5).
void drawShortcutGroups(const std::vector<ShortcutGroup>& groups);

// The dialogs of the Help menu (US-34.2): the shortcut reference (F-15) and About Aegis (F-14).
class HelpDialogs {
public:
    void openShortcuts() { shortcutsPending_ = true; }
    void openAbout() { aboutPending_ = true; }

    // Draws the dialog that is open, if any. Returns true when the user clicked Edit in Preferences
    // (srs.fr.34.8), which is disabled without `canEdit`.
    [[nodiscard]] bool draw(const std::vector<ShortcutGroup>& shortcuts, bool canEdit);

private:
    [[nodiscard]] bool drawShortcuts(const std::vector<ShortcutGroup>& shortcuts, bool canEdit);
    void drawAbout();

    bool shortcutsPending_ = false;
    bool aboutPending_ = false;
    std::array<char, 65> search_{};
    std::vector<std::string> aboutLines_;
};

} // namespace editor
