#include "editor/project_labels.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <system_error>
#include <utility>

#include "editor/play_mode.hpp"
#include "editor/scene_workspace.hpp"
#include "editor/undo_history.hpp"
#include "engine/ecs/world.hpp"
#include "engine/game/game_manifest.hpp"

namespace editor {

namespace {

constexpr const char* sceneExtension = ".scene";

struct SceneChange {
    std::filesystem::path file;
    std::string before;
    std::string after;
};

// The project's scene files in path order; `error` says why the list is not complete. Leaves out
// the per-user area, the Temp folder, and built games, which keep the tags they were built with.
std::vector<std::filesystem::path> projectScenes(const ProjectPaths& paths, std::string& error) {
    std::vector<std::filesystem::path> files;
    std::error_code problem;
    std::filesystem::recursive_directory_iterator it(paths.root(), problem);
    for (const std::filesystem::recursive_directory_iterator end; !problem && it != end;
         it.increment(problem)) {
        std::error_code ignored;
        const std::filesystem::path& path = it->path();
        if (it->is_directory(ignored)) {
            if (path.filename() == ".aegis" || path == paths.tempFolder() ||
                std::filesystem::exists(path / engine::game::gameManifestFileName, ignored)) {
                it.disable_recursion_pending();
            }
        } else if (path.extension() == sceneExtension) {
            files.push_back(path);
        }
    }
    if (problem) {
        error = "cannot list the scenes of the project: " + problem.message();
    }
    std::sort(files.begin(), files.end());
    return files;
}

std::optional<std::string> readFile(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

} // namespace

LabelDeletion ProjectLabels::deleteTag(engine::TagId tag) {
    TagsAndLayers labels = metadata_.tagsAndLayers;
    const auto index = static_cast<std::uint32_t>(tag);
    if (index >= labels.tags.size()) {
        return {"The project has no such tag", 0, {}};
    }
    if (isBuiltInTag(tag)) {
        return {"The tag " + labels.tags.at(index) + " cannot be deleted", 0, {}};
    }
    labels.tags.erase(labels.tags.begin() + static_cast<std::ptrdiff_t>(index));
    return apply(engine::LabelRemoval{tag, std::nullopt}, labels);
}

LabelDeletion ProjectLabels::deleteLayer(std::uint8_t layer) {
    TagsAndLayers labels = metadata_.tagsAndLayers;
    if (layer >= TagsAndLayers::layerCount || labels.layers.at(layer).empty()) {
        return {"The project has no such layer", 0, {}};
    }
    if (isBuiltInLayer(layer)) {
        return {"The layer Default cannot be deleted", 0, {}};
    }
    labels.layers.at(layer).clear();
    for (std::size_t other = 0; other < TagsAndLayers::layerCount; ++other) {
        engine::physics::setLayersCollide(labels.collisions, layer, other, true);
    }
    return apply(engine::LabelRemoval{std::nullopt, layer}, labels);
}

LabelDeletion ProjectLabels::apply(const engine::LabelRemoval& removal,
                                   const TagsAndLayers& labels) {
    LabelDeletion result;
    if (play_.isPlaying()) {
        result.error = "Stop the game before deleting a tag or layer";
        return result;
    }
    std::vector<std::filesystem::path> files = projectScenes(paths_, result.error);
    if (!result.succeeded()) {
        return result;
    }
    // A loaded scene from outside the project uses its tags too.
    if (const auto& open = scenes_.scenePath();
        open && std::find(files.begin(), files.end(), *open) == files.end()) {
        files.push_back(*open);
    }

    // Everything is read and changed in memory first, so an unreadable scene changes nothing.
    std::vector<SceneChange> changes;
    for (const std::filesystem::path& file : files) {
        const std::string name = paths_.assetName(file);
        std::optional<std::string> text = readFile(file);
        if (!text) {
            std::error_code ignored;
            if (!std::filesystem::exists(file, ignored)) {
                continue; // the open scene's file was removed; saving writes it again
            }
            result.error = "cannot read " + name;
            return result;
        }
        engine::SceneLabelRemoval changed =
            engine::removeLabelFromScene(*text, scenes_.world().types(), removal);
        if (changed.problem) {
            result.error = name + ": " + *changed.problem;
            return result;
        }
        if (removal.tag) {
            for (const std::string& type : changed.unknownTypes) {
                result.warnings.push_back(name + ": component type " + type +
                                          " is not registered; a tag it holds is not updated");
            }
        }
        if (changed.changed) {
            changes.push_back({file, std::move(*text), std::move(changed.text)});
        }
    }

    ProjectMetadata updated = metadata_;
    updated.tagsAndLayers = labels;
    for (const SceneChange& change : changes) {
        result.error = writeFileAtomically(change.file, change.after);
        if (!result.succeeded()) {
            break;
        }
        ++result.scenesChanged;
    }
    if (result.succeeded()) {
        result.error = writeProjectMetadata(paths_.projectFile(), updated);
    }
    if (!result.succeeded()) {
        // Put back what was written: the project still has the tag or layer.
        for (std::size_t i = 0; i < result.scenesChanged; ++i) {
            if (!writeFileAtomically(changes[i].file, changes[i].before).empty()) {
                result.error += "; " + paths_.assetName(changes[i].file) +
                                " could not be put back and has wrong tags or layers";
            }
        }
        result.scenesChanged = 0;
        return result;
    }
    metadata_ = std::move(updated);
    (void)engine::removeLabel(removal, scenes_.world());
    undo_.labelRemoved(removal);
    return result;
}

} // namespace editor
