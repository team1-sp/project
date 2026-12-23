#include "engine/game/game_manifest.hpp"

#include <fstream>
#include <iterator>
#include <utility>

#include "engine/game/layer_collisions_json.hpp"
#include "engine/game/rendering_json.hpp"
#include "engine/game/system_order_json.hpp"
#include <nlohmann/json.hpp>

namespace engine::game {

namespace {

constexpr const char* formatName = "aegis-game";

} // namespace

std::string gameManifestText(const GameManifest& manifest) {
    nlohmann::json json{
        {"format", formatName},
        {"version", gameManifestVersion},
        {"name", manifest.name},
        {"scenes", manifest.scenes},
        {"development", manifest.development},
        {"rendering", renderingToJson(manifest.rendering)},
        {"nonCollidingLayers", layerCollisionsToJson(manifest.layerCollisions)},
    };
    if (!manifest.systemOrder.empty()) {
        json["systemOrder"] = manifest.systemOrder;
    }
    if (!manifest.scripts.empty()) {
        json["scripts"] = manifest.scripts;
    }
    return json.dump(2) + "\n";
}

GameManifestResult parseGameManifest(const std::string& text) {
    GameManifestResult result;
    const nlohmann::json json = nlohmann::json::parse(text, nullptr, false);
    if (json.is_discarded() || !json.is_object()) {
        result.error = "game.json is not valid JSON";
        return result;
    }
    if (json.value("format", std::string{}) != formatName) {
        result.error = "game.json is not an Aegis game manifest";
        return result;
    }
    if (!json.contains("version") || !json["version"].is_number_integer() ||
        json["version"].get<int>() != gameManifestVersion) {
        result.error = "game.json has a version this player cannot read";
        return result;
    }
    if (!json.contains("name") || !json["name"].is_string()) {
        result.error = "game.json has no name";
        return result;
    }
    result.manifest.name = json["name"].get<std::string>();
    if (json.contains("scenes") && json["scenes"].is_array()) {
        for (const nlohmann::json& scene : json["scenes"]) {
            if (scene.is_string()) {
                result.manifest.scenes.push_back(scene.get<std::string>());
            }
        }
    }
    if (result.manifest.scenes.empty()) {
        result.error = "game.json lists no scene";
        return result;
    }
    if (const auto it = json.find("development"); it != json.end() && it->is_boolean()) {
        result.manifest.development = it->get<bool>();
    }
    if (json.contains("rendering")) {
        result.manifest.rendering = renderingFromJson(json["rendering"]);
    }
    if (const auto it = json.find("nonCollidingLayers"); it != json.end()) {
        result.manifest.layerCollisions = layerCollisionsFromJson(*it);
    }
    if (const auto it = json.find("systemOrder"); it != json.end()) {
        result.manifest.systemOrder = systemOrderFromJson(*it);
    }
    if (const auto it = json.find("scripts"); it != json.end()) {
        const std::string scripts = it->is_string() ? it->get<std::string>() : std::string();
        // A plain file name next to the executable, never a path that leaves the game's folder.
        if (scripts.empty() || scripts.find_first_of("/\\:") != std::string::npos ||
            scripts == "." || scripts == "..") {
            result.error = "game.json names a scripts library that is not a file name";
            return result;
        }
        result.manifest.scripts = scripts;
    }
    return result;
}

GameManifestResult readGameManifest(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        GameManifestResult result;
        result.error = "cannot read " + file.string();
        return result;
    }
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return parseGameManifest(text);
}

std::filesystem::path sceneFileInData(const std::filesystem::path& dataFolder,
                                      const std::string& assetName) {
    const std::filesystem::path relative = std::filesystem::path(assetName).lexically_normal();
    if (relative.empty() || relative.is_absolute() || relative.has_root_name() ||
        *relative.begin() == "..") {
        return {};
    }
    return dataFolder / relative;
}

} // namespace engine::game
