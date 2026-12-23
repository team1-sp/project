// Loading a project's scripts library (US-2.7; srs.fr.2.37 to 2.40, 6.1).
#include <algorithm>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/input_actions.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/schema.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"
#include "engine/scripting/script_library.hpp"
#include "engine/telemetry/recorder.hpp"
#include "engine/telemetry/recording.hpp"

namespace {

using engine::scripting::GameTypes;

TEST(GameTypesTest, Standard_HasTheStandardTypesAndNoScripts) {
    const std::unique_ptr<GameTypes> types = GameTypes::standard();
    EXPECT_TRUE(types->types().isFinalized());
    EXPECT_NE(types->types().find("Position"), nullptr);
    EXPECT_NE(types->types().find("Camera"), nullptr);
    EXPECT_TRUE(types->scriptComponents().empty());
    EXPECT_EQ(types->scriptSystemCount(), 0u);
    EXPECT_TRUE(types->libraryPath().empty());
}

// srs.fr.2.37, 2.38: the scripts' component type joins the standard types and the system
// runs as a gameplay system of the scripts' group (srs.fr.6.1).
TEST(GameTypesTest, Load_RegistersScriptComponentsAndGameplaySystems) {
    GameTypes::LoadResult loaded = GameTypes::load(AEGIS_TEST_SCRIPTS_PATROL_V1);
    ASSERT_TRUE(loaded.types) << loaded.problem;
    const GameTypes& types = *loaded.types;
    const engine::ComponentTypeInfo* patrol = types.types().find("Patrol");
    ASSERT_NE(patrol, nullptr);
    EXPECT_EQ(patrol->description, "Test patrol, version 1.");
    ASSERT_EQ(patrol->fields.size(), 3u);
    EXPECT_EQ(patrol->fields[0].name, "speed");
    EXPECT_NE(types.types().find("Position"), nullptr);
    EXPECT_EQ(types.scriptComponents(), std::vector<std::string>{"Patrol"});
    EXPECT_EQ(types.scriptSystemCount(), 1u);

    engine::World world(types.types());
    types.addSystems(world.systems());
    const std::optional<engine::SystemId> move = world.systems().find("PatrolMove");
    ASSERT_TRUE(move);
    EXPECT_TRUE(world.systems().isGameplay(*move));
    EXPECT_EQ(world.systems().phaseOf(*move), engine::TickPhase::GameplayRules);

    // The system's code runs from the library on the World's components.
    const engine::Entity e = world.createEntity();
    world.add(e, engine::PositionComponent{});
    void* raw = world.addComponent(e, patrol->id);
    ASSERT_NE(raw, nullptr);
    const engine::InputActionState input;
    world.systems().runPhase(engine::TickPhase::GameplayRules, engine::TickContext{1, input});
    EXPECT_FLOAT_EQ(world.get<engine::PositionComponent>(e).xMeters, 2.0f);
}

// srs.fr.6.9: an event type of the scripts works like the engine's own: it is in the schema with
// its description and payload fields, who publishes and who subscribes, its events reach the
// scripts' handler, and telemetry records them with the payload.
TEST(GameTypesTest, Load_ScriptEventTypes_ReachTheSchemaHandlersAndTelemetry) {
    GameTypes::LoadResult loaded = GameTypes::load(AEGIS_TEST_SCRIPTS_EVENTS);
    ASSERT_TRUE(loaded.types) << loaded.problem;
    engine::World world(loaded.types->types());
    loaded.types->addSystems(world.systems());
    world.beginRun();
    const engine::Entity e = world.createEntity();
    world.add(e, engine::PositionComponent{});

    const engine::Schema schema = engine::buildSchema(world);
    const auto type = std::find_if(schema.events.begin(), schema.events.end(),
                                   [](const auto& event) { return event.name == "ScoreChanged"; });
    ASSERT_NE(type, schema.events.end());
    EXPECT_EQ(type->description, "An entity got points.");
    ASSERT_EQ(type->fields.size(), 3u);
    EXPECT_EQ(type->fields[1].name, "points");
    EXPECT_EQ(type->fields[1].description, "How many");
    const auto declares = [&schema](std::string_view system, auto list) {
        for (const engine::SystemSchema& s : schema.systems) {
            if (s.declaration.name == system) {
                const auto& types = s.declaration.*list;
                return types.size() == 1 && types[0].name == "ScoreChanged";
            }
        }
        return false;
    };
    EXPECT_TRUE(declares("Scorer", &engine::SystemDeclaration::publishes));
    EXPECT_TRUE(declares("Scoreboard", &engine::SystemDeclaration::subscribes));

    engine::EcsSimulation simulation(world);
    engine::telemetry::TelemetryRecorder recorder(world, simulation, {});
    const engine::InputActionState input;
    for (const engine::TickPhase phase : engine::tickPhases) {
        simulation.runPhase(phase, engine::TickContext{0, input});
    }
    EXPECT_FLOAT_EQ(world.get<engine::PositionComponent>(e).xMeters, 2.5f);
    ASSERT_EQ(recorder.recording().events().size(), 1u);
    const engine::telemetry::EventRecord& record = recorder.recording().events()[0];
    EXPECT_EQ(recorder.recording().eventType(record).name, "ScoreChanged");
    EXPECT_EQ(record.dispatchedTick, engine::Tick{0});
    const auto payload = recorder.recording().payload(record);
    ASSERT_EQ(payload.size(), 3u);
    EXPECT_EQ(std::get<float>(payload[1].value), 2.5f);
}

// Two libraries with the same type name load side by side, each with its own layout.
TEST(GameTypesTest, Load_TwoVersionsKeepTheirOwnLayouts) {
    GameTypes::LoadResult first = GameTypes::load(AEGIS_TEST_SCRIPTS_PATROL_V1);
    GameTypes::LoadResult second = GameTypes::load(AEGIS_TEST_SCRIPTS_PATROL_V2);
    ASSERT_TRUE(first.types) << first.problem;
    ASSERT_TRUE(second.types) << second.problem;
    EXPECT_EQ(first.types->types().find("Patrol")->fields[2].name, "oldOnly");
    EXPECT_EQ(second.types->types().find("Patrol")->fields[2].name, "extra");
}

// srs.fr.2.39: a type without a semantic description is refused and named.
TEST(GameTypesTest, Load_RefusesATypeWithoutDescription) {
    const GameTypes::LoadResult loaded = GameTypes::load(AEGIS_TEST_SCRIPTS_NO_DESCRIPTION);
    EXPECT_FALSE(loaded.types);
    EXPECT_NE(loaded.problem.find("Undescribed"), std::string::npos) << loaded.problem;
}

// srs.fr.2.40: a type with a name that is taken is refused and the conflict named.
TEST(GameTypesTest, Load_RefusesADuplicateTypeName) {
    const GameTypes::LoadResult loaded = GameTypes::load(AEGIS_TEST_SCRIPTS_DUPLICATE_NAME);
    EXPECT_FALSE(loaded.types);
    EXPECT_NE(loaded.problem.find("Position"), std::string::npos) << loaded.problem;
}

TEST(GameTypesTest, Load_RefusesALibraryOfAnotherEngineBuild) {
    const GameTypes::LoadResult loaded = GameTypes::load(AEGIS_TEST_SCRIPTS_WRONG_SIGNATURE);
    EXPECT_FALSE(loaded.types);
    EXPECT_NE(loaded.problem.find("another engine build"), std::string::npos) << loaded.problem;
}

TEST(GameTypesTest, Load_RefusesALibraryWithoutEntryPoints) {
    const GameTypes::LoadResult loaded = GameTypes::load(AEGIS_TEST_SCRIPTS_NOT_SCRIPTS);
    EXPECT_FALSE(loaded.types);
    EXPECT_NE(loaded.problem.find("not an Aegis scripts library"), std::string::npos)
        << loaded.problem;
}

TEST(GameTypesTest, Load_RefusesAMissingFile) {
    const GameTypes::LoadResult loaded =
        GameTypes::load(std::filesystem::temp_directory_path() / "no-such-aegis-scripts.so");
    EXPECT_FALSE(loaded.types);
    EXPECT_NE(loaded.problem.find("Cannot load"), std::string::npos) << loaded.problem;
}

} // namespace
