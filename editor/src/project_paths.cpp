#include "editor/project_paths.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <optional>
#include <random>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

namespace editor {

namespace {

// "#RRGGBB" or "#RRGGBBAA" as RGBA with red in the highest byte; nothing for any other text.
std::optional<std::uint32_t> colorFromHex(const std::string& text) {
    if ((text.size() != 7 && text.size() != 9) || text[0] != '#') {
        return std::nullopt;
    }
    std::uint32_t value = 0;
    for (std::size_t i = 1; i < text.size(); ++i) {
        const char c = text[i];
        std::uint32_t digit = 0;
        if (c >= '0' && c <= '9') {
            digit = static_cast<std::uint32_t>(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            digit = static_cast<std::uint32_t>(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            digit = static_cast<std::uint32_t>(c - 'A' + 10);
        } else {
            return std::nullopt;
        }
        value = value * 16 + digit;
    }
    return text.size() == 7 ? (value << 8) | 0xFFu : value;
}

std::string hexFromColor(std::uint32_t rgba) {
    std::array<char, 10> text{};
    (void)std::snprintf(text.data(), text.size(), "#%08X", static_cast<unsigned int>(rgba));
    std::string hex(text.data());
    // Opaque colours are written as #RRGGBB.
    return (rgba & 0xFFu) == 0xFFu ? hex.substr(0, 7) : hex;
}

// The `rendering` member: each valid value replaces its factory default; others are ignored.
engine::rendering::RenderingSettings renderingFrom(const nlohmann::json& json) {
    engine::rendering::RenderingSettings settings;
    if (!json.is_object()) {
        return settings;
    }
    if (const auto it = json.find("clearColor"); it != json.end() && it->is_string()) {
        if (const std::optional<std::uint32_t> color = colorFromHex(it->get<std::string>())) {
            settings.clearColor = *color;
        }
    }
    if (const auto it = json.find("vsync"); it != json.end() && it->is_boolean()) {
        settings.vsync = it->get<bool>();
    }
    if (const auto it = json.find("targetFps"); it != json.end() && it->is_number_integer()) {
        const std::int64_t fps = it->get<std::int64_t>();
        if (fps >= 0 && fps <= 240 &&
            engine::rendering::isValidTargetFramesPerSecond(static_cast<int>(fps))) {
            settings.targetFramesPerSecond = static_cast<int>(fps);
        }
    }
    if (const auto it = json.find("textureFilter"); it != json.end() && it->is_string()) {
        if (const auto filter = engine::rendering::textureFilterFromName(it->get<std::string>())) {
            settings.textureFilter = *filter;
        }
    }
    return settings;
}

nlohmann::json renderingJson(const engine::rendering::RenderingSettings& settings) {
    return nlohmann::json{
        {"clearColor", hexFromColor(settings.clearColor)},
        {"vsync", settings.vsync},
        {"targetFps", settings.targetFramesPerSecond},
        {"textureFilter", engine::rendering::textureFilterName(settings.textureFilter)},
    };
}

constexpr const char* formatName = "aegis-project";
constexpr int formatVersion = 1;

std::string reasonOf(const std::error_code& error) {
    return error.message();
}

// Writes `text` to `file` through a temporary file in the same folder.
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

std::string ensureFolder(const std::filesystem::path& folder) {
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error) {
        return "cannot create " + folder.string() + ": " + reasonOf(error);
    }
    return {};
}

} // namespace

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
    }
    if (json.contains("rendering")) {
        result.metadata.rendering = renderingFrom(json["rendering"]);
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
    json["rendering"] = renderingJson(metadata.rendering);
    return writeFileAtomically(file, json.dump(2) + "\n");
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
