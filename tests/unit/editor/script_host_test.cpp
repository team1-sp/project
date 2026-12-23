// The project scripts in the Editor (US-2.7; srs.fr.2.41, 2.42; DEC-200.1, 200.2): built at
// project open and after a saved script file, reloaded without a restart, keeping the open scene,
// and never during Play mode. The build itself is faked: it copies a test scripts library.
#include <chrono>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

#include "editor/editor_session.hpp"
#include "editor/project_paths.hpp"
#include "editor/scene_workspace.hpp"
#include "editor/script_host.hpp"
#include "editor/scripts_build.hpp"
#include "engine/core/logging.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/world.hpp"
#include "engine/scene/editor_ids.hpp"
#include "engine/scripting/script_library.hpp"

namespace {

using Clock = editor::ScriptHost::Clock;

class NoDialogs final : public editor::ISceneFileDialogs {
public:
    std::optional<std::filesystem::path> chooseSceneToOpen(const std::filesystem::path&) override {
        return std::nullopt;
    }
    std::optional<std::filesystem::path> chooseSceneToSave(const std::filesystem::path&,
                                                           const std::string&) override {
        return std::nullopt;
    }
};

class CollectingLog final : public engine::ILogSink {
public:
    void write(engine::LogEntry entry) override { entries.push_back(std::move(entry)); }

    [[nodiscard]] bool has(engine::LogSeverity severity, const std::string& part) const {
        for (const engine::LogEntry& entry : entries) {
            if (entry.severity == severity && entry.message.find(part) != std::string::npos) {
                return true;
            }
        }
        return false;
    }

    std::vector<engine::LogEntry> entries;
};

// "Builds" by copying `library` to the layout's library file, or fails.
class FakeRunner final : public editor::ICommandRunner {
public:
    explicit FakeRunner(editor::ScriptsLayout layout)
        : layout_(std::move(layout)) {}

    editor::CommandResult run(const std::vector<std::string>& command) override {
        commands.push_back(command);
        std::error_code error;
        if (command.size() > 1 && command[1] == "-S") {
            std::filesystem::create_directories(layout_.buildTree, error);
            std::ofstream(layout_.buildTree / "CMakeCache.txt") << "cache\n";
            return {0, "configured\n"};
        }
        if (fail) {
            return {1, "Scripts/Broken.cpp(3): error C2065: 'x': undeclared identifier\n"};
        }
        std::filesystem::create_directories(layout_.library.parent_path(), error);
        std::filesystem::copy_file(library, layout_.library,
                                   std::filesystem::copy_options::overwrite_existing, error);
        // Each build is newer than the last, whatever the clock's resolution.
        std::filesystem::last_write_time(
            layout_.library,
            std::filesystem::file_time_type::clock::now() + std::chrono::seconds(++builds), error);
        return {0, "built\n"};
    }

    std::filesystem::path library;
    bool fail = false;
    int builds = 0;
    std::vector<std::vector<std::string>> commands;

private:
    editor::ScriptsLayout layout_;
};

class ScriptHostTest : public testing::Test {
protected:
    void SetUp() override {
        const testing::TestInfo* info = testing::UnitTest::GetInstance()->current_test_info();
        root_ = std::filesystem::temp_directory_path() / "aegis-script-host-tests" /
                (std::string(info->test_suite_name()) + '-' + info->name());
        std::error_code error;
        std::filesystem::remove_all(root_, error);
        std::filesystem::create_directories(root_ / "Assets");
        std::filesystem::create_directories(root_ / "Scripts");
        std::ofstream(root_ / "Scripts" / "Patrol.cpp") << "// a script\n";
        paths_.emplace(root_);
        layout_ = editor::scriptsLayout(*paths_);
        runner_.emplace(layout_);
        runner_->library = AEGIS_TEST_SCRIPTS_PATROL_V1;
        sdk_.cmake = "cmake";
        sdk_.generator = "Ninja";
        sdk_.config = "Debug";
        sdk_.sdkCmake = root_ / "sdk.cmake";
    }

    void TearDown() override {
        // The World goes before the host, whose library holds the World's pools and systems.
        workspace_.reset();
        world_.reset();
        host_.reset();
        std::error_code error;
        std::filesystem::remove_all(root_, error);
    }

    // The Editor's setup in main.cpp: the host first, then the World with its types, the scene
    // workspace with a new scene, and the reload hooks.
    void openProject(bool withSdk = true) {
        host_.emplace(layout_, withSdk ? std::optional<editor::ScriptsSdk>(sdk_) : std::nullopt,
                      "no SDK in this test", *runner_, log_);
        host_->loadLastBuild();
        world_.emplace(host_->current().types());
        editor::addGameSystems(*world_, host_->current());
        recent_.emplace(paths_->userLocalArea() / "recent-scenes.json");
        session_.openProject("Game");
        workspace_.emplace(*world_, ids_, *paths_, dialogs_, *recent_, session_, toasts_);
        workspace_->onSceneReplaced(
            [this](const std::vector<engine::EntityIdChange>&) { ++replaced_; });
        workspace_->newScene();
        host_->setApplyTypes([this](const engine::scripting::GameTypes& types) {
            return editor::applyScriptTypes(*world_, *workspace_, types, log_);
        });
        host_->setIsPlaying([this] { return playing_; });
    }

    // Builds now and polls until the build's result is handled.
    void buildAndPoll() {
        host_->requestBuild();
        host_->waitForBuild();
        host_->poll(now_);
    }

    engine::World& world() { return *world_; }
    // The scene's entity with a Patrol component of the World's current types.
    engine::Entity addPatrolEntity(float speed) {
        const std::optional<engine::EntityId> id =
            workspace_->createEntity(editor::NewEntityKind::Empty, {});
        const engine::Entity e = *world().find(*id);
        const engine::ComponentTypeInfo* patrol = world().types().find("Patrol");
        void* raw = world().addComponent(e, patrol->id);
        EXPECT_FALSE(engine::writeField(patrol->fields[0], raw, engine::FieldValue{speed}));
        return e;
    }

    std::filesystem::path root_;
    std::optional<editor::ProjectPaths> paths_;
    editor::ScriptsLayout layout_;
    std::optional<FakeRunner> runner_;
    editor::ScriptsSdk sdk_;
    CollectingLog log_;
    std::optional<editor::ScriptHost> host_;
    std::optional<engine::World> world_;
    engine::EditorIdAllocator ids_;
    NoDialogs dialogs_;
    std::optional<editor::RecentScenes> recent_;
    editor::EditorSession session_;
    editor::ToastQueue toasts_;
    std::optional<editor::SceneWorkspace> workspace_;
    int replaced_ = 0;
    bool playing_ = false;
    Clock::time_point now_ = Clock::time_point{} + std::chrono::hours(1);
};

// DEC-200.1: the build at project open configures, builds and loads the scripts' types.
TEST_F(ScriptHostTest, BuildAtOpen_LoadsTheScriptTypesIntoTheWorld) {
    openProject();
    EXPECT_EQ(world().types().find("Patrol"), nullptr);
    buildAndPoll();
    ASSERT_EQ(runner_->commands.size(), 2u);
    EXPECT_EQ(runner_->commands[0][1], "-S");
    EXPECT_EQ(runner_->commands[1][1], "--build");
    EXPECT_TRUE(std::filesystem::exists(layout_.folder / "CMakeLists.txt"));
    EXPECT_NE(world().types().find("Patrol"), nullptr);
    EXPECT_TRUE(world().systems().find("PatrolMove"));
    EXPECT_TRUE(world().systems().find("InputApplication"));
    EXPECT_EQ(&world().types(), &host_->current().types());
    EXPECT_TRUE(
        log_.has(engine::LogSeverity::Info, "Scripts: reloaded; 1 component type (Patrol)"));
}

// srs.fr.2.41, 2.42: a rebuild reloads the types without a restart, keeping the open scene's
// entities and the values of unchanged fields.
TEST_F(ScriptHostTest, Rebuild_KeepsTheSceneAndMigratesFieldValues) {
    openProject();
    buildAndPoll();
    const engine::Entity before = addPatrolEntity(8.0f);
    const engine::EntityId id = world().idOf(before);
    const std::size_t entities = workspace_->sceneEntities().size();
    const int replacedBefore = replaced_;

    runner_->library = AEGIS_TEST_SCRIPTS_PATROL_V2;
    buildAndPoll();

    ASSERT_EQ(workspace_->sceneEntities().size(), entities);
    const std::optional<engine::Entity> after = world().find(id);
    ASSERT_TRUE(after);
    const engine::ComponentTypeInfo* patrol = world().types().find("Patrol");
    ASSERT_NE(patrol, nullptr);
    ASSERT_EQ(patrol->fields.size(), 3u);
    const void* raw = world().component(*after, patrol->id);
    ASSERT_NE(raw, nullptr);
    EXPECT_EQ(engine::readField(patrol->fields[0], raw), engine::FieldValue{8.0f}); // kept
    EXPECT_EQ(engine::readField(patrol->fields[1], raw), engine::FieldValue{1.5f}); // retyped
    EXPECT_EQ(engine::readField(patrol->fields[2], raw), engine::FieldValue{9.0f}); // new
    EXPECT_TRUE(log_.has(engine::LogSeverity::Warning, "Patrol.lives changed type"));
    EXPECT_TRUE(log_.has(engine::LogSeverity::Warning, "Patrol.oldOnly was removed"));
    EXPECT_TRUE(workspace_->hasUnsavedChanges());
    // Selection and undo history are cleared like after Open Scene.
    EXPECT_GT(replaced_, replacedBefore);
}

// srs.fr.2.41: no reload during Play mode; it happens when Play mode stops.
TEST_F(ScriptHostTest, Reload_WaitsWhilePlayModeRuns) {
    openProject();
    playing_ = true;
    buildAndPoll();
    EXPECT_TRUE(host_->hasPendingReload());
    EXPECT_EQ(world().types().find("Patrol"), nullptr);
    EXPECT_TRUE(log_.has(engine::LogSeverity::Info, "load when Play mode stops"));
    host_->poll(now_);
    EXPECT_EQ(world().types().find("Patrol"), nullptr);

    playing_ = false;
    host_->poll(now_);
    EXPECT_FALSE(host_->hasPendingReload());
    EXPECT_NE(world().types().find("Patrol"), nullptr);
}

TEST_F(ScriptHostTest, FailedBuild_LogsErrorsAndKeepsTheLoadedScripts) {
    openProject();
    buildAndPoll();
    runner_->fail = true;
    buildAndPoll();
    EXPECT_TRUE(log_.has(engine::LogSeverity::Error, "error C2065"));
    EXPECT_TRUE(log_.has(engine::LogSeverity::Error, "the scripts did not compile"));
    EXPECT_NE(world().types().find("Patrol"), nullptr);
    EXPECT_FALSE(host_->hasPendingReload());
    EXPECT_TRUE(std::filesystem::exists(layout_.buildLog));
}

// DEC-200.2: saving a file under Scripts/ starts a build, with no button.
TEST_F(ScriptHostTest, SavedScriptFile_StartsABuild) {
    openProject();
    host_->poll(now_); // the first look at Scripts/
    EXPECT_TRUE(runner_->commands.empty());
    std::ofstream(root_ / "Scripts" / "Patrol.cpp") << "// a script, changed and longer\n";
    host_->poll(now_ + editor::ScriptHost::checkInterval);
    host_->waitForBuild();
    host_->poll(now_ + 2 * editor::ScriptHost::checkInterval);
    EXPECT_FALSE(runner_->commands.empty());
    EXPECT_NE(world().types().find("Patrol"), nullptr);
}

TEST_F(ScriptHostTest, RemovingEveryScript_GoesBackToTheStandardTypes) {
    openProject();
    buildAndPoll();
    ASSERT_NE(world().types().find("Patrol"), nullptr);
    std::filesystem::remove(root_ / "Scripts" / "Patrol.cpp");
    buildAndPoll();
    EXPECT_EQ(world().types().find("Patrol"), nullptr);
    EXPECT_NE(world().types().find("Position"), nullptr);
}

// The last build loads at project open, before the World exists.
TEST_F(ScriptHostTest, LastBuild_LoadsAtOpenWhenNotOlderThanTheEngine) {
    std::error_code error;
    std::filesystem::create_directories(layout_.library.parent_path(), error);
    std::filesystem::copy_file(AEGIS_TEST_SCRIPTS_PATROL_V1, layout_.library, error);
    ASSERT_FALSE(error);
    openProject();
    EXPECT_NE(world().types().find("Patrol"), nullptr);
}

TEST_F(ScriptHostTest, LastBuild_OlderThanTheEngineWaitsForTheRebuild) {
    std::error_code error;
    std::filesystem::create_directories(layout_.library.parent_path(), error);
    std::filesystem::copy_file(AEGIS_TEST_SCRIPTS_PATROL_V1, layout_.library, error);
    const std::filesystem::path engineLibrary = root_ / "engine.lib";
    std::ofstream(engineLibrary) << "engine\n";
    std::filesystem::last_write_time(
        engineLibrary, std::filesystem::last_write_time(layout_.library) + std::chrono::hours(1));
    sdk_.libraries = {engineLibrary};
    openProject();
    EXPECT_EQ(world().types().find("Patrol"), nullptr);
    EXPECT_TRUE(log_.has(engine::LogSeverity::Info, "older than the engine"));
}

TEST_F(ScriptHostTest, WithoutSdk_WarnsOnceThatTheScriptsCannotBeBuilt) {
    openProject(false);
    host_->requestBuild();
    host_->requestBuild();
    EXPECT_TRUE(runner_->commands.empty());
    int warnings = 0;
    for (const engine::LogEntry& entry : log_.entries) {
        warnings += entry.severity == engine::LogSeverity::Warning ? 1 : 0;
    }
    EXPECT_EQ(warnings, 1);
    EXPECT_TRUE(log_.has(engine::LogSeverity::Warning, "no SDK in this test"));
}

} // namespace
