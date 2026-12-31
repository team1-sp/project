#include "editor/shortcut_reference.hpp"

#include <algorithm>
#include <cctype>
#include <optional>
#include <utility>

namespace editor {

namespace {

ShortcutRow rowOf(const Command& command, const std::string& path, Platform platform) {
    ShortcutRow row;
    row.name = path + command.label;
    if (const std::optional<Shortcut> shortcut = command.shortcutOn(platform)) {
        row.keys = shortcutText(*shortcut, platform);
    }
    row.isBuilt = command.enabled && command.run;
    return row;
}

void addRows(const std::vector<MenuEntry>& entries, const std::string& path, Platform platform,
             std::vector<ShortcutRow>& rows) {
    for (const MenuEntry& entry : entries) {
        if (entry.isSubmenu) {
            addRows(entry.submenu, path + entry.command.label + " > ", platform, rows);
        } else {
            rows.push_back(rowOf(entry.command, path, platform));
        }
    }
}

std::string lowerCase(std::string_view text) {
    std::string result(text);
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

} // namespace

std::vector<ShortcutGroup> shortcutReference(const std::vector<Menu>& menus,
                                             const std::vector<Command>& toolbar,
                                             const std::vector<MenuEntry>& panelTabMenu,
                                             Platform platform) {
    std::vector<ShortcutGroup> groups;
    std::vector<std::string> runCommands;
    for (const Menu& menu : menus) {
        ShortcutGroup group{menu.title, {}};
        addRows(menu.entries, "", platform, group.rows);
        if (menu.title == "Run") {
            for (const ShortcutRow& row : group.rows) {
                runCommands.push_back(row.name);
            }
        } else if (menu.title == "Window") {
            // The Editor's window key (srs.fr.14.43, DEC-201.2), which has no menu item.
            group.rows.push_back(ShortcutRow{"Fullscreen", "F11", true});
        }
        groups.push_back(std::move(group));
    }

    ShortcutGroup tools{"Toolbar", {}};
    for (const Command& command : toolbar) {
        // Play, Pause and Step are the Run menu's commands (srs.fr.17.16).
        if (std::find(runCommands.begin(), runCommands.end(), command.label) == runCommands.end()) {
            tools.rows.push_back(rowOf(command, "", platform));
        }
    }
    groups.push_back(std::move(tools));

    ShortcutGroup panelTab{"Panel tab", {}};
    addRows(panelTabMenu, "", platform, panelTab.rows);
    groups.push_back(std::move(panelTab));
    return groups;
}

std::vector<ShortcutGroup> matchingShortcuts(const std::vector<ShortcutGroup>& groups,
                                             std::string_view search) {
    const std::size_t first = search.find_first_not_of(' ');
    if (first == std::string_view::npos) {
        return groups;
    }
    const std::string wanted =
        lowerCase(search.substr(first, search.find_last_not_of(' ') - first + 1));
    std::vector<ShortcutGroup> result;
    for (const ShortcutGroup& group : groups) {
        ShortcutGroup matching{group.menu, {}};
        for (const ShortcutRow& row : group.rows) {
            if (lowerCase(row.name).find(wanted) != std::string::npos ||
                lowerCase(row.keys).find(wanted) != std::string::npos) {
                matching.rows.push_back(row);
            }
        }
        if (!matching.rows.empty()) {
            result.push_back(std::move(matching));
        }
    }
    return result;
}

} // namespace editor
