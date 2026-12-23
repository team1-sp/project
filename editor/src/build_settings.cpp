#include "editor/build_settings.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

namespace editor {

namespace {

constexpr const char* userSettingsFileName = "build.json";

nlohmann::json readJson(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return nlohmann::json::object();
    }
    nlohmann::json json = nlohmann::json::parse(in, nullptr, false);
    return json.is_discarded() || !json.is_object() ? nlohmann::json::object() : json;
}

} // namespace

std::vector<std::string> includedScenes(const BuildSettings& settings) {
    std::vector<std::string> names;
    for (const BuildScene& scene : settings.scenes) {
        if (scene.included) {
            names.push_back(scene.assetName);
        }
    }
    return names;
}

bool canBuild(const BuildSettings& settings) {
    return !settings.outputFolder.empty() &&
           std::any_of(settings.scenes.begin(), settings.scenes.end(),
                       [](const BuildScene& scene) { return scene.included; });
}

bool addBuildScene(BuildSettings& settings, const std::string& assetName) {
    const bool listed =
        std::any_of(settings.scenes.begin(), settings.scenes.end(),
                    [&assetName](const BuildScene& scene) { return scene.assetName == assetName; });
    if (listed || assetName.empty()) {
        return false;
    }
    settings.scenes.push_back(BuildScene{assetName, true});
    return true;
}

void moveBuildScene(BuildSettings& settings, std::size_t from, std::size_t to) {
    std::vector<BuildScene>& scenes = settings.scenes;
    if (from >= scenes.size() || to >= scenes.size() || from == to) {
        return;
    }
    BuildScene moved = std::move(scenes[from]);
    scenes.erase(scenes.begin() + static_cast<std::ptrdiff_t>(from));
    scenes.insert(scenes.begin() + static_cast<std::ptrdiff_t>(to), std::move(moved));
}

BuildSettings readBuildSettings(const ProjectPaths& paths) {
    BuildSettings settings;
    const nlohmann::json project = readJson(paths.projectFile());
    if (const auto build = project.find("build"); build != project.end() && build->is_object()) {
        if (const auto scenes = build->find("scenes");
            scenes != build->end() && scenes->is_array()) {
            for (const nlohmann::json& scene : *scenes) {
                if (!scene.is_object() || !scene.contains("path") || !scene["path"].is_string()) {
                    continue;
                }
                BuildScene entry{scene["path"].get<std::string>(), true};
                if (const auto included = scene.find("included");
                    included != scene.end() && included->is_boolean()) {
                    entry.included = included->get<bool>();
                }
                if (addBuildScene(settings, entry.assetName)) {
                    settings.scenes.back().included = entry.included;
                }
            }
        }
        if (const auto development = build->find("development");
            development != build->end() && development->is_boolean()) {
            settings.development = development->get<bool>();
        }
    }
    const nlohmann::json user = readJson(paths.userLocalArea() / userSettingsFileName);
    if (const auto output = user.find("outputFolder");
        output != user.end() && output->is_string()) {
        settings.outputFolder = output->get<std::string>();
    }
    return settings;
}

std::string writeBuildSettings(const ProjectPaths& paths, const BuildSettings& settings) {
    nlohmann::json scenes = nlohmann::json::array();
    for (const BuildScene& scene : settings.scenes) {
        scenes.push_back({{"path", scene.assetName}, {"included", scene.included}});
    }
    nlohmann::json project = readJson(paths.projectFile());
    project["build"] = {{"scenes", std::move(scenes)}, {"development", settings.development}};
    if (std::string problem = writeFileAtomically(paths.projectFile(), project.dump(2) + "\n");
        !problem.empty()) {
        return problem;
    }

    std::error_code error;
    std::filesystem::create_directories(paths.userLocalArea(), error);
    if (error) {
        return "cannot create " + paths.userLocalArea().string() + ": " + error.message();
    }
    nlohmann::json user = readJson(paths.userLocalArea() / userSettingsFileName);
    user["outputFolder"] = settings.outputFolder;
    return writeFileAtomically(paths.userLocalArea() / userSettingsFileName, user.dump(2) + "\n");
}

} // namespace editor
