#include "editor/build_output.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>
#include <system_error>

#include "editor/project_paths.hpp"
#include <nlohmann/json.hpp>

namespace editor {

namespace {

constexpr const char* manifestFormat = "aegis-build";
constexpr int manifestVersion = 1;

// True for a relative path that stays inside its folder.
bool staysInside(const std::filesystem::path& file) {
    if (file.empty() || file.is_absolute() || file.has_root_name() || file.has_root_directory()) {
        return false;
    }
    return std::none_of(file.begin(), file.end(), [](const std::filesystem::path& part) {
        return part == ".." || part == ".";
    });
}

// `file` of `output` as an error message shows it, with the platform's separators.
std::string shown(const std::filesystem::path& output, const std::filesystem::path& file) {
    return (output / file).lexically_normal().make_preferred().string();
}

std::string key(const std::filesystem::path& file) {
    return file.lexically_normal().generic_string();
}

// Deletes the folders between `file` and `output` that are left empty.
void removeEmptyParents(const std::filesystem::path& output, std::filesystem::path file) {
    std::error_code error;
    for (file = file.parent_path(); !file.empty() && file != output; file = file.parent_path()) {
        if (!std::filesystem::is_empty(file, error) || error ||
            !std::filesystem::remove(file, error)) {
            return;
        }
    }
}

} // namespace

std::string buildManifestText(const BuildManifest& manifest) {
    nlohmann::json files = nlohmann::json::array();
    for (const std::filesystem::path& file : manifest.files) {
        files.push_back(file.generic_string());
    }
    const nlohmann::json json = {
        {"format", manifestFormat}, {"version", manifestVersion}, {"files", files}};
    return json.dump(2) + "\n";
}

BuildManifestRead readBuildManifest(const std::filesystem::path& output) {
    BuildManifestRead read;
    const std::filesystem::path file = output / buildManifestFileName;
    std::error_code error;
    if (!std::filesystem::exists(file, error)) {
        return read;
    }
    const std::string name = "Build manifest cannot be read: " + file.string() + ": ";
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        read.problem = name + "cannot open it";
        return read;
    }
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const nlohmann::json json = nlohmann::json::parse(text, nullptr, false);
    if (json.is_discarded() || !json.is_object()) {
        read.problem = name + "it is not valid JSON";
        return read;
    }
    if (json.value("format", "") != manifestFormat || json.value("version", 0) != manifestVersion) {
        read.problem = name + "unknown format or version";
        return read;
    }
    const auto files = json.find("files");
    if (files == json.end() || !files->is_array()) {
        read.problem = name + "it lists no files";
        return read;
    }
    BuildManifest manifest;
    for (const nlohmann::json& entry : *files) {
        const std::filesystem::path listed = entry.is_string()
                                                 ? std::filesystem::path(entry.get<std::string>())
                                                 : std::filesystem::path();
        if (!staysInside(listed)) {
            read.problem = name + "a file is outside the output folder";
            return read;
        }
        manifest.files.push_back(listed.lexically_normal());
    }
    read.manifest = std::move(manifest);
    return read;
}

std::vector<std::string> outputConflicts(const std::filesystem::path& output,
                                         const std::optional<BuildManifest>& previous,
                                         const std::vector<std::filesystem::path>& files) {
    std::set<std::string> listed;
    if (previous) {
        for (const std::filesystem::path& file : previous->files) {
            listed.insert(key(file));
        }
    }
    std::vector<std::string> errors;
    for (const std::filesystem::path& file : files) {
        std::error_code error;
        if (listed.count(key(file)) == 0 && std::filesystem::exists(output / file, error)) {
            errors.push_back("The build would overwrite a file it did not write: " +
                             shown(output, file));
        }
    }
    return errors;
}

std::vector<std::string> publishBuild(const std::filesystem::path& staging,
                                      const std::filesystem::path& output,
                                      const std::vector<std::filesystem::path>& files,
                                      const std::function<void()>& onFile) {
    const BuildManifestRead previous = readBuildManifest(output);
    if (!previous.problem.empty()) {
        return {previous.problem};
    }
    if (std::vector<std::string> conflicts = outputConflicts(output, previous.manifest, files);
        !conflicts.empty()) {
        return conflicts;
    }

    // The previous build's files that the new build does not have, such as a scene taken out of
    // the build, go away with it.
    if (previous.manifest) {
        std::set<std::string> kept;
        for (const std::filesystem::path& file : files) {
            kept.insert(key(file));
        }
        for (const std::filesystem::path& file : previous.manifest->files) {
            if (kept.count(key(file)) != 0) {
                continue;
            }
            std::error_code error;
            std::filesystem::remove(output / file, error);
            if (error) {
                return {"Cannot delete " + shown(output, file) + ": " + error.message()};
            }
            removeEmptyParents(output, output / file);
        }
    }

    for (const std::filesystem::path& file : files) {
        const std::filesystem::path target = output / file;
        std::error_code error;
        std::filesystem::create_directories(target.parent_path(), error);
        if (!error) {
            std::filesystem::copy_file(staging / file, target,
                                       std::filesystem::copy_options::overwrite_existing, error);
        }
        if (error) {
            return {"Cannot write " + shown(output, file) + ": " + error.message()};
        }
        if (onFile) {
            onFile();
        }
    }

    BuildManifest manifest;
    manifest.files = files;
    if (std::string problem =
            writeFileAtomically(output / buildManifestFileName, buildManifestText(manifest));
        !problem.empty()) {
        return {"Cannot write the build manifest: " + problem};
    }
    return {};
}

} // namespace editor
