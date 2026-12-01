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

// True when both files exist and hold the same bytes.
bool sameContent(const std::filesystem::path& a, const std::filesystem::path& b) {
    std::ifstream first(a, std::ios::binary);
    std::ifstream second(b, std::ios::binary);
    if (!first || !second) {
        return false;
    }
    return std::equal(std::istreambuf_iterator<char>(first), std::istreambuf_iterator<char>(),
                      std::istreambuf_iterator<char>(second), std::istreambuf_iterator<char>());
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

std::error_code SystemOutputFiles::createFolders(const std::filesystem::path& folder) {
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    return error;
}

std::error_code SystemOutputFiles::copy(const std::filesystem::path& from,
                                        const std::filesystem::path& to) {
    std::error_code error;
    std::filesystem::copy_file(from, to, std::filesystem::copy_options::overwrite_existing, error);
    return error;
}

std::error_code SystemOutputFiles::remove(const std::filesystem::path& file) {
    std::error_code error;
    std::filesystem::remove(file, error);
    return error;
}

std::string SystemOutputFiles::writeText(const std::filesystem::path& file,
                                         const std::string& text) {
    return writeFileAtomically(file, text);
}

namespace {

// One publish: what it changed so far, so a failure can put it back (srs.fr.28.18).
class Publish {
public:
    Publish(const PublishFolders& folders, IOutputFiles& fileSystem)
        : folders_(folders)
        , files_(fileSystem) {}

    // Copies each file of the output folder that the publish may change into the backup folder.
    // Returns the error, empty on success.
    std::string backUp(const std::vector<std::filesystem::path>& files) {
        for (const std::filesystem::path& file : files) {
            std::error_code exists;
            if (!std::filesystem::exists(folders_.output / file, exists)) {
                continue;
            }
            const std::filesystem::path copy = folders_.backup / file;
            std::error_code error = files_.createFolders(copy.parent_path());
            if (!error) {
                error = files_.copy(folders_.output / file, copy);
            }
            if (error) {
                return "Cannot back up " + shown(folders_.output, file) + ": " + error.message();
            }
            backedUp_.insert(key(file));
        }
        return {};
    }

    std::string remove(const std::filesystem::path& file) {
        changed_.push_back(file);
        if (const std::error_code error = files_.remove(folders_.output / file)) {
            return "Cannot delete " + shown(folders_.output, file) + ": " + error.message();
        }
        removeEmptyParents(folders_.output, folders_.output / file);
        return {};
    }

    std::string copy(const std::filesystem::path& file) {
        const std::filesystem::path target = folders_.output / file;
        changed_.push_back(file);
        std::error_code error = files_.createFolders(target.parent_path());
        if (!error) {
            error = files_.copy(folders_.staging / file, target);
        }
        if (error) {
            return "Cannot write " + shown(folders_.output, file) + ": " + error.message();
        }
        return {};
    }

    std::string writeManifest(const BuildManifest& manifest) {
        changed_.emplace_back(buildManifestFileName);
        if (std::string problem = files_.writeText(folders_.output / buildManifestFileName,
                                                   buildManifestText(manifest));
            !problem.empty()) {
            return "Cannot write the build manifest: " + problem;
        }
        return {};
    }

    // Puts every changed file back as it was, newest change first. Returns the files that could
    // not be put back.
    std::vector<std::filesystem::path> putBack() {
        std::vector<std::filesystem::path> failed;
        std::set<std::string> done;
        for (auto it = changed_.rbegin(); it != changed_.rend(); ++it) {
            if (!done.insert(key(*it)).second) {
                continue;
            }
            const std::filesystem::path target = folders_.output / *it;
            std::error_code error;
            if (backedUp_.count(key(*it)) != 0) {
                if (sameContent(target, folders_.backup / *it)) {
                    // Never changed, such as a game executable that was still running.
                    continue;
                }
                error = files_.createFolders(target.parent_path());
                if (!error) {
                    error = files_.copy(folders_.backup / *it, target);
                }
            } else {
                error = files_.remove(target);
                if (!error) {
                    removeEmptyParents(folders_.output, target);
                }
            }
            if (error) {
                failed.push_back(*it);
            }
        }
        return failed;
    }

private:
    const PublishFolders& folders_;
    IOutputFiles& files_;
    std::set<std::string> backedUp_;
    std::vector<std::filesystem::path> changed_;
};

void removeFolder(const std::filesystem::path& folder) {
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
}

} // namespace

std::vector<std::string> publishBuild(const PublishFolders& folders,
                                      const std::vector<std::filesystem::path>& files,
                                      const std::function<void()>& onFile,
                                      IOutputFiles& fileSystem) {
    const std::filesystem::path& output = folders.output;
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
    std::set<std::string> kept;
    for (const std::filesystem::path& file : files) {
        kept.insert(key(file));
    }
    std::vector<std::filesystem::path> dropped;
    std::vector<std::filesystem::path> touched{buildManifestFileName};
    if (previous.manifest) {
        for (const std::filesystem::path& file : previous.manifest->files) {
            touched.push_back(file);
            if (kept.count(key(file)) == 0) {
                dropped.push_back(file);
            }
        }
    }

    Publish publish(folders, fileSystem);
    removeFolder(folders.backup);
    if (std::string problem = publish.backUp(touched); !problem.empty()) {
        removeFolder(folders.backup);
        return {problem};
    }

    std::string problem;
    for (const std::filesystem::path& file : dropped) {
        if (problem = publish.remove(file); !problem.empty()) {
            break;
        }
    }
    if (problem.empty()) {
        for (const std::filesystem::path& file : files) {
            if (problem = publish.copy(file); !problem.empty()) {
                break;
            }
            if (onFile) {
                onFile();
            }
        }
    }
    if (problem.empty()) {
        BuildManifest manifest;
        manifest.files = files;
        problem = publish.writeManifest(manifest);
    }
    if (problem.empty()) {
        removeFolder(folders.backup);
        return {};
    }

    std::vector<std::string> errors;
    const std::vector<std::filesystem::path> failed = publish.putBack();
    if (!failed.empty()) {
        // The folder holds neither build, so no manifest may claim it does.
        std::error_code ignored = fileSystem.remove(output / buildManifestFileName);
        (void)ignored;
        for (const std::filesystem::path& file : failed) {
            errors.push_back("Build output is incomplete: " + shown(output, file));
        }
    }
    errors.push_back(std::move(problem));
    removeFolder(folders.backup);
    return errors;
}

std::vector<std::string> publishBuild(const PublishFolders& folders,
                                      const std::vector<std::filesystem::path>& files,
                                      const std::function<void()>& onFile) {
    SystemOutputFiles system;
    return publishBuild(folders, files, onFile, system);
}

} // namespace editor
