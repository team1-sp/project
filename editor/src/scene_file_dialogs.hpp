#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "editor/scene_workspace.hpp"

namespace editor {

// The operating system's file pickers through nativefiledialog-extended (DEC-80.3), filtered to
// `.scene` files (srs.fr.15.2, 15.9). Call from the thread that runs the main window. A picker
// that fails to open is reported on the standard error output and counts as cancelled.
class NativeSceneFileDialogs final : public ISceneFileDialogs {
public:
    NativeSceneFileDialogs();
    ~NativeSceneFileDialogs() override;
    NativeSceneFileDialogs(const NativeSceneFileDialogs&) = delete;
    NativeSceneFileDialogs& operator=(const NativeSceneFileDialogs&) = delete;

    [[nodiscard]] std::optional<std::filesystem::path>
    chooseSceneToOpen(const std::filesystem::path& folder) override;
    [[nodiscard]] std::optional<std::filesystem::path>
    chooseSceneToSave(const std::filesystem::path& folder, const std::string& defaultName) override;

private:
    bool ready_ = false;
};

} // namespace editor
