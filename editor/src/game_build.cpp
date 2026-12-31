#include "editor/game_build.hpp"

#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#include "editor/build_output.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/game/game_manifest.hpp"
#include "engine/game/standard_types.hpp"
#include "engine/scene/scene_file.hpp"

namespace editor {

namespace {

// Loads `file` into a World of its own, as the player will, to find a scene it cannot load before
// the build starts. Returns the reason, or empty when it loads.
std::string sceneProblem(const std::filesystem::path& file, const std::string& assetName) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return "Scene file not found: " + assetName;
    }
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    static const engine::TypeRegistry types = engine::makeStandardTypes();
    engine::World world(types);
    const engine::SceneLoadResult loaded =
        engine::loadScene(world, text, engine::assetIdFromName(assetName));
    if (loaded.problem) {
        return "Scene cannot be loaded: " + assetName + ": " + *loaded.problem;
    }
    return {};
}

} // namespace

std::string gameExecutableName(const std::string& projectName) {
    std::string name;
    for (const char c : projectName) {
        const auto byte = static_cast<unsigned char>(c);
        const bool refused = byte < 0x20 || c == '<' || c == '>' || c == ':' || c == '"' ||
                             c == '/' || c == '\\' || c == '|' || c == '?' || c == '*';
        name += refused ? '_' : c;
    }
    // Windows drops trailing dots and spaces from file names.
    while (!name.empty() && (name.back() == '.' || name.back() == ' ')) {
        name.pop_back();
    }
    if (name.empty()) {
        name = "Game";
    }
#ifdef _WIN32
    name += ".exe";
#endif
    return name;
}

BuildPlan planGameBuild(const ProjectPaths& paths, const GameBuildRequest& request) {
    BuildPlan plan;
    std::error_code error;
    if (request.player.empty() || !std::filesystem::is_regular_file(request.player, error)) {
        plan.errors.push_back("The Aegis player was not found: " + request.player.string());
    } else {
        plan.executable = gameExecutableName(request.projectName);
        plan.files.push_back(BuildFile{plan.executable, request.player, {}});
    }

    std::string scriptsName;
    if (!request.scriptsLibrary.empty()) {
        if (!std::filesystem::is_regular_file(request.scriptsLibrary, error)) {
            plan.errors.push_back("The project scripts are not built yet: " +
                                  request.scriptsLibrary.string());
        } else {
            scriptsName = request.scriptsLibrary.filename().string();
            plan.files.push_back(BuildFile{scriptsName, request.scriptsLibrary, {}});
        }
    }

    const std::vector<std::string> scenes = includedScenes(request.settings);
    if (scenes.empty()) {
        plan.errors.emplace_back("No scene is ticked in Build Settings");
    }
    const std::filesystem::path data(engine::game::gameDataFolderName);
    for (const std::string& assetName : scenes) {
        const std::filesystem::path inData = engine::game::sceneFileInData(data, assetName);
        if (inData.empty()) {
            plan.errors.push_back("Scene is outside the project: " + assetName);
            continue;
        }
        const std::filesystem::path source = paths.fromAssetName(assetName);
        if (std::string problem = sceneProblem(source, assetName); !problem.empty()) {
            plan.errors.push_back(std::move(problem));
            continue;
        }
        plan.files.push_back(BuildFile{inData, source, {}});
    }

    engine::game::GameManifest manifest;
    manifest.name = request.projectName;
    manifest.scenes = scenes;
    manifest.development = request.settings.development;
    manifest.rendering = request.rendering;
    manifest.layerCollisions = request.layerCollisions;
    manifest.scripts = scriptsName;
    plan.files.push_back(BuildFile{data / engine::game::gameManifestFileName, std::nullopt,
                                   engine::game::gameManifestText(manifest)});
    return plan;
}

GameBuildResult writeBuildFiles(const BuildPlan& plan, const std::filesystem::path& folder) {
    GameBuildResult result;
    for (const BuildFile& file : plan.files) {
        const std::filesystem::path target = folder / file.path;
        std::error_code error;
        std::filesystem::create_directories(target.parent_path(), error);
        if (error) {
            result.errors.push_back("Cannot create " + target.parent_path().string() + ": " +
                                    error.message());
            return result;
        }
        if (file.source) {
            std::filesystem::copy_file(*file.source, target,
                                       std::filesystem::copy_options::overwrite_existing, error);
            if (error) {
                result.errors.push_back("Cannot write " + target.string() + ": " + error.message());
                return result;
            }
        } else {
            std::ofstream out(target, std::ios::binary | std::ios::trunc);
            out << file.content;
            out.close();
            if (!out) {
                result.errors.push_back("Cannot write " + target.string());
                return result;
            }
        }
    }
    result.succeeded = true;
    result.executable = folder / plan.executable;
    return result;
}

std::filesystem::path buildStagingFolder(const ProjectPaths& paths) {
    return paths.tempFolder() / "Build" / "Staging";
}

std::filesystem::path buildBackupFolder(const ProjectPaths& paths) {
    return paths.tempFolder() / "Build" / "Backup";
}

namespace {

class NoProgress final : public IBuildProgress {
public:
    void log(std::string /*line*/) override {}
    void progress(std::size_t /*done*/, std::size_t /*total*/) override {}
    [[nodiscard]] bool cancelRequested() const override { return false; }
    [[nodiscard]] bool endCancelling() override { return true; }
};

void removeFolder(const std::filesystem::path& folder) {
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
}

} // namespace

GameBuildResult runGameBuild(const ProjectPaths& paths, const GameBuildRequest& request,
                             IBuildProgress& progress) {
    GameBuildResult result;
    const std::filesystem::path output(request.settings.outputFolder);
    progress.log("Checking the scenes of the build");
    const BuildPlan plan = planGameBuild(paths, request);
    if (!plan.errors.empty()) {
        result.errors = plan.errors;
        return result;
    }
    // Staging the files, then copying them into the output folder: two steps per file.
    const std::size_t total = plan.files.size() * 2;
    std::size_t done = 0;
    progress.progress(done, total);

    const std::filesystem::path staging = buildStagingFolder(paths);
    removeFolder(staging);
    progress.log("Staging in " + staging.string());
    for (const BuildFile& file : plan.files) {
        if (progress.cancelRequested()) {
            removeFolder(staging);
            progress.log("Build cancelled");
            result.cancelled = true;
            return result;
        }
        BuildPlan one;
        one.files.push_back(file);
        const GameBuildResult written = writeBuildFiles(one, staging);
        if (!written.succeeded) {
            removeFolder(staging);
            result.errors = written.errors;
            return result;
        }
        progress.log("Wrote " + file.path.generic_string());
        progress.progress(++done, total);
    }
    if (!progress.endCancelling()) {
        removeFolder(staging);
        progress.log("Build cancelled");
        result.cancelled = true;
        return result;
    }

    progress.log("Copying the build to " + output.string());
    std::vector<std::filesystem::path> files;
    files.reserve(plan.files.size());
    for (const BuildFile& file : plan.files) {
        files.push_back(file.path);
    }
    result.errors = publishBuild({staging, buildBackupFolder(paths), output}, files,
                                 [&] { progress.progress(++done, total); });
    removeFolder(staging);
    if (!result.errors.empty()) {
        return result;
    }
    result.succeeded = true;
    result.executable = output / plan.executable;
    progress.log("Build succeeded: " + result.executable.string());
    return result;
}

GameBuildResult buildGame(const ProjectPaths& paths, const GameBuildRequest& request) {
    NoProgress none;
    return runGameBuild(paths, request, none);
}

} // namespace editor
