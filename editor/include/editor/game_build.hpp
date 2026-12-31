#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "editor/build_settings.hpp"
#include "editor/project_paths.hpp"
#include "engine/physics/layer_collisions.hpp"
#include "engine/rendering/rendering_settings.hpp"

namespace editor {

// What a build needs besides the Build Settings (US-28.1, DEC-109.1).
struct GameBuildRequest {
    // The project's name: the game's window title and executable name.
    std::string projectName;
    // The Aegis player executable that the build copies as the game's executable; the Editor
    // finds it next to itself.
    std::filesystem::path player;
    BuildSettings settings;
    // The project's Rendering settings (US-4.2), which the game uses.
    engine::rendering::RenderingSettings rendering;
    // Which of the project's layers collide in the game (srs.fr.2.56).
    engine::physics::LayerCollisions layerCollisions = engine::physics::everyLayerCollides();
    // The project's built scripts library (US-2.7, DEC-200.4), copied next to the executable;
    // empty when the project has no scripts.
    std::filesystem::path scriptsLibrary;
};

// One file of a built game: copied from `source`, or written with `content` when there is no
// source. `path` is relative to the output folder.
struct BuildFile {
    std::filesystem::path path;
    std::optional<std::filesystem::path> source;
    std::string content;
};

// The files a build writes, worked out before anything is written. When `errors` is not empty,
// the build must not start.
struct BuildPlan {
    std::vector<BuildFile> files;
    // The game's executable, relative to the output folder ("My Game.exe").
    std::filesystem::path executable;
    std::vector<std::string> errors;
};

// The game's executable file name: the project's name with the characters Windows refuses in a
// file name replaced by "_", and ".exe" on Windows; "Game" when nothing is left.
[[nodiscard]] std::string gameExecutableName(const std::string& projectName);

// Works out the files of the build of `request` from the saved files (srs.fr.28.8): the player as
// the game's executable, the scripts library next to it, each ticked scene under Data/ by its
// asset name, and Data/game.json. A missing player or scripts library, a scene file that is
// missing or cannot be loaded, or no ticked scene is an error naming it.
[[nodiscard]] BuildPlan planGameBuild(const ProjectPaths& paths, const GameBuildRequest& request);

// What a build did.
struct GameBuildResult {
    bool succeeded = false;
    // The user cancelled it (srs.fr.28.11); the output folder is as it was.
    bool cancelled = false;
    // The full path of the built game's executable, when the build succeeded.
    std::filesystem::path executable;
    std::vector<std::string> errors;
};

// Writes the files of `plan` into `folder`, creating the folders they need. Stops at the first
// file that cannot be written, with an error naming it and the reason.
[[nodiscard]] GameBuildResult writeBuildFiles(const BuildPlan& plan,
                                              const std::filesystem::path& folder);

// What a running build reports and asks (US-28.2). Called from the thread that runs the build.
class IBuildProgress {
public:
    virtual ~IBuildProgress() = default;
    // A line of the build log (srs.fr.28.10).
    virtual void log(std::string line) = 0;
    // `done` of `total` steps are finished.
    virtual void progress(std::size_t done, std::size_t total) = 0;
    // True when the user clicked Cancel (srs.fr.28.11).
    [[nodiscard]] virtual bool cancelRequested() const = 0;
    // The build is about to change the output folder, and from here on a Cancel does nothing
    // (srs.fr.35.14). False when Cancel came first: the build must stop instead.
    [[nodiscard]] virtual bool endCancelling() = 0;
};

// The build's staging folder inside the project's Temp folder (srs.fr.28.17).
[[nodiscard]] std::filesystem::path buildStagingFolder(const ProjectPaths& paths);

// Where the previous build's files are backed up while the output folder is replaced, inside the
// project's Temp folder (srs.fr.28.18).
[[nodiscard]] std::filesystem::path buildBackupFolder(const ProjectPaths& paths);

// Plans the build, writes it into the staging folder and then copies it into the output folder of
// the settings with publishBuild() (US-28.3: only the files of the previous build are replaced),
// reporting each file to `progress`. Cancel is honoured until the copy into the
// output folder starts: the staging folder is deleted and the output folder is left as it was
// (srs.fr.28.11). The staging folder is deleted when the build ends.
[[nodiscard]] GameBuildResult
runGameBuild(const ProjectPaths& paths, const GameBuildRequest& request, IBuildProgress& progress);

// runGameBuild() without progress or cancel.
[[nodiscard]] GameBuildResult buildGame(const ProjectPaths& paths, const GameBuildRequest& request);

} // namespace editor
