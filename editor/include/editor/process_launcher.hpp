#pragma once

#include <filesystem>
#include <string>

namespace editor {

// Starts programs for the Editor: the built game after Build and Run (srs.fr.28.9, 28.14) and the
// file browser on a folder (srs.fr.28.13). Tests use a fake.
class IProcessLauncher {
public:
    virtual ~IProcessLauncher() = default;
    // Starts `executable` on its own, in its folder, without waiting for it. Returns false when it
    // could not be started.
    virtual bool start(const std::filesystem::path& executable) = 0;
    // Opens `folder` in the operating system's file browser. Returns false when it could not.
    virtual bool openFolder(const std::filesystem::path& folder) = 0;
    // Opens `url` in the default web browser (srs.fr.22.21). Returns false when it could not.
    virtual bool openUrl(const std::string& url) = 0;
};

// The operating system's process start, without a shell.
class SystemProcessLauncher final : public IProcessLauncher {
public:
    bool start(const std::filesystem::path& executable) override;
    bool openFolder(const std::filesystem::path& folder) override;
    bool openUrl(const std::string& url) override;
};

} // namespace editor
