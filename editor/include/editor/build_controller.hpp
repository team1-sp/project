#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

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

    // srs.fr.28.3: Add Open Scene needs a loaded scene.
    [[nodiscard]] bool canAddOpenScene() const;
    void addOpenScene();
    // srs.fr.28.6: Browse... next to Output folder.
    void browseOutputFolder();

    // srs.fr.28.7: Build and Build and Run.
    [[nodiscard]] bool canBuild() const;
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

    // The last build's result, when there has been one.
    [[nodiscard]] const std::optional<GameBuildResult>& lastResult() const { return lastResult_; }

private:
    void start(bool run);
    void runBuild(bool run);
    void store();

    const ProjectPaths& paths_;
    std::string projectName_;
    engine::rendering::RenderingSettings rendering_;
    std::filesystem::path player_;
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
};

} // namespace editor
