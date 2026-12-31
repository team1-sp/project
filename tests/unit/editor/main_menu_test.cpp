// Editor main window tests (US-14.1; srs.fr.14.2 to 14.6). They use the window-free menu model
// and session, so they need neither raylib nor Dear ImGui.
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "editor/command.hpp"
#include "editor/editor_session.hpp"
#include "editor/main_menu.hpp"

namespace {

using editor::Key;
using editor::Menu;
using editor::MenuEntry;
using editor::Panel;
using editor::Platform;
using editor::Shortcut;

class RecordingActions final : public editor::IEditorActions {
public:
    void exit() override { calls.push_back("exit"); }
    [[nodiscard]] bool canOpenScenes() const override { return projectOpen; }
    void newScene() override { calls.push_back("new scene"); }
    void openScene() override { calls.push_back("open scene"); }
    [[nodiscard]] std::vector<std::string> recentScenes() const override { return recent; }
    void openRecentScene(const std::string& name) override { calls.push_back("recent " + name); }
    [[nodiscard]] bool canSaveScene() const override { return sceneLoaded; }
    void saveScene() override { calls.push_back("save"); }
    void saveSceneAs() override { calls.push_back("save as"); }
    [[nodiscard]] bool canUndo() const override { return !undoName.empty(); }
    [[nodiscard]] std::string undoLabel() const override { return "Undo " + undoName; }
    void undo() override { calls.push_back("undo"); }
    [[nodiscard]] bool canRedo() const override { return false; }
    void redo() override { calls.push_back("redo"); }
    [[nodiscard]] bool canCreateEntity() const override { return sceneLoaded; }
    void createEntity(editor::NewEntityKind kind) override {
        calls.push_back(std::string("create ") + editor::menuLabel(kind));
    }
    [[nodiscard]] bool canSetCameraTarget() const override { return entitySelected && hasCamera; }
    [[nodiscard]] std::string cameraTargetProblem() const override {
        return hasCamera ? "" : "No enabled camera";
    }
    void setSelectedAsCameraTarget() override { calls.push_back("camera target"); }
    [[nodiscard]] bool canMoveSprite() const override { return entitySelected; }
    [[nodiscard]] bool isEntityPanelActive() const override { return entityPanelActive; }
    [[nodiscard]] bool canDeleteSelection() const override { return entitySelected; }
    void deleteSelection() override { calls.push_back("delete"); }
    [[nodiscard]] bool canRenameSelection() const override { return entitySelected; }
    void renameSelection() override { calls.push_back("rename"); }
    [[nodiscard]] bool canSelectAll() const override { return entitySelected; }
    void selectAll() override { calls.push_back("select all"); }
    [[nodiscard]] bool canFrameSelection() const override { return entitySelected; }
    void frameSelection() override { calls.push_back("frame"); }
    [[nodiscard]] bool canFind() const override { return entitySelected; }
    void find() override { calls.push_back("find"); }
    void moveSelectedSprite(editor::SpriteEnd end) override {
        calls.push_back(end == editor::SpriteEnd::Front ? "to front" : "to back");
    }
    void showPanel(Panel panel) override {
        calls.push_back(std::string("show ") + editor::panelName(panel));
    }
    [[nodiscard]] std::optional<Panel> activePanel() const override { return active; }
    [[nodiscard]] bool isPanelMaximized() const override { return maximized; }
    void toggleMaximizedPanel() override { maximized = !maximized; }
    void closePanel() override { calls.push_back("close panel"); }
    void addPanelTab(Panel added) override {
        calls.push_back(std::string("add tab ") + editor::panelName(added));
    }
    [[nodiscard]] bool canLockPanel() const override { return active == Panel::Inspector; }
    [[nodiscard]] bool isPanelLocked() const override { return locked; }
    void togglePanelLock() override { locked = !locked; }
    void resetLayout() override { calls.push_back("reset layout"); }
    void openAssistant() override { calls.push_back("open assistant"); }
    void toggleAssistant() override {
        assistantOpen = !assistantOpen;
        calls.push_back("toggle assistant");
    }
    [[nodiscard]] bool canAskAboutSelection() const override { return selectionAvailable; }
    void askAboutSelection() override { calls.push_back("ask selection"); }
    [[nodiscard]] bool canDiagnoseLastRun() const override { return runAvailable; }
    void diagnoseLastRun() override { calls.push_back("diagnose run"); }
    void openAiPrivacySettings() override { calls.push_back("open AI settings"); }
    [[nodiscard]] bool canOpenPreferences() const override { return preferencesAvailable; }
    void openPreferences() override { calls.push_back("open preferences"); }
    [[nodiscard]] bool canOpenWebPage() const override { return browserAvailable; }
    void openWebPage(const std::string& url) override { calls.push_back("web " + url); }
    void openShortcutReference() override { calls.push_back("open shortcuts"); }
    void openAbout() override { calls.push_back("open about"); }
    [[nodiscard]] bool canUseTransformTools() const override { return sceneLoaded; }
    [[nodiscard]] editor::TransformToolState transformTools() const override { return tools; }
    void chooseTransformTool(editor::TransformTool tool) override { tools.tool = tool; }
    void toggleGizmoOrigin() override { tools.origin = editor::toggled(tools.origin); }
    void toggleGizmoAxes() override { tools.axes = editor::toggled(tools.axes); }
    void toggleGridSnap() override { tools.snap = !tools.snap; }
    [[nodiscard]] bool canUseComponentMenu() const override { return entitySelected; }
    [[nodiscard]] bool canAddComponent(const std::string& typeName) const override {
        return entitySelected && typeName != "AudioSource" && typeName != "Inventory";
    }
    void addComponent(const std::string& typeName) override { calls.push_back("add " + typeName); }
    void openComponentPicker() override { calls.push_back("open picker"); }

    std::vector<std::string> calls;
    std::optional<Panel> active;
    bool maximized = false;
    bool locked = false;
    editor::TransformToolState tools;
    std::vector<std::string> recent;
    std::string undoName;
    bool projectOpen = false;
    bool sceneLoaded = false;
    bool selectionAvailable = false;
    bool runAvailable = false;
    bool assistantOpen = false;
    bool preferencesAvailable = false;
    bool browserAvailable = false;
    bool entitySelected = false;
    bool hasCamera = false;
    bool entityPanelActive = false;
};

const Menu& menuTitled(const std::vector<Menu>& menus, const char* title) {
    for (const Menu& menu : menus) {
        if (menu.title == title) {
            return menu;
        }
    }
    ADD_FAILURE() << "no menu " << title;
    return menus.front();
}

const MenuEntry& entryLabelled(const std::vector<MenuEntry>& entries, const char* label) {
    for (const MenuEntry& entry : entries) {
        if (entry.command.label == label) {
            return entry;
        }
    }
    ADD_FAILURE() << "no entry " << label;
    return entries.front();
}

// Every command in `entries` and their submenus, depth first.
void collectCommands(const std::vector<MenuEntry>& entries,
                     std::vector<const editor::Command*>& commands) {
    for (const MenuEntry& entry : entries) {
        if (entry.isSubmenu) {
            collectCommands(entry.submenu, commands);
        } else {
            commands.push_back(&entry.command);
        }
    }
}

} // namespace

// srs.fr.14.4: the menu bar holds these nine menus, in this order (D-01 to D-09).
TEST(MainMenuTest, MenuBar_HoldsTheNineMenusInOrder) {
    RecordingActions actions;

    const std::vector<Menu> menus = editor::buildMainMenu(actions);

    std::vector<std::string> titles;
    for (const Menu& menu : menus) {
        titles.push_back(menu.title);
        EXPECT_FALSE(menu.entries.empty()) << menu.title;
    }
    EXPECT_EQ(titles, (std::vector<std::string>{"File", "Edit", "Assets", "Entity", "Component",
                                                "Run", "AI", "Window", "Help"}));
}

// srs.fr.14.5: only implemented items are enabled. Selection and run commands stay disabled
// until their corresponding state exists.
TEST(MainMenuTest, ItemsNotBuiltYet_AreDisabled) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);

    std::vector<std::string> enabled;
    for (const Menu& menu : menus) {
        std::vector<const editor::Command*> commands;
        collectCommands(menu.entries, commands);
        for (const editor::Command* command : commands) {
            if (command->isEnabled()) {
                enabled.push_back(menu.title + " > " + command->label);
            }
        }
    }

    EXPECT_EQ(enabled,
              (std::vector<std::string>{
                  "File > Exit", "Edit > Project Settings...", "AI > Open Assistant",
                  "AI > AI Settings...", "Window > Scene", "Window > Game", "Window > Hierarchy",
                  "Window > Inspector", "Window > Project", "Window > Console", "Window > Systems",
                  "Help > Keyboard Shortcuts", "Help > About Aegis"}));
}

// File > Exit and Window > General call the Editor's actions.
TEST(MainMenuTest, EnabledItems_CallTheirActions) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const Menu& window = menuTitled(menus, "Window");
    const MenuEntry& general = entryLabelled(window.entries, "General");

    entryLabelled(menuTitled(menus, "File").entries, "Exit").command.run();
    entryLabelled(general.submenu, "Console").command.run();
    entryLabelled(general.submenu, "Scene").command.run();

    EXPECT_EQ(actions.calls, (std::vector<std::string>{"exit", "show Console", "show Scene"}));
}

TEST(MainMenuTest, AiContextCommandsFollowSelectionAndRunAvailability) {
    RecordingActions actions;
    std::vector<Menu> menus = editor::buildMainMenu(actions);
    const Menu& ai = menuTitled(menus, "AI");
    const editor::Command& ask = entryLabelled(ai.entries, "Ask about Selection").command;
    const editor::Command& diagnose = entryLabelled(ai.entries, "Diagnose Last Run").command;

    EXPECT_FALSE(ask.isEnabled());
    EXPECT_FALSE(diagnose.isEnabled());

    actions.selectionAvailable = true;
    actions.runAvailable = true;
    EXPECT_TRUE(ask.isEnabled());
    EXPECT_TRUE(diagnose.isEnabled());
    ask.run();
    diagnose.run();
    EXPECT_EQ(actions.calls, (std::vector<std::string>{"ask selection", "diagnose run"}));
}

TEST(MainMenuTest, AiOpenAndSettingsCommandsCallTheirEditorActions) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const Menu& ai = menuTitled(menus, "AI");

    entryLabelled(ai.entries, "Open Assistant").command.run();
    entryLabelled(ai.entries, "AI Settings...").command.run();

    EXPECT_EQ(actions.calls, (std::vector<std::string>{"open assistant", "open AI settings"}));
}

TEST(MainMenuTest, ProjectAndAiSettingsUseTheSameAvailableAction) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);

    const editor::Command& projectSettings =
        entryLabelled(menuTitled(menus, "Edit").entries, "Project Settings...").command;
    const editor::Command& aiSettings =
        entryLabelled(menuTitled(menus, "AI").entries, "AI Settings...").command;
    ASSERT_TRUE(projectSettings.isEnabled());
    ASSERT_TRUE(aiSettings.isEnabled());
    projectSettings.run();
    aiSettings.run();
    EXPECT_EQ(actions.calls, (std::vector<std::string>{"open AI settings", "open AI settings"}));
}

// srs.fr.14.46 (was srs.fr.14.46), DEC-201.5, DEC-84.8: Edit > Preferences... on Ctrl+Shift+E opens
// Preferences once the Editor keeps them.
TEST(MainMenuTest, Preferences_OnCtrlShiftEFollowsItsAction) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const editor::Command& preferences =
        entryLabelled(menuTitled(menus, "Edit").entries, "Preferences...").command;

    EXPECT_FALSE(preferences.isEnabled());
    ASSERT_TRUE(preferences.shortcut.has_value());
    EXPECT_EQ(editor::shortcutText(*preferences.shortcut, Platform::Windows), "Ctrl+Shift+E");

    actions.preferencesAvailable = true;
    ASSERT_TRUE(preferences.isEnabled());
    preferences.run();
    EXPECT_EQ(actions.calls, (std::vector<std::string>{"open preferences"}));
}

// srs.fr.14.22, 14.23: Window > General lists the panels in order, on Ctrl+1 to Ctrl+6.
TEST(MainMenuTest, WindowGeneral_ListsPanelsOnCtrlOneToSix) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const MenuEntry& general = entryLabelled(menuTitled(menus, "Window").entries, "General");

    std::vector<std::string> items;
    for (const MenuEntry& entry : general.submenu) {
        items.push_back(entry.command.label + " " +
                        editor::shortcutText(*entry.command.shortcut, Platform::Windows));
    }
    EXPECT_EQ(items,
              (std::vector<std::string>{"Scene Ctrl+1", "Game Ctrl+2", "Hierarchy Ctrl+3",
                                        "Inspector Ctrl+4", "Project Ctrl+5", "Console Ctrl+6"}));
}

// File > Open Recent is a submenu with no entries while there is no recent scene, so it is drawn
// disabled.
TEST(MainMenuTest, OpenRecentWithoutRecentScenes_IsEmptySubmenu) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);

    const MenuEntry& openRecent = entryLabelled(menuTitled(menus, "File").entries, "Open Recent");

    EXPECT_TRUE(openRecent.isSubmenu);
    EXPECT_TRUE(openRecent.submenu.empty());
    ASSERT_TRUE(openRecent.submenuSource);
    EXPECT_TRUE(openRecent.submenuSource().empty());
}

// srs.fr.15.4: Open Recent lists the recent scenes in order, and each opens its scene.
TEST(MainMenuTest, OpenRecentWithRecentScenes_ListsAndOpensThem) {
    RecordingActions actions;
    actions.recent = {"Assets/B.scene", "Assets/A.scene"};
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const MenuEntry& openRecent = entryLabelled(menuTitled(menus, "File").entries, "Open Recent");

    const std::vector<MenuEntry> entries = openRecent.submenuSource();
    ASSERT_EQ(entries.size(), 2U);
    EXPECT_EQ(entries[0].command.label, "Assets/B.scene");
    entries[1].command.run();
    EXPECT_EQ(actions.calls, std::vector<std::string>{"recent Assets/A.scene"});
}

// US-15.1: New Scene and Open Scene need a project; Save and Save As need a loaded scene.
TEST(MainMenuTest, SceneCommands_FollowProjectAndScene) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const std::vector<MenuEntry>& file = menuTitled(menus, "File").entries;
    const editor::Command& newScene = entryLabelled(file, "New Scene").command;
    const editor::Command& save = entryLabelled(file, "Save").command;
    const editor::Command& saveAs = entryLabelled(file, "Save As...").command;
    const editor::Command& open = entryLabelled(file, "Open Scene...").command;

    EXPECT_FALSE(newScene.isEnabled());
    EXPECT_FALSE(open.isEnabled());
    EXPECT_FALSE(save.isEnabled());
    actions.projectOpen = true;
    EXPECT_TRUE(newScene.isEnabled());
    EXPECT_TRUE(open.isEnabled());
    EXPECT_FALSE(save.isEnabled());
    actions.sceneLoaded = true;
    EXPECT_TRUE(save.isEnabled());
    EXPECT_TRUE(saveAs.isEnabled());

    newScene.run();
    open.run();
    save.run();
    saveAs.run();
    EXPECT_EQ(actions.calls,
              (std::vector<std::string>{"new scene", "open scene", "save", "save as"}));
    EXPECT_EQ(editor::shortcutText(*newScene.shortcut, Platform::Windows), "Ctrl+N");
    EXPECT_EQ(editor::shortcutText(*saveAs.shortcut, Platform::Windows), "Ctrl+Shift+S");
}

// srs.fr.14.5: with no scene to play, only the AI Assistant toolbar control is enabled.
TEST(MainMenuTest, Toolbar_OnlyAssistantIsEnabled) {
    RecordingActions actions;
    const std::vector<editor::Command> toolbar = editor::buildToolbar(actions);

    ASSERT_FALSE(toolbar.empty());
    for (std::size_t i = 0; i + 1 < toolbar.size(); ++i) {
        EXPECT_FALSE(toolbar[i].isEnabled()) << toolbar[i].label;
    }
    EXPECT_TRUE(toolbar.back().isEnabled());
    EXPECT_EQ(editor::shortcutText(*toolbar.back().shortcut, Platform::Windows), "Ctrl+Shift+A");
}

// srs.fr.17.1 to 17.5: each tool button, and its key, chooses its tool once a scene is loaded
// (DEC-84.5).
TEST(MainMenuTest, Toolbar_ToolButtonsChooseTheirToolWithASceneLoaded) {
    RecordingActions actions;
    const std::vector<editor::Command> toolbar = editor::buildToolbar(actions);
    ASSERT_EQ(toolbar.size(), 12U);
    actions.sceneLoaded = true;

    const std::vector<std::pair<editor::TransformTool, const char*>> tools = {
        {editor::TransformTool::Hand, "Q"},   {editor::TransformTool::Move, "W"},
        {editor::TransformTool::Rotate, "E"}, {editor::TransformTool::Scale, "R"},
        {editor::TransformTool::Rect, "T"},
    };
    for (std::size_t i = 0; i < tools.size(); ++i) {
        EXPECT_TRUE(toolbar[i].isEnabled()) << toolbar[i].label;
        EXPECT_EQ(editor::shortcutText(*toolbar[i].shortcut, Platform::Windows), tools[i].second);
        toolbar[i].run();
        EXPECT_EQ(actions.tools.tool, tools[i].first) << toolbar[i].label;
    }
}

// srs.fr.17.6 to 17.8: the toggles flip their option, and Pivot/Center and Global/Local flip
// their label.
TEST(MainMenuTest, Toolbar_TogglesFlipTheOptionAndTheLabel) {
    RecordingActions actions;
    const std::vector<editor::Command> toolbar = editor::buildToolbar(actions);
    actions.sceneLoaded = true;
    const editor::Command& origin = toolbar[5];
    const editor::Command& axes = toolbar[6];
    const editor::Command& snap = toolbar[7];

    EXPECT_EQ(origin.shownLabel(), "Pivot");
    EXPECT_EQ(editor::shortcutText(*origin.shortcut, Platform::Windows), "Z");
    origin.run();
    EXPECT_EQ(actions.tools.origin, editor::GizmoOrigin::Center);
    EXPECT_EQ(origin.shownLabel(), "Center");
    EXPECT_EQ(origin.label, "Pivot"); // the stable name stays
    origin.run();
    EXPECT_EQ(origin.shownLabel(), "Pivot");

    EXPECT_EQ(axes.shownLabel(), "Global");
    EXPECT_EQ(editor::shortcutText(*axes.shortcut, Platform::Windows), "X");
    axes.run();
    EXPECT_EQ(actions.tools.axes, editor::GizmoAxes::Local);
    EXPECT_EQ(axes.shownLabel(), "Local");

    EXPECT_EQ(editor::shortcutText(*snap.shortcut, Platform::Windows), "Ctrl+G"); // DEC-84.6
    snap.run();
    EXPECT_TRUE(actions.tools.snap);
    snap.run();
    EXPECT_FALSE(actions.tools.snap);
}

// DEC-84.6: no two different commands share a shortcut, so Snap's Ctrl+G takes no other
// command's keys. The Run menu and the toolbar share Play, Pause and Step, the same commands.
TEST(MainMenuTest, Shortcuts_BelongToOneCommandEach) {
    RecordingActions actions;
    std::map<std::string, std::set<std::string>> labelsByShortcut;
    std::function<void(const std::vector<MenuEntry>&)> collect = [&](const std::vector<MenuEntry>&
                                                                         entries) {
        for (const MenuEntry& entry : entries) {
            if (entry.command.shortcut) {
                labelsByShortcut[editor::shortcutText(*entry.command.shortcut, Platform::Windows)]
                    .insert(entry.command.label);
            }
            collect(entry.submenu);
        }
    };
    for (const Menu& menu : editor::buildMainMenu(actions)) {
        collect(menu.entries);
    }
    collect(editor::buildPanelTabMenu(actions));
    for (const editor::Command& command : editor::buildToolbar(actions)) {
        if (command.shortcut) {
            labelsByShortcut[editor::shortcutText(*command.shortcut, Platform::Windows)].insert(
                command.label);
        }
    }
    ASSERT_EQ(labelsByShortcut.count("Ctrl+G"), 1U);
    EXPECT_EQ(labelsByShortcut["Ctrl+G"], std::set<std::string>{"Snap"});
    for (const auto& [shortcut, labels] : labelsByShortcut) {
        EXPECT_EQ(labels.size(), 1U) << shortcut;
    }
}

// srs.fr.14.6: Ctrl on Windows, Cmd in its place on macOS.
TEST(ShortcutTest, CtrlShortcuts_ReadCtrlOnWindowsAndCmdOnMacOS) {
    const Shortcut saveAs{Key::S, true, true, false};
    const Shortcut rename{Key::F2, false, false, false};
    const Shortcut step{Key::P, true, false, true};

    EXPECT_EQ(editor::shortcutText(saveAs, Platform::Windows), "Ctrl+Shift+S");
    EXPECT_EQ(editor::shortcutText(saveAs, Platform::MacOS), "Cmd+Shift+S");
    EXPECT_EQ(editor::shortcutText(step, Platform::Windows), "Ctrl+Alt+P");
    EXPECT_EQ(editor::shortcutText(step, Platform::MacOS), "Cmd+Alt+P");
    EXPECT_EQ(editor::shortcutText(rename, Platform::MacOS), "F2");
}

// srs.fr.15.15: File > Exit is Alt+F4 on Windows and Cmd+Q on macOS.
TEST(ShortcutTest, Exit_IsAltF4OnWindowsAndCmdQOnMacOS) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const editor::Command& exit = entryLabelled(menuTitled(menus, "File").entries, "Exit").command;

    EXPECT_EQ(editor::shortcutText(*exit.shortcutOn(Platform::Windows), Platform::Windows),
              "Alt+F4");
    EXPECT_EQ(editor::shortcutText(*exit.shortcutOn(Platform::MacOS), Platform::MacOS), "Cmd+Q");
}

// srs.fr.14.2: the title shows the project and the active scene, then "*" while anything has
// unsaved changes.
TEST(EditorSessionTest, MainWindowTitle_ShowsProjectSceneAndUnsavedMark) {
    constexpr const char* dash = " \xE2\x80\x94 ";
    editor::EditorSession session;
    EXPECT_EQ(session.mainWindowTitle(), "Aegis Editor 0.1");

    session.openProject("DemoGame");
    EXPECT_EQ(session.mainWindowTitle(), std::string("Aegis Editor 0.1") + dash + "DemoGame");

    session.setActiveScene("DemoScene.scene");
    const std::string saved =
        std::string("Aegis Editor 0.1") + dash + "DemoGame" + dash + "DemoScene.scene";
    EXPECT_EQ(session.mainWindowTitle(), saved);

    session.setUnsavedItems({"DemoScene.scene", "Slime.asset"});
    EXPECT_EQ(session.mainWindowTitle(), saved + "*");

    session.setUnsavedItems({});
    EXPECT_EQ(session.mainWindowTitle(), saved);
}

// srs.fr.14.3, 15.22: with nothing unsaved the Editor closes at once.
TEST(EditorSessionTest, ConfirmCloseWithNothingUnsaved_AllowsClose) {
    editor::EditorSession session;
    session.openProject("DemoGame");

    EXPECT_TRUE(session.confirmClose());
    EXPECT_FALSE(session.isUnsavedChangesDialogRequested());
}

// srs.fr.14.3, 15.22: with unsaved items the Editor stays open and asks for the Unsaved Changes
// dialog (F-01).
TEST(EditorSessionTest, ConfirmCloseWithUnsavedItems_KeepsOpenAndRequestsDialog) {
    editor::EditorSession session;
    session.openProject("DemoGame");
    session.setUnsavedItems({"DemoScene.scene"});

    EXPECT_FALSE(session.confirmClose());
    EXPECT_TRUE(session.isUnsavedChangesDialogRequested());

    session.clearUnsavedChangesDialogRequest();
    EXPECT_FALSE(session.isUnsavedChangesDialogRequested());
}

namespace {

// srs.fr.16.2 to 16.4: Edit > Undo names the change it reverts and is enabled only with a step.
TEST(MainMenuTest, Undo_NamesTheChangeAndFollowsTheHistory) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const std::vector<MenuEntry>& edit = menuTitled(menus, "Edit").entries;
    const editor::Command& undo = entryLabelled(edit, "Undo").command;
    const editor::Command& redo = entryLabelled(edit, "Redo").command;

    EXPECT_FALSE(undo.isEnabled());
    EXPECT_EQ(redo.shownLabel(), "Redo");
    actions.undoName = "Move Player";
    EXPECT_TRUE(undo.isEnabled());
    EXPECT_EQ(undo.shownLabel(), "Undo Move Player");
    EXPECT_EQ(editor::shortcutText(*undo.shortcut, Platform::Windows), "Ctrl+Z");
    EXPECT_EQ(editor::shortcutText(*redo.shortcut, Platform::Windows), "Ctrl+Y");
    undo.run();
    EXPECT_EQ(actions.calls, std::vector<std::string>{"undo"});
}

} // namespace

namespace {

class PlayActions final : public editor::IEditorActions {
public:
    void exit() override {}
    void showPanel(Panel /*panel*/) override {}
    void openAssistant() override {}
    void toggleAssistant() override {}
    [[nodiscard]] bool canAskAboutSelection() const override { return false; }
    void askAboutSelection() override {}
    [[nodiscard]] bool canDiagnoseLastRun() const override { return false; }
    void diagnoseLastRun() override {}
    void openAiPrivacySettings() override {}
    [[nodiscard]] bool canPlay() const override { return true; }
    [[nodiscard]] bool isPlaying() const override { return playing; }
    void play() override { calls.push_back("play"); }
    [[nodiscard]] bool canStep() const override { return paused; }
    void pause() override { calls.push_back("pause"); }
    void step() override { calls.push_back("step"); }

    bool playing = false;
    bool paused = false;
    std::vector<std::string> calls;
};

// srs.fr.17.16: Run > Play, Pause and Step behave like the toolbar's buttons.
TEST(MainMenuTest, RunMenuAndToolbar_PlayPauseStepCallTheSameActions) {
    PlayActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const std::vector<editor::Command> toolbar = editor::buildToolbar(actions);
    const std::vector<MenuEntry>& run = menuTitled(menus, "Run").entries;
    const editor::Command& play = entryLabelled(run, "Play").command;
    const editor::Command& pause = entryLabelled(run, "Pause").command;
    const editor::Command& step = entryLabelled(run, "Step").command;

    EXPECT_TRUE(play.isEnabled());
    EXPECT_FALSE(pause.isEnabled());
    EXPECT_FALSE(step.isEnabled());
    EXPECT_TRUE(toolbar[8].isEnabled());
    actions.playing = true;
    actions.paused = true;
    EXPECT_TRUE(pause.isEnabled());
    EXPECT_TRUE(toolbar[10].isEnabled());

    play.run();
    toolbar[8].run();
    pause.run();
    toolbar[10].run();
    step.run();
    EXPECT_EQ(actions.calls, (std::vector<std::string>{"play", "play", "pause", "step", "step"}));
    EXPECT_EQ(editor::shortcutText(*step.shortcut, Platform::Windows), "Ctrl+Alt+P");
}

} // namespace

// US-21.1: the Entity menu's creation items need a loaded scene and create their entity;
// Create Empty is on Ctrl+Shift+N (srs.fr.21.1 to 21.7).
TEST(MainMenuTest, EntityCreateItems_FollowSceneAndCreate) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const Menu& entity = menuTitled(menus, "Entity");
    const editor::Command& empty = entryLabelled(entity.entries, "Create Empty").command;
    const MenuEntry& twoD = entryLabelled(entity.entries, "2D Object");
    const MenuEntry& demo = entryLabelled(entity.entries, "Demo");

    EXPECT_EQ(editor::shortcutText(*empty.shortcut, Platform::Windows), "Ctrl+Shift+N");
    EXPECT_FALSE(empty.isEnabled());
    actions.sceneLoaded = true;
    EXPECT_TRUE(empty.isEnabled());

    std::vector<std::string> labels;
    for (const MenuEntry* sub : {&twoD, &demo}) {
        for (const MenuEntry& item : sub->submenu) {
            labels.push_back(item.command.label);
            EXPECT_TRUE(item.command.isEnabled()) << item.command.label;
        }
    }
    EXPECT_EQ(labels,
              (std::vector<std::string>{"Sprite", "Box", "Circle", "Polygon", "Camera", "Player",
                                        "Obstacle", "Collectible", "Unlockable", "Objective"}));
    empty.run();
    entryLabelled(twoD.submenu, "Circle").command.run();
    entryLabelled(demo.submenu, "Objective").command.run();
    EXPECT_EQ(actions.calls, (std::vector<std::string>{"create Create Empty", "create Circle",
                                                       "create Objective"}));
}

// US-15.2: File > Build Settings... and Build and Run (srs.fr.15.13, 15.14).
namespace {

class BuildActions final : public editor::IEditorActions {
public:
    void exit() override {}
    [[nodiscard]] bool canOpenBuildSettings() const override { return projectOpen; }
    void openBuildSettings() override { calls.push_back("build settings"); }
    [[nodiscard]] bool canBuildAndRun() const override { return sceneInBuild; }
    void buildAndRun() override { calls.push_back("build and run"); }
    void showPanel(Panel /*panel*/) override {}
    void openAssistant() override {}
    void toggleAssistant() override {}
    [[nodiscard]] bool canAskAboutSelection() const override { return false; }
    void askAboutSelection() override {}
    [[nodiscard]] bool canDiagnoseLastRun() const override { return false; }
    void diagnoseLastRun() override {}
    void openAiPrivacySettings() override {}

    std::vector<std::string> calls;
    bool projectOpen = false;
    bool sceneInBuild = false;
};

} // namespace

TEST(MainMenuTest, BuildCommands_FollowProjectAndBuildSettings) {
    BuildActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const std::vector<MenuEntry>& file = menuTitled(menus, "File").entries;
    const editor::Command& settings = entryLabelled(file, "Build Settings...").command;
    const editor::Command& buildAndRun = entryLabelled(file, "Build and Run").command;

    EXPECT_FALSE(settings.isEnabled());
    EXPECT_FALSE(buildAndRun.isEnabled());
    actions.projectOpen = true;
    EXPECT_TRUE(settings.isEnabled());
    EXPECT_FALSE(buildAndRun.isEnabled()); // no scene in the build yet
    actions.sceneInBuild = true;
    EXPECT_TRUE(buildAndRun.isEnabled());

    settings.run();
    buildAndRun.run();
    EXPECT_EQ(actions.calls, (std::vector<std::string>{"build settings", "build and run"}));
    EXPECT_EQ(editor::shortcutText(*settings.shortcut, Platform::Windows), "Ctrl+Shift+B");
    EXPECT_EQ(editor::shortcutText(*buildAndRun.shortcut, Platform::Windows), "Ctrl+B");
    EXPECT_EQ(editor::shortcutText(*buildAndRun.shortcut, Platform::MacOS), "Cmd+B");
}

// srs.fr.22.53 to 22.55: the Component menu lists the six categories and Search..., opens only
// with an entity selected, adds the chosen component and opens the picker.
TEST(MainMenuTest, ComponentMenu_ListsCategoriesAndFollowsTheSelection) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const Menu& component = menuTitled(menus, "Component");

    std::vector<std::string> labels;
    for (const MenuEntry& entry : component.entries) {
        labels.push_back(entry.command.label);
    }
    EXPECT_EQ(labels, (std::vector<std::string>{"Core", "Rendering", "Audio", "Physics", "Input",
                                                "Gameplay", "Search..."}));
    const auto itemsOf = [&component](const char* category) {
        std::vector<std::string> items;
        for (const MenuEntry& entry : entryLabelled(component.entries, category).submenu) {
            items.push_back(entry.command.label);
        }
        return items;
    };
    // Tag and layer are entity properties, not components.
    EXPECT_EQ(itemsOf("Core"), (std::vector<std::string>{"Position", "Velocity"}));
    EXPECT_EQ(itemsOf("Rendering"), (std::vector<std::string>{"Sprite", "Camera"}));
    EXPECT_EQ(itemsOf("Audio"), (std::vector<std::string>{"Audio Source"}));
    EXPECT_EQ(itemsOf("Physics"),
              (std::vector<std::string>{"RigidBody", "Box Collider", "Circle Collider",
                                        "Polygon Collider"}));
    EXPECT_EQ(itemsOf("Input"), (std::vector<std::string>{"Player Input"}));
    EXPECT_EQ(itemsOf("Gameplay"),
              (std::vector<std::string>{"Inventory", "Collectible", "Unlockable", "Objective"}));

    const MenuEntry& box =
        entryLabelled(entryLabelled(component.entries, "Physics").submenu, "Box Collider");
    const MenuEntry& search = entryLabelled(component.entries, "Search...");
    EXPECT_FALSE(component.isEnabled());
    EXPECT_FALSE(box.command.isEnabled());
    EXPECT_FALSE(search.command.isEnabled());

    actions.entitySelected = true;
    EXPECT_TRUE(component.isEnabled());
    EXPECT_TRUE(box.command.isEnabled());
    EXPECT_FALSE(entryLabelled(entryLabelled(component.entries, "Audio").submenu, "Audio Source")
                     .command.isEnabled());
    box.command.run();
    search.command.run();
    EXPECT_EQ(actions.calls, (std::vector<std::string>{"add BoxCollider", "open picker"}));
}

// srs.fr.21.9 to 21.12, 18.31: the Entity menu's items on a selection are disabled without one, and
// Set as Camera Target says when a camera is missing.
TEST(MainMenuTest, EntityMenu_ArrangesTheSelectedEntity) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const std::vector<MenuEntry>& entries = menuTitled(menus, "Entity").entries;
    const MenuEntry& target = entryLabelled(entries, "Set as Camera Target");
    const MenuEntry& front = entryLabelled(entries, "Move to Front");
    const MenuEntry& back = entryLabelled(entries, "Move to Back");
    actions.hasCamera = true;
    for (const MenuEntry* entry : {&target, &front, &back}) {
        EXPECT_FALSE(entry->command.isEnabled()) << entry->command.label;
    }
    EXPECT_EQ(target.command.disabledReason(), "");

    actions.entitySelected = true;
    for (const MenuEntry* entry : {&target, &front, &back}) {
        EXPECT_TRUE(entry->command.isEnabled()) << entry->command.label;
        entry->command.run();
    }
    EXPECT_EQ(actions.calls, (std::vector<std::string>{"camera target", "to front", "to back"}));

    actions.hasCamera = false;
    EXPECT_FALSE(target.command.isEnabled());
    EXPECT_EQ(target.command.disabledReason(), "No enabled camera");
}

// srs.fr.16.10, 16.12, 16.14 to 16.16: Delete to Find follow what the Editor can do.
TEST(MainMenuTest, EditMenu_WorksOnTheSelection) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const std::vector<MenuEntry>& entries = menuTitled(menus, "Edit").entries;
    for (const char* label : {"Delete", "Rename", "Select All", "Frame Selected", "Find"}) {
        const MenuEntry& entry = entryLabelled(entries, label);
        actions.entitySelected = false;
        EXPECT_FALSE(entry.command.isEnabled()) << label;
        actions.entitySelected = true;
        ASSERT_TRUE(entry.command.isEnabled()) << label;
        entry.command.run();
    }
    EXPECT_EQ(actions.calls,
              (std::vector<std::string>{"delete", "rename", "select all", "frame", "find"}));
}

// srs.fr.14.39 to 14.41: when a shortcut acts, by where the keyboard is.
TEST(MainMenuTest, Shortcuts_FollowTheFocus) {
    RecordingActions actions;
    actions.entitySelected = true;
    actions.entityPanelActive = true;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const std::vector<MenuEntry>& entries = menuTitled(menus, "Edit").entries;
    const editor::Command& remove = entryLabelled(entries, "Delete").command;        // Del
    const editor::Command& selectAll = entryLabelled(entries, "Select All").command; // Ctrl+A
    const auto acts = [](const editor::Command& command, const editor::ShortcutFocus& focus) {
        return editor::shortcutActs(command, editor::Platform::Windows, focus);
    };
    editor::ShortcutFocus dialog;
    dialog.dialogOpen = true;
    editor::ShortcutFocus menu;
    menu.menuOpen = true;
    editor::ShortcutFocus game;
    game.gameHasKeyboard = true;

    EXPECT_TRUE(acts(remove, {}));
    EXPECT_TRUE(acts(selectAll, {}));
    EXPECT_FALSE(acts(remove, dialog));
    EXPECT_FALSE(acts(selectAll, dialog));
    EXPECT_FALSE(acts(remove, menu));
    EXPECT_TRUE(acts(selectAll, menu));
    EXPECT_FALSE(acts(remove, game));
    EXPECT_TRUE(acts(selectAll, game));

    actions.entityPanelActive = false; // such as in the Console; the menu item still works
    EXPECT_FALSE(acts(remove, {}));
    EXPECT_TRUE(remove.isEnabled());

    actions.entityPanelActive = true;
    actions.entitySelected = false;
    EXPECT_FALSE(acts(remove, {}));
    EXPECT_FALSE(acts(entryLabelled(entries, "Undo").command, {})); // nothing to undo
}

// srs.fr.14.16 to 14.21: the panel tab menu (E-07) about the active panel.
TEST(MainMenuTest, PanelTabMenu_ActsOnTheActivePanel) {
    RecordingActions actions;
    const std::vector<MenuEntry> menu = editor::buildPanelTabMenu(actions);
    std::vector<std::string> labels;
    for (const MenuEntry& entry : menu) {
        labels.push_back(entry.command.label);
    }
    ASSERT_EQ(labels, (std::vector<std::string>{"Maximize", "Close Tab", "Add Tab", "Lock",
                                                "Reset Layout"}));
    const editor::Command& maximize = menu[0].command;
    const editor::Command& close = menu[1].command;
    const editor::Command& lock = menu[3].command;
    const editor::Command& reset = menu[4].command;
    EXPECT_EQ(editor::shortcutText(*maximize.shortcut, Platform::Windows), "Shift+Space");
    EXPECT_EQ(editor::shortcutText(*close.shortcut, Platform::Windows), "Ctrl+W");

    EXPECT_FALSE(maximize.isEnabled()); // no panel is active
    EXPECT_FALSE(close.isEnabled());
    EXPECT_TRUE(reset.isEnabled());

    actions.active = Panel::Scene;
    ASSERT_TRUE(maximize.isEnabled());
    EXPECT_FALSE(maximize.checked());
    maximize.run();
    EXPECT_TRUE(maximize.checked());
    EXPECT_FALSE(lock.isEnabled()); // only the Inspector and the Hierarchy have a lock
    actions.active = Panel::Inspector;
    ASSERT_TRUE(lock.isEnabled());
    lock.run();
    EXPECT_TRUE(lock.checked());

    close.run();
    reset.run();
    EXPECT_EQ(actions.calls, (std::vector<std::string>{"close panel", "reset layout"}));
}

// srs.fr.14.19: Add Tab offers every other panel; the panels that are not built yet are disabled.
TEST(MainMenuTest, PanelTabMenu_AddTabOffersTheOtherPanels) {
    RecordingActions actions;
    actions.active = Panel::Inspector;
    const std::vector<MenuEntry> menu = editor::buildPanelTabMenu(actions);
    const MenuEntry& addTab = entryLabelled(menu, "Add Tab");

    std::vector<std::string> enabled;
    for (const MenuEntry& entry : addTab.submenu) {
        if (entry.command.isEnabled()) {
            enabled.push_back(entry.command.label);
        }
    }
    EXPECT_EQ(enabled,
              (std::vector<std::string>{"Scene", "Game", "Hierarchy", "Systems", "Components",
                                        "Project", "Console", "AI Assistant"}));
    entryLabelled(addTab.submenu, "Console").command.run();
    EXPECT_EQ(actions.calls, std::vector<std::string>{"add tab Console"});
}

// srs.fr.14.41: while the game has the keyboard, Shift+Space is the game's.
TEST(MainMenuTest, Maximize_IsTheGamesKeyWhileItHasTheKeyboard) {
    RecordingActions actions;
    actions.active = Panel::Game;
    const std::vector<MenuEntry> menu = editor::buildPanelTabMenu(actions);
    editor::ShortcutFocus focus;
    EXPECT_TRUE(editor::shortcutActs(menu[0].command, Platform::Windows, focus));
    focus.gameHasKeyboard = true;
    EXPECT_FALSE(editor::shortcutActs(menu[0].command, Platform::Windows, focus));
}

// srs.fr.34.2, 34.4.
TEST(MainMenuTest, Help_OpensTheShortcutReferenceAndAbout) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const std::vector<MenuEntry>& help = menuTitled(menus, "Help").entries;
    entryLabelled(help, "Keyboard Shortcuts").command.run();
    entryLabelled(help, "About Aegis").command.run();
    EXPECT_EQ(actions.calls, (std::vector<std::string>{"open shortcuts", "open about"}));
}

// srs.fr.34.1, 34.3.
TEST(MainMenuTest, Help_OpensTheDocumentationAndTheNewIssuePage) {
    RecordingActions actions;
    const std::vector<Menu> menus = editor::buildMainMenu(actions);
    const std::vector<MenuEntry>& help = menuTitled(menus, "Help").entries;
    const editor::Command& documentation = entryLabelled(help, "Documentation").command;
    const editor::Command& reportBug = entryLabelled(help, "Report a Bug").command;
    EXPECT_FALSE(documentation.isEnabled());
    actions.browserAvailable = true;
    ASSERT_TRUE(documentation.isEnabled());
    ASSERT_TRUE(reportBug.isEnabled());
    documentation.run();
    reportBug.run();
    EXPECT_EQ(actions.calls,
              (std::vector<std::string>{
                  "web https://github.com/team1-sp/project/blob/main/docs/README.md",
                  "web https://github.com/team1-sp/project/issues/new?template=2-bug.yml"}));
}
