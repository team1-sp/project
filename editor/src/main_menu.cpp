#include "editor/main_menu.hpp"

#include <array>
#include <cstddef>
#include <utility>

#include "editor/component_picker.hpp"

namespace editor {

namespace {

bool always() {
    return true;
}

Shortcut ctrl(Key key) {
    return Shortcut{key, true, false, false};
}

Shortcut ctrlShift(Key key) {
    return Shortcut{key, true, true, false};
}

Shortcut plain(Key key) {
    return Shortcut{key, false, false, false};
}

// An item whose feature is not built yet: it shows its label and shortcut and stays disabled.
MenuEntry notBuilt(std::string label, std::optional<Shortcut> shortcut = std::nullopt,
                   bool separatorBefore = false) {
    MenuEntry entry;
    entry.command.label = std::move(label);
    entry.command.shortcut = shortcut;
    entry.separatorBefore = separatorBefore;
    return entry;
}

MenuEntry submenu(std::string label, std::vector<MenuEntry> entries, bool separatorBefore = false) {
    MenuEntry entry;
    entry.command.label = std::move(label);
    entry.isSubmenu = true;
    entry.submenu = std::move(entries);
    entry.separatorBefore = separatorBefore;
    return entry;
}

std::vector<MenuEntry> notBuiltList(std::initializer_list<const char*> labels) {
    std::vector<MenuEntry> entries;
    for (const char* label : labels) {
        entries.push_back(notBuilt(label));
    }
    return entries;
}

// D-01.
Menu fileMenu(IEditorActions& actions) {
    MenuEntry exit;
    exit.command.label = "Exit";
    exit.command.shortcut = Shortcut{Key::F4, false, false, true};
    exit.command.macosShortcut = ctrl(Key::Q);
    exit.command.enabled = always;
    exit.command.run = [&actions] { actions.exit(); };
    exit.separatorBefore = true;

    const auto canOpen = [&actions] { return actions.canOpenScenes(); };
    const auto canSave = [&actions] { return actions.canSaveScene(); };

    MenuEntry newScene = notBuilt("New Scene", ctrl(Key::N));
    newScene.command.enabled = canOpen;
    newScene.command.run = [&actions] { actions.newScene(); };

    MenuEntry openScene = notBuilt("Open Scene...", ctrl(Key::O));
    openScene.command.enabled = canOpen;
    openScene.command.run = [&actions] { actions.openScene(); };

    // srs.fr.15.4: the last opened scenes, most recent first; disabled while the list is empty.
    MenuEntry openRecent = submenu("Open Recent", {});
    openRecent.submenuSource = [&actions] {
        std::vector<MenuEntry> entries;
        for (const std::string& name : actions.recentScenes()) {
            MenuEntry entry;
            entry.command.label = name;
            entry.command.enabled = always;
            entry.command.run = [&actions, name] { actions.openRecentScene(name); };
            entries.push_back(std::move(entry));
        }
        return entries;
    };

    MenuEntry save = notBuilt("Save", ctrl(Key::S), true);
    save.command.enabled = canSave;
    save.command.run = [&actions] { actions.saveScene(); };

    MenuEntry saveAs = notBuilt("Save As...", ctrlShift(Key::S));
    saveAs.command.enabled = canSave;
    saveAs.command.run = [&actions] { actions.saveSceneAs(); };

    // srs.fr.15.13, 15.14.
    MenuEntry buildSettings = notBuilt("Build Settings...", ctrlShift(Key::B), true);
    buildSettings.command.enabled = [&actions] { return actions.canOpenBuildSettings(); };
    buildSettings.command.run = [&actions] { actions.openBuildSettings(); };

    MenuEntry buildAndRun = notBuilt("Build and Run", ctrl(Key::B));
    buildAndRun.command.enabled = [&actions] { return actions.canBuildAndRun(); };
    buildAndRun.command.run = [&actions] { actions.buildAndRun(); };

    return Menu{"File",
                {
                    std::move(newScene),
                    std::move(openScene),
                    notBuilt("Open Scene Additive..."),
                    std::move(openRecent),
                    std::move(save),
                    std::move(saveAs),
                    notBuilt("New Project...", std::nullopt, true),
                    notBuilt("Open Project..."),
                    std::move(buildSettings),
                    std::move(buildAndRun),
                    std::move(exit),
                },
                {}};
}

// D-02.
Menu editMenu(IEditorActions& actions) {
    MenuEntry projectSettings;
    projectSettings.command.label = "Project Settings...";
    projectSettings.command.enabled = always;
    projectSettings.command.run = [&actions] { actions.openAiPrivacySettings(); };
    projectSettings.separatorBefore = true;

    // srs.fr.14.46 (replaces srs.fr.14.46, DEC-84.8): Ctrl+Shift+E, as Ctrl+, needs another
    // key on Turkish Q keyboards (PRB-84.1).
    MenuEntry preferences = notBuilt("Preferences...", ctrlShift(Key::E));
    preferences.command.enabled = [&actions] { return actions.canOpenPreferences(); };
    preferences.command.run = [&actions] { actions.openPreferences(); };

    MenuEntry undo = notBuilt("Undo", ctrl(Key::Z));
    undo.command.enabled = [&actions] { return actions.canUndo(); };
    undo.command.run = [&actions] { actions.undo(); };
    undo.command.labelSource = [&actions] { return actions.undoLabel(); };

    MenuEntry redo = notBuilt("Redo", ctrl(Key::Y));
    redo.command.enabled = [&actions] { return actions.canRedo(); };
    redo.command.run = [&actions] { actions.redo(); };
    redo.command.labelSource = [&actions] { return actions.redoLabel(); };

    MenuEntry remove = notBuilt("Delete", plain(Key::Delete));
    remove.command.enabled = [&actions] { return actions.canDeleteSelection(); };
    remove.command.run = [&actions] { actions.deleteSelection(); };

    MenuEntry rename = notBuilt("Rename", plain(Key::F2));
    rename.command.enabled = [&actions] { return actions.canRenameSelection(); };
    rename.command.run = [&actions] { actions.renameSelection(); };

    MenuEntry selectAll = notBuilt("Select All", ctrl(Key::A), true);
    selectAll.command.enabled = [&actions] { return actions.canSelectAll(); };
    selectAll.command.run = [&actions] { actions.selectAll(); };

    MenuEntry frame = notBuilt("Frame Selected", plain(Key::F));
    frame.command.enabled = [&actions] { return actions.canFrameSelection(); };
    frame.command.run = [&actions] { actions.frameSelection(); };

    MenuEntry find = notBuilt("Find", ctrl(Key::F));
    find.command.enabled = [&actions] { return actions.canFind(); };
    find.command.run = [&actions] { actions.find(); };

    for (MenuEntry* entry : {&remove, &rename, &frame}) {
        entry->command.actsOnFocusedPanel = [&actions] { return actions.isEntityPanelActive(); };
    }

    return Menu{"Edit",
                {
                    std::move(undo),
                    std::move(redo),
                    notBuilt("Cut", ctrl(Key::X), true),
                    notBuilt("Copy", ctrl(Key::C)),
                    notBuilt("Paste", ctrl(Key::V)),
                    notBuilt("Duplicate", ctrl(Key::D)),
                    std::move(remove),
                    std::move(rename),
                    std::move(selectAll),
                    std::move(frame),
                    std::move(find),
                    std::move(projectSettings),
                    std::move(preferences),
                },
                {}};
}

// D-03.
Menu assetsMenu() {
    return Menu{"Assets",
                {
                    submenu("Create", notBuiltList({"Folder", "Scene", "Sprite Sheet", "Input Map",
                                                    "Prefab"})),
                    notBuilt("Import New Asset..."),
                    notBuilt("Show in Explorer", std::nullopt, true),
                    notBuilt("Refresh", ctrl(Key::R)),
                    notBuilt("Reimport"),
                },
                {}};
}

MenuEntry createEntry(IEditorActions& actions, NewEntityKind kind,
                      std::optional<Shortcut> shortcut = std::nullopt) {
    MenuEntry entry = notBuilt(menuLabel(kind), shortcut);
    entry.command.enabled = [&actions] { return actions.canCreateEntity(); };
    entry.command.run = [&actions, kind] { actions.createEntity(kind); };
    return entry;
}

std::vector<MenuEntry> createEntries(IEditorActions& actions,
                                     const std::vector<NewEntityKind>& kinds) {
    std::vector<MenuEntry> entries;
    for (const NewEntityKind kind : kinds) {
        entries.push_back(createEntry(actions, kind));
    }
    return entries;
}

// D-04.
Menu entityMenu(IEditorActions& actions) {
    std::vector<MenuEntry> entries = buildCreateEntityEntries(actions);
    entries.push_back(notBuilt("Create Prefab from Selection", std::nullopt, true));
    MenuEntry cameraTarget = notBuilt("Set as Camera Target");
    cameraTarget.command.enabled = [&actions] { return actions.canSetCameraTarget(); };
    cameraTarget.command.disabledReason = [&actions] { return actions.cameraTargetProblem(); };
    cameraTarget.command.run = [&actions] { actions.setSelectedAsCameraTarget(); };
    entries.push_back(std::move(cameraTarget));
    const auto moveSprite = [&actions](const char* label, SpriteEnd end) {
        MenuEntry entry = notBuilt(label, std::nullopt, end == SpriteEnd::Front);
        entry.command.enabled = [&actions] { return actions.canMoveSprite(); };
        entry.command.run = [&actions, end] { actions.moveSelectedSprite(end); };
        return entry;
    };
    entries.push_back(moveSprite("Move to Front", SpriteEnd::Front));
    entries.push_back(moveSprite("Move to Back", SpriteEnd::Back));
    return Menu{"Entity", std::move(entries), {}};
}

// D-05 (US-22.5, srs.fr.22.53 to 22.55).
Menu componentMenu(IEditorActions& actions) {
    std::vector<MenuEntry> entries;
    for (const ComponentMenuCategory& category : componentMenuLayout()) {
        std::vector<MenuEntry> items;
        for (const ComponentMenuItem& item : category.items) {
            MenuEntry entry = notBuilt(std::string(item.label));
            const std::string typeName(item.typeName);
            entry.command.enabled = [&actions, typeName] {
                return actions.canAddComponent(typeName);
            };
            entry.command.run = [&actions, typeName] { actions.addComponent(typeName); };
            items.push_back(std::move(entry));
        }
        entries.push_back(submenu(std::string(category.name), std::move(items)));
    }
    MenuEntry search = notBuilt("Search...", std::nullopt, true);
    search.command.enabled = [&actions] { return actions.canUseComponentMenu(); };
    search.command.run = [&actions] { actions.openComponentPicker(); };
    entries.push_back(std::move(search));
    Menu menu{"Component", std::move(entries), {}};
    menu.enabled = [&actions] { return actions.canUseComponentMenu(); };
    return menu;
}

// Play, Pause and Step, shared by the Run menu and the toolbar (srs.fr.17.16).
Command playCommand(IEditorActions& actions) {
    Command command;
    command.label = "Play";
    command.shortcut = ctrl(Key::P);
    command.enabled = [&actions] { return actions.canPlay(); };
    command.run = [&actions] { actions.play(); };
    return command;
}

Command pauseCommand(IEditorActions& actions) {
    Command command;
    command.label = "Pause";
    command.shortcut = ctrlShift(Key::P);
    command.enabled = [&actions] { return actions.isPlaying(); };
    command.run = [&actions] { actions.pause(); };
    return command;
}

Command stepCommand(IEditorActions& actions) {
    Command command;
    command.label = "Step";
    command.shortcut = Shortcut{Key::P, true, false, true};
    command.enabled = [&actions] { return actions.canStep(); };
    command.run = [&actions] { actions.step(); };
    return command;
}

MenuEntry entryOf(Command command) {
    MenuEntry entry;
    entry.command = std::move(command);
    return entry;
}

// D-06.
Menu runMenu(IEditorActions& actions) {
    return Menu{"Run",
                {
                    entryOf(playCommand(actions)),
                    entryOf(pauseCommand(actions)),
                    entryOf(stepCommand(actions)),
                    notBuilt("Run Headless...", ctrlShift(Key::H), true),
                    notBuilt("Stop Headless Run", plain(Key::Escape)),
                    notBuilt("Run Playtest Agent...", std::nullopt, true),
                    notBuilt("Telemetry Recording", std::nullopt, true),
                    notBuilt("Export Telemetry..."),
                    submenu("Debug Flags",
                            notBuiltList({"No Collider", "Unlock Without Item",
                                          "Unreachable Objective", "Out of Bounds"}),
                            true),
                },
                {}};
}

// D-07.
Menu aiMenu(IEditorActions& actions) {
    MenuEntry openAssistant;
    openAssistant.command.label = "Open Assistant";
    openAssistant.command.enabled = always;
    openAssistant.command.run = [&actions] { actions.openAssistant(); };

    MenuEntry askAboutSelection;
    askAboutSelection.command.label = "Ask about Selection";
    askAboutSelection.command.enabled = [&actions] { return actions.canAskAboutSelection(); };
    askAboutSelection.command.run = [&actions] { actions.askAboutSelection(); };

    MenuEntry diagnoseLastRun;
    diagnoseLastRun.command.label = "Diagnose Last Run";
    diagnoseLastRun.command.enabled = [&actions] { return actions.canDiagnoseLastRun(); };
    diagnoseLastRun.command.run = [&actions] { actions.diagnoseLastRun(); };

    MenuEntry aiSettings;
    aiSettings.command.label = "AI Settings...";
    aiSettings.command.enabled = always;
    aiSettings.command.run = [&actions] { actions.openAiPrivacySettings(); };
    aiSettings.separatorBefore = true;

    return Menu{"AI",
                {
                    std::move(openAssistant),
                    std::move(askAboutSelection),
                    std::move(diagnoseLastRun),
                    notBuilt("Open Semantic Graph", std::nullopt, true),
                    notBuilt("Rebuild Graph"),
                    notBuilt("Export Graph..."),
                    std::move(aiSettings),
                },
                {}};
}

// D-08.
Menu windowMenu(IEditorActions& actions) {
    constexpr std::array<Key, generalPanelCount> panelKeys = {
        Key::Digit1, Key::Digit2, Key::Digit3, Key::Digit4, Key::Digit5, Key::Digit6};
    std::vector<MenuEntry> general;
    for (std::size_t i = 0; i < panelKeys.size(); ++i) {
        const auto panel = static_cast<Panel>(i);
        MenuEntry entry;
        entry.command.label = panelName(panel);
        entry.command.shortcut = ctrl(panelKeys[i]);
        entry.command.enabled = always;
        entry.command.run = [&actions, panel] { actions.showPanel(panel); };
        general.push_back(std::move(entry));
    }

    MenuEntry systems;
    systems.command.label = panelName(Panel::Systems);
    systems.command.enabled = always;
    systems.command.run = [&actions] { actions.showPanel(Panel::Systems); };
    std::vector<MenuEntry> analysis =
        notBuiltList({"Telemetry", "Headless Runs", "Bug Report", "Event Bus"});
    analysis.insert(analysis.begin(), std::move(systems));

    return Menu{
        "Window",
        {
            submenu("General", std::move(general)),
            submenu("Analysis", std::move(analysis)),
            submenu("AI", notBuiltList({"Assistant", "Semantic Graph"})),
            submenu("Layouts", notBuiltList({"Default", "AI", "Debug", "Save Layout...", "Reset"}),
                    true),
        },
        {}};
}

// D-09.
Menu helpMenu(IEditorActions& actions) {
    const auto webPage = [&actions](const char* label, const char* url, bool separatorBefore) {
        MenuEntry entry = notBuilt(label, std::nullopt, separatorBefore);
        entry.command.enabled = [&actions] { return actions.canOpenWebPage(); };
        entry.command.run = [&actions, url] { actions.openWebPage(url); };
        return entry;
    };

    MenuEntry shortcuts = notBuilt("Keyboard Shortcuts");
    shortcuts.command.enabled = always;
    shortcuts.command.run = [&actions] { actions.openShortcutReference(); };

    MenuEntry about = notBuilt("About Aegis", std::nullopt, true);
    about.command.enabled = always;
    about.command.run = [&actions] { actions.openAbout(); };

    return Menu{"Help",
                {
                    webPage("Documentation", documentationUrl, false),
                    std::move(shortcuts),
                    webPage("Report a Bug", reportBugUrl, true),
                    std::move(about),
                },
                {}};
}

Command toolbarCommand(const char* label, std::optional<Shortcut> shortcut = std::nullopt) {
    Command command;
    command.label = label;
    command.shortcut = shortcut;
    return command;
}

// A toolbar option of US-17.1: enabled with a loaded scene (DEC-84.5).
Command optionCommand(IEditorActions& actions, const char* label, Shortcut shortcut,
                      std::function<void()> run) {
    Command command = toolbarCommand(label, shortcut);
    command.enabled = [&actions] { return actions.canUseTransformTools(); };
    command.run = std::move(run);
    return command;
}

Command toolCommand(IEditorActions& actions, const char* label, Shortcut shortcut,
                    TransformTool tool) {
    return optionCommand(actions, label, shortcut,
                         [&actions, tool] { actions.chooseTransformTool(tool); });
}

} // namespace

const char* panelName(Panel panel) {
    switch (panel) {
    case Panel::Scene:
        return "Scene";
    case Panel::Game:
        return "Game";
    case Panel::Hierarchy:
        return "Hierarchy";
    case Panel::Inspector:
        return "Inspector";
    case Panel::Project:
        return "Project";
    case Panel::Console:
        return "Console";
    case Panel::Systems:
        return "Systems";
    case Panel::Components:
        return "Components";
    case Panel::Assistant:
        return "AI Assistant";
    }
    return "?";
}

std::vector<MenuEntry> buildCreateEntityEntries(IEditorActions& actions) {
    return {
        createEntry(actions, NewEntityKind::Empty, ctrlShift(Key::N)),
        submenu("2D Object", createEntries(actions, twoDObjectKinds())),
        submenu("Demo", createEntries(actions, demoKinds())),
    };
}

std::vector<MenuEntry> buildPanelTabMenu(IEditorActions& actions) {
    const auto hasPanel = [&actions] { return actions.activePanel().has_value(); };

    MenuEntry maximize = notBuilt("Maximize", Shortcut{Key::Space, false, true, false});
    maximize.command.enabled = hasPanel;
    maximize.command.checked = [&actions] { return actions.isPanelMaximized(); };
    maximize.command.run = [&actions] { actions.toggleMaximizedPanel(); };

    MenuEntry close = notBuilt("Close Tab", ctrl(Key::W));
    close.command.enabled = hasPanel;
    close.command.run = [&actions] { actions.closePanel(); };

    const auto tab = [&actions](Panel panel) {
        MenuEntry entry = notBuilt(panelName(panel));
        entry.command.enabled = [&actions, panel] {
            const std::optional<Panel> active = actions.activePanel();
            return active.has_value() && *active != panel;
        };
        entry.command.run = [&actions, panel] { actions.addPanelTab(panel); };
        return entry;
    };
    MenuEntry addTab = submenu("Add Tab",
                               {
                                   tab(Panel::Scene),
                                   tab(Panel::Game),
                                   tab(Panel::Hierarchy),
                                   tab(Panel::Inspector),
                                   tab(Panel::Systems),
                                   tab(Panel::Components),
                                   tab(Panel::Project),
                                   tab(Panel::Console),
                                   notBuilt("Telemetry"),
                                   notBuilt("Headless Runs"),
                                   notBuilt("Semantic Graph"),
                                   tab(Panel::Assistant),
                               },
                               true);

    MenuEntry lock = notBuilt("Lock");
    lock.command.enabled = [&actions] { return actions.canLockPanel(); };
    lock.command.checked = [&actions] { return actions.isPanelLocked(); };
    lock.command.run = [&actions] { actions.togglePanelLock(); };

    MenuEntry reset = notBuilt("Reset Layout", std::nullopt, true);
    reset.command.enabled = always;
    reset.command.run = [&actions] { actions.resetLayout(); };

    return {std::move(maximize), std::move(close), std::move(addTab), std::move(lock),
            std::move(reset)};
}

std::vector<Menu> buildMainMenu(IEditorActions& actions) {
    std::vector<Menu> menus;
    menus.push_back(fileMenu(actions));
    menus.push_back(editMenu(actions));
    menus.push_back(assetsMenu());
    menus.push_back(entityMenu(actions));
    menus.push_back(componentMenu(actions));
    menus.push_back(runMenu(actions));
    menus.push_back(aiMenu(actions));
    menus.push_back(windowMenu(actions));
    menus.push_back(helpMenu(actions));
    return menus;
}

std::vector<Command> buildToolbar(IEditorActions& actions) {
    std::vector<Command> commands = {
        toolCommand(actions, "Hand", plain(Key::Q), TransformTool::Hand),     // srs.fr.17.1
        toolCommand(actions, "Move", plain(Key::W), TransformTool::Move),     // srs.fr.17.2
        toolCommand(actions, "Rotate", plain(Key::E), TransformTool::Rotate), // srs.fr.17.3
        toolCommand(actions, "Scale", plain(Key::R), TransformTool::Scale),   // srs.fr.17.4
        toolCommand(actions, "Rect", plain(Key::T), TransformTool::Rect),     // srs.fr.17.5
        optionCommand(actions, "Pivot", plain(Key::Z), [&actions] { actions.toggleGizmoOrigin(); }),
        optionCommand(actions, "Global", plain(Key::X), [&actions] { actions.toggleGizmoAxes(); }),
        // srs.fr.17.8, reworded in changes/84.md (DEC-84.6): Ctrl+G, a letter key that sits in the
        // same place on US and Turkish Q keyboards, unlike Ctrl+\ (PRB-84.1).
        optionCommand(actions, "Snap", ctrl(Key::G), [&actions] { actions.toggleGridSnap(); }),
        playCommand(actions),
        pauseCommand(actions),
        stepCommand(actions),
        toolbarCommand("AI Assistant", ctrlShift(Key::A)),
    };
    // srs.fr.17.6, 17.7: the toggles name the current option.
    commands[5].labelSource = [&actions] {
        return std::string(labelOf(actions.transformTools().origin));
    };
    commands[6].labelSource = [&actions] {
        return std::string(labelOf(actions.transformTools().axes));
    };
    commands.back().enabled = always;
    commands.back().run = [&actions] { actions.toggleAssistant(); };
    return commands;
}

} // namespace editor
