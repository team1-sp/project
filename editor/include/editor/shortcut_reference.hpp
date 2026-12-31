#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "editor/command.hpp"
#include "editor/main_menu.hpp"

namespace editor {

// One command of the shortcut reference (F-15).
struct ShortcutRow {
    std::string name;    // with its submenus: "General > Console"
    std::string keys;    // empty: the command has no shortcut
    bool isBuilt = true; // false: the feature behind the command is not built yet
};

struct ShortcutGroup {
    std::string menu;
    std::vector<ShortcutRow> rows;
};

// Every command and its shortcut on `platform`, grouped by menu (srs.fr.34.6): the menu bar's
// menus, then the toolbar's own commands and the panel tab menu. Lists that change, such as File >
// Open Recent, are left out.
[[nodiscard]] std::vector<ShortcutGroup>
shortcutReference(const std::vector<Menu>& menus, const std::vector<Command>& toolbar,
                  const std::vector<MenuEntry>& panelTabMenu, Platform platform);

// The commands whose name or keys contain `search`, ignoring letter case and the spaces around it
// (srs.fr.34.7). Groups without one are left out.
[[nodiscard]] std::vector<ShortcutGroup> matchingShortcuts(const std::vector<ShortcutGroup>& groups,
                                                           std::string_view search);

} // namespace editor
