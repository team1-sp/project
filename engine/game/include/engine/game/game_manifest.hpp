#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "engine/physics/layer_collisions.hpp"
#include "engine/rendering/rendering_settings.hpp"

namespace engine::game {

// A built game's layout (DEC-109.1), in the output folder of a build:
//   <Game>.exe            the Aegis player, renamed after the project
//   Data/game.json        this manifest
//   Data/<asset name>     each scene of the build, by its asset name ("Data/Assets/Level1.scene")
inline constexpr const char* gameDataFolderName = "Data";
inline constexpr const char* gameManifestFileName = "game.json";

// The version of game.json this build writes and reads.
inline constexpr int gameManifestVersion = 1;

// What Data/game.json holds: everything the Aegis player needs besides the scene files.
struct GameManifest {
    // The project's name: the window title.
    std::string name;
    // The scenes of the build by asset name, in build order. The first is the one the game loads
    // at start (srs.fr.28.2).
    std::vector<std::string> scenes;
    // Development build (srs.fr.28.5): the stats overlay and the log output are on.
    bool development = false;
    // The project's Rendering settings (US-4.2).
    rendering::RenderingSettings rendering;
    // Which layers collide (srs.fr.2.56).
    physics::LayerCollisions layerCollisions = physics::everyLayerCollides();
    // The project's manual system order by name (srs.fr.25.3); empty for the default order.
    std::vector<std::string> systemOrder;
    // The project's scripts library (US-2.7, DEC-200.4): its file name next to the game's
    // executable, which the player loads at start; empty when the project has no scripts.
    std::string scripts;

    friend bool operator==(const GameManifest&, const GameManifest&) = default;
};

[[nodiscard]] std::string gameManifestText(const GameManifest& manifest);

struct GameManifestResult {
    GameManifest manifest;
    std::string error; // empty on success
    [[nodiscard]] bool succeeded() const { return error.empty(); }
};

// Reads a game.json text. Refuses invalid JSON, another format, another version, and a manifest
// without a name or without any scene.
[[nodiscard]] GameManifestResult parseGameManifest(const std::string& text);
[[nodiscard]] GameManifestResult readGameManifest(const std::filesystem::path& file);

// The file a scene asset name stands for inside the data folder; empty when the name would leave
// the folder ("../x.scene", an absolute path).
[[nodiscard]] std::filesystem::path sceneFileInData(const std::filesystem::path& dataFolder,
                                                    const std::string& assetName);

} // namespace engine::game
