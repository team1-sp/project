#include "main_window_view.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "dialog_input.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"
#include "engine/rendering/sprite_view.hpp"
#include "engine/rendering_raylib/game_view_renderer.hpp"
#include "engine/rendering_raylib/scene_view_renderer.hpp"
#include "theme.hpp"
#include <IconsFontAwesome6.h>

namespace editor {

namespace {

// Indexed by Key, in the order of its enumerators.
constexpr std::array<ImGuiKey, 31> imguiKeys = {
    ImGuiKey_A,     ImGuiKey_B, ImGuiKey_C,  ImGuiKey_D,  ImGuiKey_E,      ImGuiKey_F,
    ImGuiKey_G,     ImGuiKey_H, ImGuiKey_N,  ImGuiKey_O,  ImGuiKey_P,      ImGuiKey_Q,
    ImGuiKey_R,     ImGuiKey_S, ImGuiKey_T,  ImGuiKey_V,  ImGuiKey_W,      ImGuiKey_X,
    ImGuiKey_Y,     ImGuiKey_Z, ImGuiKey_1,  ImGuiKey_2,  ImGuiKey_3,      ImGuiKey_4,
    ImGuiKey_5,     ImGuiKey_6, ImGuiKey_F2, ImGuiKey_F4, ImGuiKey_Delete, ImGuiKey_Escape,
    ImGuiKey_Space,
};

// Dear ImGui's Ctrl stands for Cmd on macOS (ConfigMacOSXBehaviors), as srs.fr.14.6 asks.
ImGuiKeyChord keyChord(const Shortcut& shortcut) {
    ImGuiKeyChord chord = imguiKeys.at(static_cast<std::size_t>(shortcut.key));
    if (shortcut.ctrl) {
        chord |= ImGuiMod_Ctrl;
    }
    if (shortcut.shift) {
        chord |= ImGuiMod_Shift;
    }
    if (shortcut.alt) {
        chord |= ImGuiMod_Alt;
    }
    return chord;
}

} // namespace

MainWindowView::MainWindowView(EditorSession& session, EditorStatus& status, ConsoleModel& console,
                               AssistantEntryPoints& assistant, AssistantChat& assistantChat,
                               ProjectSettingsState& projectSettings,
                               IExternalCodeEditor& externalEditor,
                               IEntityNavigator& entityNavigator, CloseEditor closeEditor,
                               SetTitle setTitle, AiPrivacySettingsController* aiSettings)
    : session_(session)
    , status_(status)
    , console_(console)
    , assistant_(assistant)
    , assistantChat_(assistantChat)
    , assistantChatPanel_(assistantChat)
    , projectSettings_(projectSettings)
    , externalEditor_(externalEditor)
    , entityNavigator_(entityNavigator)
    , aiSettings_(aiSettings)
    , closeEditor_(std::move(closeEditor))
    , setTitle_(std::move(setTitle))
    , platform_(currentPlatform())
    , menus_(buildMainMenu(*this))
    , toolbar_(buildToolbar(*this))
    , panelTabMenu_(buildPanelTabMenu(*this))
    , createEntries_(buildCreateEntityEntries(*this)) {
    shortcuts_ = shortcutReference(menus_, toolbar_, panelTabMenu_, platform_);
}

void MainWindowView::setGameView(GameViewModel* model,
                                 engine::rendering_raylib::GameViewRenderer* renderer,
                                 engine::rendering::SceneOrder* sceneOrder,
                                 engine::rendering::RenderingSettings settings) {
    gameView_ = model;
    gameRenderer_ = renderer;
    sceneOrder_ = sceneOrder;
    renderingSettings_ = settings;
}

void MainWindowView::setBuild(BuildController* build) {
    build_ = build;
    if (build_ != nullptr) {
        // srs.fr.28.16: Show Errors sends each build error to the Console and opens it.
        build_->setErrorSink([this](const std::vector<std::string>& errors) {
            for (const std::string& error : errors) {
                engine::LogEntry entry;
                entry.severity = engine::LogSeverity::Error;
                entry.message = "Build: " + error;
                console_.write(std::move(entry));
            }
            showPanel(Panel::Console);
        });
    }
}

void MainWindowView::setScenes(SceneWorkspace* scenes, ToastQueue* toasts) {
    scenes_ = scenes;
    toasts_ = toasts;
}

void MainWindowView::draw() {
    if (firstFrame_) {
        firstFrame_ = false;
        // Saved layouts come with the layout stories; until then every start shows the Default
        // layout, so Dear ImGui writes no imgui.ini.
        ImGui::GetIO().IniFilename = nullptr;
    }

    if (aiSettings_ != nullptr) {
        aiSettings_->poll();
        status_.aiService =
            aiSettings_->isServiceConnected() ? AiServiceState::Connected : AiServiceState::Offline;
    }
    // Closing the main window asked for the unsaved-changes check (srs.fr.14.3).
    if (session_.isUnsavedChangesDialogRequested()) {
        session_.clearUnsavedChangesDialogRequest();
        exit();
    }
    updateTitle();
    // srs.fr.20.7: every render frame counts towards the Stats overlay's FPS.
    gameStats_.frameRendered(static_cast<double>(ImGui::GetIO().DeltaTime));
    // srs.fr.20.8: the game's keyboard capture ends with Play mode.
    if (gameView_ != nullptr && !isPlaying()) {
        gameView_->playStopped();
    }
    // srs.fr.14.43, 14.44: F11 switches fullscreen in Edit and Play mode, also while a text field
    // has focus, a dialog is open or the Game view captures the keyboard. It is a window key, not
    // a shortcut on the scene, and no engine::Key, so it never reaches the game.
    if (toggleFullscreen_ && ImGui::IsKeyPressed(ImGuiKey_F11, false)) {
        toggleFullscreen_();
    }
    ShortcutFocus focus;
    focus.dialogOpen = ImGui::GetTopMostPopupModal() != nullptr;
    focus.menuOpen = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup);
    focus.gameHasKeyboard = gameView_ != nullptr && gameView_->keyboardCaptured();
    for (const Menu& menu : menus_) {
        runShortcuts(menu.entries, focus);
    }
    runShortcuts(panelTabMenu_, focus);
    for (const Command& command : toolbar_) {
        // Play, Pause and Step are the Run menu's commands; their shortcuts run there.
        if (command.label != "Play" && command.label != "Pause" && command.label != "Step") {
            runShortcut(command, focus);
        }
    }
    drawMenuBar();
    // The toolbar and the status bar take their height off the main viewport's work area first,
    // so the dock space fills what is left between them.
    drawToolbar();
    drawStatusBar();
    drawPanels();
    drawComponentPicker();
    openRequestedProjectSettings();
    drawProjectSettings();
    if (consent_ != nullptr) {
        consentDialog_.draw(*consent_);
    }
    if (helpDialogs_.draw(shortcuts_, canOpenPreferences())) {
        openPreferences();
        showShortcutsList_ = true;
    }
    drawPreferences();
    if (build_ != nullptr) {
        build_->poll();
    }
    drawBuildSettingsDialog();
    drawBuildUnsavedDialog();
    drawBuildProgressDialog();
    drawUnsavedChangesDialog();
    drawDeleteConfirmation();
    drawPickEntityDialog();
    drawToasts();
    drawPlayTint();
    applyPreferences();
}

void MainWindowView::exit() {
    stopPlay();
    if (scenes_ != nullptr) {
        scenes_->runAfterUnsavedCheck([this] {
            if (closeEditor_) {
                closeEditor_();
            }
        });
        return;
    }
    if (session_.confirmClose() && closeEditor_) {
        closeEditor_();
    }
}

bool MainWindowView::canOpenScenes() const {
    return scenes_ != nullptr && !scenes_->unsavedPrompt();
}

void MainWindowView::newScene() {
    if (canOpenScenes()) {
        stopPlay();
        scenes_->newScene();
    }
}

void MainWindowView::openScene() {
    if (canOpenScenes()) {
        stopPlay();
        scenes_->openScene();
    }
}

std::vector<std::string> MainWindowView::recentScenes() const {
    return scenes_ != nullptr ? scenes_->recentScenes() : std::vector<std::string>{};
}

void MainWindowView::openRecentScene(const std::string& name) {
    if (canOpenScenes()) {
        stopPlay();
        scenes_->openRecent(name);
    }
}

bool MainWindowView::canSaveScene() const {
    // Play mode's state is never saved; Stop first.
    return canOpenScenes() && scenes_->hasScene() && !isPlaying();
}

void MainWindowView::saveScene() {
    if (canSaveScene()) {
        (void)scenes_->save();
    }
}

void MainWindowView::saveSceneAs() {
    if (canSaveScene()) {
        scenes_->saveAs();
    }
}

bool MainWindowView::canOpenBuildSettings() const {
    return build_ != nullptr;
}

void MainWindowView::openBuildSettings() {
    if (canOpenBuildSettings()) {
        build_->openDialog();
    }
}

bool MainWindowView::canBuildAndRun() const {
    // A build reads the saved files, and Save and Build must not save Play mode's state: Stop
    // first (DEC-125.1).
    return build_ != nullptr && canOpenScenes() && !isPlaying() && build_->hasSceneInBuild();
}

void MainWindowView::buildAndRun() {
    if (canBuildAndRun()) {
        build_->buildAndRunFromMenu();
    }
}

bool MainWindowView::canUndo() const {
    return history_ != nullptr && canOpenScenes() && !isPlaying() && history_->canUndo();
}

std::string MainWindowView::undoLabel() const {
    return history_ != nullptr ? history_->undoLabel() : std::string("Undo");
}

void MainWindowView::undo() {
    if (canUndo()) {
        history_->undo();
    }
}

bool MainWindowView::canRedo() const {
    return history_ != nullptr && canOpenScenes() && !isPlaying() && history_->canRedo();
}

std::string MainWindowView::redoLabel() const {
    return history_ != nullptr ? history_->redoLabel() : std::string("Redo");
}

void MainWindowView::redo() {
    if (canRedo()) {
        history_->redo();
    }
}

bool MainWindowView::canPlay() const {
    return play_ != nullptr && canOpenScenes() && play_->canPlay();
}

bool MainWindowView::isPlaying() const {
    return play_ != nullptr && play_->isPlaying();
}

void MainWindowView::play() {
    if (!canPlay()) {
        return;
    }
    if (play_->togglePlay()) {
        showPanel(Panel::Game); // srs.fr.17.9
    }
}

bool MainWindowView::isPaused() const {
    return play_ != nullptr && play_->isPaused();
}

void MainWindowView::pause() {
    if (play_ != nullptr) {
        play_->togglePause();
    }
}

bool MainWindowView::canStep() const {
    return play_ != nullptr && play_->canStep();
}

void MainWindowView::step() {
    if (play_ != nullptr) {
        play_->step();
    }
}

bool MainWindowView::canUseTransformTools() const {
    // DEC-84.5: with a loaded scene, in Edit and Play mode; Play mode only keeps the choice, as
    // the Scene view neither selects nor drags then (DEC-92.2).
    return scenes_ != nullptr && scenes_->hasScene();
}

void MainWindowView::chooseTransformTool(TransformTool tool) {
    if (canUseTransformTools()) {
        transformTools_.tool = tool;
    }
}

void MainWindowView::toggleGizmoOrigin() {
    if (canUseTransformTools()) {
        transformTools_.origin = toggled(transformTools_.origin);
    }
}

void MainWindowView::toggleGizmoAxes() {
    if (canUseTransformTools()) {
        transformTools_.axes = toggled(transformTools_.axes);
    }
}

void MainWindowView::toggleGridSnap() {
    if (canUseTransformTools()) {
        transformTools_.snap = !transformTools_.snap;
    }
}

bool MainWindowView::canCreateEntity() const {
    // Stop throws away what changed during play (srs.fr.17.25), so the Entity menu edits the scene
    // only in Edit mode (DEC-96.1).
    return scenes_ != nullptr && scenes_->hasScene() && history_ != nullptr && !isPlaying();
}

void MainWindowView::createEntity(NewEntityKind kind) {
    if (!canCreateEntity()) {
        return;
    }
    const engine::World& world = std::as_const(*scenes_).world();
    const Placement placement =
        selection_ != nullptr && !createAtRoot_
            ? entityMenuPlacement(world, *selection_, scenes_->sceneId(), sceneCamera_.center())
            : Placement{engine::noEntity, sceneCamera_.center()};
    std::optional<engine::EntityId> created;
    history_->perform(std::string("Create ") + defaultName(kind),
                      [&] { created = scenes_->createEntity(kind, placement); });
    if (!created) {
        return;
    }
    // The new entity is selected and its row shown (srs.fr.21.1).
    if (selection_ != nullptr) {
        selection_->selectEntities({*created});
    }
    hierarchy_.reveal(world, *created);
    if (kind == NewEntityKind::Empty) {
        startRenaming(*created);
    }
}

std::optional<engine::EntityId> MainWindowView::soleEditableEntity() const {
    if (!canCreateEntity() || selection_ == nullptr || selection_->selectedEntities().size() != 1 ||
        !std::as_const(*scenes_).world().find(selection_->selectedEntities().front())) {
        return std::nullopt;
    }
    return selection_->selectedEntities().front();
}

engine::rendering::SceneOrder MainWindowView::loadedScenes() const {
    engine::rendering::SceneOrder order;
    order.scenes = {scenes_->sceneId()};
    return order;
}

bool MainWindowView::canSetCameraTarget() const {
    return soleEditableEntity() && cameraTargetProblem().empty();
}

std::string MainWindowView::cameraTargetProblem() const {
    // srs.fr.18.31.
    return soleEditableEntity() && !engine::rendering::findActiveCamera(
                                       std::as_const(*scenes_).world(), loadedScenes())
               ? "No enabled camera"
               : "";
}

void MainWindowView::setSelectedAsCameraTarget() {
    const std::optional<engine::EntityId> id = soleEditableEntity();
    if (!id || cameraTarget(std::as_const(*scenes_).world(), loadedScenes()) == *id) {
        return;
    }
    history_->perform("Set Camera Target",
                      [&] { (void)setCameraTarget(scenes_->world(), loadedScenes(), *id); });
}

bool MainWindowView::canMoveSprite() const {
    const std::optional<engine::EntityId> id = soleEditableEntity();
    if (!id) {
        return false;
    }
    const engine::World& world = std::as_const(*scenes_).world();
    return world.has<engine::SpriteComponent>(*world.find(*id));
}

void MainWindowView::moveSelectedSprite(SpriteEnd end) {
    if (!canMoveSprite()) {
        return;
    }
    const engine::EntityId id = selection_->selectedEntities().front();
    history_->perform(end == SpriteEnd::Front ? "Move to Front" : "Move to Back",
                      [&] { (void)moveSpriteTo(scenes_->world(), scenes_->sceneId(), id, end); });
}

void MainWindowView::stopPlay() {
    if (play_ != nullptr) {
        play_->stop();
    }
}

void MainWindowView::drawPlayTint() {
    if (!isPlaying()) {
        return;
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::GetForegroundDrawList()->AddRectFilled(
        viewport->Pos,
        ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y),
        themeColor::playTint);
}

void MainWindowView::drawUnsavedChangesDialog() {
    constexpr const char* title = "Unsaved Changes";
    if (scenes_ == nullptr || !scenes_->unsavedPrompt()) {
        return;
    }
    if (!ImGui::IsPopupOpen(title)) {
        ImGui::OpenPopup(title);
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5F, 0.5F));
    bool open = true;
    if (!ImGui::BeginPopupModal(title, &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        if (!open) {
            scenes_->answerUnsavedPrompt(UnsavedChoice::Cancel); // srs.fr.35.2
        }
        return;
    }
    const DialogAnswer keys = dialogAnswer(DialogRule::General, dialogInput());
    ImGui::TextUnformatted("Do you want to save the changes to these items?");
    for (const std::string& item : *scenes_->unsavedPrompt()) {
        ImGui::BulletText("%s", item.c_str());
    }
    ImGui::Spacing();
    std::optional<UnsavedChoice> choice;
    if (ImGui::Button("Save") || keys == DialogAnswer::Primary) {
        choice = UnsavedChoice::Save;
    }
    ImGui::SameLine();
    if (ImGui::Button("Don't Save")) {
        choice = UnsavedChoice::DontSave;
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || keys == DialogAnswer::Cancel) {
        choice = UnsavedChoice::Cancel;
    }
    if (choice) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    if (choice) {
        // After EndPopup: the answer may open a file dialog or close the Editor.
        scenes_->answerUnsavedPrompt(*choice);
    }
}

bool MainWindowView::isEntityPanelActive() const {
    return panels_.active() == Panel::Hierarchy || panels_.active() == Panel::Scene;
}

bool MainWindowView::canDeleteSelection() const {
    return canCreateEntity() && selection_ != nullptr && !selection_->selectedEntities().empty();
}

void MainWindowView::deleteSelection() {
    if (!canDeleteSelection()) {
        return;
    }
    const engine::World& world = std::as_const(*scenes_).world();
    const std::vector<engine::EntityId> ids = selection_->selectedEntities();
    std::vector<EntityReference> references = referencesTo(world, scenes_->sceneEntities(), ids);
    if (references.empty()) {
        deleteNow(ids); // srs.fr.16.10
        return;
    }
    pendingDelete_ = PendingDelete{ids, deletionSubject(world, ids), std::move(references)};
}

void MainWindowView::deleteNow(const std::vector<engine::EntityId>& ids) {
    history_->perform("Delete " + deletionSubject(std::as_const(*scenes_).world(), ids),
                      [&] { deleteEntities(scenes_->world(), ids); });
    selection_->clear();
}

bool MainWindowView::canRenameSelection() const {
    return soleEditableEntity().has_value();
}

void MainWindowView::renameSelection() {
    if (const std::optional<engine::EntityId> id = soleEditableEntity()) {
        startRenaming(*id);
    }
}

void MainWindowView::startRenaming(engine::EntityId id) {
    const engine::World& world = std::as_const(*scenes_).world();
    const std::optional<engine::Entity> e = world.find(id);
    if (!e) {
        return;
    }
    // The row must be there to edit the name in: a search that hides it is cleared.
    hierarchy_.reveal(world, id);
    const HierarchyView view = hierarchy_.build(world, scenes_->sceneName());
    if (std::none_of(view.rows.begin(), view.rows.end(),
                     [id](const HierarchyRow& row) { return row.id == id; })) {
        hierarchy_.clearSearch();
        hierarchySearch_.fill('\0');
    }
    const std::string_view name = world.get<engine::NameComponent>(*e).name.view();
    renameBuffer_.fill('\0');
    std::copy_n(name.begin(), std::min(name.size(), renameBuffer_.size() - 1),
                renameBuffer_.begin());
    hierarchy_.startRename(id);
    renameFocusPending_ = true;
    panels_.show(Panel::Hierarchy);
}

bool MainWindowView::canSelectAll() const {
    return panels_.active() == Panel::Hierarchy && selection_ != nullptr && scenes_ != nullptr &&
           scenes_->hasScene();
}

void MainWindowView::selectAll() {
    if (canSelectAll()) {
        HierarchyPanelModel::selectAll(
            hierarchy_.build(std::as_const(*scenes_).world(), scenes_->sceneName()), *selection_);
    }
}

bool MainWindowView::canFrameSelection() const {
    return scenes_ != nullptr && scenes_->hasScene() && selection_ != nullptr &&
           !selection_->selectedEntities().empty();
}

void MainWindowView::frameSelection() {
    if (canFrameSelection()) {
        (void)sceneCamera_.frame(std::as_const(*scenes_).world(), selection_->selectedEntities());
    }
}

bool MainWindowView::canFind() const {
    // The Project, Event Bus and Semantic Graph panels get their search boxes with their stories.
    return panels_.active() == Panel::Console ||
           (panels_.active() == Panel::Components && systems_ != nullptr) ||
           (panels_.active() == Panel::Hierarchy && scenes_ != nullptr && scenes_->hasScene());
}

void MainWindowView::find() {
    if (canFind()) {
        searchFocusPending_ = true;
        panels_.show(*panels_.active()); // a click on the menu took the focus
    }
}

void MainWindowView::drawDeleteConfirmation() {
    constexpr const char* title = "Delete";
    if (!pendingDelete_) {
        return;
    }
    if (!ImGui::IsPopupOpen(title)) {
        ImGui::OpenPopup(title);
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                            ImVec2(0.5F, 0.5F));
    bool open = true;
    if (!ImGui::BeginPopupModal(title, &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        if (!open) {
            pendingDelete_.reset();
        }
        return;
    }
    ImGui::Text("Delete %s?", pendingDelete_->subject.c_str());
    ImGui::Spacing();
    // srs.fr.35.5. A long list scrolls, so the buttons stay on the screen.
    ImGui::TextUnformatted("These references will become empty:");
    ImGui::SetNextWindowSizeConstraints(ImVec2(ImGui::GetFontSize() * 24.0F, 0.0F),
                                        ImVec2(FLT_MAX, ImGui::GetFontSize() * 16.0F));
    if (ImGui::BeginChild("##References", ImVec2(0.0F, 0.0F),
                          ImGuiChildFlags_AutoResizeX | ImGuiChildFlags_AutoResizeY)) {
        for (const EntityReference& reference : pendingDelete_->references) {
            ImGui::BulletText("%s", reference.text.c_str());
        }
    }
    ImGui::EndChild();
    ImGui::Spacing();
    ImGui::TextDisabled("This can be undone."); // srs.fr.35.7
    ImGui::Spacing();
    // srs.fr.35.13: Enter cancels; Delete needs a click.
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    const bool confirmed = ImGui::Button("Delete");
    ImGui::PopItemFlag();
    ImGui::SameLine();
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    const bool cancelled =
        ImGui::Button("Cancel") ||
        dialogAnswer(DialogRule::Destructive, dialogInput()) == DialogAnswer::Cancel;
    if (confirmed || cancelled) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    if (confirmed && canDeleteSelection()) {
        deleteNow(pendingDelete_->ids); // srs.fr.35.6
    }
    if (confirmed || cancelled) {
        pendingDelete_.reset();
    }
}

void MainWindowView::drawBuildSettingsDialog() {
    if (build_ == nullptr || !build_->isDialogOpen()) {
        return;
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5F, 0.5F));
    ImGui::SetNextWindowSize(ImVec2(560.0F, 460.0F), ImGuiCond_Appearing);
    bool open = true;
    constexpr ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
    if (!ImGui::Begin("Build Settings", &open, flags)) {
        ImGui::End();
        if (!open) {
            build_->closeDialog();
        }
        return;
    }
    const BuildSettings& settings = build_->settings();

    // srs.fr.28.1, 28.2: the scenes in the build, each with its checkbox, in an order the user
    // changes by dragging. The number is the ticked scene's place; 0 is the one the game loads
    // at start.
    ImGui::SeparatorText("Scenes In Build");
    const float footer = ImGui::GetFrameHeightWithSpacing() * 6.0F;
    ImGui::BeginChild("##BuildScenes", ImVec2(0.0F, -footer), ImGuiChildFlags_Borders);
    if (settings.scenes.empty()) {
        ImGui::TextDisabled("No scenes. Open a scene and click Add Open Scene.");
    }
    std::optional<std::pair<std::size_t, std::size_t>> move;
    int tickedIndex = 0;
    for (std::size_t i = 0; i < settings.scenes.size(); ++i) {
        const BuildScene& scene = settings.scenes[i];
        ImGui::PushID(static_cast<int>(i));
        bool included = scene.included;
        if (ImGui::Checkbox("##included", &included)) {
            build_->setIncluded(i, included);
        }
        ImGui::SameLine();
        const std::string number = scene.included ? std::to_string(tickedIndex++) : std::string();
        const float numberWidth = ImGui::CalcTextSize("000").x;
        ImGui::Selectable(scene.assetName.c_str(), false, ImGuiSelectableFlags_None,
                          ImVec2(ImGui::GetContentRegionAvail().x - numberWidth, 0.0F));
        if (ImGui::BeginDragDropSource()) {
            const int index = static_cast<int>(i);
            ImGui::SetDragDropPayload("AEGIS_BUILD_SCENE", &index, sizeof index);
            ImGui::TextUnformatted(scene.assetName.c_str());
            ImGui::EndDragDropSource();
        }
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("AEGIS_BUILD_SCENE")) {
                int from = 0;
                std::memcpy(&from, payload->Data, sizeof from);
                move = std::make_pair(static_cast<std::size_t>(from), i);
            }
            ImGui::EndDragDropTarget();
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%s", number.c_str());
        ImGui::PopID();
    }
    ImGui::EndChild();
    if (move) {
        build_->moveScene(move->first, move->second);
    }
    ImGui::BeginDisabled(!build_->canAddOpenScene());
    const bool addOpenScene = ImGui::Button("Add Open Scene");
    ImGui::EndDisabled();

    // srs.fr.28.4 to 28.6.
    ImGui::Spacing();
    constexpr float labelWidth = 130.0F;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Platform");
    ImGui::SameLine(labelWidth);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##Platform", "Windows")) {
        ImGui::Selectable("Windows", true);
        ImGui::EndCombo();
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Development build");
    ImGui::SameLine(labelWidth);
    bool development = settings.development;
    if (ImGui::Checkbox("##Development", &development)) {
        build_->setDevelopment(development);
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Output folder");
    ImGui::SameLine(labelWidth);
    const float browseWidth =
        ImGui::CalcTextSize("Browse...").x + ImGui::GetStyle().FramePadding.x * 2.0F;
    ImGui::SetNextItemWidth(-(browseWidth + ImGui::GetStyle().ItemSpacing.x));
    std::string shownFolder =
        settings.outputFolder.empty() ? std::string("Not set") : settings.outputFolder;
    ImGui::BeginDisabled();
    ImGui::InputText("##OutputFolder", shownFolder.data(), shownFolder.size() + 1,
                     ImGuiInputTextFlags_ReadOnly);
    ImGui::EndDisabled();
    ImGui::SameLine();
    const bool browse = ImGui::Button("Browse...");

    // srs.fr.28.7 to 28.9: Build is the primary button (Enter); Esc closes the dialog.
    ImGui::Separator();
    const float buttonsWidth =
        ImGui::CalcTextSize("Build").x + ImGui::CalcTextSize("Build and Run").x +
        ImGui::GetStyle().FramePadding.x * 4.0F + ImGui::GetStyle().ItemSpacing.x;
    ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - buttonsWidth);
    const bool buildable = build_->canBuild() && !isPlaying() && canOpenScenes();
    ImGui::BeginDisabled(!buildable);
    const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    const DialogAnswer keys =
        dialogAnswer(DialogRule::General, focused ? dialogInput() : DialogInput{}, buildable);
    const bool buildNow = ImGui::Button("Build") || keys == DialogAnswer::Primary;
    ImGui::SameLine();
    const bool buildAndRun = ImGui::Button("Build and Run");
    ImGui::EndDisabled();
    if (isPlaying()) {
        ImGui::TextDisabled("Stop Play mode to build.");
    }
    if (keys == DialogAnswer::Cancel) {
        open = false;
    }
    ImGui::End();
    if (!open) {
        build_->closeDialog();
    }
    // After End: these may open the operating system's dialogs.
    if (addOpenScene) {
        build_->addOpenScene();
    }
    if (browse) {
        build_->browseOutputFolder();
    }
    if (buildNow) {
        build_->build();
    } else if (buildAndRun) {
        build_->buildAndRun();
    }
}

void MainWindowView::drawBuildUnsavedDialog() {
    constexpr const char* title = "Unsaved Changes##Build";
    if (build_ == nullptr || !build_->unsavedPrompt()) {
        return;
    }
    if (!ImGui::IsPopupOpen(title)) {
        ImGui::OpenPopup(title);
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5F, 0.5F));
    bool open = true;
    if (!ImGui::BeginPopupModal(title, &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        if (!open) {
            build_->answerUnsavedPrompt(BuildUnsavedChoice::Cancel); // srs.fr.35.2
        }
        return;
    }
    const DialogAnswer keys = dialogAnswer(DialogRule::General, dialogInput());
    // srs.fr.28.8: the build uses the saved files.
    ImGui::TextUnformatted("These items have unsaved changes. The build uses the saved files.");
    for (const std::string& item : *build_->unsavedPrompt()) {
        ImGui::BulletText("%s", item.c_str());
    }
    ImGui::Spacing();
    std::optional<BuildUnsavedChoice> choice;
    if (ImGui::Button("Save and Build") || keys == DialogAnswer::Primary) {
        choice = BuildUnsavedChoice::SaveAndBuild;
    }
    ImGui::SameLine();
    if (ImGui::Button("Build Saved Version")) {
        choice = BuildUnsavedChoice::BuildSavedVersion;
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || keys == DialogAnswer::Cancel) {
        choice = BuildUnsavedChoice::Cancel;
    }
    if (choice) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    if (choice) {
        // After EndPopup: Save and Build may open a file dialog.
        build_->answerUnsavedPrompt(*choice);
    }
}

void MainWindowView::drawBuildProgressDialog() {
    constexpr const char* title = "Build##Progress";
    if (build_ == nullptr || !build_->isProgressDialogOpen()) {
        return;
    }
    if (!ImGui::IsPopupOpen(title)) {
        ImGui::OpenPopup(title);
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5F, 0.5F));
    ImGui::SetNextWindowSize(ImVec2(560.0F, 360.0F), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoSavedSettings)) {
        return;
    }
    const BuildStatus status = build_->buildStatus();
    const bool running = status.state == BuildState::Running;

    // srs.fr.28.10: progress bar and build log while it runs; both stay after it ends.
    switch (status.state) {
    case BuildState::Running:
        ImGui::TextUnformatted(status.cancelling ? "Cancelling..." : "Building...");
        break;
    case BuildState::Succeeded:
        ImGui::TextColored(ImVec4(0.28F, 0.82F, 0.45F, 1.0F), "Build succeeded");
        break;
    case BuildState::Failed: {
        // srs.fr.28.15: the number of errors.
        const std::size_t count = status.result.errors.size();
        ImGui::TextColored(ImVec4(0.92F, 0.28F, 0.28F, 1.0F), "Build failed \xC2\xB7 %zu %s", count,
                           count == 1 ? "error" : "errors");
        break;
    }
    case BuildState::Cancelled:
        ImGui::TextDisabled("Build cancelled. The output folder was not changed.");
        break;
    case BuildState::Idle:
        break;
    }
    ImGui::ProgressBar(status.progress, ImVec2(-FLT_MIN, 0.0F));
    const float buttons = ImGui::GetFrameHeightWithSpacing() * 1.5F;
    ImGui::BeginChild("##BuildLog", ImVec2(0.0F, -buttons), ImGuiChildFlags_Borders);
    ImGui::PushFont(themeFonts().mono, 0.0F);
    for (const std::string& line : status.log) {
        ImGui::TextUnformatted(line.c_str());
    }
    for (const std::string& error : status.result.errors) {
        ImGui::TextColored(ImVec4(0.92F, 0.28F, 0.28F, 1.0F), "%s", error.c_str());
    }
    ImGui::PopFont();
    if (running) {
        ImGui::SetScrollHereY(1.0F);
    }
    ImGui::EndChild();

    bool close = false;
    if (running) {
        // srs.fr.28.11.
        ImGui::BeginDisabled(status.cancelling);
        if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            build_->cancelBuild();
        }
        ImGui::EndDisabled();
    } else {
        if (status.state == BuildState::Succeeded) {
            // srs.fr.28.12 to 28.14.
            if (ImGui::Button("Open Folder")) {
                build_->openOutputFolder();
            }
            ImGui::SameLine();
            if (ImGui::Button("Run")) {
                build_->runBuiltGame();
            }
            ImGui::SameLine();
        } else if (status.state == BuildState::Failed) {
            // srs.fr.28.15, 28.16.
            if (ImGui::Button("Show Errors")) {
                build_->showErrors();
                close = true;
            }
            ImGui::SameLine();
        }
        if (ImGui::Button("Close") || ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
            ImGui::IsKeyPressed(ImGuiKey_Enter, false)) {
            close = true;
        }
    }
    if (close) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    if (close) {
        build_->closeProgressDialog();
    }
}

void MainWindowView::drawToasts() {
    const ToastBoard::Clock::time_point now = ToastBoard::Clock::now();
    if (toasts_ != nullptr) {
        for (Toast& toast : toasts_->takePending()) {
            // Every toast also goes to the Console, so it can be read after it is gone.
            std::string line = toast.text;
            for (const std::string& detail : toast.details) {
                line += "\n  " + detail;
            }
            engine::LogEntry entry;
            entry.severity = toast.kind == ToastKind::Error ? engine::LogSeverity::Error
                                                            : engine::LogSeverity::Info;
            entry.message = std::move(line);
            console_.write(std::move(entry));
            toastBoard_.show(std::move(toast), now);
        }
    }
    toastBoard_.hideExpired(now);

    constexpr float margin = 16.0F;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    float bottom = viewport->WorkPos.y + viewport->WorkSize.y - margin;
    std::optional<std::size_t> closed;
    std::optional<std::size_t> acted;
    // The newest is at the bottom. Those that find no room show once others are closed.
    for (std::size_t i = toastBoard_.toasts().size();
         i-- > 0 && bottom > viewport->WorkPos.y + margin * 4.0F;) {
        const Toast& toast = toastBoard_.toasts()[i];
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - margin, bottom),
                                ImGuiCond_Always, ImVec2(1.0F, 1.0F));
        ImGui::SetNextWindowBgAlpha(0.92F);
        const std::string name = "##toast" + std::to_string(toastBoard_.toasts().size() - i);
        constexpr ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking;
        if (ImGui::Begin(name.c_str(), nullptr, flags)) {
            if (toast.kind == ToastKind::Error) {
                ImGui::TextColored(ImVec4(0.92F, 0.28F, 0.28F, 1.0F), "%s", toast.text.c_str());
            } else {
                ImGui::TextUnformatted(toast.text.c_str());
            }
            if (toast.action) { // srs.fr.35.12
                ImGui::SameLine();
                if (ImGui::TextLink(toast.action->label.c_str())) {
                    acted = i;
                }
            }
            ImGui::SameLine();
            if (ImGui::SmallButton(ICON_FA_XMARK)) { // srs.fr.35.11
                closed = i;
            }
            for (const std::string& detail : toast.details) {
                ImGui::TextDisabled("%s", detail.c_str());
            }
            bottom -= ImGui::GetWindowHeight() + 8.0F;
        }
        ImGui::End();
    }
    if (acted) {
        toastBoard_.runAction(*acted);
    } else if (closed) {
        toastBoard_.close(*closed);
    }
}

void MainWindowView::showPanel(Panel panel) {
    panels_.show(panel);
}

bool MainWindowView::isPanelMaximized() const {
    return panels_.maximized().has_value() && panels_.maximized() == panels_.active();
}

void MainWindowView::toggleMaximizedPanel() {
    if (panels_.active()) {
        panels_.toggleMaximized(*panels_.active());
    }
}

void MainWindowView::closePanel() {
    const std::optional<Panel> panel = panels_.active();
    if (!panel) {
        return;
    }
    panels_.close(*panel);
    if (panel == Panel::Assistant) {
        assistant_.closeAssistant();
    }
}

void MainWindowView::addPanelTab(Panel panel) {
    if (!panels_.active()) {
        return;
    }
    if (panel == Panel::Assistant) {
        assistant_.openAssistant();
    }
    panels_.addTab(panel, *panels_.active());
}

bool MainWindowView::canLockPanel() const {
    if (scenes_ == nullptr || !scenes_->hasScene()) {
        return false;
    }
    return panels_.active() == Panel::Hierarchy ||
           (panels_.active() == Panel::Inspector &&
            (inspector_.isLocked() ||
             (selection_ != nullptr && !selection_->selectedEntities().empty())));
}

bool MainWindowView::isPanelLocked() const {
    return (panels_.active() == Panel::Hierarchy && hierarchy_.isLocked()) ||
           (panels_.active() == Panel::Inspector && inspector_.isLocked());
}

void MainWindowView::togglePanelLock() {
    if (!canLockPanel()) {
        return;
    }
    if (panels_.active() == Panel::Hierarchy) {
        hierarchy_.setLocked(!hierarchy_.isLocked());
    } else {
        inspector_.toggleLock(selection_ != nullptr ? selection_->selectedEntities()
                                                    : std::vector<engine::EntityId>{});
    }
}

void MainWindowView::openAssistant() {
    assistant_.openAssistant();
}

void MainWindowView::toggleAssistant() {
    assistant_.toggleAssistant();
}

bool MainWindowView::canAskAboutSelection() const {
    return !assistantChat_.isAwaitingConsent() && assistant_.canAskAboutSelection();
}

void MainWindowView::askAboutSelection() {
    assistant_.askAboutSelection();
    if (assistant_.isAssistantOpen()) {
        assistantChat_.importEntryPoint(assistant_.messageDraft(), assistant_.attachedContexts());
        if (consent_ != nullptr) {
            static_cast<void>(consent_->reportIfOffline()); // srs.fr.33.22
        }
    }
}

bool MainWindowView::canDiagnoseLastRun() const {
    return !assistantChat_.isAwaitingConsent() && assistant_.canDiagnoseLastRun();
}

void MainWindowView::diagnoseLastRun() {
    assistant_.diagnoseLastRun();
}

void MainWindowView::openWebPage(const std::string& url) {
    if (launcher_ != nullptr && !launcher_->openUrl(url) && toasts_ != nullptr) {
        // The address lets the user open the page by hand.
        toasts_->push({ToastKind::Error, "Could not open the web browser. The page is " + url, {}});
    }
}

void MainWindowView::openAiPrivacySettings() {
    projectSettingsOpen_ = true;
    if (aiSettings_ == nullptr) {
        return;
    }
    aiSettings_->openTab();
    std::snprintf(serviceAddress_.data(), serviceAddress_.size(), "%s",
                  aiSettings_->addressDraft().c_str());
}

void MainWindowView::openRequestedProjectSettings() {
    if (!projectSettings_.isOpen()) {
        return;
    }
    projectSettings_.close();
    // AI and Privacy is the only Project Settings tab so far (US-33.5).
    if (projectSettings_.selectedTab() == ProjectSettingsTab::AiAndPrivacy) {
        openAiPrivacySettings();
    }
}

void MainWindowView::updateTitle() {
    std::string title = session_.mainWindowTitle();
    if (title != shownTitle_) {
        shownTitle_ = std::move(title);
        if (setTitle_) {
            setTitle_(shownTitle_);
        }
    }
}

void MainWindowView::runShortcuts(const std::vector<MenuEntry>& entries,
                                  const ShortcutFocus& focus) {
    for (const MenuEntry& entry : entries) {
        runShortcuts(entry.submenu, focus);
        runShortcut(entry.command, focus);
    }
}

void MainWindowView::runShortcut(const Command& command, const ShortcutFocus& focus) {
    if (shortcutActs(command, platform_, focus) &&
        ImGui::Shortcut(keyChord(*command.shortcutOn(platform_)), ImGuiInputFlags_RouteGlobal)) {
        command.run();
    }
}

void MainWindowView::drawMenuBar() {
    if (!ImGui::BeginMainMenuBar()) {
        return;
    }
    for (const Menu& menu : menus_) {
        if (ImGui::BeginMenu(menu.title.c_str(), menu.isEnabled())) {
            drawMenuEntries(menu.entries);
            ImGui::EndMenu();
        }
    }
    ImGui::EndMainMenuBar();
}

void MainWindowView::drawMenuEntries(const std::vector<MenuEntry>& entries) {
    for (const MenuEntry& entry : entries) {
        if (entry.separatorBefore) {
            ImGui::Separator();
        }
        const char* label = entry.command.label.c_str();
        if (entry.isSubmenu) {
            const std::vector<MenuEntry> items =
                entry.submenuSource ? entry.submenuSource() : entry.submenu;
            if (ImGui::BeginMenu(label, !items.empty())) {
                drawMenuEntries(items);
                ImGui::EndMenu();
            }
            continue;
        }
        const std::optional<Shortcut> shortcut = entry.command.shortcutOn(platform_);
        const std::string shortcutLabel = shortcut ? shortcutText(*shortcut, platform_) : "";
        // A changing label ("Undo Move Player") keeps the item's ID through "###".
        const std::string shownLabel =
            entry.command.labelSource ? entry.command.shownLabel() + "###" + entry.command.label
                                      : entry.command.label;
        label = shownLabel.c_str();
        // A disabled item is drawn in muted text and does not highlight under the mouse
        // (srs.fr.14.5).
        if (ImGui::MenuItem(label, shortcutLabel.c_str(),
                            entry.command.checked && entry.command.checked(),
                            entry.command.isEnabled())) {
            entry.command.run();
        }
        if (entry.command.disabledReason && !entry.command.isEnabled() &&
            ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            const std::string reason = entry.command.disabledReason();
            if (!reason.empty()) {
                ImGui::SetTooltip("%s", reason.c_str());
            }
        }
    }
}

void MainWindowView::drawToolbar() {
    constexpr ImGuiWindowFlags barFlags = ImGuiWindowFlags_NoScrollbar |
                                          ImGuiWindowFlags_NoSavedSettings |
                                          ImGuiWindowFlags_NoScrollWithMouse;
    // Buttons of C-01 by their index in buildToolbar(), with the design's icons.
    constexpr std::array<const char*, 12> icons = {
        ICON_FA_HAND,          ICON_FA_ARROWS_UP_DOWN_LEFT_RIGHT,
        ICON_FA_ROTATE,        ICON_FA_UP_RIGHT_AND_DOWN_LEFT_FROM_CENTER,
        ICON_FA_VECTOR_SQUARE, ICON_FA_CROSSHAIRS,
        ICON_FA_GLOBE,         ICON_FA_TABLE_CELLS,
        ICON_FA_PLAY,          ICON_FA_PAUSE,
        ICON_FA_FORWARD_STEP,  ICON_FA_WAND_MAGIC,
    };
    // Pivot, Global, Snap and AI Assistant show their name beside the icon.
    constexpr std::size_t firstToggle = 5;
    constexpr std::size_t firstRunButton = 8;
    constexpr std::size_t aiButton = 11;

    ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImGuiStyle& style = ImGui::GetStyle();
    const float height = ImGui::GetFrameHeight() + 2.0F * style.WindowPadding.y;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::GetColorU32(ImGuiCol_MenuBarBg));
    const bool open =
        ImGui::BeginViewportSideBar("##Toolbar", viewport, ImGuiDir_Up, height, barFlags);
    ImGui::PopStyleColor();
    if (open && toolbar_.size() == icons.size()) {
        const auto button = [this, &icons](std::size_t index) {
            const Command& command = toolbar_[index];
            const bool named =
                (index >= firstToggle && index < firstRunButton) || index == aiButton;
            const std::string label = std::string(icons.at(index)) +
                                      (named ? " " + command.shownLabel() : std::string()) + "##" +
                                      command.label;
            ImGui::BeginDisabled(!command.isEnabled());
            // srs.fr.17.9: Play is blue during Play mode; Pause is blue while paused. US-17.1:
            // the chosen transform tool and Snap while it is on are blue too.
            // TransformTool lists the tools in the toolbar's order.
            const bool toolOn =
                index < firstToggle && static_cast<std::size_t>(transformTools_.tool) == index;
            const bool snapOn = index == firstRunButton - 1 && transformTools_.snap;
            const bool highlighted = index == aiButton ||
                                     (index == firstRunButton && isPlaying()) ||
                                     (index == firstRunButton + 1 && isPaused()) ||
                                     (command.isEnabled() && (toolOn || snapOn));
            if (highlighted) {
                ImGui::PushStyleColor(ImGuiCol_Button, index == aiButton ? themeColor::aiButton
                                                                         : themeColor::accent);
            }
            if (ImGui::Button(label.c_str())) {
                command.run();
            }
            if (highlighted) {
                ImGui::PopStyleColor();
            }
            ImGui::EndDisabled();
            const std::optional<Shortcut> shortcut = command.shortcutOn(platform_);
            if (shortcut && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled |
                                                 ImGuiHoveredFlags_ForTooltip)) {
                ImGui::SetTooltip("%s (%s)", command.label.c_str(),
                                  shortcutText(*shortcut, platform_).c_str());
            }
        };
        const auto groupGap = [&style] { ImGui::SameLine(0.0F, style.ItemSpacing.x * 3.0F); };

        // Left: transform tools, then the Pivot, Global and Snap toggles.
        for (std::size_t i = 0; i < firstRunButton; ++i) {
            button(i);
            if (i + 1 == firstToggle) {
                groupGap();
            } else {
                ImGui::SameLine(0.0F, 2.0F);
            }
        }

        // Centre: the Windowed / Headless mode switch, Play, Pause, Step and the tick counter
        // (srs.fr.17.15, before the first tick).
        const std::string tickString =
            play_ != nullptr ? play_->counterText()
                             : std::string("Tick \xE2\x80\x94 \xC2\xB7 0 executed \xC2\xB7 0.00 s");
        const char* tickText = tickString.c_str();
        ImGui::PushFont(themeFonts().mono, 0.0F);
        // Measured at a fixed sample, so the toolbar does not move as the counter grows.
        const float tickWidth =
            ImGui::CalcTextSize("Tick 1 239 \xC2\xB7 1 240 executed \xC2\xB7 20.67 s").x;
        ImGui::PopFont();
        const float centreWidth = ImGui::CalcTextSize("WindowedHeadless").x +
                                  4.0F * style.FramePadding.x + 3.0F * ImGui::GetFrameHeight() +
                                  tickWidth + 8.0F * style.ItemSpacing.x;
        const float centreX = (ImGui::GetWindowWidth() - centreWidth) * 0.5F;
        if (centreX > ImGui::GetCursorPosX()) {
            ImGui::SetCursorPosX(centreX);
        }
        ImGui::BeginDisabled();
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetColorU32(ImGuiCol_Header));
        ImGui::Button("Windowed");
        ImGui::PopStyleColor();
        ImGui::SameLine(0.0F, 0.0F);
        ImGui::Button("Headless");
        ImGui::EndDisabled();
        groupGap();
        for (std::size_t i = firstRunButton; i < aiButton; ++i) {
            button(i);
            ImGui::SameLine(0.0F, 2.0F);
        }
        groupGap();
        // Right: AI Assistant and the layout menu. Measured first, so the tick counter ends in
        // "..." instead of running under them when a large UI scale leaves too little room.
        const std::string layoutLabel = std::string("Layout: Default ") + ICON_FA_CARET_DOWN;
        const float rightWidth =
            ImGui::CalcTextSize((std::string(icons.at(aiButton)) + " AI Assistant").c_str()).x +
            ImGui::CalcTextSize(layoutLabel.c_str()).x + 4.0F * style.FramePadding.x +
            style.ItemSpacing.x;
        const float rightX = ImGui::GetWindowWidth() - rightWidth - style.WindowPadding.x;

        ImGui::PushFont(themeFonts().mono, 0.0F);
        ImGui::AlignTextToFramePadding();
        const float tickRoom = rightX - style.ItemSpacing.x - ImGui::GetCursorPosX();
        ImGui::PushStyleColor(ImGuiCol_Text, themeColor::mutedText);
        if (ImGui::CalcTextSize(tickText).x <= tickRoom) {
            ImGui::TextUnformatted(tickText);
        } else if (tickRoom > 0.0F) {
            const ImVec2 min = ImGui::GetCursorScreenPos();
            const ImVec2 max(min.x + tickRoom, min.y + ImGui::GetTextLineHeight());
            ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), min, max, max.x, tickText,
                                      nullptr, nullptr);
            ImGui::Dummy(ImVec2(tickRoom, ImGui::GetTextLineHeight()));
        }
        ImGui::PopStyleColor();
        ImGui::PopFont();

        ImGui::SameLine(rightX);
        button(aiButton);
        ImGui::SameLine();
        ImGui::BeginDisabled();
        ImGui::Button(layoutLabel.c_str());
        ImGui::EndDisabled();
    }
    ImGui::End();
}

void MainWindowView::drawStatusBar() {
    constexpr ImGuiWindowFlags barFlags = ImGuiWindowFlags_NoScrollbar |
                                          ImGuiWindowFlags_NoSavedSettings |
                                          ImGuiWindowFlags_NoScrollWithMouse;
    const ImGuiStyle& style = ImGui::GetStyle();
    // Each item has this much room on both sides for its hover background; items are this far
    // apart (B-01: about 16 px from one text to the next).
    const float itemPadding = style.ItemInnerSpacing.x;
    const float itemGap = style.ItemSpacing.x;
    const float dotDiameter = ImGui::GetFontSize() * 0.6F;
    const float dotGap = style.ItemInnerSpacing.x;

    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::PushStyleColor(ImGuiCol_WindowBg, themeColor::statusBarBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(style.WindowPadding.x, 0.0F));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0F, 0.0F));
    const bool open = ImGui::BeginViewportSideBar("##StatusBar", viewport, ImGuiDir_Down,
                                                  ImGui::GetFrameHeight(), barFlags);
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
    if (!open) {
        ImGui::End();
        return;
    }

    const StatusBar bar =
        buildStatusBar(status_, static_cast<double>(ImGui::GetIO().Framerate), *this);
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 windowPos = ImGui::GetWindowPos();
    const ImVec2 windowSize = ImGui::GetWindowSize();
    drawList->AddLine(windowPos, ImVec2(windowPos.x + windowSize.x, windowPos.y),
                      themeColor::statusBarBorder);

    const auto dotColour = [](StatusDot dot) {
        switch (dot) {
        case StatusDot::Green:
            return themeColor::onlineDot;
        case StatusDot::Red:
            return themeColor::recordingDot;
        case StatusDot::Grey:
        case StatusDot::None:
            break;
        }
        return themeColor::offlineDot;
    };
    // The width of the item's text and dot, without the padding.
    const auto contentWidth = [&](const StatusItem& item, const std::string& text) {
        return ImGui::CalcTextSize(text.c_str()).x +
               (item.dot != StatusDot::None ? dotDiameter + dotGap : 0.0F);
    };
    // Draws one item at the cursor, at most `maxWidth` wide; text that does not fit ends in "...".
    // A clickable item highlights under the mouse, shows its target as a tooltip and runs it when
    // clicked (srs.fr.14.7, 14.9, 14.10).
    const auto drawItem = [&](const StatusItem& item, const std::string& text, const char* id,
                              float maxWidth) {
        const float width = std::min(contentWidth(item, text), maxWidth);
        if (width <= 0.0F) {
            return;
        }
        const ImVec2 size(width + 2.0F * itemPadding, windowSize.y);
        const ImVec2 min = ImGui::GetCursorScreenPos();
        const ImVec2 max(min.x + size.x, min.y + size.y);
        bool hovered = false;
        if (item.isClickable()) {
            if (ImGui::InvisibleButton(id, size)) {
                item.click.run();
            }
            hovered = ImGui::IsItemHovered();
            if (hovered) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("%s", item.click.label.c_str());
            }
        } else {
            ImGui::Dummy(size);
        }
        if (hovered) {
            drawList->AddRectFilled(ImVec2(min.x, min.y + 2.0F), ImVec2(max.x, max.y - 1.0F),
                                    themeColor::statusHover, style.FrameRounding);
        }
        float x = min.x + itemPadding;
        const float centreY = min.y + size.y * 0.5F;
        if (item.dot != StatusDot::None) {
            drawList->AddCircleFilled(ImVec2(x + dotDiameter * 0.5F, centreY), dotDiameter * 0.5F,
                                      dotColour(item.dot));
            x += dotDiameter + dotGap;
        }
        const ImU32 textColour = item.colour == StatusTextColour::Warning ? themeColor::warningText
                                                                          : themeColor::statusText;
        const float textTop = centreY - ImGui::GetFontSize() * 0.5F;
        const ImVec2 textMax(min.x + itemPadding + width, max.y);
        ImGui::PushStyleColor(ImGuiCol_Text, textColour);
        if (width < contentWidth(item, text)) {
            ImGui::RenderTextEllipsis(drawList, ImVec2(x, textTop), textMax, textMax.x,
                                      text.c_str(), nullptr, nullptr);
        } else {
            drawList->AddText(ImVec2(x, textTop), textColour, text.c_str());
        }
        ImGui::PopStyleColor();
    };

    // The right-hand items first, so the message knows how much room is left for it.
    float rightWidth = 0.0F;
    for (const StatusItem& item : bar.right) {
        rightWidth += contentWidth(item, item.text) + 2.0F * itemPadding;
    }
    if (!bar.right.empty()) {
        rightWidth += itemGap * static_cast<float>(bar.right.size() - 1);
    }
    const float contentLeft = ImGui::GetCursorPosX();
    const float rightX =
        std::max(contentLeft, windowSize.x - style.WindowPadding.x + itemPadding - rightWidth);

    // Left: the last Console message (srs.fr.14.7).
    if (!bar.message.text.empty()) {
        ImGui::SetCursorPosX(contentLeft - itemPadding);
        const std::string text = ICON_FA_CIRCLE_INFO " " + bar.message.text;
        const float maxWidth = rightX - itemGap - contentLeft - itemPadding;
        drawItem(bar.message, text, "##StatusMessage", maxWidth);
    }

    // Right: debug flags, REC, mode, FPS, entities and the AI service.
    ImGui::SetCursorPos(ImVec2(rightX, 0.0F));
    for (std::size_t i = 0; i < bar.right.size(); ++i) {
        if (i > 0) {
            ImGui::SameLine(0.0F, itemGap);
        }
        const std::string id = "##StatusItem" + std::to_string(i);
        ImGui::SetCursorPosY(0.0F);
        drawItem(bar.right[i], bar.right[i].text, id.c_str(), FLT_MAX);
    }
    ImGui::End();
}

void MainWindowView::drawPanels() {
    // Collect a finished answer even while the AI Assistant is closed.
    assistantChat_.update();
    // Its entry points (US-33.1) open and close the AI Assistant.
    const bool assistantOpen = assistant_.isAssistantOpen();
    focusMessageBox_ = assistantOpen && assistant_.takeMessageBoxFocusRequest();
    if (focusMessageBox_ || (assistantOpen && !panels_.isOpen(Panel::Assistant))) {
        panels_.show(Panel::Assistant);
    } else if (!assistantOpen && panels_.isOpen(Panel::Assistant)) {
        panels_.close(Panel::Assistant);
    }
    panelDock_.draw({
        [this](Panel panel) {
            return panel == Panel::Console ? console_.tabLabel() : std::string(panelName(panel));
        },
        [this](Panel panel) { drawPanelContents(panel); },
        [this] { drawMenuEntries(panelTabMenu_); },
    });
    if (assistantOpen && !panels_.isOpen(Panel::Assistant)) {
        assistant_.closeAssistant(); // the ✕ of its tab
    }
    drawMaximizedGameView();
}

void MainWindowView::drawPanelContents(Panel panel) {
    if (panel == Panel::Console) {
        drawConsolePanel();
    } else if (panel == Panel::Assistant) {
        drawAssistantPanel();
    } else if (panel == Panel::Systems && systems_ != nullptr) {
        drawSystemsPanel();
    } else if (panel == Panel::Components && systems_ != nullptr) {
        drawComponentsPanel();
    } else if (panel == Panel::Hierarchy && scenes_ != nullptr && scenes_->hasScene()) {
        drawHierarchyPanel();
    } else if (panel == Panel::Scene && scenes_ != nullptr && scenes_->hasScene() &&
               sceneRenderer_ != nullptr && sceneOrder_ != nullptr) {
        drawSceneViewPanel();
    } else if (panel == Panel::Game && scenes_ != nullptr && scenes_->hasScene() &&
               gameView_ != nullptr && gameRenderer_ != nullptr) {
        if (gameView_->fillsMainWindow(isPlaying())) {
            ImGui::TextDisabled("Maximized on Play");
        } else {
            drawGameViewPanel();
        }
    } else if (panel == Panel::Inspector && scenes_ != nullptr && scenes_->hasScene()) {
        if (isPlaying()) {
            // srs.fr.17.18.
            ImGui::PushStyleColor(ImGuiCol_ChildBg, themeColor::playModeBar);
            ImGui::PushStyleColor(ImGuiCol_Text, 0xFF000000);
            if (ImGui::BeginChild("##PlayModeBar", ImVec2(0.0F, ImGui::GetFrameHeight()),
                                  ImGuiChildFlags_None)) {
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(" Changes in Play mode are not saved");
            }
            ImGui::EndChild();
            ImGui::PopStyleColor(2);
        }
        drawInspectorPanel();
    } else {
        ImGui::TextDisabled("%s", session_.isProjectOpen() ? "" : "No project open");
    }
}

void MainWindowView::drawHierarchyPanel() {
    const engine::World& world = std::as_const(*scenes_).world();
    const ImGuiStyle& style = ImGui::GetStyle();

    // + shows the Entity menu's creation items (srs.fr.18.17), then the search box with ✕
    // (srs.fr.18.3 to 18.6).
    const float clearWidth = ImGui::GetFrameHeight();
    if (ImGui::Button(ICON_FA_PLUS "##HierarchyCreate", ImVec2(clearWidth, 0.0F))) {
        ImGui::OpenPopup("##HierarchyCreateMenu");
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Create an entity");
    }
    if (ImGui::BeginPopup("##HierarchyCreateMenu")) {
        drawMenuEntries(createEntries_);
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - clearWidth - style.ItemSpacing.x);
    if (searchFocusPending_ && panels_.active() == Panel::Hierarchy) {
        ImGui::SetKeyboardFocusHere(); // srs.fr.16.16
        searchFocusPending_ = false;
    }
    if (ImGui::InputTextWithHint("##HierarchySearch", ICON_FA_MAGNIFYING_GLASS " Search",
                                 hierarchySearch_.data(), hierarchySearch_.size())) {
        hierarchy_.setSearch(hierarchySearch_.data());
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Name, t:Component or id:Number");
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(hierarchy_.search().empty());
    if (ImGui::Button(ICON_FA_XMARK "##HierarchyClear", ImVec2(clearWidth, 0.0F))) {
        hierarchy_.clearSearch();
        hierarchySearch_.fill('\0');
    }
    ImGui::EndDisabled();

    // srs.fr.14.20: the row of a new selection is shown, unless the panel is locked.
    const engine::EntityId rowToShow = hierarchy_.followSelection(
        world, selection_ != nullptr ? selection_->selectedEntity().value_or(engine::noEntity)
                                     : engine::noEntity);
    const HierarchyView view = hierarchy_.build(world, scenes_->sceneName());
    if (!ImGui::BeginChild("##HierarchyTree", ImVec2(0.0F, 0.0F), ImGuiChildFlags_None)) {
        ImGui::EndChild();
        return;
    }
    // The scene name is the root of the tree (srs.fr.18.1).
    // The icons are merged into the regular font only.
    ImGui::TextUnformatted(ICON_FA_FILM);
    ImGui::SameLine();
    ImGui::PushFont(themeFonts().semiBold);
    ImGui::TextUnformatted(view.sceneName.c_str());
    ImGui::PopFont();
    if (!view.hint.empty()) {
        ImGui::TextDisabled("%s", view.hint.c_str());
    }

    const float indent = style.IndentSpacing;
    const float arrowWidth = ImGui::GetFontSize();
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    // srs.fr.18.16.
    const engine::EntityId followed = cameraTarget(world, loadedScenes());
    for (const HierarchyRow& row : view.rows) {
        ImGui::PushID(static_cast<int>(static_cast<std::uint64_t>(row.id)));
        const float rowX = ImGui::GetCursorPosX() + indent * static_cast<float>(row.depth + 1);
        ImGui::SetCursorPosX(rowX);
        // Fold arrow (srs.fr.18.7); Alt+click folds every descendant.
        const ImVec2 arrowPos = ImGui::GetCursorScreenPos();
        if (row.hasChildren && !view.searching) {
            if (ImGui::InvisibleButton("##Fold", ImVec2(arrowWidth, ImGui::GetTextLineHeight()))) {
                hierarchy_.toggleFold(world, row.id, ImGui::GetIO().KeyAlt);
            }
            ImGui::RenderArrow(&drawList, arrowPos, ImGui::GetColorU32(ImGuiCol_Text),
                               row.expanded ? ImGuiDir_Down : ImGuiDir_Right, 0.7F);
        } else {
            ImGui::Dummy(ImVec2(arrowWidth, ImGui::GetTextLineHeight()));
        }
        ImGui::SameLine(0.0F, 0.0F);
        const ImVec2 textPos = ImGui::GetCursorScreenPos();
        // A new empty entity opens its name for editing (srs.fr.21.1). Enter or a click elsewhere
        // keeps the typed name; Escape puts the old one back.
        if (hierarchy_.renaming() == row.id) {
            if (renameFocusPending_) {
                ImGui::SetKeyboardFocusHere();
                renameFocusPending_ = false;
            }
            // The typed text starts where the row's name was drawn.
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() - style.FramePadding.x);
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(style.FramePadding.x, 0.0F));
            (void)ImGui::InputText("##Rename", renameBuffer_.data(), renameBuffer_.size(),
                                   ImGuiInputTextFlags_AutoSelectAll);
            ImGui::PopStyleVar();
            if (ImGui::IsItemDeactivated()) {
                const std::string name = renameBuffer_.data();
                if (history_ != nullptr && name != row.name && !name.empty()) {
                    history_->perform("Rename " + row.name, [this, id = row.id, &name] {
                        (void)renameEntity(scenes_->world(), id, name);
                    });
                }
                hierarchy_.stopRename();
            }
            ImGui::PopID();
            continue;
        }
        // The row selects on click: Ctrl adds or removes, Shift selects a range, and a double
        // click centres the Scene view camera on the entity (srs.fr.18.8 to 18.11).
        const bool selected = selection_ != nullptr && selection_->isSelected(row.id);
        if (ImGui::Selectable("##Row", selected,
                              ImGuiSelectableFlags_AllowDoubleClick |
                                  ImGuiSelectableFlags_AllowOverlap,
                              ImVec2(0.0F, ImGui::GetTextLineHeight())) &&
            !pickEntity(row.id) && selection_ != nullptr) {
            const ImGuiIO& io = ImGui::GetIO();
            hierarchy_.click(view, row.id, RowClick{io.KeyCtrl, io.KeyShift}, *selection_);
            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                (void)sceneCamera_.centreOn(world, row.id);
            }
        }
        if (row.id == rowToShow && !ImGui::IsItemVisible()) {
            ImGui::SetScrollHereY();
        }
        const std::string shown = row.name.empty() ? "(unnamed)" : row.name;
        drawRowDragAndDrop(row, shown, textPos.x, view.searching);
        // Right-click: the entity context menu (E-01, srs.fr.18.23).
        if (ImGui::BeginPopupContextItem("##EntityMenu")) {
            drawEntityContextMenu(row.id);
            ImGui::EndPopup();
        }
        // The name, muted when the entity is disabled (srs.fr.18.2), with the matching text
        // highlighted (srs.fr.18.3).
        const ImU32 textColor = row.enabled && !row.name.empty() ? ImGui::GetColorU32(ImGuiCol_Text)
                                                                 : themeColor::mutedText;
        for (const TextRange& range : row.highlights) {
            const char* begin = shown.c_str() + range.start;
            const float x0 = ImGui::CalcTextSize(shown.c_str(), begin).x;
            const float x1 = x0 + ImGui::CalcTextSize(begin, begin + range.length).x;
            drawList.AddRectFilled(ImVec2(textPos.x + x0, textPos.y),
                                   ImVec2(textPos.x + x1, textPos.y + ImGui::GetTextLineHeight()),
                                   themeColor::searchHighlight);
        }
        drawList.AddText(textPos, textColor, shown.c_str());
        drawRowIcons(row, engine::Vec2{textPos.x + ImGui::CalcTextSize(shown.c_str()).x, textPos.y},
                     row.id == followed);
        ImGui::PopID();
    }
    if (view.sceneIsEmpty) {
        drawEmptyHierarchy();
    } else if (view.searching && view.rows.empty()) {
        ImGui::TextDisabled("No matching entities");
    }
    // The empty area under the rows: a drop there makes the entity a root, and a right-click
    // shows the empty-area menu (E-02, srs.fr.18.23).
    const ImVec2 rest = ImGui::GetContentRegionAvail();
    // A click there clears the selection, as in other editors.
    if (ImGui::InvisibleButton("##HierarchyEmpty",
                               ImVec2(std::max(rest.x, 1.0F), std::max(rest.y, 1.0F))) &&
        selection_ != nullptr) {
        selection_->clear();
    }
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(entityPayload)) {
            engine::EntityId dragged{};
            std::memcpy(&dragged, payload->Data, sizeof dragged);
            pendingDrop_ = PendingDrop{dragged, engine::noEntity, DropPlace::Onto};
        }
        ImGui::EndDragDropTarget();
    }
    if (ImGui::BeginPopupContextItem("##EmptyAreaMenu")) {
        drawEmptyAreaContextMenu();
        ImGui::EndPopup();
    }
    ImGui::EndChild();
    applyPendingDrop();
}

void MainWindowView::drawEmptyHierarchy() {
    ImGui::Spacing();
    const ImVec2 size(std::min(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 14.0F),
                      0.0F);
    ImGui::BeginDisabled(!canCreateEntity());
    if (ImGui::Button(ICON_FA_PLUS " Create Entity", size)) {
        createEntity(NewEntityKind::Empty); // srs.fr.14.33: opens its name for editing
    }
    if (ImGui::Button(ICON_FA_PLUS " Add Demo Player", size)) {
        createEntity(NewEntityKind::DemoPlayer); // srs.fr.14.34
    }
    ImGui::EndDisabled();
}

void MainWindowView::drawRowIcons(const HierarchyRow& row, engine::Vec2 nameEnd,
                                  bool isCameraTarget) {
    const float y = nameEnd.y;
    // The row is one item over its whole width, so each icon with a click is a button on top of it.
    const float right = ImGui::GetItemRectMax().x;
    const bool rowHovered =
        ImGui::IsMouseHoveringRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    const float gap = ImGui::GetStyle().ItemInnerSpacing.x;
    const float side = ImGui::CalcTextSize(ICON_FA_LOCK_OPEN).x; // the widest icon
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const auto button = [&](const char* name, const char* icon, float x, unsigned int color) {
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        const bool clicked = ImGui::InvisibleButton(name, ImVec2(side, ImGui::GetTextLineHeight()));
        drawList.AddText(ImVec2(x, y), color, icon);
        return clicked;
    };
    const ImVec2 after = ImGui::GetCursorScreenPos();

    float x = nameEnd.x + gap;
    if (!row.problems.empty()) { // srs.fr.18.14, 18.15
        const bool clicked =
            button("##Problems", ICON_FA_CIRCLE_EXCLAMATION, x, themeColor::errorText);
        if (ImGui::IsItemHovered()) {
            std::string text;
            for (const std::string& problem : row.problems) {
                text += (text.empty() ? "" : "\n") + problem;
            }
            ImGui::SetTooltip("%s", text.c_str());
        }
        if (clicked && selection_ != nullptr) {
            selection_->selectEntities({row.id});
            inspector_.unlock(); // it must show this entity
            showPanel(Panel::Inspector);
        }
        x += side + gap;
    }
    if (row.approximated) { // srs.fr.3.43
        drawList.AddText(ImVec2(x, y), themeColor::warningText, ICON_FA_TRIANGLE_EXCLAMATION);
        if (ImGui::IsMouseHoveringRect(ImVec2(x, y), ImVec2(x + side, y + side))) {
            ImGui::SetTooltip("%s", approximatedShapeText);
        }
        x += side + gap;
    }
    if (isCameraTarget) { // srs.fr.18.16
        drawList.AddText(ImVec2(x, y), ImGui::GetColorU32(ImGuiCol_Text), ICON_FA_VIDEO);
        if (ImGui::IsMouseHoveringRect(ImVec2(x, y), ImVec2(x + side, y + side))) {
            ImGui::SetTooltip("The active camera follows this entity");
        }
    }

    // srs.fr.18.12, 18.13: the icons of a visible, selectable entity show while the mouse is on its
    // row, the others always.
    if (marks_ != nullptr) {
        const bool hidden = marks_->isHidden(row.id);
        const bool locked = marks_->isLocked(row.id);
        if (hidden || rowHovered) {
            if (button("##Eye", hidden ? ICON_FA_EYE_SLASH : ICON_FA_EYE,
                       right - 2.0F * (side + gap),
                       hidden ? ImGui::GetColorU32(ImGuiCol_Text) : themeColor::mutedText)) {
                marks_->toggleHidden(row.id);
            }
            ImGui::SetItemTooltip(hidden ? "Show in the Scene view" : "Hide in the Scene view");
        }
        if (locked || rowHovered) {
            if (button("##SceneLock", locked ? ICON_FA_LOCK : ICON_FA_LOCK_OPEN, right - side - gap,
                       locked ? ImGui::GetColorU32(ImGuiCol_Text) : themeColor::mutedText)) {
                marks_->toggleLocked(row.id);
            }
            ImGui::SetItemTooltip(locked ? "Let the Scene view select it"
                                         : "Keep the Scene view from selecting it");
        }
    }
    ImGui::SetCursorScreenPos(after);
}

void MainWindowView::drawRowDragAndDrop(const HierarchyRow& row, const std::string& name,
                                        float textX, bool searching) {
    const engine::EntityId id = row.id;
    // srs.fr.18.18 to 18.20: a row is dragged by its name and dropped above, onto or below
    // another row. Only the dragged row moves, not the rest of the selection.
    if (history_ != nullptr && !isPlaying() &&
        ImGui::BeginDragDropSource(ImGuiDragDropFlags_None)) {
        ImGui::SetDragDropPayload(entityPayload, &id, sizeof id);
        ImGui::TextUnformatted(name.c_str());
        ImGui::EndDragDropSource();
    }
    if (!ImGui::BeginDragDropTarget()) {
        return;
    }
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const float height = std::max(max.y - min.y, 1.0F);
    const DropPlace place = dropPlaceAt((ImGui::GetMousePos().y - min.y) / height);
    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(
            entityPayload,
            ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
        engine::EntityId dragged{};
        std::memcpy(&dragged, payload->Data, sizeof dragged);
        const DropTarget drop = resolveDrop(scenes_->world(), row, place, searching);
        if (dropProblem(scenes_->world(), dragged, drop.row, drop.place)) {
            // srs.fr.18.20: a drop into itself or a descendant is refused.
            ImGui::SetMouseCursor(ImGuiMouseCursor_NotAllowed);
        } else {
            ImDrawList& drawList = *ImGui::GetWindowDrawList();
            if (place == DropPlace::Onto) {
                drawList.AddRect(ImVec2(textX, min.y), max, themeColor::accent, 2.0F, 0, 2.0F);
            } else {
                const float y = place == DropPlace::Above ? min.y : max.y;
                drawList.AddLine(ImVec2(textX, y), ImVec2(max.x, y), themeColor::accent, 2.0F);
            }
            if (payload->IsDelivery()) {
                pendingDrop_ = PendingDrop{dragged, drop.row, drop.place};
            }
        }
    }
    ImGui::EndDragDropTarget();
}

void MainWindowView::applyPendingDrop() {
    if (!pendingDrop_ || history_ == nullptr) {
        pendingDrop_.reset();
        return;
    }
    const PendingDrop drop = *pendingDrop_;
    pendingDrop_.reset();
    engine::World& world = scenes_->world();
    const std::optional<engine::Entity> dragged = world.find(drop.dragged);
    if (!dragged) {
        return;
    }
    const bool toRoot = drop.target == engine::noEntity;
    if (toRoot ? world.get<engine::HierarchyComponent>(*dragged).parent == engine::noEntity
               : dropProblem(world, drop.dragged, drop.target, drop.place).has_value()) {
        return;
    }
    if (!dropKeepsScale(world, drop.dragged, drop.target, toRoot ? DropPlace::Onto : drop.place)) {
        if (toasts_ != nullptr) {
            toasts_->push({ToastKind::Error, scaleDropProblem, {}}); // srs.fr.3.45
        }
        return;
    }
    const std::string name(world.get<engine::NameComponent>(*dragged).name.view());
    history_->perform("Move " + name, [&] {
        if (toRoot) {
            (void)dropAtRoot(scenes_->world(), drop.dragged);
        } else {
            (void)dropEntity(scenes_->world(), drop.dragged, drop.target, drop.place);
        }
    });
    hierarchy_.reveal(world, drop.dragged);
}

void MainWindowView::drawEntityContextMenu(engine::EntityId id) {
    // Right-clicking a row that is not selected selects it alone, so the menu acts on it.
    if (selection_ != nullptr && !selection_->isSelected(id)) {
        selection_->selectEntities({id});
    }
    const bool editable = history_ != nullptr && !isPlaying();
    // srs.fr.18.24, 18.29, 18.31, 18.32 and 18.33 work; the other items come with US-18.5.
    if (ImGui::MenuItem("Rename", "F2", false, editable)) {
        startRenaming(id);
    }
    ImGui::MenuItem("Duplicate", "Ctrl+D", false, false);
    if (ImGui::MenuItem("Delete", "Del", false, canDeleteSelection())) {
        deleteSelection(); // srs.fr.18.26
    }
    ImGui::Separator();
    ImGui::MenuItem("Copy", "Ctrl+C", false, false);
    ImGui::MenuItem("Paste as Child", nullptr, false, false);
    ImGui::Separator();
    if (ImGui::MenuItem("Create Empty Child", nullptr, false, canCreateEntity())) {
        if (selection_ != nullptr) {
            selection_->selectEntities({id});
        }
        createEntity(NewEntityKind::Empty);
    }
    ImGui::MenuItem("Create Prefab", nullptr, false, false);
    ImGui::Separator();
    if (ImGui::MenuItem("Set as Camera Target", nullptr, false, canSetCameraTarget())) {
        setSelectedAsCameraTarget(); // srs.fr.18.31
    }
    if (const std::string problem = cameraTargetProblem();
        !problem.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("%s", problem.c_str());
    }
    if (ImGui::MenuItem("Select Children", nullptr, false, selection_ != nullptr)) {
        selectChildren(id);
    }
    ImGui::Separator();
    // srs.fr.18.33: the row is the selection now, which the AI Assistant takes as its context.
    if (ImGui::MenuItem(ICON_FA_WAND_MAGIC " Ask AI about This", nullptr, false,
                        canAskAboutSelection())) {
        askAboutSelection();
    }
    ImGui::MenuItem("Show in Semantic Graph", nullptr, false, false);
}

void MainWindowView::drawEmptyAreaContextMenu() {
    // srs.fr.18.35: Create ▸ puts the entity at the scene root, so the selection is cleared
    // first (srs.fr.21.13).
    if (ImGui::BeginMenu("Create", canCreateEntity())) {
        if (selection_ != nullptr && !selection_->selectedEntities().empty()) {
            createAtRoot_ = true;
        }
        drawMenuEntries(createEntries_);
        createAtRoot_ = false;
        ImGui::EndMenu();
    }
    ImGui::MenuItem("Paste", "Ctrl+V", false, false);
    ImGui::Separator();
    if (ImGui::MenuItem("Expand All")) {
        hierarchy_.expandAll();
    }
    if (ImGui::MenuItem("Collapse All")) {
        hierarchy_.collapseAll(scenes_->world());
    }
}

void MainWindowView::selectChildren(engine::EntityId id) {
    const engine::World& world = std::as_const(*scenes_).world();
    const std::optional<engine::Entity> e = world.find(id);
    if (!e) {
        return;
    }
    std::vector<engine::EntityId> ids = selection_->selectedEntities();
    for (engine::EntityId child = world.get<engine::HierarchyComponent>(*e).firstChild;
         child != engine::noEntity;
         child = world.get<engine::HierarchyComponent>(*world.find(child)).nextSibling) {
        if (std::find(ids.begin(), ids.end(), child) == ids.end()) {
            ids.push_back(child);
        }
    }
    selection_->selectEntities(std::move(ids));
    hierarchy_.reveal(world, world.get<engine::HierarchyComponent>(*e).firstChild);
}

void MainWindowView::drawSceneViewPanel() {
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    if (avail.x < 1.0F || avail.y < 1.0F) {
        return;
    }
    // The canvas takes the mouse, so a drag on it does not move the window, and the overlay's
    // zoom button drawn later may lie on top of it.
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("##SceneCanvas", avail,
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) {
        ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY); // the wheel zooms instead of scrolling
    }

    // The model and the image work in physical pixels, like the Game view (srs.fr.20.2).
    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 fb = io.DisplayFramebufferScale;
    SceneViewInput input;
    input.canvasPixels = engine::Vec2{avail.x * fb.x, avail.y * fb.y};
    input.mousePixels =
        engine::Vec2{(io.MousePos.x - origin.x) * fb.x, (io.MousePos.y - origin.y) * fb.y};
    input.hovered = hovered;
    input.leftDown = io.MouseDown[ImGuiMouseButton_Left];
    input.middleDown = io.MouseDown[ImGuiMouseButton_Middle];
    input.altDown = io.KeyAlt;
    input.wheel = hovered ? io.MouseWheel : 0.0F;
    // srs.fr.17.1: a left drag pans with the Hand tool (DEC-91.1).
    input.handTool = transformTools_.tool == TransformTool::Hand;
    sceneView_.update(input);
    // The gizmo's sizes follow the display and the UI scale, as the 13-pixel font does.
    const float handleScale = fb.x * ImGui::GetFontSize() / 13.0F;
    updateSceneEdit(input, handleScale);

    // srs.fr.19.1: grid under the sprites; collider outlines and camera bounds over them.
    sceneOrder_->scenes = {scenes_->sceneId()};
    const engine::World& world = std::as_const(*scenes_).world();
    const engine::rendering::ViewTransform view = sceneView_.view();
    std::vector<engine::rendering::WorldLine> grid;
    if (overlays_.grid) {
        grid = gridLines(view, input.canvasPixels, transformTools_.gridStepMeters);
    }
    const EntityFilter shown = [this](engine::EntityId id) { // srs.fr.18.12
        return marks_ == nullptr || !marks_->isHidden(id);
    };
    std::vector<engine::rendering::WorldLine> helpers; // srs.fr.19.14
    const auto add = [&helpers](const std::vector<engine::rendering::WorldLine>& lines) {
        helpers.insert(helpers.end(), lines.begin(), lines.end());
    };
    if (overlays_.colliders) {
        add(colliderOutlines(world, *sceneOrder_, shown));
    }
    if (overlays_.cameraBounds) {
        add(cameraBoundsOutlines(world, *sceneOrder_, shown));
    }
    if (overlays_.velocityArrows) {
        add(velocityArrows(world, *sceneOrder_, shown));
    }
    sceneRenderer_->render(static_cast<int>(input.canvasPixels.x),
                           static_cast<int>(input.canvasPixels.y), view, grid, helpers, shown);

    const ImVec2 end(origin.x + avail.x, origin.y + avail.y);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->PushClipRect(origin, end, true);
    sceneRenderer_->drawImage(origin.x, origin.y, end.x, end.y);
    drawSceneEditOverlay(engine::Vec2{origin.x, origin.y}, engine::Vec2{fb.x, fb.y}, handleScale);

    if (overlays_.entityIds) { // srs.fr.19.14
        for (const EntityIdLabel& label : entityIdLabels(world, *sceneOrder_, shown)) {
            const engine::Vec2 at =
                engine::rendering::worldToScreen(label.worldMeters, input.canvasPixels, view);
            const ImVec2 size = ImGui::CalcTextSize(label.text.c_str());
            const ImVec2 corner(origin.x + at.x / fb.x - size.x / 2.0F, origin.y + at.y / fb.y);
            draw->AddRectFilled(ImVec2(corner.x - 2.0F, corner.y),
                                ImVec2(corner.x + size.x + 2.0F, corner.y + size.y),
                                IM_COL32(0, 0, 0, 0xB0), 3.0F);
            draw->AddText(corner, IM_COL32(0xE0, 0xE0, 0xE0, 0xFF), label.text.c_str());
        }
    }
    drawOverlayControls(engine::Vec2{origin.x, origin.y});

    // srs.fr.19.4, 19.5: the zoom percentage in the top-right corner; a click resets it.
    const float pad = ImGui::GetStyle().ItemSpacing.x;
    const std::string zoom = sceneView_.zoomLabel();
    const float zoomWidth =
        ImGui::CalcTextSize(zoom.c_str()).x + ImGui::GetStyle().FramePadding.x * 2.0F;
    ImGui::SetCursorScreenPos(ImVec2(end.x - zoomWidth - pad, origin.y + pad));
    if (ImGui::SmallButton(zoom.c_str())) {
        sceneView_.resetZoom();
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) {
        ImGui::SetTooltip("Reset zoom to 100 %%");
    }

    // srs.fr.19.6: the cursor's world coordinates in the lower-right corner.
    if (const std::optional<engine::Vec2> cursor = sceneView_.cursorWorld()) {
        const std::string text = cursorLabel(*cursor);
        const ImVec2 size = ImGui::CalcTextSize(text.c_str());
        const ImVec2 at(end.x - size.x - pad, end.y - size.y - pad);
        draw->AddRectFilled(ImVec2(at.x - pad / 2.0F, at.y - pad / 2.0F),
                            ImVec2(end.x - pad / 2.0F, end.y - pad / 2.0F), IM_COL32(0, 0, 0, 0xB0),
                            4.0F);
        draw->AddText(at, IM_COL32(0xE0, 0xE0, 0xE0, 0xFF), text.c_str());
    }
    draw->PopClipRect();
}

void MainWindowView::updateSceneEdit(const SceneViewInput& input, float handleScale) {
    if (scenes_ == nullptr || selection_ == nullptr || !scenes_->hasScene()) {
        return;
    }
    engine::World& world = scenes_->world();
    const ImageSizeLookup imageSize =
        [this](engine::AssetId sprite) -> std::optional<engine::Vec2> {
        return sceneRenderer_ != nullptr ? sceneRenderer_->imagePixels(sprite) : std::nullopt;
    };
    // srs.fr.18.12, 18.13
    const PickableFilter pickable = [this](engine::EntityId id) {
        return marks_ == nullptr || marks_->isPickable(id);
    };
    const bool pressed = input.hovered && input.leftDown && !pickMouseWasDown_;
    pickMouseWasDown_ = input.leftDown;
    // srs.fr.36.39: while the Pick Entity dialog is open, a click chooses instead of selecting,
    // and that click does nothing else until the button is up.
    if (entityPick_ || pickClickHeld_) {
        sceneEdit_.cancel(world);
        colliderEdit_.cancel(world);
        if (entityPick_ && pressed) {
            const std::optional<engine::EntityId> hit =
                pickSprite(engine::rendering::buildSpriteDrawList(world, *sceneOrder_),
                           engine::rendering::screenToWorld(input.mousePixels, input.canvasPixels,
                                                            sceneView_.view()),
                           imageSize, pickable);
            pickClickHeld_ = hit && pickEntity(*hit);
        }
        pickClickHeld_ = pickClickHeld_ && input.leftDown;
        return;
    }
    // DEC-92.2: Play mode neither selects nor drags in the Scene view, like Undo and Redo.
    if (isPlaying()) {
        sceneEdit_.cancel(world);
        colliderEdit_.cancel(world);
        colliderHandlesShown_.clear();
        return;
    }
    SceneEditInput edit;
    edit.canvasPixels = input.canvasPixels;
    edit.mousePixels = input.mousePixels;
    edit.hovered = input.hovered;
    edit.leftDown = input.leftDown;
    edit.panGesture = input.altDown || input.handTool || sceneView_.panning() ||
                      transformTools_.tool == TransformTool::Hand;
    edit.dragThresholdPixels =
        ImGui::GetIO().MouseDragThreshold * ImGui::GetIO().DisplayFramebufferScale.x;
    edit.handleScale = handleScale;
    SceneEditContext context{world,
                             *sceneOrder_,
                             *selection_,
                             transformTools_,
                             imageSize,
                             pickable,
                             [this](const std::string& name, const std::function<void()>& change) {
                                 if (history_ != nullptr) {
                                     history_->perform(name, change);
                                 } else {
                                     change();
                                 }
                             }};
    // srs.fr.22.32: while Edit Collider is on, the last selected entity's collider has handles,
    // which take the mouse before the selection and the gizmo.
    colliderHandlesShown_.clear();
    const std::vector<engine::EntityId>& selected = selection_->selectedEntities();
    if (editedCollider_ && !selected.empty()) {
        const engine::EntityId target = selected.back();
        const bool took = colliderEdit_.update(edit, sceneView_.view(), world, target,
                                               *editedCollider_, context.commit);
        for (const ColliderHandleView& handle : colliderHandles(world, target, *editedCollider_)) {
            colliderHandlesShown_.push_back(engine::rendering::worldToScreen(
                handle.world, edit.canvasPixels, sceneView_.view()));
        }
        if (took) {
            sceneEdit_.cancel(world);
            return;
        }
    } else {
        colliderEdit_.cancel(world);
    }
    sceneEdit_.update(edit, sceneView_.view(), context);
}

void MainWindowView::drawOverlayControls(engine::Vec2 origin) {
    const ImGuiStyle& style = ImGui::GetStyle();
    ImGui::SetCursorScreenPos(
        ImVec2(origin.x + style.ItemSpacing.x, origin.y + style.ItemSpacing.x));
    ImGui::BeginGroup();
    // srs.fr.19.13: the Grid toggle, blue while the grid is shown, and the grid and snap step.
    const bool on = overlays_.grid;
    if (on) {
        ImGui::PushStyleColor(ImGuiCol_Button, style.Colors[ImGuiCol_ButtonActive]);
    }
    if (ImGui::Button("Grid")) {
        overlays_.grid = !overlays_.grid;
    }
    if (on) {
        ImGui::PopStyleColor();
    }
    ImGui::SetItemTooltip("Show or hide the grid");
    ImGui::SameLine();
    if (!editingGridStep_) {
        std::snprintf(gridStepText_.data(), gridStepText_.size(), "%g",
                      static_cast<double>(transformTools_.gridStepMeters));
    }
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 4.0F);
    ImGui::InputText("##GridStep", gridStepText_.data(), gridStepText_.size(),
                     ImGuiInputTextFlags_AutoSelectAll);
    editingGridStep_ = ImGui::IsItemActive();
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        if (const std::optional<float> step = parseGridStep(gridStepText_.data())) {
            transformTools_.gridStepMeters = *step;
        } else if (toasts_ != nullptr) {
            toasts_->push({ToastKind::Error, std::string(gridStepProblem), {}});
        }
    }
    ImGui::SetItemTooltip("Grid and snap step in units");
    ImGui::SameLine();
    // srs.fr.19.14: the menu stays open, so several helpers can be switched at once.
    if (ImGui::Button("Gizmos " ICON_FA_CARET_DOWN)) {
        ImGui::OpenPopup("##Gizmos");
    }
    ImGui::SetNextWindowPos(ImVec2(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y));
    ImGui::EndGroup();
    if (ImGui::BeginPopup("##Gizmos")) {
        ImGui::Checkbox("Colliders", &overlays_.colliders);
        ImGui::Checkbox("Velocity Arrows", &overlays_.velocityArrows);
        ImGui::Checkbox("Camera Bounds", &overlays_.cameraBounds);
        ImGui::Checkbox("Entity IDs", &overlays_.entityIds);
        // Nothing records the raycasts of a run yet.
        ImGui::BeginDisabled();
        bool raycasts = false;
        ImGui::Checkbox("Raycast Debug", &raycasts);
        ImGui::EndDisabled();
        ImGui::EndPopup();
    }
}

void MainWindowView::drawSceneEditOverlay(engine::Vec2 origin, engine::Vec2 fb,
                                          float handleScale) const {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    // Canvas pixels to screen coordinates.
    const auto screen = [origin, fb](engine::Vec2 p) {
        return ImVec2(origin.x + p.x / fb.x, origin.y + p.y / fb.y);
    };

    // srs.fr.19.9: the selection box while it is dragged.
    if (const std::optional<SceneEditController::PixelBox> box = sceneEdit_.selectionBox()) {
        const ImVec2 a = screen(box->from);
        const ImVec2 b = screen(box->to);
        const ImVec2 lo(std::min(a.x, b.x), std::min(a.y, b.y));
        const ImVec2 hi(std::max(a.x, b.x), std::max(a.y, b.y));
        draw->AddRectFilled(lo, hi, IM_COL32(0x50, 0x90, 0xE0, 0x30));
        draw->AddRect(lo, hi, IM_COL32(0x50, 0x90, 0xE0, 0xD0));
    }

    // srs.fr.19.7: the active tool's gizmo on the selection.
    // srs.fr.22.32: Edit Collider's handles, the one under the mouse lit.
    for (std::size_t i = 0; i < colliderHandlesShown_.size(); ++i) {
        const ImVec2 at = screen(colliderHandlesShown_[i]);
        const float half = colliderHandlePixels * 0.5F * handleScale / fb.x;
        const bool lit = colliderEdit_.activeHandle() == i;
        draw->AddRectFilled(ImVec2(at.x - half, at.y - half), ImVec2(at.x + half, at.y + half),
                            lit ? IM_COL32(0xFF, 0xE0, 0x40, 0xFF)
                                : IM_COL32(0x60, 0xE0, 0x80, 0xFF));
        draw->AddRect(ImVec2(at.x - half, at.y - half), ImVec2(at.x + half, at.y + half),
                      IM_COL32(0x10, 0x20, 0x10, 0xFF));
    }

    const std::optional<SceneEditController::GizmoView>& gizmo = sceneEdit_.gizmo();
    if (!gizmo) {
        return;
    }
    const float unit = handleScale / fb.x; // gizmo sizes in screen coordinates
    const ImVec2 o = screen(gizmo->originPixels);
    const float length = gizmoSize::axisLength * unit;
    // srs.fr.17.7: the gizmo's X axis and Y axis (up) on the screen, turned on Local axes.
    const ImVec2 ax(std::cos(gizmo->axesRadians), -std::sin(gizmo->axesRadians));
    const ImVec2 ay(-std::sin(gizmo->axesRadians), -std::cos(gizmo->axesRadians));
    const auto along = [o](ImVec2 x, float a, ImVec2 y, float b) {
        return ImVec2(o.x + x.x * a + y.x * b, o.y + x.y * a + y.y * b);
    };
    const ImVec2 xEnd = along(ax, length, ay, 0.0F);
    const ImVec2 yEnd = along(ax, 0.0F, ay, length);
    const float thickness = 2.0F * std::max(unit, 1.0F);
    const auto colour = [&gizmo](GizmoHandle handle, ImU32 normal) {
        const bool lit = gizmo->active == handle || (!gizmo->active && gizmo->hovered == handle);
        return lit ? IM_COL32(0xFF, 0xE0, 0x40, 0xFF) : normal;
    };
    const ImU32 red = IM_COL32(0xE0, 0x50, 0x50, 0xFF);
    const ImU32 green = IM_COL32(0x60, 0xC8, 0x60, 0xFF);
    const ImU32 centre = IM_COL32(0xE0, 0xE0, 0xE0, 0xC0);
    const auto square = [&](ImVec2 at, float half, ImU32 fill) {
        draw->AddRectFilled(ImVec2(at.x - half, at.y - half), ImVec2(at.x + half, at.y + half),
                            fill);
    };

    switch (gizmo->tool) {
    case TransformTool::Move: { // srs.fr.17.2: X and Y arrows
        const float head = 8.0F * unit;
        const ImU32 x = colour(GizmoHandle::MoveX, red);
        const ImU32 y = colour(GizmoHandle::MoveY, green);
        draw->AddLine(o, along(ax, length - head, ay, 0.0F), x, thickness);
        draw->AddTriangleFilled(xEnd, along(ax, length - head * 1.6F, ay, head * 0.6F),
                                along(ax, length - head * 1.6F, ay, -head * 0.6F), x);
        draw->AddLine(o, along(ax, 0.0F, ay, length - head), y, thickness);
        draw->AddTriangleFilled(yEnd, along(ax, -head * 0.6F, ay, length - head * 1.6F),
                                along(ax, head * 0.6F, ay, length - head * 1.6F), y);
        square(o, gizmoSize::centreHalf * unit, colour(GizmoHandle::MoveFree, centre));
        break;
    }
    case TransformTool::Rotate: { // srs.fr.17.3: a ring with a handle on it (DEC-84.7)
        const ImU32 blue = IM_COL32(0x50, 0x90, 0xE0, 0xFF);
        const float radius = gizmoSize::ringRadius * unit;
        // A point on the ring at a world angle (counter-clockwise); the screen has y down.
        const auto onRing = [o](float r, float radians) {
            return ImVec2(o.x + r * std::cos(radians), o.y - r * std::sin(radians));
        };
        if (gizmo->turnRadians) {
            // The turn so far, shaded from where the handle started; a full turn or more shades
            // the whole disc.
            constexpr float fullTurn = 2.0F * std::numbers::pi_v<float>;
            const float turn = std::clamp(*gizmo->turnRadians, -fullTurn, fullTurn);
            const float start = gizmo->handleRadians - *gizmo->turnRadians;
            const int steps = std::max(1, static_cast<int>(std::fabs(turn) / fullTurn * 64.0F));
            const ImU32 shade = IM_COL32(0x50, 0x90, 0xE0, 0x40);
            for (int i = 0; i < steps; ++i) {
                const float a = start + turn * static_cast<float>(i) / static_cast<float>(steps);
                const float b =
                    start + turn * static_cast<float>(i + 1) / static_cast<float>(steps);
                draw->AddTriangleFilled(o, onRing(radius, a), onRing(radius, b), shade);
            }
            draw->AddLine(o, onRing(radius, start), IM_COL32(0x50, 0x90, 0xE0, 0x90),
                          thickness / 2.0F);
        }
        draw->AddCircle(o, radius, colour(GizmoHandle::RotateRing, blue), 64, thickness);
        // The handle: a spoke from the centre to a knob on the ring, at the entity's rotation.
        const ImU32 knob = colour(GizmoHandle::RotateHandle, blue);
        const ImVec2 knobAt = onRing(radius, gizmo->handleRadians);
        draw->AddLine(o, knobAt, knob, thickness);
        draw->AddCircleFilled(o, 3.0F * unit, knob);
        draw->AddCircleFilled(knobAt, gizmoSize::knobRadius * unit, knob);
        draw->AddCircle(knobAt, gizmoSize::knobRadius * unit, IM_COL32(0xFF, 0xFF, 0xFF, 0xD0), 0,
                        thickness / 2.0F);
        if (gizmo->turnRadians) {
            // The turn in degrees beside the handle, counter-clockwise positive.
            char text[32];
            std::snprintf(
                text, sizeof(text), "%+.1f\xC2\xB0",
                static_cast<double>(*gizmo->turnRadians * 180.0F / std::numbers::pi_v<float>));
            const ImVec2 at =
                onRing(radius + 2.0F * gizmoSize::knobRadius * unit, gizmo->handleRadians);
            const ImVec2 size = ImGui::CalcTextSize(text);
            draw->AddText(ImVec2(at.x - size.x / 2.0F, at.y - size.y / 2.0F),
                          IM_COL32(0xFF, 0xFF, 0xFF, 0xFF), text);
        }
        break;
    }
    case TransformTool::Scale: { // srs.fr.17.4: square handles
        draw->AddLine(o, xEnd, colour(GizmoHandle::ScaleX, red), thickness);
        draw->AddLine(o, yEnd, colour(GizmoHandle::ScaleY, green), thickness);
        square(xEnd, gizmoSize::endHalf * unit, colour(GizmoHandle::ScaleX, red));
        square(yEnd, gizmoSize::endHalf * unit, colour(GizmoHandle::ScaleY, green));
        square(o, gizmoSize::centreHalf * unit, colour(GizmoHandle::ScaleUniform, centre));
        break;
    }
    case TransformTool::Rect: { // srs.fr.17.5: corner handles around the sprite
        constexpr std::array<GizmoHandle, 4> corners{
            GizmoHandle::RectLowerLeft, GizmoHandle::RectLowerRight, GizmoHandle::RectUpperRight,
            GizmoHandle::RectUpperLeft};
        const ImU32 outline = IM_COL32(0x50, 0x90, 0xE0, 0xFF);
        for (std::size_t i = 0; i < corners.size(); ++i) {
            draw->AddLine(screen(gizmo->rectPixels.at(i)),
                          screen(gizmo->rectPixels.at((i + 1) % corners.size())), outline,
                          thickness / 2.0F);
        }
        for (std::size_t i = 0; i < corners.size(); ++i) {
            square(screen(gizmo->rectPixels.at(i)), gizmoSize::endHalf * unit,
                   colour(corners.at(i), outline));
        }
        break;
    }
    case TransformTool::Hand:
        break;
    }
}

void MainWindowView::drawGameViewPanel() {
    drawGameViewControls();
    drawCustomResolutionDialog();
    drawGameImage();
}

void MainWindowView::drawGameViewControls() {
    // Resolution ▾ (srs.fr.20.2, 20.3).
    const GameResolution current = gameView_->resolution();
    std::string preview = gameResolutionLabel(current);
    if (current == GameResolution::Custom) {
        const PixelSize custom = gameView_->customSize();
        preview = std::to_string(custom.width) + "\xC3\x97" + std::to_string(custom.height);
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Resolution");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::CalcTextSize("1920\xC3\x97"
                                                "1080")
                                .x +
                            ImGui::GetFrameHeight() * 2.0F);
    if (ImGui::BeginCombo("##Resolution", preview.c_str())) {
        for (const GameResolution choice : {GameResolution::FreeAspect, GameResolution::Hd720,
                                            GameResolution::Hd1080, GameResolution::Custom}) {
            if (ImGui::Selectable(gameResolutionLabel(choice), choice == current)) {
                if (choice == GameResolution::Custom) {
                    customDialogPending_ = true;
                } else {
                    gameView_->pickResolution(choice);
                }
            }
        }
        ImGui::EndCombo();
    }

    // Scale (srs.fr.20.4).
    ImGui::SameLine(0.0F, ImGui::GetStyle().ItemSpacing.x * 3.0F);
    ImGui::TextUnformatted("Scale");
    ImGui::SameLine();
    float scale = gameView_->scale();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7.0F);
    if (ImGui::SliderFloat("##Scale", &scale, GameViewModel::minScale, GameViewModel::maxScale,
                           "%.1f\xC3\x97")) {
        gameView_->setScale(scale);
    }

    // The toggles (srs.fr.20.5 to 20.7), blue while on.
    const auto toggle = [](const char* label, bool on) {
        if (on) {
            ImGui::PushStyleColor(ImGuiCol_Button, themeColor::accent);
        }
        const bool clicked = ImGui::Button(label);
        if (on) {
            ImGui::PopStyleColor();
        }
        return clicked;
    };
    ImGui::SameLine(0.0F, ImGui::GetStyle().ItemSpacing.x * 3.0F);
    if (toggle("Maximize on Play", gameView_->maximizeOnPlay())) {
        gameView_->setMaximizeOnPlay(!gameView_->maximizeOnPlay());
    }
    ImGui::SameLine();
    const std::string muteLabel =
        std::string(gameView_->muted() ? ICON_FA_VOLUME_XMARK : ICON_FA_VOLUME_HIGH) + " Mute";
    if (toggle(muteLabel.c_str(), gameView_->muted())) {
        gameView_->setMuted(!gameView_->muted());
    }
    ImGui::SameLine();
    if (toggle("Stats", gameView_->statsShown())) {
        gameView_->setStatsShown(!gameView_->statsShown());
    }
}

void MainWindowView::drawCustomResolutionDialog() {
    constexpr const char* title = "Custom Resolution";
    if (customDialogPending_) {
        customDialogPending_ = false;
        const PixelSize custom = gameView_->customSize();
        std::snprintf(customWidth_.data(), customWidth_.size(), "%d", custom.width);
        std::snprintf(customHeight_.data(), customHeight_.size(), "%d", custom.height);
        ImGui::OpenPopup(title);
    }
    bool open = true;
    if (!ImGui::BeginPopupModal(title, &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    // srs.fr.20.3: each refused field shows its reason under it.
    const auto field = [](const char* label, std::array<char, 16>& text,
                          const std::optional<std::string>& problem) {
        ImGui::TextUnformatted(label);
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0F);
        ImGui::InputText((std::string("##") + label).c_str(), text.data(), text.size(),
                         ImGuiInputTextFlags_CharsDecimal);
        if (problem) {
            ImGui::TextColored(ImVec4(0.88F, 0.29F, 0.29F, 1.0F), "%s", problem->c_str());
        }
    };
    const std::optional<std::string> widthProblem = customWidthProblem(customWidth_.data());
    const std::optional<std::string> heightProblem = customHeightProblem(customHeight_.data());
    field("Width (px)", customWidth_, widthProblem);
    field("Height (px)", customHeight_, heightProblem);
    ImGui::Spacing();
    const bool valid = !widthProblem && !heightProblem;
    const DialogAnswer keys = dialogAnswer(DialogRule::General, dialogInput(), valid);
    ImGui::BeginDisabled(!valid);
    if (ImGui::Button("Apply") || keys == DialogAnswer::Primary) {
        (void)gameView_->applyCustom(customWidth_.data(), customHeight_.data());
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || keys == DialogAnswer::Cancel) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void MainWindowView::drawGameImage() {
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    if (avail.x < 1.0F || avail.y < 1.0F) {
        return;
    }
    const PixelSize panel{static_cast<int>(avail.x), static_cast<int>(avail.y)};
    // srs.fr.20.2: Free Aspect renders at the panel's size in physical pixels.
    const ImVec2 framebufferScale = ImGui::GetIO().DisplayFramebufferScale;
    const PixelSize physical{static_cast<int>(avail.x * framebufferScale.x),
                             static_cast<int>(avail.y * framebufferScale.y)};
    const PixelSize size = gameView_->renderSize(physical);

    if (sceneOrder_ != nullptr) {
        sceneOrder_->scenes = {scenes_->sceneId()};
    }
    // srs.fr.20.1, 4.26: Play mode shows the running game with follow; Edit mode shows the
    // camera's authored view without it.
    const int drawCalls = gameRenderer_->render(size.width, size.height,
                                                isPlaying() ? engine::rendering::CameraFollow::On
                                                            : engine::rendering::CameraFollow::Off);

    // srs.fr.20.2, 20.4: letterboxed in the panel, then magnified about its centre and clipped.
    const PixelRect image = magnify(letterbox(size, panel), panel, gameView_->scale());
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 end(origin.x + avail.x, origin.y + avail.y);
    draw->PushClipRect(origin, end, true);
    draw->AddRectFilled(origin, end, IM_COL32(0x10, 0x10, 0x10, 0xFF)); // the bars
    gameRenderer_->drawImage(origin.x + image.x, origin.y + image.y,
                             origin.x + image.x + image.width, origin.y + image.y + image.height);
    draw->PopClipRect();

    // srs.fr.20.8: a click on the image during Play mode gives the keyboard to the game.
    ImGui::InvisibleButton("##GameImage", avail);
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        gameView_->clicked(isPlaying());
    }
    const float pad = ImGui::GetStyle().ItemSpacing.x;
    if (gameView_->keyboardCaptured()) {
        const char* hint = "Keyboard captured by the game \xC2\xB7 Esc to release";
        const ImVec2 hintSize = ImGui::CalcTextSize(hint);
        const ImVec2 at(end.x - hintSize.x - pad, end.y - hintSize.y - pad);
        draw->AddRectFilled(ImVec2(at.x - pad / 2.0F, at.y - pad / 2.0F),
                            ImVec2(end.x - pad / 2.0F, end.y - pad / 2.0F), IM_COL32(0, 0, 0, 0xB0),
                            4.0F);
        draw->AddText(at, IM_COL32(0xE0, 0xE0, 0xE0, 0xFF), hint);
    }
    if (gameView_->statsShown()) {
        drawStatsOverlay(origin.x + pad, origin.y + pad, drawCalls);
    }
}

void MainWindowView::drawStatsOverlay(float left, float top, int drawCalls) {
    // srs.fr.20.7: FPS, render frame time, physics step time, entity count and draw calls.
    const engine::rendering_raylib::DisplayInfo display = engine::rendering_raylib::displayInfo();
    const std::optional<double> target =
        targetFrameRate(renderingSettings_, display.vsync, display.monitorRefreshHertz);
    const double fps = gameStats_.framesPerSecond();
    const bool red = isBelowTargetRate(fps, target);
    char lines[5][64];
    std::snprintf(lines[0], sizeof lines[0], "FPS %.0f", fps);
    std::snprintf(lines[1], sizeof lines[1], "Frame %.2f ms", gameStats_.frameMilliseconds());
    std::snprintf(lines[2], sizeof lines[2], "Physics %.2f ms",
                  play_ != nullptr ? play_->physicsStepMilliseconds() : 0.0);
    std::snprintf(lines[3], sizeof lines[3], "Entities %zu",
                  std::as_const(*scenes_).world().entityCount());
    std::snprintf(lines[4], sizeof lines[4], "Draw calls %d", drawCalls);

    ImGui::PushFont(themeFonts().mono, 0.0F);
    float width = 0.0F;
    for (const char* line : lines) {
        width = std::max(width, ImGui::CalcTextSize(line).x);
    }
    const float lineHeight = ImGui::GetTextLineHeight();
    const float pad = ImGui::GetStyle().ItemSpacing.x / 2.0F;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(ImVec2(left, top),
                        ImVec2(left + width + 2.0F * pad, top + 5.0F * lineHeight + 2.0F * pad),
                        IM_COL32(0, 0, 0, 0xB0), 4.0F);
    for (int i = 0; i < 5; ++i) {
        const ImU32 colour =
            i == 0 && red ? IM_COL32(0xE0, 0x4A, 0x4A, 0xFF) : IM_COL32(0xE0, 0xE0, 0xE0, 0xFF);
        draw->AddText(ImVec2(left + pad, top + pad + static_cast<float>(i) * lineHeight), colour,
                      lines[i]);
    }
    ImGui::PopFont();
}

void MainWindowView::drawMaximizedGameView() {
    if (gameView_ == nullptr || gameRenderer_ == nullptr || scenes_ == nullptr ||
        !scenes_->hasScene() || !gameView_->fillsMainWindow(isPlaying())) {
        maximizedFocusPending_ = true;
        return;
    }
    // srs.fr.20.5: the whole area between the toolbar and the status bar, so Stop stays in reach.
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    if (maximizedFocusPending_) {
        maximizedFocusPending_ = false;
        ImGui::SetNextWindowFocus();
    }
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                       ImGuiWindowFlags_NoDocking |
                                       ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("Game##Maximized", nullptr, flags)) {
        drawGameViewPanel();
    }
    ImGui::End();
}

void MainWindowView::drawAssistantPanel() {
    AssistantServiceView service;
    if (consent_ != nullptr) {
        service = {consent_->isServiceConnected(), consent_->sendDisabledReason()};
    }
    assistantChatPanel_.draw(focusMessageBox_, service);
}

void MainWindowView::drawConsolePanel() {
    if (ImGui::Button("Clear")) {
        console_.clear();
    }
    ImGui::SameLine();
    bool clearOnPlay = console_.clearOnPlay();
    if (ImGui::Checkbox("Clear on Play", &clearOnPlay)) {
        console_.setClearOnPlay(clearOnPlay);
    }
    ImGui::SameLine();
    bool collapse = console_.collapse();
    if (ImGui::Checkbox("Collapse", &collapse)) {
        console_.setCollapse(collapse);
    }
    ImGui::SameLine();
    bool errorPause = console_.errorPause();
    if (ImGui::Checkbox("Error Pause", &errorPause)) {
        console_.setErrorPause(errorPause);
    }

    const editor::ConsoleCounts counts = console_.counts();
    const auto severityToggle = [&](engine::LogSeverity severity, const char* icon,
                                    std::size_t count, const char* id) {
        bool visible = console_.isSeverityVisible(severity);
        ImGui::SameLine();
        const std::string label = std::string(icon) + " " + std::to_string(count) + id;
        if (ImGui::Checkbox(label.c_str(), &visible)) {
            console_.setSeverityVisible(severity, visible);
        }
    };
    severityToggle(engine::LogSeverity::Info, ICON_FA_CIRCLE_INFO, counts.info, "##Info");
    severityToggle(engine::LogSeverity::Warning, ICON_FA_TRIANGLE_EXCLAMATION, counts.warning,
                   "##Warning");
    severityToggle(engine::LogSeverity::Error, ICON_FA_CIRCLE_XMARK, counts.error, "##Error");

    ImGui::SameLine();
    ImGui::SetNextItemWidth(std::max(140.0F, ImGui::GetContentRegionAvail().x));
    if (searchFocusPending_ && panels_.active() == Panel::Console) {
        ImGui::SetKeyboardFocusHere(); // srs.fr.16.16
        searchFocusPending_ = false;
    }
    if (ImGui::InputTextWithHint("##ConsoleSearch", "Search messages", consoleSearch_.data(),
                                 consoleSearch_.size())) {
        console_.setSearch(consoleSearch_.data());
    }

    const engine::LogEntry* selected = console_.selectedEntry();
    const float detailHeight =
        selected != nullptr ? ImGui::GetContentRegionAvail().y * 0.38F : 0.0F;
    const float rowsHeight = selected != nullptr ? ImGui::GetContentRegionAvail().y - detailHeight
                                                 : ImGui::GetContentRegionAvail().y;
    constexpr ImGuiTableFlags tableFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH |
                                           ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable;
    if (ImGui::BeginTable("##ConsoleRows", 3, tableFlags, ImVec2(0.0F, rowsHeight))) {
        ImGui::TableSetupColumn("Level", ImGuiTableColumnFlags_WidthFixed, 58.0F);
        ImGui::TableSetupColumn("Message", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Tick", ImGuiTableColumnFlags_WidthFixed, 72.0F);
        ImGui::TableHeadersRow();
        for (const ConsoleRow& row : console_.visibleRows()) {
            const engine::LogEntry& log = console_.entries()[row.entryIndex];
            const char* icon = ICON_FA_CIRCLE_INFO;
            if (log.severity == engine::LogSeverity::Warning) {
                icon = ICON_FA_TRIANGLE_EXCLAMATION;
            } else if (log.severity == engine::LogSeverity::Error) {
                icon = ICON_FA_CIRCLE_XMARK;
            }
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            const std::string selectableId = "##ConsoleRow" + std::to_string(row.entryIndex);
            const bool isSelected = console_.selectedIndex() == row.entryIndex;
            if (ImGui::Selectable(selectableId.c_str(), isSelected,
                                  ImGuiSelectableFlags_SpanAllColumns |
                                      ImGuiSelectableFlags_AllowDoubleClick)) {
                console_.select(row.entryIndex);
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    const ConsoleActivation activation =
                        console_.activate(row.entryIndex, externalEditor_, entityNavigator_);
                    if (activation.entityNavigationRequested) {
                        panels_.show(Panel::Hierarchy);
                    }
                }
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(icon);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(log.message.c_str());
            if (row.count > 1) {
                ImGui::SameLine();
                ImGui::TextDisabled("x%zu", row.count);
            }
            ImGui::TableSetColumnIndex(2);
            if (log.tick) {
                ImGui::Text("%llu", static_cast<unsigned long long>(*log.tick));
            } else {
                ImGui::TextDisabled("—");
            }
        }
        ImGui::EndTable();
    }

    selected = console_.selectedEntry();
    if (selected == nullptr) {
        return;
    }
    ImGui::SeparatorText("Details");
    ImGui::Text("%s  ·  Tick ", engine::logSeverityName(selected->severity));
    ImGui::SameLine(0.0F, 0.0F);
    if (selected->tick) {
        ImGui::Text("%llu", static_cast<unsigned long long>(*selected->tick));
    } else {
        ImGui::TextDisabled("—");
    }
    ImGui::TextWrapped("%s", selected->message.c_str());
    if (selected->stackTrace) {
        ImGui::Spacing();
        ImGui::TextDisabled("Stack trace");
        ImGui::TextUnformatted(selected->stackTrace->c_str());
    }
}

void MainWindowView::drawPreferences() {
    if (!preferencesOpen_ || preferences_ == nullptr) {
        return;
    }
    const double now = ImGui::GetTime();
    const float em = ImGui::GetFontSize();
    // The width follows the UI scale; a height of 0 fits the contents.
    ImGui::SetNextWindowSize(ImVec2(em * 36.0F, 0.0F), ImGuiCond_Always);
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5F, 0.5F));
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking |
                                       ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoResize;
    if (!ImGui::Begin("Preferences", &preferencesOpen_, flags)) {
        ImGui::End();
        return;
    }
    // srs.fr.35.18: Esc closes Preferences without a prompt; changes stay applied.
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
        ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        preferencesOpen_ = false;
    }

    const EditorPreferences& current = preferences_->preferences();
    const float labelWidth = em * 11.0F;

    ImGui::PushFont(themeFonts().semiBold, 0.0F);
    ImGui::TextUnformatted("Appearance");
    ImGui::PopFont();
    ImGui::Spacing();

    // srs.fr.14.48: the four UI scale values, as one row of buttons.
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("UI scale (font size)");
    ImGui::SameLine(labelWidth);
    for (const int preset : uiScalePresetsPercent) {
        const bool selected = preset == current.uiScalePercent;
        if (selected) {
            ImGui::PushStyleColor(ImGuiCol_Button, themeColor::accent);
        }
        const std::string label = std::to_string(preset) + " %##UiScale";
        if (ImGui::Button(label.c_str(), ImVec2(em * 4.0F, 0.0F))) {
            preferences_->setUiScalePercent(preset, now);
        }
        if (selected) {
            ImGui::PopStyleColor();
        }
        ImGui::SameLine();
    }
    ImGui::NewLine();

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Auto-scale with window");
    ImGui::SameLine(labelWidth);
    bool autoScale = current.autoScaleWithWindow;
    if (ImGui::Checkbox("##AutoScale", &autoScale)) {
        preferences_->setAutoScaleWithWindow(autoScale, now);
    }
    const float logicalHeight = ImGui::GetIO().DisplaySize.y / themeDisplayScale();
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetColorU32(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("Text and controls grow a little as the main window gets taller, up to "
                       "%d %% of the UI scale. Now drawn at %d %%.",
                       static_cast<int>(windowScaleMax * 100.0F + 0.5F),
                       static_cast<int>(uiScaleFor(current, logicalHeight) * 100.0F + 0.5F));
    ImGui::PopStyleColor();

    ImGui::Spacing();
    // srs.fr.34.8: the list of srs.fr.27.32, which US-27.7 will make editable.
    if (showShortcutsList_) {
        showShortcutsList_ = false;
        ImGui::SetNextItemOpen(true);
        ImGui::SetWindowFocus();
    }
    if (ImGui::CollapsingHeader("Shortcuts")) {
        ImGui::TextDisabled("Shortcuts can't be changed yet.");
        if (ImGui::BeginChild("##ShortcutsList", ImVec2(0.0F, em * 18.0F),
                              ImGuiChildFlags_Borders)) {
            drawShortcutGroups(shortcuts_);
        }
        ImGui::EndChild();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    if (ImGui::Button("Reset to Defaults")) {
        preferences_->resetToDefaults(now);
    }
    ImGui::SameLine();
    const char* hint = "Changes apply at once";
    const float closeWidth =
        ImGui::CalcTextSize("Close").x + ImGui::GetStyle().FramePadding.x * 2.0F;
    const float hintWidth = ImGui::CalcTextSize(hint).x;
    const float rightGroup = hintWidth + ImGui::GetStyle().ItemSpacing.x + closeWidth;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() +
                         std::max(0.0F, ImGui::GetContentRegionAvail().x - rightGroup));
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", hint);
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, themeColor::accent);
    if (ImGui::Button("Close")) {
        preferencesOpen_ = false;
    }
    ImGui::PopStyleColor();
    if (!preferences_->lastError().empty()) {
        ImGui::TextColored(ImVec4(0.92F, 0.28F, 0.28F, 1.0F), "%s",
                           preferences_->lastError().c_str());
    }
    ImGui::End();
}

void MainWindowView::applyPreferences() {
    if (preferences_ == nullptr) {
        return;
    }
    const double now = ImGui::GetTime();
    if (windowState_) {
        if (const std::optional<engine::WindowState> state = windowState_()) {
            preferences_->observeWindow(*state, now);
        }
    }
    (void)preferences_->saveIfDue(now);
    // DEC-201.3: the window's height in pixels at 100 % display scaling decides how much the
    // text grows. The new size is used from the next frame on.
    const float logicalHeight = ImGui::GetIO().DisplaySize.y / themeDisplayScale();
    setThemeScale(uiScaleFor(preferences_->preferences(), logicalHeight));
}

void MainWindowView::drawProjectSettings() {
    if (!projectSettingsOpen_) {
        return;
    }

    ImGui::SetNextWindowSize(ImVec2(620.0F, 480.0F), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Project Settings", &projectSettingsOpen_)) {
        ImGui::End();
        return;
    }

    ImGui::SeparatorText("AI and Privacy");
    if (aiSettings_ == nullptr) {
        ImGui::TextDisabled("No project open");
        ImGui::End();
        return;
    }
    ImGui::TextUnformatted("Service address");
    ImGui::SetNextItemWidth(-130.0F);
    if (ImGui::InputText("##AiServiceAddress", serviceAddress_.data(), serviceAddress_.size())) {
        aiSettings_->setAddressDraft(serviceAddress_.data());
    }
    const bool addressLostFocus = ImGui::IsItemDeactivatedAfterEdit();
    ImGui::SameLine();
    if (ImGui::Button("Test Connection")) {
        aiSettings_->setAddressDraft(serviceAddress_.data());
        aiSettings_->testConnection();
    } else if (addressLostFocus) {
        aiSettings_->setAddressDraft(serviceAddress_.data());
        // A new address is checked at once (srs.fr.33.21).
        (void)aiSettings_->commitAddressOnFocusLoss();
    }
    if (!aiSettings_->addressError().empty()) {
        ImGui::TextColored(ImVec4(0.92F, 0.28F, 0.28F, 1.0F), "%s",
                           aiSettings_->addressError().c_str());
    }

    const ConnectionState connection = aiSettings_->connectionState();
    if (connection == ConnectionState::Checking) {
        ImGui::TextDisabled("Checking connection...");
    } else if (!aiSettings_->connectionText().empty()) {
        const ImVec4 colour = connection == ConnectionState::Connected
                                  ? ImVec4(0.28F, 0.82F, 0.45F, 1.0F)
                                  : ImVec4(0.92F, 0.28F, 0.28F, 1.0F);
        ImGui::TextColored(colour, "%s", aiSettings_->connectionText().c_str());
    }

    ImGui::Spacing();
    ImGui::TextUnformatted("Model");
    const std::string modelText = aiSettings_->modelFieldText();
    const bool modelsAvailable = aiSettings_->modelListState() == ModelListState::Available;
    ImGui::BeginDisabled(!modelsAvailable);
    ImGui::SetNextItemWidth(-1.0F);
    if (ImGui::BeginCombo("##AiModel", modelText.c_str())) {
        for (const engine::bridge::AvailableModel& model : aiSettings_->models()) {
            const bool selected = model.identifier == aiSettings_->settings().modelIdentifier;
            const std::string label = model.displayName + "##" + model.identifier;
            if (ImGui::Selectable(label.c_str(), selected)) {
                (void)aiSettings_->selectModel(model.identifier);
            }
            if (selected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    if (aiSettings_->modelListState() == ModelListState::Loading) {
        ImGui::TextDisabled("Loading models...");
    }
    if (!aiSettings_->modelsError().empty()) {
        ImGui::TextColored(ImVec4(0.92F, 0.28F, 0.28F, 1.0F), "%s",
                           aiSettings_->modelsError().c_str());
    }
    if (!aiSettings_->sendingEnabled()) {
        ImGui::TextDisabled("Sending disabled: %s", aiSettings_->sendDisabledReason().data());
    }

    ImGui::Spacing();
    ImGui::SeparatorText("Data sharing");
    bool sourceCode = aiSettings_->settings().allowSourceCode;
    if (ImGui::Checkbox("Allow sending source code", &sourceCode)) {
        aiSettings_->requestAllow(ProjectDataCategory::SourceCode, sourceCode);
    }
    bool telemetry = aiSettings_->settings().allowTelemetry;
    if (ImGui::Checkbox("Allow sending telemetry", &telemetry)) {
        aiSettings_->requestAllow(ProjectDataCategory::Telemetry, telemetry);
    }
    bool askEveryTime = aiSettings_->settings().askBeforeEverySend;
    if (ImGui::Checkbox("Ask before every send", &askEveryTime)) {
        aiSettings_->setAskBeforeEverySend(askEveryTime);
    }

    if (aiSettings_->pendingConfirmation() != PrivacyConfirmation::None) {
        ImGui::OpenPopup("Confirm data sharing");
    }
    bool open = true;
    if (ImGui::BeginPopupModal("Confirm data sharing", &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        const DialogAnswer keys = dialogAnswer(DialogRule::General, dialogInput());
        ImGui::TextWrapped("%s", aiSettings_->confirmationText().c_str());
        if (ImGui::Button("Enable") || keys == DialogAnswer::Primary) {
            aiSettings_->confirmPrivacyChange();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel") || keys == DialogAnswer::Cancel) {
            aiSettings_->cancelPrivacyChange();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    } else if (!open) {
        aiSettings_->cancelPrivacyChange(); // srs.fr.35.2
    }

    if (!aiSettings_->persistenceError().empty()) {
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.92F, 0.28F, 0.28F, 1.0F), "Could not save settings: %s",
                           aiSettings_->persistenceError().c_str());
    }
    ImGui::End();
}

} // namespace editor
