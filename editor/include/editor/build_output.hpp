#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace editor {

// The build manifest (US-28.3, srs.fr.28.17, DEC-111.1): a file in the output folder that lists
// the files of the build that was last copied there, so the next build replaces exactly those
// files and never another file the user keeps in that folder.
inline constexpr const char* buildManifestFileName = "aegis-build.json";

struct BuildManifest {
    // The files of the build, relative to the output folder, with "/" separators.
    std::vector<std::filesystem::path> files;
};

// The text of `manifest` as written to aegis-build.json.
[[nodiscard]] std::string buildManifestText(const BuildManifest& manifest);

// What reading the output folder's manifest found.
struct BuildManifestRead {
    // No value when the folder has no manifest (no build was copied there yet).
    std::optional<BuildManifest> manifest;
    // Why a manifest that exists cannot be used; empty when it can.
    std::string problem;
};

// Reads the manifest of `output`. A file entry that is absolute or leaves the folder ("..") makes
// the manifest unusable, so a damaged manifest can never point a build at other files.
[[nodiscard]] BuildManifestRead readBuildManifest(const std::filesystem::path& output);

// The files of `files` (relative to `output`) that exist in `output` but are not listed in
// `previous`, as the errors that name them. A build must not overwrite them (srs.fr.28.17).
[[nodiscard]] std::vector<std::string>
outputConflicts(const std::filesystem::path& output, const std::optional<BuildManifest>& previous,
                const std::vector<std::filesystem::path>& files);

// The file operations of publishBuild(). Tests replace them to make one fail (US-28.4).
class IOutputFiles {
public:
    virtual ~IOutputFiles() = default;
    virtual std::error_code createFolders(const std::filesystem::path& folder) = 0;
    // Copies `from` to `to`, replacing `to`.
    virtual std::error_code copy(const std::filesystem::path& from,
                                 const std::filesystem::path& to) = 0;
    // Deletes `file`; no error when it does not exist.
    virtual std::error_code remove(const std::filesystem::path& file) = 0;
    // Writes `text` to `file` through a temporary file; returns the reason on failure.
    virtual std::string writeText(const std::filesystem::path& file, const std::string& text) = 0;
};

// IOutputFiles on the real file system.
class SystemOutputFiles : public IOutputFiles {
public:
    std::error_code createFolders(const std::filesystem::path& folder) override;
    std::error_code copy(const std::filesystem::path& from,
                         const std::filesystem::path& to) override;
    std::error_code remove(const std::filesystem::path& file) override;
    std::string writeText(const std::filesystem::path& file, const std::string& text) override;
};

// The folders publishBuild() works with.
struct PublishFolders {
    // Where the build was written (srs.fr.28.17).
    std::filesystem::path staging;
    // Where the previous build's files are copied before they are replaced (srs.fr.28.18).
    std::filesystem::path backup;
    // The output folder of the Build Settings.
    std::filesystem::path output;
};

// Copies the build's `files` from the staging folder into the output folder (srs.fr.28.17): fails
// before changing anything when the output folder's manifest cannot be read or a file would
// overwrite one the previous build did not write. Otherwise it backs up the previous build's
// files and manifest, deletes the previous build's files that the new build no longer has, copies
// the new files and writes the new manifest last. `onFile` is called after each copied file.
//
// When a change fails part way (srs.fr.28.18, DEC-112.1), every file already changed is put back
// from the backup, so the output folder holds the previous build and its manifest, and the error
// names the file and the reason. A file that cannot be put back deletes the output folder's
// manifest and adds "Build output is incomplete: <file>" before that error. The backup folder is
// deleted at the end. Returns the errors; empty on success.
[[nodiscard]] std::vector<std::string> publishBuild(const PublishFolders& folders,
                                                    const std::vector<std::filesystem::path>& files,
                                                    const std::function<void()>& onFile,
                                                    IOutputFiles& fileSystem);

// publishBuild() on the real file system.
[[nodiscard]] std::vector<std::string> publishBuild(const PublishFolders& folders,
                                                    const std::vector<std::filesystem::path>& files,
                                                    const std::function<void()>& onFile = {});

} // namespace editor
