#include "editor/project_paths.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <optional>
#include <random>
#include <system_error>
#include <utility>

#include "engine/game/layer_collisions_json.hpp"
#include "engine/game/rendering_json.hpp"
#include "engine/game/system_order_json.hpp"
#include "engine/scene/editor_ids.hpp"
#include <nlohmann/json.hpp>

namespace editor {

namespace {

constexpr const char* formatName = "aegis-project";
constexpr int formatVersion = 1;

std::string reasonOf(const std::error_code& error) {
    return error.message();
}

std::string ensureFolder(const std::filesystem::path& folder) {
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error) {
        return "cannot create " + folder.string() + ": " + reasonOf(error);
    }
    return {};
}

char lowerAscii(char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool sameIgnoringCase(std::string_view a, std::string_view b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return lowerAscii(x) == lowerAscii(y);
           });
}

// Why `name` cannot be the name of a `kind` ("tag" or "layer"), whatever the other names are.
std::string nameProblem(const std::string& kind, std::string_view name) {
    if (name.empty()) {
        return "Enter a " + kind + " name";
    }
    if (name.size() > TagsAndLayers::maxNameBytes) {
        return "A " + kind + " name can have at most 64 bytes";
    }
    if (name.front() == ' ' || name.back() == ' ') {
        return "A " + kind + " name cannot start or end with a space";
    }
    return {};
}

// A list of strings that starts with Untagged and Obstacle, which every project has at these
// places, or the new-project list: entities hold indexes,
// so a damaged list is not repaired entry by entry (srs.fr.2.81).
std::vector<std::string> tagsFromJson(const nlohmann::json& json) {
    const TagsAndLayers defaults;
    if (!json.is_array() || json.empty()) {
        return defaults.tags;
    }
    std::vector<std::string> tags;
    for (const nlohmann::json& tag : json) {
        if (!tag.is_string()) {
            return defaults.tags;
        }
        tags.push_back(tag.get<std::string>());
    }
    if (tags.size() < 2 || tags[0] != defaults.tags[0] || tags[1] != defaults.tags[1]) {
        return defaults.tags;
    }
    return tags;
}

// Up to 32 names; anything that is not a string leaves its slot unnamed. Slot 0 is always
// Default, which cannot be renamed (srs.fr.2.81).
std::array<std::string, TagsAndLayers::layerCount> layersFromJson(const nlohmann::json& json) {
    std::array<std::string, TagsAndLayers::layerCount> layers = TagsAndLayers{}.layers;
    if (!json.is_array()) {
        return layers;
    }
    for (std::size_t slot = 1; slot < layers.size() && slot < json.size(); ++slot) {
        if (json[slot].is_string()) {
            layers.at(slot) = json[slot].get<std::string>();
        }
    }
    return layers;
}

} // namespace

std::string writeFileAtomically(const std::filesystem::path& file, const std::string& text) {
    std::filesystem::path temporary = file;
    temporary += ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) {
            return "cannot write " + temporary.string();
        }
        out << text;
        out.close();
        if (!out) {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return "cannot write " + temporary.string();
        }
    }
    std::error_code error;
    std::filesystem::rename(temporary, file, error);
    if (error) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return "cannot replace " + file.string() + ": " + reasonOf(error);
    }
    return {};
}

ProjectPaths::ProjectPaths(std::filesystem::path root)
    : root_(std::move(root)) {
}

std::filesystem::path ProjectPaths::projectFile() const {
    return root_ / projectFileName;
}

std::filesystem::path ProjectPaths::assetsFolder() const {
    return root_ / "Assets";
}

std::filesystem::path ProjectPaths::userLocalArea() const {
    return root_ / ".aegis" / "user";
}

std::filesystem::path ProjectPaths::tempFolder() const {
    return root_ / "Temp";
}

std::string ProjectPaths::assetName(const std::filesystem::path& file) const {
    const std::filesystem::path absolute = file.lexically_normal();
    const std::filesystem::path relative = absolute.lexically_relative(root_);
    if (!relative.empty() && *relative.begin() != "..") {
        return relative.generic_string();
    }
    return absolute.generic_string();
}

std::filesystem::path ProjectPaths::fromAssetName(const std::string& name) const {
    const std::filesystem::path path(name);
    if (path.is_absolute()) {
        return path.lexically_normal();
    }
    return (root_ / path).lexically_normal();
}

ProjectMetadataResult readProjectMetadata(const std::filesystem::path& file) {
    ProjectMetadataResult result;
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        result.error = "cannot read " + file.string();
        return result;
    }
    const nlohmann::json json = nlohmann::json::parse(in, nullptr, false);
    if (json.is_discarded() || !json.is_object()) {
        result.error = file.string() + " is not valid JSON";
        return result;
    }
    if (json.value("format", std::string{}) != formatName) {
        result.error = file.string() + " is not an Aegis project file";
        return result;
    }
    if (!json.contains("version") || !json["version"].is_number_integer() ||
        json["version"].get<int>() != formatVersion) {
        result.error = file.string() + " has a project file version this Editor cannot read";
        return result;
    }
    if (!json.contains("id") || !json["id"].is_string() || !json.contains("name") ||
        !json["name"].is_string()) {
        result.error = file.string() + " has no project ID or name";
        return result;
    }
    result.metadata.id = json["id"].get<std::string>();
    result.metadata.name = json["name"].get<std::string>();
    if (json.contains("editorIdWatermark")) {
        const nlohmann::json& watermark = json["editorIdWatermark"];
        if (!watermark.is_number_unsigned() &&
            !(watermark.is_number_integer() && watermark.get<std::int64_t>() >= 0)) {
            result.error = file.string() + " has an editorIdWatermark that is not a whole number";
            return result;
        }
        result.metadata.editorIdWatermark = engine::EntityId{watermark.get<std::uint64_t>()};
        if (result.metadata.editorIdWatermark > engine::lastEditorEntityId) {
            result.error = file.string() + " has an editorIdWatermark in the runtime ID range";
            return result;
        }
    }
    if (json.contains("rendering")) {
        result.metadata.rendering = engine::game::renderingFromJson(json["rendering"]);
    }
    if (json.contains("tags")) {
        result.metadata.tagsAndLayers.tags = tagsFromJson(json["tags"]);
    }
    if (json.contains("layers")) {
        result.metadata.tagsAndLayers.layers = layersFromJson(json["layers"]);
    }
    if (json.contains("nonCollidingLayers")) {
        result.metadata.tagsAndLayers.collisions =
            engine::game::layerCollisionsFromJson(json["nonCollidingLayers"]);
    }
    if (json.contains("systemOrder")) {
        result.metadata.systemOrder = engine::game::systemOrderFromJson(json["systemOrder"]);
    }
    return result;
}

std::string writeProjectMetadata(const std::filesystem::path& file,
                                 const ProjectMetadata& metadata) {
    // Keep members a later build added.
    nlohmann::json json = nlohmann::json::object();
    {
        std::ifstream in(file, std::ios::binary);
        if (in) {
            nlohmann::json existing = nlohmann::json::parse(in, nullptr, false);
            if (!existing.is_discarded() && existing.is_object()) {
                json = std::move(existing);
            }
        }
    }
    json["format"] = formatName;
    json["version"] = formatVersion;
    json["id"] = metadata.id;
    json["name"] = metadata.name;
    json["editorIdWatermark"] = static_cast<std::uint64_t>(metadata.editorIdWatermark);
    json["rendering"] = engine::game::renderingToJson(metadata.rendering);
    json["tags"] = metadata.tagsAndLayers.tags;
    json["layers"] = metadata.tagsAndLayers.layers;
    json["nonCollidingLayers"] =
        engine::game::layerCollisionsToJson(metadata.tagsAndLayers.collisions);
    if (metadata.systemOrder.empty()) {
        json.erase("systemOrder");
    } else {
        json["systemOrder"] = metadata.systemOrder;
    }
    return writeFileAtomically(file, json.dump(2) + "\n");
}

std::string tagNameProblem(const TagsAndLayers& labels, std::string_view name) {
    std::string problem = nameProblem("tag", name);
    for (const std::string& tag : labels.tags) {
        if (problem.empty() && sameIgnoringCase(tag, name)) {
            problem = "The tag " + tag + " already exists";
        }
    }
    return problem;
}

std::string layerNameProblem(const TagsAndLayers& labels, std::size_t layer,
                             std::string_view name) {
    if (layer >= TagsAndLayers::layerCount) {
        return "The project has no such layer";
    }
    if (isBuiltInLayer(layer)) {
        return "The layer Default cannot be renamed";
    }
    std::string problem = nameProblem("layer", name);
    for (std::size_t other = 0; other < labels.layers.size(); ++other) {
        if (problem.empty() && other != layer && sameIgnoringCase(labels.layers.at(other), name)) {
            problem = "The layer " + labels.layers.at(other) + " already exists";
        }
    }
    return problem;
}

bool isBuiltInTag(engine::TagId tag) {
    return tag == engine::untaggedTag || tag == engine::obstacleTag;
}

bool isBuiltInLayer(std::size_t layer) {
    return layer == 0;
}

AddTagResult addProjectTag(const std::filesystem::path& projectFile, ProjectMetadata& metadata,
                           std::string_view name) {
    AddTagResult result;
    result.error = tagNameProblem(metadata.tagsAndLayers, name);
    if (!result.error.empty()) {
        return result;
    }
    ProjectMetadata updated = metadata;
    updated.tagsAndLayers.tags.emplace_back(name);
    result.error = writeProjectMetadata(projectFile, updated);
    if (!result.error.empty()) {
        return result;
    }
    metadata = std::move(updated);
    result.tag = engine::TagId{static_cast<std::uint32_t>(metadata.tagsAndLayers.tags.size() - 1)};
    return result;
}

std::string makeProjectId() {
    std::random_device device;
    std::uniform_int_distribution<unsigned int> digit(0, 15);
    constexpr std::array<char, 16> hex = {'0', '1', '2', '3', '4', '5', '6', '7',
                                          '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
    std::string id(32, '0');
    for (char& c : id) {
        c = hex.at(digit(device));
    }
    return id;
}

OpenedProject openProjectFolder(const std::filesystem::path& folder,
                                const std::function<std::string()>& newProjectId) {
    OpenedProject opened;
    std::error_code error;
    const std::filesystem::path root = std::filesystem::absolute(folder, error).lexically_normal();
    if (error) {
        opened.error = "cannot open project " + folder.string() + ": " + reasonOf(error);
        return opened;
    }
    // A trailing separator leaves an empty last element; the folder name is the one before it.
    std::filesystem::path cleanRoot = root;
    if (!cleanRoot.has_filename() && cleanRoot.has_parent_path()) {
        cleanRoot = cleanRoot.parent_path();
    }
    ProjectPaths paths(cleanRoot);

    if (std::string problem = ensureFolder(paths.root()); !problem.empty()) {
        opened.error = std::move(problem);
        return opened;
    }
    if (!std::filesystem::exists(paths.projectFile(), error)) {
        ProjectMetadata metadata;
        metadata.id = newProjectId();
        metadata.name = paths.root().filename().string();
        if (std::string problem = writeProjectMetadata(paths.projectFile(), metadata);
            !problem.empty()) {
            opened.error = std::move(problem);
            return opened;
        }
        opened.created = true;
    }
    ProjectMetadataResult read = readProjectMetadata(paths.projectFile());
    if (!read.succeeded()) {
        opened.error = std::move(read.error);
        return opened;
    }
    for (const std::filesystem::path& needed : {paths.assetsFolder(), paths.userLocalArea()}) {
        if (std::string problem = ensureFolder(needed); !problem.empty()) {
            opened.error = std::move(problem);
            return opened;
        }
    }
    const std::filesystem::path ignore = paths.userLocalArea() / ".gitignore";
    if (!std::filesystem::exists(ignore, error)) {
        if (std::string problem = writeFileAtomically(ignore, "*\n"); !problem.empty()) {
            opened.error = std::move(problem);
            return opened;
        }
    }
    opened.metadata = std::move(read.metadata);
    opened.paths = std::move(paths);
    return opened;
}

} // namespace editor
