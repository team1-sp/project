#include "scene_file_dialogs.hpp"

#include <cstdio>

#include <nfd.h>

namespace editor {

namespace {

const nfdu8filteritem_t sceneFilter[] = {{"Aegis scene", "scene"}};

std::optional<std::filesystem::path> finish(nfdresult_t result, nfdu8char_t* chosen) {
    if (result == NFD_OKAY) {
        std::filesystem::path path(reinterpret_cast<const char8_t*>(chosen));
        NFD_FreePathU8(chosen);
        return path;
    }
    if (result == NFD_ERROR) {
        std::fprintf(stderr, "error: the file picker failed: %s\n", NFD_GetError());
    }
    return std::nullopt;
}

} // namespace

NativeSceneFileDialogs::NativeSceneFileDialogs()
    : ready_(NFD_Init() == NFD_OKAY) {
    if (!ready_) {
        std::fprintf(stderr, "error: the file picker is unavailable: %s\n", NFD_GetError());
    }
}

NativeSceneFileDialogs::~NativeSceneFileDialogs() {
    if (ready_) {
        NFD_Quit();
    }
}

std::optional<std::filesystem::path>
NativeSceneFileDialogs::chooseSceneToOpen(const std::filesystem::path& folder) {
    if (!ready_) {
        return std::nullopt;
    }
    const std::u8string start = folder.u8string();
    nfdu8char_t* chosen = nullptr;
    const nfdresult_t result = NFD_OpenDialogU8(
        &chosen, sceneFilter, 1, reinterpret_cast<const nfdu8char_t*>(start.c_str()));
    return finish(result, chosen);
}

std::optional<std::filesystem::path>
NativeSceneFileDialogs::chooseSceneToSave(const std::filesystem::path& folder,
                                          const std::string& defaultName) {
    if (!ready_) {
        return std::nullopt;
    }
    const std::u8string start = folder.u8string();
    nfdu8char_t* chosen = nullptr;
    const nfdresult_t result =
        NFD_SaveDialogU8(&chosen, sceneFilter, 1,
                         reinterpret_cast<const nfdu8char_t*>(start.c_str()), defaultName.c_str());
    return finish(result, chosen);
}

std::optional<std::filesystem::path>
NativeSceneFileDialogs::chooseFolder(const std::filesystem::path& start) {
    if (!ready_) {
        return std::nullopt;
    }
    const std::u8string folder = start.u8string();
    nfdu8char_t* chosen = nullptr;
    const nfdresult_t result =
        NFD_PickFolderU8(&chosen, reinterpret_cast<const nfdu8char_t*>(folder.c_str()));
    return finish(result, chosen);
}

} // namespace editor
