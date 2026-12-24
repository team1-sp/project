#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "aegis/assistant/grounded/evidence_sources.hpp"

namespace aegis::assistant {

// Production ProjectSourceReader: reads, never writes, regular files inside
// <projectRoot>/Scripts. Paths refused by refuseScriptPath(), files whose resolved location leaves
// the Scripts folder (for example through a symbolic link) and files over 200 KB are not read.
class ScriptsFolderReader final : public ProjectSourceReader {
public:
    explicit ScriptsFolderReader(std::filesystem::path projectRoot);

    [[nodiscard]] std::optional<std::string> readScript(std::string_view path) const override;
    // Links are not followed, and at most 2000 files are listed.
    [[nodiscard]] std::vector<std::string> listScripts() const override;
    [[nodiscard]] std::optional<std::size_t> scriptBytes(std::string_view path) const override;

private:
    // The file `path` names, or nothing when the Scripts folder has no such file.
    [[nodiscard]] std::optional<std::filesystem::path> resolve(std::string_view path) const;

    std::filesystem::path projectRoot_;
};

} // namespace aegis::assistant
