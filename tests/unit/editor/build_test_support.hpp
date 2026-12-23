#pragma once

// A project folder with a SceneWorkspace for the Build tests (US-28.x).
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

#include "editor/build_controller.hpp"
#include "editor/editor_session.hpp"
#include "editor/editor_types.hpp"
#include "editor/project_paths.hpp"
#include "editor/scene_workspace.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/scene/editor_ids.hpp"

namespace build_test {

class FakeSceneDialogs final : public editor::ISceneFileDialogs {
public:
    std::optional<std::filesystem::path> saveAnswer;
    int saveCalls = 0;

    std::optional<std::filesystem::path>
    chooseSceneToOpen(const std::filesystem::path& /*folder*/) override {
        return std::nullopt;
    }
    std::optional<std::filesystem::path>
    chooseSceneToSave(const std::filesystem::path& /*folder*/,
                      const std::string& /*defaultName*/) override {
        ++saveCalls;
        return saveAnswer;
    }
};

class FakeFolderDialog final : public editor::IFolderDialog {
public:
    std::optional<std::filesystem::path> answer;
    std::filesystem::path lastStart;
    std::optional<std::filesystem::path> chooseFolder(const std::filesystem::path& start) override {
        lastStart = start;
        return answer;
    }
};

class FakeLauncher final : public editor::IProcessLauncher {
public:
    std::vector<std::filesystem::path> started;
    std::vector<std::filesystem::path> opened;
    bool succeeds = true;
    bool start(const std::filesystem::path& executable) override {
        started.push_back(executable);
        return succeeds;
    }
    bool openFolder(const std::filesystem::path& folder) override {
        opened.push_back(folder);
        return succeeds;
    }
    bool openUrl(const std::string& url) override {
        urls.push_back(url);
        return succeeds;
    }
    std::vector<std::string> urls;
};

inline std::string readText(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

inline void writeText(const std::filesystem::path& file, const std::string& text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << text;
}

// A fresh project in the temporary folder, named after the test, with a fake Aegis player.
class BuildFixture : public testing::Test {
protected:
    void SetUp() override {
        const testing::TestInfo* info = testing::UnitTest::GetInstance()->current_test_info();
        base_ = std::filesystem::temp_directory_path() / "aegis-build-tests" /
                (std::string(info->test_suite_name()) + '-' + info->name());
        std::error_code error;
        std::filesystem::remove_all(base_, error);
        editor::OpenedProject opened =
            editor::openProjectFolder(base_ / "My Game", [] { return std::string(32, 'a'); });
        ASSERT_TRUE(opened.paths) << opened.error;
        paths_.emplace(*opened.paths);
        metadata_ = opened.metadata;
        player_ = base_ / "engine" / "aegis_player";
        writeText(player_, "PLAYER");
        output_ = base_ / "Output";
        recent_.emplace(paths_->userLocalArea() / "recent-scenes.json");
        session_.openProject(metadata_.name);
        scenes_.emplace(world_, ids_, *paths_, sceneDialogs_, *recent_, session_, toasts_);
    }

    void TearDown() override {
        scenes_.reset();
        std::error_code error;
        std::filesystem::remove_all(base_, error);
    }

    std::filesystem::path asset(const char* name) const { return paths_->assetsFolder() / name; }

    // A new scene saved as Assets/<name>, open and clean.
    void saveScene(const char* name) {
        scenes_->newScene();
        sceneDialogs_.saveAnswer = asset(name);
        ASSERT_TRUE(scenes_->save());
        (void)toasts_.takePending();
    }

    std::filesystem::path base_;
    std::optional<editor::ProjectPaths> paths_;
    editor::ProjectMetadata metadata_;
    std::filesystem::path player_;
    std::filesystem::path output_;
    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
    engine::EditorIdAllocator ids_;
    std::optional<editor::RecentScenes> recent_;
    editor::EditorSession session_;
    editor::ToastQueue toasts_;
    FakeSceneDialogs sceneDialogs_;
    std::optional<editor::SceneWorkspace> scenes_;
};

} // namespace build_test
