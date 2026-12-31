#pragma once

#include <array>
#include <chrono>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assistant_chat_panel.hpp"
#include "consent_dialog.hpp"
#include "editor/ai_privacy_settings.hpp"
#include "editor/assistant_chat.hpp"
#include "editor/assistant_entry_points.hpp"
#include "editor/build_controller.hpp"
#include "editor/collider_editing.hpp"
#include "editor/command.hpp"
#include "editor/component_picker.hpp"
#include "editor/components_panel.hpp"
#include "editor/console_model.hpp"
#include "editor/editor_preferences.hpp"
#include "editor/editor_session.hpp"
#include "editor/entity_deletion.hpp"
#include "editor/entity_navigation.hpp"
#include "editor/field_editing.hpp"
#include "editor/game_view.hpp"
#include "editor/hierarchy_panel.hpp"
#include "editor/inspector.hpp"
#include "editor/main_menu.hpp"
#include "editor/panel_layout.hpp"
#include "editor/play_mode.hpp"
#include "editor/process_launcher.hpp"
#include "editor/question_consent.hpp"
#include "editor/scene_edit_controller.hpp"
#include "editor/scene_overlays.hpp"
#include "editor/scene_view.hpp"
#include "editor/scene_view_camera.hpp"
#include "editor/scene_view_marks.hpp"
#include "editor/scene_workspace.hpp"
#include "editor/status_bar.hpp"
#include "editor/systems_panel.hpp"
#include "editor/undo_history.hpp"
#include "engine/rendering/rendering_settings.hpp"
#include "help_dialogs.hpp"
#include "panel_dock.hpp"

namespace engine::rendering {
struct SceneOrder;
}

namespace engine::rendering_raylib {
class GameViewRenderer;
class SceneViewRenderer;
} // namespace engine::rendering_raylib

namespace editor {

// Draws the Editor's main window with Dear ImGui each render frame (srs.fr.14.1): the menu bar
// and the toolbar at the top, Hierarchy on the left, Scene and Game in the centre, Inspector on
// the right, Project and Console at the bottom and the status bar at the very bottom. The panels
// are empty until their stories fill them.
class MainWindowView final : public IEditorActions {
public:
    // Ends the Editor's run; called once the unsaved-changes check has passed.
    using CloseEditor = std::function<void()>;
    // Shows a new title in the main window's title bar.
    using SetTitle = std::function<void(const std::string&)>;
    // Switches the main window between borderless fullscreen and its state before (US-14.7).
    using ToggleFullscreen = std::function<void()>;
    // The main window's size, position and state now (DEC-201.4); nullopt when unknown.
    using WindowStateSource = std::function<std::optional<engine::WindowState>()>;

    // `session` and `status` must outlive the view.
    MainWindowView(EditorSession& session, EditorStatus& status, ConsoleModel& console,
                   AssistantEntryPoints& assistant, AssistantChat& assistantChat,
                   ProjectSettingsState& projectSettings, IExternalCodeEditor& externalEditor,
                   IEntityNavigator& entityNavigator, CloseEditor closeEditor, SetTitle setTitle,
                   AiPrivacySettingsController* aiSettings = nullptr);

    // The open project's scenes (US-15.1); null while no project is open. `toasts` is where the
    // Editor's toasts come from. Both must outlive the view.
    void setScenes(SceneWorkspace* scenes, ToastQueue* toasts);
    // The service state and consent rules in front of every question (US-33.4). Must outlive the
    // view; null: the AI service is offline.
    void setConsent(ConsentingQuestionSender* consent) { consent_ = consent; }
    // The undo history of the open project's scenes (US-16.1); null while no project is open.
    void setUndoHistory(UndoHistory* history) { history_ = history; }
    // Play mode of the open project's scenes (US-17.2); null while no project is open.
    void setPlayMode(PlayMode* play) { play_ = play; }
    // Where the Components panel (US-26.1) reads which components the project's scripts define.
    void setProjectComponents(std::function<ProjectComponents()> source) {
        projectComponents_ = std::move(source);
    }
    // The Systems panel (US-25.1), and the World of both panels; empty without a project.
    void setSystems(SystemsController* systems) { systems_ = systems; }
    // Build Settings and Build of the open project (US-28.1); null while no project is open.
    void setBuild(BuildController* build);
    // The Editor's selection, which the Hierarchy changes (US-18.2); null in views without one.
    void setSelection(EntityNavigation* selection) { selection_ = selection; }
    // What the Hierarchy's eye and lock icons set for the Scene view (US-18.3); must outlive the
    // view.
    void setSceneViewMarks(SceneViewMarks* marks) { marks_ = marks; }
    // The renderer that draws the World into the Scene view (US-19.1); null while no project is
    // open. It draws in the scene order given to setGameView() and must outlive the view.
    void setSceneViewRenderer(engine::rendering_raylib::SceneViewRenderer* renderer) {
        sceneRenderer_ = renderer;
    }
    // The Game view (US-20.1): its controls and keyboard capture, the renderer that draws the
    // World into it, the scene order it draws in (kept to the loaded scene here) and the project's
    // Rendering settings, for the Stats overlay's target rate. Null while no project is open; all
    // must outlive the view.
    void setGameView(GameViewModel* model, engine::rendering_raylib::GameViewRenderer* renderer,
                     engine::rendering::SceneOrder* sceneOrder,
                     engine::rendering::RenderingSettings settings);
    // What F11 does (srs.fr.14.43); without it F11 does nothing.
    void setToggleFullscreen(ToggleFullscreen toggleFullscreen) {
        toggleFullscreen_ = std::move(toggleFullscreen);
    }

    // The Editor's per-user preferences (DEC-201.5): Edit > Preferences... changes them, the UI
    // scale follows them and the main window's size, and the store follows the window through
    // `windowState`. Null: Preferences stays disabled. `store` must outlive the view.
    void setPreferences(EditorPreferencesStore* store, WindowStateSource windowState) {
        preferences_ = store;
        windowState_ = std::move(windowState);
    }

    // The open project's tags and layers, which the Inspector's Tag ▾ and Layer ▾ list, and how
    // Add Tag… adds one to the project (US-22.1). Null and empty while no project is open; the
    // list must outlive the view.
    using AddTag = std::function<AddTagResult(std::string_view name)>;
    void setTagsAndLayers(const TagsAndLayers* labels, AddTag addTag);
    // Opens web pages, such as a component's documentation (srs.fr.22.21); null: Open
    // Documentation is disabled. Must outlive the view.
    void setLauncher(IProcessLauncher* launcher) { launcher_ = launcher; }
    // The assets the asset fields' pickers list (srs.fr.22.26); null: the pickers are empty.
    // Must outlive the view.
    void setAssetCatalog(IAssetCatalog* assets) { assets_ = assets; }
    // srs.fr.22.32: the collider type whose handles the Scene view shows, set by Edit Collider.
    [[nodiscard]] std::optional<engine::TypeId> editedCollider() const { return editedCollider_; }

    // Builds this render frame's interface. Call it between ImGui::NewFrame() and ImGui::Render().
    void draw();

    void exit() override;
    [[nodiscard]] bool canOpenScenes() const override;
    void newScene() override;
    void openScene() override;
    [[nodiscard]] std::vector<std::string> recentScenes() const override;
    void openRecentScene(const std::string& name) override;
    [[nodiscard]] bool canSaveScene() const override;
    void saveScene() override;
    void saveSceneAs() override;
    [[nodiscard]] bool canOpenBuildSettings() const override;
    void openBuildSettings() override;
    [[nodiscard]] bool canBuildAndRun() const override;
    void buildAndRun() override;
    [[nodiscard]] bool canUndo() const override;
    [[nodiscard]] std::string undoLabel() const override;
    void undo() override;
    [[nodiscard]] bool canRedo() const override;
    [[nodiscard]] std::string redoLabel() const override;
    void redo() override;
    [[nodiscard]] bool canPlay() const override;
    [[nodiscard]] bool isPlaying() const override;
    void play() override;
    [[nodiscard]] bool isPaused() const override;
    void pause() override;
    [[nodiscard]] bool canStep() const override;
    void step() override;
    [[nodiscard]] bool canUseTransformTools() const override;
    [[nodiscard]] TransformToolState transformTools() const override { return transformTools_; }
    void chooseTransformTool(TransformTool tool) override;
    void toggleGizmoOrigin() override;
    void toggleGizmoAxes() override;
    void toggleGridSnap() override;
    [[nodiscard]] bool canCreateEntity() const override;
    [[nodiscard]] bool canSetCameraTarget() const override;
    [[nodiscard]] std::string cameraTargetProblem() const override;
    void setSelectedAsCameraTarget() override;
    [[nodiscard]] bool canMoveSprite() const override;
    void moveSelectedSprite(SpriteEnd end) override;
    [[nodiscard]] bool isEntityPanelActive() const override;
    [[nodiscard]] bool canDeleteSelection() const override;
    void deleteSelection() override;
    [[nodiscard]] bool canRenameSelection() const override;
    void renameSelection() override;
    [[nodiscard]] bool canSelectAll() const override;
    void selectAll() override;
    [[nodiscard]] bool canFrameSelection() const override;
    void frameSelection() override;
    [[nodiscard]] bool canFind() const override;
    void find() override;
    void createEntity(NewEntityKind kind) override;
    [[nodiscard]] bool canUseComponentMenu() const override;
    [[nodiscard]] bool canAddComponent(const std::string& typeName) const override;
    void addComponent(const std::string& typeName) override;
    void openComponentPicker() override;
    void showPanel(Panel panel) override;
    [[nodiscard]] std::optional<Panel> activePanel() const override { return panels_.active(); }
    [[nodiscard]] bool isPanelMaximized() const override;
    void toggleMaximizedPanel() override;
    void closePanel() override;
    void addPanelTab(Panel panel) override;
    [[nodiscard]] bool canLockPanel() const override;
    [[nodiscard]] bool isPanelLocked() const override;
    void togglePanelLock() override;
    void resetLayout() override { panels_.reset(); }
    void openAssistant() override;
    void toggleAssistant() override;
    [[nodiscard]] bool canAskAboutSelection() const override;
    void askAboutSelection() override;
    [[nodiscard]] bool canDiagnoseLastRun() const override;
    void diagnoseLastRun() override;
    void openAiPrivacySettings() override;
    [[nodiscard]] bool canOpenPreferences() const override { return preferences_ != nullptr; }
    void openPreferences() override { preferencesOpen_ = preferences_ != nullptr; }
    [[nodiscard]] bool canOpenWebPage() const override { return launcher_ != nullptr; }
    void openWebPage(const std::string& url) override;
    void openShortcutReference() override { helpDialogs_.openShortcuts(); }
    void openAbout() override { helpDialogs_.openAbout(); }

private:
    // Edit > Preferences... (F-05, DEC-201.5): UI scale, Auto-scale with window and Reset to
    // Defaults; every change applies at once (srs.fr.14.47).
    void drawPreferences();
    // After the frame's last widget: follows the main window, saves the preferences when due and
    // sets the UI scale the next frame is drawn with (DEC-201.3).
    void applyPreferences();
    void updateTitle();
    void runShortcuts(const std::vector<MenuEntry>& entries, const ShortcutFocus& focus);
    void runShortcut(const Command& command, const ShortcutFocus& focus);
    void drawMenuBar();
    void drawMenuEntries(const std::vector<MenuEntry>& entries);
    void drawToolbar();
    void drawStatusBar();
    void drawPanels();
    void drawPanelContents(Panel panel);
    void drawAssistantPanel();
    void drawConsolePanel();
    // The Hierarchy panel (C-02): search box and entity tree (US-18.1).
    void drawHierarchyPanel();
    // The Systems panel (C-09, US-25.1). drawSystemRow() returns the system dropped on the row.
    void drawSystemsPanel();
    std::optional<engine::SystemId> drawSystemRow(const SystemRow& row);
    void drawSystemDetails();
    void drawResetOrderDialog();
    // The Components panel (C-15, US-26.1).
    void refreshComponents();
    void drawComponentsPanel();
    void drawComponentsToolbar();
    // The two first steps of a scene without entities (B-06, srs.fr.14.32 to 14.34).
    void drawEmptyHierarchy();
    // US-18.4: drag and drop of the last drawn row (`textX` is where its name starts), applied
    // after the tree is drawn as one undo step; the entity and empty-area menus (E-01, E-02).
    // A row's badges and camera icon after its name, whose top right corner is `nameEnd`, and its
    // eye and lock icons at the right edge (srs.fr.18.12 to 18.16).
    void drawRowIcons(const HierarchyRow& row, engine::Vec2 nameEnd, bool isCameraTarget);
    void drawRowDragAndDrop(const HierarchyRow& row, const std::string& name, float textX,
                            bool searching);
    void applyPendingDrop();
    void drawEntityContextMenu(engine::EntityId id);
    void drawEmptyAreaContextMenu();
    // The entity the Entity menu's single-entity commands act on: the only selected one, while the
    // scene can be edited.
    [[nodiscard]] std::optional<engine::EntityId> soleEditableEntity() const;
    // Which scenes are loaded, the active one first.
    [[nodiscard]] engine::rendering::SceneOrder loadedScenes() const;
    void selectChildren(engine::EntityId id);
    // The Inspector panel (C-05, inspector_panel.cpp): the entity header of US-22.1, the Add Tag
    // dialog and one foldout per shared component. A header edit is one undo step in Edit mode and
    // applies at once in Play mode (srs.fr.17.18).
    void drawInspectorPanel();
    void drawEntityHeader(const EntityHeader& header);
    void drawTagCombo(const EntityHeader& header, const TagsAndLayers& labels);
    void drawLayerCombo(const EntityHeader& header, const TagsAndLayers& labels);
    void drawAddTagDialog();
    // US-22.2: a component's foldout header with its checkbox, (i) popover and ⋮ menu (E-04),
    // and the dialog that names the components a removal takes with it (F-02).
    void drawComponentFoldout(const EntityHeader& header, const SharedComponent& component);
    void drawComponentInfo();
    void drawComponentMenu(const EntityHeader& header, const SharedComponent& component);
    void requestRemoveComponent(const EntityHeader& header, const SharedComponent& component);
    // US-22.3: the fields of a component foldout, one row each (srs.fr.22.22 to 22.33).
    void drawComponentFields(const EntityHeader& header, const SharedComponent& component);
    void drawFieldValue(const EntityHeader& header, const engine::ComponentTypeInfo& type,
                        const FieldRow& row);
    // One number box: `key` names it, `shown` is its text ("" when the entities differ), `axis`
    // is the X or Y of a Vec2 field (0 or 1) or -1. Typed text is stored on Enter or focus loss.
    void drawNumberBox(const EntityHeader& header, const engine::ComponentTypeInfo& type,
                       std::size_t field, int axis, const std::string& key, const char* dragLabel);
    void drawAssetField(const EntityHeader& header, const engine::ComponentTypeInfo& type,
                        std::size_t field, const std::string& key);
    // US-36.5: an entity reference field (C-05d); setting it, or a toast that says why not; and the
    // Pick Entity dialog (F-16), which pickEntity() answers. pickEntity() returns false when the
    // dialog is not open.
    void drawEntityField(const EntityHeader& header, const engine::ComponentTypeInfo& type,
                         std::size_t field, const std::string& key);
    void setEntityReference(const EntityHeader& header, const engine::ComponentTypeInfo& type,
                            std::size_t field, engine::EntityId target, const std::string& key);
    void drawPickEntityDialog();
    bool pickEntity(engine::EntityId target);
    void drawColorField(const EntityHeader& header, const engine::ComponentTypeInfo& type,
                        std::size_t field, const std::string& key);
    // Stores `value` as one undo step (srs.fr.22.33), or flashes the field red with the reason.
    void commitField(const EntityHeader& header, const engine::ComponentTypeInfo& type,
                     std::size_t field, const engine::FieldValue& value, const std::string& key);
    // srs.fr.22.23: a drag that started on a label or a picker; ends as one undo step.
    void beginFieldDrag(const EntityHeader& header, engine::TypeId type, const std::string& key);
    // Stores `value` live during the drag; endFieldDrag() makes the last one that was accepted the
    // undo step.
    void dragFieldTo(const EntityHeader& header, engine::TypeId type, std::size_t field,
                     const engine::FieldValue& value);
    void endFieldDrag(const engine::ComponentTypeInfo& type, std::size_t field);
    void flashField(const std::string& key, std::string problem);
    [[nodiscard]] bool flashing(const std::string& key) const;
    void drawRemoveComponentDialog();
    // US-22.5: the Add Component button under the foldouts, the Add Component picker (F-03), and
    // adding a component to entities as one undo step, with a Console warning for each entity
    // that already had it (srs.fr.22.54) and its foldout shown open at the bottom (srs.fr.22.51).
    void drawAddComponentButton(const EntityHeader& header);
    void drawComponentPicker();
    void addComponentTo(const std::vector<engine::EntityId>& ids, const ComponentChoice& choice);
    void applyHeaderEdit(std::string_view action, const std::vector<engine::EntityId>& ids,
                         const std::function<void()>& change);
    // The Scene view (C-03, US-19.1): the canvas with its grid, sprites, collider outlines and
    // camera bounds, pan and zoom, the zoom percentage and the cursor's world coordinates.
    void drawSceneViewPanel();
    // srs.fr.19.13, 19.14: Grid, the grid step field and Gizmos ▾ in the canvas's top-left corner.
    void drawOverlayControls(engine::Vec2 origin);
    // US-19.2: selection and gizmo drags on the canvas (in Edit mode only, DEC-92.2), then the
    // selection box and the gizmo drawn over it; `origin` is the canvas's top-left corner on the
    // screen and `fb` the framebuffer scale, from screen to canvas pixels.
    void updateSceneEdit(const SceneViewInput& input, float handleScale);
    void drawSceneEditOverlay(engine::Vec2 origin, engine::Vec2 fb, float handleScale) const;
    // The Game view (C-04, US-20.1): Resolution ▾, Scale, Maximize on Play, Mute and Stats above
    // the game image, the Custom… dialog and the Stats overlay.
    void drawGameViewPanel();
    void drawGameViewControls();
    void drawCustomResolutionDialog();
    void drawGameImage();
    void drawStatsOverlay(float left, float top, int drawCalls);
    // srs.fr.20.5: during Play mode with Maximize on Play, the Game view covers the panels.
    void drawMaximizedGameView();
    void drawProjectSettings();
    // The Build Settings dialog (F-06, US-28.1) while it is open, and the unsaved-changes question
    // a build asks first (srs.fr.28.8).
    void drawBuildSettingsDialog();
    void drawBuildUnsavedDialog();
    // The build progress and result dialog (F-12 to F-12c, US-28.2).
    void drawBuildProgressDialog();
    // The Unsaved Changes dialog (F-01, srs.fr.15.22) while the scenes ask for it.
    void drawUnsavedChangesDialog();
    // srs.fr.35.5 to 35.8: F-02 for entities that others refer to, and the deletion itself, one
    // undo step.
    void drawDeleteConfirmation();
    void deleteNow(const std::vector<engine::EntityId>& ids);
    // Opens the name of `id` for editing in its Hierarchy row (srs.fr.16.12).
    void startRenaming(engine::EntityId id);
    void drawToasts();
    // srs.fr.17.17: the whole main window is tinted during Play mode.
    void drawPlayTint();
    // srs.fr.15.25: an action that replaces the scene or closes the Editor stops Play mode first.
    void stopPlay();
    // Turns an AI-and-Privacy request from the assistant entry points into the settings window.
    void openRequestedProjectSettings();

    EditorSession& session_;
    EditorStatus& status_;
    ConsoleModel& console_;
    AssistantEntryPoints& assistant_;
    AssistantChat& assistantChat_;
    AssistantChatPanel assistantChatPanel_;
    ProjectSettingsState& projectSettings_;
    IExternalCodeEditor& externalEditor_;
    IEntityNavigator& entityNavigator_;
    AiPrivacySettingsController* aiSettings_;
    ConsentingQuestionSender* consent_ = nullptr;
    ConsentDialog consentDialog_;
    SceneWorkspace* scenes_ = nullptr;
    ToastQueue* toasts_ = nullptr;
    UndoHistory* history_ = nullptr;
    SceneViewMarks* marks_ = nullptr;
    PlayMode* play_ = nullptr;
    BuildController* build_ = nullptr;
    ToastBoard toastBoard_;
    CloseEditor closeEditor_;
    SetTitle setTitle_;
    ToggleFullscreen toggleFullscreen_;
    EditorPreferencesStore* preferences_ = nullptr;
    WindowStateSource windowState_;
    bool preferencesOpen_ = false;
    bool showShortcutsList_ = false; // Preferences unfolds its Shortcuts list (srs.fr.34.8)
    HelpDialogs helpDialogs_;
    std::vector<ShortcutGroup> shortcuts_; // every command, for the reference and Preferences
    Platform platform_;
    std::vector<Menu> menus_;
    std::vector<Command> toolbar_;
    std::vector<MenuEntry> panelTabMenu_;
    // The Entity menu's creation items, also behind the Hierarchy's + button (srs.fr.18.17).
    std::vector<MenuEntry> createEntries_;
    // The empty-area menu's Create ▸ places at the scene root whatever is selected (srs.fr.18.35).
    bool createAtRoot_ = false;
    // A Hierarchy drop waiting to be applied after the tree is drawn; target noEntity: the root.
    struct PendingDrop {
        engine::EntityId dragged = engine::noEntity;
        engine::EntityId target = engine::noEntity;
        DropPlace place = DropPlace::Onto;
    };
    std::optional<PendingDrop> pendingDrop_;
    static constexpr const char* entityPayload = "AEGIS_ENTITY";
    std::string shownTitle_;
    // Which panels are open, and where they are docked (US-14.3). Edit > Select All and Find act on
    // the active one (srs.fr.16.14, 16.16).
    PanelLayout panels_;
    PanelDock panelDock_{panels_};
    bool focusMessageBox_ = false;    // of the AI Assistant, in this frame
    bool searchFocusPending_ = false; // in the active panel
    std::array<char, 256> consoleSearch_{};
    HierarchyPanelModel hierarchy_;
    EntityNavigation* selection_ = nullptr;
    SceneViewCamera sceneCamera_;
    SceneViewModel sceneView_{sceneCamera_};
    // The transform tool options (DEC-92.1), set by the toolbar and its keys (US-17.1).
    TransformToolState transformTools_;
    // srs.fr.19.13, 19.14: the overlay's choices and the text in its grid step field.
    SceneOverlays overlays_;
    std::array<char, 32> gridStepText_{};
    bool editingGridStep_ = false;
    SceneEditController sceneEdit_;
    // srs.fr.22.32: Edit Collider's handle drags and where its handles are on the canvas.
    ColliderEditController colliderEdit_;
    std::vector<engine::Vec2> colliderHandlesShown_;
    engine::rendering_raylib::SceneViewRenderer* sceneRenderer_ = nullptr;
    std::array<char, 256> hierarchySearch_{};
    // The name being edited in a Hierarchy row (srs.fr.21.1): 64 bytes and the terminator.
    std::array<char, 65> renameBuffer_{};
    bool renameFocusPending_ = false;
    // The Inspector (US-22.1): its padlock, the project's tags and layers, the Name field's text
    // and the Add Tag dialog's name, error and entities.
    InspectorModel inspector_;
    const TagsAndLayers* tagsAndLayers_ = nullptr;
    AddTag addTag_;
    std::array<char, 65> inspectorName_{};
    std::array<char, 65> newTagName_{};
    std::string newTagError_;
    std::vector<engine::EntityId> addTagFor_;
    bool addTagPending_ = false;
    // US-22.2: the (i) popover's description, read when it opens; the removal waiting for F-02.
    std::optional<ComponentInfo> componentInfo_;
    struct PendingRemove {
        std::vector<engine::EntityId> ids;
        engine::TypeId type{};
        std::vector<engine::TypeId> dependents;
        std::string message;
    };
    std::optional<PendingRemove> pendingRemove_;
    // The field that the Pick Entity dialog sets, while it is open.
    struct EntityPick {
        std::vector<engine::EntityId> ids;
        engine::TypeId type{};
        std::size_t field = 0;
        std::string key;
        engine::EntityId highlighted = engine::noEntity;
        engine::Vec2 at{}; // where the dialog opens, on the screen
    };
    std::optional<EntityPick> entityPick_;
    ComponentsPanelModel components_;
    std::function<ProjectComponents()> projectComponents_;
    std::array<char, 65> componentSearch_{};
    std::optional<ComponentColumn> sortComponentsBy_;
    const engine::TypeRegistry* listedTypes_ = nullptr; // compared only, never read
    engine::AssetId listedScene_{};
    SystemsController* systems_ = nullptr;
    std::string selectedSystem_; // by name, which a scripts reload keeps
    std::array<char, 65> entityPickSearch_{};
    bool pickMouseWasDown_ = false;
    bool pickClickHeld_ = false;
    // The entities F-02 asks about, and what refers to them.
    struct PendingDelete {
        std::vector<engine::EntityId> ids;
        std::string subject;
        std::vector<EntityReference> references;
    };
    std::optional<PendingDelete> pendingDelete_;
    bool removeDialogPending_ = false;
    // US-22.5: the picker, where it opens (under the Inspector's button, or centred for the
    // Component menu), its search text, and the component whose new foldout to scroll to.
    ComponentPickerModel picker_;
    bool pickerOpenPending_ = false;
    bool pickerRefocus_ = false;
    std::optional<engine::Vec2> pickerAnchor_;
    std::array<char, 128> pickerSearch_{};
    std::optional<engine::TypeId> scrollToComponent_;
    IProcessLauncher* launcher_ = nullptr;
    // US-22.3: the text of the number box being typed in, the drag in progress, the fields that
    // flash red with their reason, the asset catalog and the collider whose handles are shown.
    std::string typingKey_;
    std::array<char, 128> typingText_{};
    std::optional<FieldDrag> fieldDrag_;
    std::string dragKey_;
    std::optional<engine::FieldValue> dragValue_; // the last value the drag stored
    struct FieldFlash {
        double until = 0.0;
        std::string problem;
    };
    std::map<std::string, FieldFlash> flashes_;
    IAssetCatalog* assets_ = nullptr;
    std::optional<engine::TypeId> editedCollider_;
    std::array<char, 512> serviceAddress_{};
    bool projectSettingsOpen_ = false;
    GameViewModel* gameView_ = nullptr;
    engine::rendering_raylib::GameViewRenderer* gameRenderer_ = nullptr;
    engine::rendering::SceneOrder* sceneOrder_ = nullptr;
    engine::rendering::RenderingSettings renderingSettings_{};
    GameViewStats gameStats_;
    std::array<char, 16> customWidth_{};
    std::array<char, 16> customHeight_{};
    bool customDialogPending_ = false;
    bool maximizedFocusPending_ = true;
    bool firstFrame_ = true;
};

} // namespace editor
