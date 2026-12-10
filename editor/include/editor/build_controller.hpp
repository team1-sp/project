#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "editor/build_job.hpp"
#include "editor/build_settings.hpp"
#include "editor/game_build.hpp"
#include "editor/process_launcher.hpp"
#include "editor/project_paths.hpp"
#include "engine/rendering/rendering_settings.hpp"

namespace editor {

class EditorSession;
class SceneWorkspace;
class ToastQueue;

// The operating system's folder picker (srs.fr.28.6). Returns nothing when the user cancels. The
// editor executable implements it with nativefiledialog-extended (DEC-80.3); tests use a fake.
class IFolderDialog {
public:
    virtual ~IFolderDialog() = default;
    [[nodiscard]] virtual std::optional<std::filesystem::path>
    chooseFolder(const std::filesystem::path& start) = 0;
};

// The answers of the dialog a build with unsaved changes shows first (srs.fr.28.8).
enum class BuildUnsavedChoice { SaveAndBuild, BuildSavedVersion, Cancel };

// The Build Settings dialog (F-06) and Build, without a window (US-28.1, srs.fr.28.1 to 28.9,
// DEC-109.1). Every change to the settings is written at once (readBuildSettings). The paths,
// scenes, session, dialogs, launcher and toasts must outlive it.
class BuildController {
public:
    BuildController(const ProjectPaths& paths, std::string projectName,
                    engine::rendering::RenderingSettings rendering, std::filesystem::path player,
                    SceneWorkspace& scenes, EditorSession& session, IFolderDialog& folders,
                    IProcessLauncher& launcher, ToastQueue& toasts);

    // File > Build Settings... opens the dialog (srs.fr.15.13).
    [[nodiscard]] bool isDialogOpen() const { return dialogOpen_; }
    void openDialog() { dialogOpen_ = true; }
    void closeDialog() { dialogOpen_ = false; }

    [[nodiscard]] const BuildSettings& settings() const { return settings_; }
    // srs.fr.28.1: ticks or unticks the scene at `index`.
    void setIncluded(std::size_t index, bool included);
    // srs.fr.28.2: the scene at `from` moves to `to`.
    void moveScene(std::size_t from, std::size_t to);
    // srs.fr.28.5.
    void setDevelopment(bool on);
    // US-2.7, DEC-200.4: what tells a build where the project's scripts library is; it gives an
    // empty path when the project has no scripts. Unset, builds have no scripts.
    void setScriptsLibrary(std::function<std::filesystem::path()> scriptsLibrary) {
        scriptsLibrary_ = std::move(scriptsLibrary);
    }

    // srs.fr.28.3: Add Open Scene needs a loaded scene.
    [[nodiscard]] bool canAddOpenScene() const;
    void addOpenScene();
    // srs.fr.28.6: Browse... next to Output folder.
    void browseOutputFolder();

    // srs.fr.28.7: Build and Build and Run.
    [[nodiscard]] bool canBuild() const;
    // While a build runs, nothing else builds and the settings stay as they are.
    // File > Build and Run, Ctrl+B (srs.fr.15.14): at least one scene is in the build.
    [[nodiscard]] bool hasSceneInBuild() const;
    // Builds with the last build settings and starts the game; when no output folder is set yet,
    // opens the Build Settings dialog instead, so the user can choose one (DEC-125.1).
    void buildAndRunFromMenu();
    // srs.fr.28.8, 28.9. With unsaved changes they first ask for unsavedPrompt().
    void build();
    void buildAndRun();
    // The items with unsaved changes while the dialog of srs.fr.28.8 is asked for.
    [[nodiscard]] const std::optional<std::vector<std::string>>& unsavedPrompt() const {
        return prompt_;
    }
    void answerUnsavedPrompt(BuildUnsavedChoice choice);

    // The last build's result, once it has finished.
    [[nodiscard]] const std::optional<GameBuildResult>& lastResult() const { return lastResult_; }

    // The build progress dialog (F-12, US-28.2). A build runs on a thread of its own; call poll()
    // every render frame to finish it (Build and Run then starts the game, srs.fr.28.9).
    void poll();
    [[nodiscard]] bool isBuilding() const { return job_.isRunning(); }
    [[nodiscard]] BuildStatus buildStatus() const { return job_.status(); }
    [[nodiscard]] bool isProgressDialogOpen() const { return progressOpen_; }
    // Closes the dialog once the build has ended.
    void closeProgressDialog();
    // srs.fr.28.11.
    void cancelBuild() { job_.cancel(); }
    // srs.fr.28.12 to 28.14: after a successful build.
    void openOutputFolder();
    void runBuiltGame();
    // srs.fr.28.15, 28.16: after a failed build, sends each error to `errorSink`, which writes
    // them to the Console and opens it.
    using ErrorSink = std::function<void(const std::vector<std::string>& errors)>;
    void setErrorSink(ErrorSink sink) { errorSink_ = std::move(sink); }
    void showErrors();
    // Waits for a running build; for tests.
    void waitForBuild() { job_.wait(); }

private:
    void start(bool run);
    void runBuild(bool run);
    void store();

    const ProjectPaths& paths_;
    std::string projectName_;
    engine::rendering::RenderingSettings rendering_;
    std::filesystem::path player_;
    std::function<std::filesystem::path()> scriptsLibrary_;
    SceneWorkspace& scenes_;
    EditorSession& session_;
    IFolderDialog& folders_;
    IProcessLauncher& launcher_;
    ToastQueue& toasts_;

    BuildSettings settings_;
    bool dialogOpen_ = false;
    std::optional<std::vector<std::string>> prompt_;
    bool pendingRun_ = false;
    std::optional<GameBuildResult> lastResult_;
    BuildJob job_;
    bool runWhenBuilt_ = false;
    bool progressOpen_ = false;
    ErrorSink errorSink_;
};

} // namespace editor
