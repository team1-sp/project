// The shortcut reference (US-34.2; srs.fr.34.6, 34.7), without a window.
#include <algorithm>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "editor/main_menu.hpp"
#include "editor/shortcut_reference.hpp"

namespace {

using editor::Platform;
using editor::ShortcutGroup;
using editor::ShortcutRow;

class NoActions final : public editor::IEditorActions {
public:
    void exit() override {}
    void showPanel(editor::Panel /*panel*/) override {}
    void openAssistant() override {}
    void toggleAssistant() override {}
    [[nodiscard]] bool canAskAboutSelection() const override { return false; }
    void askAboutSelection() override {}
    [[nodiscard]] bool canDiagnoseLastRun() const override { return false; }
    void diagnoseLastRun() override {}
    void openAiPrivacySettings() override {}
};

std::vector<ShortcutGroup> reference(Platform platform = Platform::Windows) {
    NoActions actions;
    return editor::shortcutReference(editor::buildMainMenu(actions), editor::buildToolbar(actions),
                                     editor::buildPanelTabMenu(actions), platform);
}

// "<keys>" of the row, or "missing".
std::string keysOf(const std::vector<ShortcutGroup>& groups, const std::string& menu,
                   const std::string& name) {
    for (const ShortcutGroup& group : groups) {
        for (const ShortcutRow& row : group.rows) {
            if (group.menu == menu && row.name == name) {
                return row.keys;
            }
        }
    }
    return "missing";
}

std::vector<std::string> names(const std::vector<ShortcutGroup>& groups) {
    std::vector<std::string> result;
    for (const ShortcutGroup& group : groups) {
        for (const ShortcutRow& row : group.rows) {
            result.push_back(group.menu + ": " + row.name);
        }
    }
    return result;
}

} // namespace

TEST(ShortcutReferenceTest, Groups_AreTheMenusThenToolbarAndPanelTab) {
    std::vector<std::string> menus;
    for (const ShortcutGroup& group : reference()) {
        menus.push_back(group.menu);
        EXPECT_FALSE(group.rows.empty()) << group.menu;
    }
    EXPECT_EQ(menus,
              (std::vector<std::string>{"File", "Edit", "Assets", "Entity", "Component", "Run",
                                        "AI", "Window", "Help", "Toolbar", "Panel tab"}));
}

TEST(ShortcutReferenceTest, Commands_ShowTheirKeysAlsoFromSubmenusAndWithoutAShortcut) {
    const std::vector<ShortcutGroup> groups = reference();
    EXPECT_EQ(keysOf(groups, "File", "Save As..."), "Ctrl+Shift+S");
    EXPECT_EQ(keysOf(groups, "Window", "General > Console"), "Ctrl+6");
    EXPECT_EQ(keysOf(groups, "Entity", "Create Empty"), "Ctrl+Shift+N");
    EXPECT_EQ(keysOf(groups, "Help", "About Aegis"), "");
    EXPECT_EQ(keysOf(groups, "Toolbar", "Move"), "W");
    EXPECT_EQ(keysOf(groups, "Panel tab", "Maximize"), "Shift+Space");
    EXPECT_EQ(keysOf(groups, "Window", "Fullscreen"), "F11"); // srs.fr.14.43: no menu item
}

// The toolbar's Play, Pause and Step are the Run menu's commands (srs.fr.17.16).
TEST(ShortcutReferenceTest, RunCommands_AreListedOnce) {
    const std::vector<ShortcutGroup> groups = reference();
    EXPECT_EQ(keysOf(groups, "Run", "Play"), "Ctrl+P");
    EXPECT_EQ(keysOf(groups, "Toolbar", "Play"), "missing");
}

TEST(ShortcutReferenceTest, CommandsNotBuiltYet_AreMarked) {
    for (const ShortcutGroup& group : reference()) {
        for (const ShortcutRow& row : group.rows) {
            if (row.name == "Save") {
                EXPECT_TRUE(row.isBuilt);
            } else if (row.name == "Cut") {
                EXPECT_FALSE(row.isBuilt);
            }
        }
    }
}

// srs.fr.14.6.
TEST(ShortcutReferenceTest, OnMacOS_ShowsTheMacKeys) {
    const std::vector<ShortcutGroup> groups = reference(Platform::MacOS);
    EXPECT_EQ(keysOf(groups, "File", "Exit"), "Cmd+Q");
    EXPECT_EQ(keysOf(groups, "File", "Save"), "Cmd+S");
}

// srs.fr.34.7.
TEST(ShortcutReferenceTest, Search_MatchesNameOrKeyIgnoringCase) {
    const std::vector<ShortcutGroup> groups = reference();
    EXPECT_EQ(names(editor::matchingShortcuts(groups, "frame sel")),
              std::vector<std::string>{"Edit: Frame Selected"});
    EXPECT_EQ(names(editor::matchingShortcuts(groups, " ctrl+w ")),
              std::vector<std::string>{"Panel tab: Close Tab"});
    EXPECT_TRUE(editor::matchingShortcuts(groups, "no such command").empty());
    EXPECT_EQ(names(editor::matchingShortcuts(groups, "  ")), names(groups));
}
