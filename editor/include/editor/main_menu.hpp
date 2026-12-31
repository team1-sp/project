#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "editor/command.hpp"
#include "editor/entity_arranging.hpp"
#include "editor/entity_creation.hpp"
#include "editor/transform_gizmo.hpp"

namespace editor {

// The panels of the Default layout (srs.fr.14.1), in the order of Window > General and of the
// shortcuts Ctrl+1 to Ctrl+6 (srs.fr.14.22, 14.23).
enum class Panel {
    Scene,
    Game,
    Hierarchy,
    Inspector,
    Project,
    Console,
    // Window > Analysis
    Systems,
    // A tab only: the Window menu does not list it (srs.fr.14.22 to 14.25).
    Components,
    // The AI Assistant (US-33.1), closed until the user opens it.
    Assistant,
};

inline constexpr int panelCount = 9;
// The panels of Window > General, from Scene to Console.
inline constexpr int generalPanelCount = 6;

// The panel's name as its tab and the Window menu show it: "Scene", "Game", ...
[[nodiscard]] const char* panelName(Panel panel);

// What the menu bar and the toolbar can ask the Editor to do. More actions join as their
// stories are built.
class IEditorActions {
public:
    virtual ~IEditorActions() = default;

    // File > Exit: applies the unsaved-changes check, then closes the Editor (srs.fr.15.15).
    virtual void exit() = 0;
    // The File menu's scene commands (US-15.1). New and Open need an open project; Save and
    // Save As need a loaded scene. Without a project they are unavailable, which is the default.
    [[nodiscard]] virtual bool canOpenScenes() const { return false; }
    virtual void newScene() {}
    virtual void openScene() {}
    // File > Open Recent: asset names, most recent first (srs.fr.15.4).
    [[nodiscard]] virtual std::vector<std::string> recentScenes() const { return {}; }
    virtual void openRecentScene(const std::string& /*name*/) {}
    [[nodiscard]] virtual bool canSaveScene() const { return false; }
    virtual void saveScene() {}
    virtual void saveSceneAs() {}
    // File > Build Settings... and Build and Run (US-15.2, srs.fr.15.13, 15.14). Build Settings
    // needs an open project; Build and Run at least one scene in the build.
    [[nodiscard]] virtual bool canOpenBuildSettings() const { return false; }
    virtual void openBuildSettings() {}
    [[nodiscard]] virtual bool canBuildAndRun() const { return false; }
    virtual void buildAndRun() {}
    // Edit > Undo and Redo (US-16.1). The labels name the change (srs.fr.16.4).
    [[nodiscard]] virtual bool canUndo() const { return false; }
    [[nodiscard]] virtual std::string undoLabel() const { return "Undo"; }
    virtual void undo() {}
    [[nodiscard]] virtual bool canRedo() const { return false; }
    [[nodiscard]] virtual std::string redoLabel() const { return "Redo"; }
    virtual void redo() {}
    // Run > Play, Pause and Step and the toolbar's buttons (US-17.2, srs.fr.17.16).
    [[nodiscard]] virtual bool canPlay() const { return false; }
    [[nodiscard]] virtual bool isPlaying() const { return false; }
    virtual void play() {}
    [[nodiscard]] virtual bool isPaused() const { return false; }
    virtual void pause() {}
    [[nodiscard]] virtual bool canStep() const { return false; }
    virtual void step() {}
    // The toolbar's transform tools and their Pivot/Center, Local/Global and Grid snap options
    // (US-17.1, srs.fr.17.1 to 17.8). They need a loaded scene, in Edit and Play mode (DEC-84.5).
    [[nodiscard]] virtual bool canUseTransformTools() const { return false; }
    [[nodiscard]] virtual TransformToolState transformTools() const { return {}; }
    virtual void chooseTransformTool(TransformTool /*tool*/) {}
    virtual void toggleGizmoOrigin() {}
    virtual void toggleGizmoAxes() {}
    virtual void toggleGridSnap() {}
    // Entity > Create Empty, 2D Object and Demo (US-21.1). They need a loaded scene.
    [[nodiscard]] virtual bool canCreateEntity() const { return false; }
    virtual void createEntity(NewEntityKind /*kind*/) {}
    // Entity > Set as Camera Target, Move to Front and Move to Back (US-21.2, srs.fr.21.9 to
    // 21.12), for one selected entity; the last two need its Sprite. While a camera is all that is
    // missing, cameraTargetProblem() says so (srs.fr.18.31).
    [[nodiscard]] virtual bool canSetCameraTarget() const { return false; }
    [[nodiscard]] virtual std::string cameraTargetProblem() const { return {}; }
    virtual void setSelectedAsCameraTarget() {}
    [[nodiscard]] virtual bool canMoveSprite() const { return false; }
    virtual void moveSelectedSprite(SpriteEnd /*end*/) {}
    // srs.fr.14.39: the Hierarchy or the Scene view has the focus, so the Edit menu's shortcuts act
    // on entities.
    [[nodiscard]] virtual bool isEntityPanelActive() const { return false; }
    // Edit > Delete (srs.fr.16.10) on the selected entities. The Editor asks first when something
    // that stays refers to one of them (srs.fr.16.11).
    [[nodiscard]] virtual bool canDeleteSelection() const { return false; }
    virtual void deleteSelection() {}
    // Edit > Rename (srs.fr.16.12): opens the one selected entity's name in its Hierarchy row.
    [[nodiscard]] virtual bool canRenameSelection() const { return false; }
    virtual void renameSelection() {}
    // Edit > Select All (srs.fr.16.14): every row of the active panel, a Hierarchy.
    [[nodiscard]] virtual bool canSelectAll() const { return false; }
    virtual void selectAll() {}
    // Edit > Frame Selected (srs.fr.16.15): centres the Scene view on the selection.
    [[nodiscard]] virtual bool canFrameSelection() const { return false; }
    virtual void frameSelection() {}
    // Edit > Find (srs.fr.16.16): the keyboard goes to the active panel's search box.
    [[nodiscard]] virtual bool canFind() const { return false; }
    virtual void find() {}
    // The Component menu (US-22.5): enabled only while one or more entities are selected
    // (srs.fr.22.53). A component can be chosen when its type is registered; choosing it adds it to
    // every selected entity that lacks it (srs.fr.22.54). Search... opens the Add Component picker
    // (srs.fr.22.55).
    [[nodiscard]] virtual bool canUseComponentMenu() const { return false; }
    [[nodiscard]] virtual bool canAddComponent(const std::string& /*typeName*/) const {
        return false;
    }
    virtual void addComponent(const std::string& /*typeName*/) {}
    virtual void openComponentPicker() {}
    // Opens the panel, or brings it to the front if it is open (srs.fr.14.22).
    virtual void showPanel(Panel panel) = 0;
    // The panel tab menu (E-07, US-14.3), about the active panel: the one whose menu is open or,
    // for the shortcuts, that had the focus last.
    [[nodiscard]] virtual std::optional<Panel> activePanel() const { return std::nullopt; }
    [[nodiscard]] virtual bool isPanelMaximized() const { return false; }
    virtual void toggleMaximizedPanel() {}       // srs.fr.14.17
    virtual void closePanel() {}                 // srs.fr.14.18
    virtual void addPanelTab(Panel /*panel*/) {} // srs.fr.14.19
    // srs.fr.14.20: only the Inspector and the Hierarchy have a lock.
    [[nodiscard]] virtual bool canLockPanel() const { return false; }
    [[nodiscard]] virtual bool isPanelLocked() const { return false; }
    virtual void togglePanelLock() {}
    virtual void resetLayout() {} // srs.fr.14.21
    virtual void openAssistant() = 0;
    virtual void toggleAssistant() = 0;
    [[nodiscard]] virtual bool canAskAboutSelection() const = 0;
    virtual void askAboutSelection() = 0;
    [[nodiscard]] virtual bool canDiagnoseLastRun() const = 0;
    virtual void diagnoseLastRun() = 0;
    // Opens Project Settings at AI and Privacy, with project-backed controls when available.
    virtual void openAiPrivacySettings() = 0;
    // Edit > Preferences... (srs.fr.14.46): the Editor's per-user preferences (DEC-201.5).
    [[nodiscard]] virtual bool canOpenPreferences() const { return false; }
    virtual void openPreferences() {}
    // Help > Documentation and Report a Bug: opens `url` in the default web browser (srs.fr.34.1,
    // 34.3).
    [[nodiscard]] virtual bool canOpenWebPage() const { return false; }
    virtual void openWebPage(const std::string& /*url*/) {}
    // Help > Keyboard Shortcuts and About Aegis (srs.fr.34.2, 34.4).
    virtual void openShortcutReference() {}
    virtual void openAbout() {}
};

// One line of a menu: a command, or a submenu of further entries.
struct MenuEntry {
    Command command;
    // True for a submenu; only its label is used from `command`. A submenu with no entries, such
    // as File > Open Recent with no recent scene, is disabled.
    bool isSubmenu = false;
    std::vector<MenuEntry> submenu;
    // For a submenu whose entries change, such as File > Open Recent: called each time the
    // submenu is drawn, in place of `submenu`.
    std::function<std::vector<MenuEntry>()> submenuSource;
    // Draws a separator line above the entry.
    bool separatorBefore = false;
};

// One menu of the menu bar.
struct Menu {
    std::string title;
    std::vector<MenuEntry> entries;
    // The condition under which the menu opens; empty: always. A disabled menu's title is drawn
    // in muted text (srs.fr.14.5).
    std::function<bool()> enabled;

    [[nodiscard]] bool isEnabled() const { return !enabled || enabled(); }
};

// The pages behind Help > Documentation and Help > Report a Bug.
inline constexpr const char* documentationUrl =
    "https://github.com/team1-sp/project/blob/main/docs/README.md";
inline constexpr const char* reportBugUrl =
    "https://github.com/team1-sp/project/issues/new?template=2-bug.yml";

// The menu bar: File, Edit, Assets, Entity, Component, Run, AI, Window and Help, with the items of
// D-01 to D-09 (srs.fr.14.4). An item whose feature is not built yet is disabled (srs.fr.14.5).
// `actions` must outlive the menus.
[[nodiscard]] std::vector<Menu> buildMainMenu(IEditorActions& actions);

// The Entity menu's creation items (srs.fr.21.1 to 21.7): Create Empty (Ctrl+Shift+N), then the
// 2D Object and Demo submenus. The Entity menu and the Hierarchy's + button (srs.fr.18.17) show
// them. `actions` must outlive the entries.
[[nodiscard]] std::vector<MenuEntry> buildCreateEntityEntries(IEditorActions& actions);

// The panel tab menu (E-07, srs.fr.14.16 to 14.21): Maximize, Close Tab, Add Tab, Lock and Reset
// Layout. Its shortcuts act on the active panel. `actions` must outlive the entries.
[[nodiscard]] std::vector<MenuEntry> buildPanelTabMenu(IEditorActions& actions);

// The toolbar buttons of C-01, left to right: the five transform tools (Q, W, E, R, T), the
// Pivot/Center (Z), Global/Local (X) and Snap (Ctrl+G, DEC-84.6) toggles, Play, Pause and Step, and
// AI Assistant. The toggles' labels name the current option (srs.fr.17.6, 17.7). Play, Pause and
// Step are the Run menu's commands (srs.fr.17.16).
[[nodiscard]] std::vector<Command> buildToolbar(IEditorActions& actions);

} // namespace editor
