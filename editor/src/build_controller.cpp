#include "editor/build_controller.hpp"

#include <utility>

#include "editor/editor_session.hpp"
#include "editor/scene_workspace.hpp"

namespace editor {

BuildController::BuildController(const ProjectPaths& paths, const ProjectMetadata& project,
                                 std::filesystem::path player, SceneWorkspace& scenes,
                                 EditorSession& session, IFolderDialog& folders,
                                 IProcessLauncher& launcher, ToastQueue& toasts)
    : paths_(paths)
    , project_(project)
    , player_(std::move(player))
    , scenes_(scenes)
    , session_(session)
    , folders_(folders)
    , launcher_(launcher)
    , toasts_(toasts)
    , settings_(readBuildSettings(paths)) {
}

void BuildController::setIncluded(std::size_t index, bool included) {
    if (index < settings_.scenes.size() && settings_.scenes[index].included != included) {
        settings_.scenes[index].included = included;
        store();
    }
}

void BuildController::moveScene(std::size_t from, std::size_t to) {
    const BuildSettings before = settings_;
    moveBuildScene(settings_, from, to);
    if (settings_ != before) {
        store();
    }
}

void BuildController::setDevelopment(bool on) {
    if (settings_.development != on) {
        settings_.development = on;
        store();
    }
}

bool BuildController::canAddOpenScene() const {
    return scenes_.hasScene() && !prompt_;
}

void BuildController::addOpenScene() {
    if (!canAddOpenScene()) {
        return;
    }
    if (!scenes_.scenePath()) {
        // srs.fr.28.3: a scene never saved is saved first, as Save As... does; a cancelled or
        // failed save leaves the list as it is.
        scenes_.saveAs();
        if (!scenes_.scenePath()) {
            return;
        }
    }
    if (addBuildScene(settings_, paths_.assetName(*scenes_.scenePath()))) {
        store();
    }
}

void BuildController::browseOutputFolder() {
    const std::filesystem::path start = settings_.outputFolder.empty()
                                            ? paths_.root()
                                            : std::filesystem::path(settings_.outputFolder);
    const std::optional<std::filesystem::path> chosen = folders_.chooseFolder(start);
    if (chosen && chosen->string() != settings_.outputFolder) {
        settings_.outputFolder = chosen->string();
        store();
    }
}

bool BuildController::canBuild() const {
    return editor::canBuild(settings_) && !prompt_ && !job_.isRunning();
}

void BuildController::build() {
    start(false);
}

void BuildController::buildAndRun() {
    start(true);
}

bool BuildController::hasSceneInBuild() const {
    return !includedScenes(settings_).empty() && !prompt_ && !job_.isRunning();
}

void BuildController::buildAndRunFromMenu() {
    if (!hasSceneInBuild()) {
        return;
    }
    if (!canBuild()) {
        openDialog();
        return;
    }
    start(true);
}

void BuildController::start(bool run) {
    if (!canBuild()) {
        return;
    }
    if (scenes_.hasUnsavedChanges()) {
        // srs.fr.28.8: Save and Build, Build Saved Version or Cancel first.
        prompt_ = session_.unsavedItems();
        pendingRun_ = run;
        return;
    }
    runBuild(run);
}

void BuildController::answerUnsavedPrompt(BuildUnsavedChoice choice) {
    if (!prompt_) {
        return;
    }
    switch (choice) {
    case BuildUnsavedChoice::SaveAndBuild:
        // Step 1 of srs.fr.29.21: save every item, asking for a file name for a scene never
        // saved; when a save fails or is cancelled, the dialog stays open and nothing is built.
        if (!scenes_.save()) {
            prompt_ = session_.unsavedItems();
            return;
        }
        break;
    case BuildUnsavedChoice::BuildSavedVersion:
        break;
    case BuildUnsavedChoice::Cancel:
        prompt_.reset();
        return;
    }
    prompt_.reset();
    runBuild(pendingRun_);
}

void BuildController::runBuild(bool run) {
    GameBuildRequest request;
    request.projectName = project_.name;
    request.player = player_;
    request.settings = settings_;
    request.rendering = project_.rendering;
    request.layerCollisions = project_.tagsAndLayers.collisions;
    request.systemOrder = project_.systemOrder;
    if (scriptsLibrary_) {
        request.scriptsLibrary = scriptsLibrary_();
    }
    const ProjectPaths paths = paths_;
    // srs.fr.28.8: the progress dialog (F-12) shows the build.
    if (job_.start([paths, request = std::move(request)](IBuildProgress& progress) {
            return runGameBuild(paths, request, progress);
        })) {
        runWhenBuilt_ = run;
        progressOpen_ = true;
        lastResult_.reset();
    }
}

void BuildController::poll() {
    std::optional<GameBuildResult> finished = job_.takeFinished();
    if (!finished) {
        return;
    }
    lastResult_ = std::move(finished);
    if (lastResult_->succeeded) { // srs.fr.35.9
        toasts_.push({ToastKind::Info, "Build done", {}, ToastAction{"Open Folder", [this] {
                                                                         openOutputFolder();
                                                                     }}});
    }
    if (runWhenBuilt_ && lastResult_->succeeded) {
        runBuiltGame(); // srs.fr.28.9
    }
    runWhenBuilt_ = false;
}

void BuildController::closeProgressDialog() {
    if (!job_.isRunning()) {
        progressOpen_ = false;
    }
}

void BuildController::openOutputFolder() {
    if (lastResult_ && lastResult_->succeeded &&
        !launcher_.openFolder(std::filesystem::path(settings_.outputFolder))) {
        toasts_.push({ToastKind::Error, "Could not open the folder", {settings_.outputFolder}});
    }
}

void BuildController::runBuiltGame() {
    if (lastResult_ && lastResult_->succeeded && !launcher_.start(lastResult_->executable)) {
        toasts_.push(
            {ToastKind::Error, "Could not start the game", {lastResult_->executable.string()}});
    }
}

void BuildController::showErrors() {
    if (lastResult_ && !lastResult_->succeeded && !lastResult_->cancelled && errorSink_) {
        errorSink_(lastResult_->errors);
    }
}

void BuildController::store() {
    if (std::string problem = writeBuildSettings(paths_, settings_); !problem.empty()) {
        toasts_.push({ToastKind::Error, "Could not save the build settings", {problem}});
    }
}

} // namespace editor
