#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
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

// Copies the build's `files` from `staging` into `output` (srs.fr.28.17): fails before changing
// anything when the output folder's manifest cannot be read or a file would overwrite one the
// previous build did not write; otherwise deletes the previous build's files that the new build
// no longer has, copies the new files and writes the new manifest last. `onFile` is called after
// each copied file. Returns the errors; empty on success.
[[nodiscard]] std::vector<std::string> publishBuild(const std::filesystem::path& staging,
                                                    const std::filesystem::path& output,
                                                    const std::vector<std::filesystem::path>& files,
                                                    const std::function<void()>& onFile = {});

} // namespace editor
