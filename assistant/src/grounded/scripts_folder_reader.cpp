#include "aegis/assistant/grounded/scripts_folder_reader.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#include "aegis/assistant/grounded/context_assembly.hpp"

namespace aegis::assistant {
namespace {

constexpr std::size_t maximumListedScripts = 2000;

[[nodiscard]] bool isWithin(const std::filesystem::path& path,
                            const std::filesystem::path& folder) {
    auto pathPart = path.begin();
    for (auto folderPart = folder.begin(); folderPart != folder.end(); ++folderPart, ++pathPart) {
        if (pathPart == path.end() || *pathPart != *folderPart) {
            return false;
        }
    }
    return pathPart != path.end();
}

} // namespace

ScriptsFolderReader::ScriptsFolderReader(std::filesystem::path projectRoot)
    : projectRoot_(std::move(projectRoot)) {
}

std::optional<std::filesystem::path> ScriptsFolderReader::resolve(std::string_view path) const {
    if (refuseScriptPath(path)) {
        return std::nullopt;
    }
    std::error_code error;
    const std::filesystem::path scripts =
        std::filesystem::canonical(projectRoot_ / std::filesystem::path(scriptsFolder), error);
    if (error) {
        return std::nullopt;
    }
    std::filesystem::path resolved =
        std::filesystem::canonical(projectRoot_ / std::filesystem::path(std::string(path)), error);
    if (error || !isWithin(resolved, scripts)) {
        return std::nullopt;
    }
    const bool regularFile = std::filesystem::is_regular_file(resolved, error);
    if (error || !regularFile) {
        return std::nullopt;
    }
    return resolved;
}

std::optional<std::size_t> ScriptsFolderReader::scriptBytes(std::string_view path) const {
    const std::optional<std::filesystem::path> file = resolve(path);
    if (!file) {
        return std::nullopt;
    }
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(*file, error);
    return error ? std::nullopt : std::optional(static_cast<std::size_t>(size));
}

std::vector<std::string> ScriptsFolderReader::listScripts() const {
    std::vector<std::string> paths;
    std::error_code error;
    const std::filesystem::path folder = projectRoot_ / std::filesystem::path(scriptsFolder);
    std::filesystem::recursive_directory_iterator entry(folder, error);
    const std::filesystem::recursive_directory_iterator end;
    while (!error && entry != end && paths.size() < maximumListedScripts) {
        std::error_code typeError;
        if (entry->symlink_status(typeError).type() == std::filesystem::file_type::regular) {
            std::string path = std::string(scriptsFolder) +
                               entry->path().lexically_relative(folder).generic_string();
            if (!refuseScriptPath(path)) {
                paths.push_back(std::move(path));
            }
        }
        entry.increment(error);
    }
    std::sort(paths.begin(), paths.end());
    return paths;
}

std::optional<std::string> ScriptsFolderReader::readScript(std::string_view path) const {
    const std::optional<std::filesystem::path> file = resolve(path);
    const std::optional<std::size_t> size = scriptBytes(path);
    if (!file || !size || *size > maximumSourceBytes) {
        return std::nullopt;
    }
    std::ifstream input(*file, std::ios::binary);
    if (!input) {
        return std::nullopt;
    }
    std::string content((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    if (input.bad()) {
        return std::nullopt;
    }
    return content;
}

} // namespace aegis::assistant
