// The edge-patrol test fixture script, built for real (US-2.7, DEC-200.3, DEC-200.7): the
// Editor's scripts build generates the CMake project, builds
// tests/scripting/edge-patrol-project/Scripts against this build tree's engine with the CMake and
// compiler that built it, loads the library and runs the EdgePatrol system, which moves its
// entity to the right screen edge and back.
#include <chrono>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

#include "editor/project_paths.hpp"
#include "editor/script_host.hpp"
#include "editor/scripts_build.hpp"
#include "engine/core/input_actions.hpp"
#include "engine/core/logging.hpp"
#include "engine/core/simulation.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/world.hpp"
#include "engine/scene/scene_file.hpp"
#include "engine/scripting/script_library.hpp"

namespace {

class CollectingLog final : public engine::ILogSink {
public:
    void write(engine::LogEntry entry) override {
        text += entry.message + "\n";
        if (entry.severity == engine::LogSeverity::Error) {
            ++errors;
        }
    }
    std::string text;
    int errors = 0;
};

TEST(SampleScriptsTest, EdgePatrolBuildsLoadsAndTurnsAtTheScreenEdge) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "aegis-sample-scripts-test";
    std::error_code error;
    std::filesystem::remove_all(root, error);
    std::filesystem::create_directories(root);
    std::filesystem::copy(AEGIS_SAMPLE_PROJECT, root, std::filesystem::copy_options::recursive);

    const editor::ScriptsSdkResult sdk = editor::readScriptsSdk(AEGIS_SCRIPT_SDK_FILE);
    ASSERT_TRUE(sdk.sdk) << sdk.problem;
    editor::SystemCommandRunner runner;
    CollectingLog log;
    std::optional<engine::World> world;
    {
        editor::ScriptHost host(editor::scriptsLayout(editor::ProjectPaths(root)), sdk.sdk, {},
                                runner, log);
        host.setApplyTypes([&world](const engine::scripting::GameTypes& types) {
            world.emplace(types.types());
            editor::addGameSystems(*world, types);
            return true;
        });
        host.requestBuild();
        host.waitForBuild();
        host.poll(editor::ScriptHost::Clock::now());
        ASSERT_EQ(log.errors, 0) << log.text;
        ASSERT_TRUE(world) << log.text;
        const engine::ComponentTypeInfo* patrol = world->types().find("EdgePatrol");
        ASSERT_NE(patrol, nullptr) << log.text;
        EXPECT_TRUE(world->systems().find("EdgePatrol"));

        // The sample scene loads with every component known.
        const engine::SceneLoadResult loaded =
            engine::loadSceneFile(*world, root / "Assets" / "EdgePatrol.scene", engine::AssetId{1});
        ASSERT_FALSE(loaded.problem) << *loaded.problem;
        EXPECT_TRUE(loaded.warnings.empty()) << loaded.warnings.front();
        std::optional<engine::Entity> mover;
        for (const engine::Entity e : loaded.entities) {
            if (world->component(e, patrol->id) != nullptr) {
                mover = e;
            }
        }
        ASSERT_TRUE(mover);

        // 20 m half view at zoom 1, 0.5 m margin: the entity turns at x = 19.5 and comes back.
        const engine::InputActionState input;
        float highest = -1000.0f;
        for (engine::Tick tick = 0; tick < 60 * 12; ++tick) {
            world->systems().runPhase(engine::TickPhase::GameplayRules,
                                      engine::TickContext{tick, input});
            highest = std::max(highest, world->get<engine::PositionComponent>(*mover).xMeters);
        }
        EXPECT_FLOAT_EQ(highest, 19.5f);
        EXPECT_LT(world->get<engine::PositionComponent>(*mover).xMeters, 19.5f);
        world.reset(); // before the host unloads the library
    }
    std::filesystem::remove_all(root, error);
}

} // namespace

// srs.fr.6.7: a gameplay system never calls the Physics Adapter. Project scripts compile and
// link only against what the scripts SDK offers, the core and the ECS, so no physics header or
// library is within their reach; contacts come to them as Collision events.
TEST(SampleScriptsTest, ScriptsSdk_OffersNoPhysicsToProjectScripts) {
    const editor::ScriptsSdkResult sdk = editor::readScriptsSdk(AEGIS_SCRIPT_SDK_FILE);
    ASSERT_TRUE(sdk.sdk) << sdk.problem;
    ASSERT_FALSE(sdk.sdk->libraries.empty());
    for (const std::filesystem::path& library : sdk.sdk->libraries) {
        EXPECT_EQ(library.filename().string().find("physics"), std::string::npos) << library;
    }
    std::ifstream file(sdk.sdk->sdkCmake);
    ASSERT_TRUE(file) << sdk.sdk->sdkCmake;
    std::stringstream text;
    text << file.rdbuf();
    EXPECT_NE(text.str().find("engine/ecs/include"), std::string::npos);
    EXPECT_EQ(text.str().find("physics"), std::string::npos) << text.str();
}
