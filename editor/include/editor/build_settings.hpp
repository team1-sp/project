#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "editor/project_paths.hpp"

namespace editor {

// One scene in the Build Settings list (srs.fr.28.1): its asset name ("Assets/Level1.scene") and
// whether the build includes it.
struct BuildScene {
    std::string assetName;
    bool included = true;

    friend bool operator==(const BuildScene&, const BuildScene&) = default;
};

// What the Build Settings dialog (F-06) edits (US-28.1). The platform is always Windows
// (srs.fr.28.4), so it is not stored.
struct BuildSettings {
    // In build order; the first ticked scene is the one the game loads at start (srs.fr.28.2).
    std::vector<BuildScene> scenes;
    // Development build: the stats overlay and the log output (srs.fr.28.5).
    bool development = false;
    // Empty until the user chooses one with Browse... (srs.fr.28.6).
    std::string outputFolder;

    friend bool operator==(const BuildSettings&, const BuildSettings&) = default;
};

// The ticked scenes, in build order.
[[nodiscard]] std::vector<std::string> includedScenes(const BuildSettings& settings);
// srs.fr.28.7: at least one scene is ticked and an output folder is set.
[[nodiscard]] bool canBuild(const BuildSettings& settings);
// srs.fr.28.3: adds `assetName` at the end, ticked, unless it is listed. Returns true when added.
bool addBuildScene(BuildSettings& settings, const std::string& assetName);
// srs.fr.28.2: moves the scene at `from` so that it ends up at index `to` of the list. Nothing
// when either index is outside the list.
void moveBuildScene(BuildSettings& settings, std::size_t from, std::size_t to);

// Where the settings live (DEC-109.1): the scene list and Development build are shared by the
// team, as the `build` member of aegis.project; the output folder is a path on this computer, in
// the per-user area (`.aegis/user/build.json`). Missing or damaged values give the defaults.
[[nodiscard]] BuildSettings readBuildSettings(const ProjectPaths& paths);
// Writes both files, keeping the other members of aegis.project. Returns the reason on failure,
// empty on success.
[[nodiscard]] std::string writeBuildSettings(const ProjectPaths& paths,
                                             const BuildSettings& settings);

} // namespace editor
