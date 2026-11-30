// Saving a scene to a .scene file and loading it back (US-2.4; srs.fr.2.19 to 2.21, 2.83, 2.104;
// docs/design/scene-file-format.md).
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "../ecs/ecs_test_helpers.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/world.hpp"
#include "engine/scene/scene_file.hpp"
#include <nlohmann/json.hpp>

namespace {

using ecs_test::editorId;
using ecs_test::HealthComponent;
using ecs_test::MoodComponent;
using ecs_test::MoodKind;
using engine::AssetId;
using engine::Entity;
using engine::EntityId;
using engine::HierarchyComponent;
using engine::PositionComponent;
using engine::World;

const AssetId levelOne = engine::assetIdFromName("Scenes/LevelOne.scene");
const AssetId levelTwo = engine::assetIdFromName("Scenes/LevelTwo.scene");

Entity make(World& world, std::uint64_t id, const char* name, AssetId scene = levelOne) {
    const Entity e = world.createEntity(editorId(id));
    EXPECT_TRUE(world.get<engine::NameComponent>(e).name.assign(name));
    world.get<engine::EntityInfoComponent>(e).sourceScene = scene;
    return e;
}

// A small scene: a door with two children, a disabled key, components of every kind.
void buildScene(World& world) {
    const Entity door = make(world, 10, "Door");
    const Entity hinge = make(world, 12, "Hinge");
    const Entity lock = make(world, 11, "Lock");
    const Entity key = make(world, 20, "Key");
    world.setParent(hinge, door); // added first: the first child, although its ID is higher
    world.setParent(lock, door);
    world.add(door, PositionComponent{1.5f, -2.0f, 0.25f, 1.0f, 2.0f});
    world.add(door, HealthComponent{40});
    world.setComponentEnabled<HealthComponent>(door, false);
    MoodComponent mood{MoodKind::Angry, {}};
    EXPECT_TRUE(mood.label.assign("grumpy"));
    world.add(lock, mood);
    world.add<ecs_test::MarkerTag>(key);
    world.get<engine::EntityInfoComponent>(key).layer = 3;
    world.get<engine::EntityInfoComponent>(key).tag = engine::TagId{1};
    world.setEnabled(key, false);
}

std::vector<EntityId> childrenOf(const World& world, EntityId parent) {
    std::vector<EntityId> children;
    for (EntityId child = world.get<HierarchyComponent>(*world.find(parent)).firstChild;
         child != engine::noEntity;
         child = world.get<HierarchyComponent>(*world.find(child)).nextSibling) {
        children.push_back(child);
    }
    return children;
}

} // namespace

// srs.fr.2.19, 2.20: entities, components, field values and parent-child relations come back
// with their saved IDs.
TEST(SceneFile, SaveThenLoad_RecreatesEntitiesComponentsAndHierarchy) {
    World original{ecs_test::types()};
    buildScene(original);
    const engine::SceneSaveResult saved = engine::saveScene(original, levelOne);
    ASSERT_FALSE(saved.problem.has_value()) << *saved.problem;

    World loaded{ecs_test::types()};
    const engine::SceneLoadResult result = engine::loadScene(loaded, saved.text, levelTwo);

    ASSERT_FALSE(result.problem.has_value()) << *result.problem;
    EXPECT_TRUE(result.warnings.empty());
    EXPECT_EQ(result.entities.size(), 4u);
    const Entity door = *loaded.find(editorId(10));
    const Entity key = *loaded.find(editorId(20));
    EXPECT_EQ(loaded.get<engine::NameComponent>(door).name.view(), "Door");
    EXPECT_EQ(childrenOf(loaded, editorId(10)),
              (std::vector<EntityId>{editorId(12), editorId(11)}));
    const PositionComponent& position = loaded.get<PositionComponent>(door);
    EXPECT_EQ(position.xMeters, 1.5f);
    EXPECT_EQ(position.yMeters, -2.0f);
    EXPECT_EQ(position.rotationRadians, 0.25f);
    EXPECT_EQ(position.scaleY, 2.0f);
    EXPECT_EQ(loaded.get<HealthComponent>(door).points, 40);
    EXPECT_FALSE(loaded.isComponentEnabled<HealthComponent>(door));
    const MoodComponent& mood = loaded.get<MoodComponent>(*loaded.find(editorId(11)));
    EXPECT_EQ(mood.mood, MoodKind::Angry);
    EXPECT_EQ(mood.label.view(), "grumpy");
    EXPECT_TRUE(loaded.has<ecs_test::MarkerTag>(key));
    EXPECT_FALSE(loaded.isEnabled(key));
    EXPECT_EQ(loaded.get<engine::EntityInfoComponent>(key).layer, 3);
    EXPECT_EQ(loaded.get<engine::EntityInfoComponent>(key).tag, engine::TagId{1});
    // srs.fr.2.83: loaded entities belong to the scene they were loaded as.
    EXPECT_EQ(loaded.get<engine::EntityInfoComponent>(door).sourceScene, levelTwo);
}

// Saving is deterministic, so saving a loaded scene gives the same text.
TEST(SceneFile, SaveLoadSave_GivesTheSameText) {
    World original{ecs_test::types()};
    buildScene(original);
    const std::string first = engine::saveScene(original, levelOne).text;
    World loaded{ecs_test::types()};
    ASSERT_FALSE(engine::loadScene(loaded, first, levelOne).problem.has_value());

    EXPECT_EQ(engine::saveScene(loaded, levelOne).text, first);
}

// The documented text format: format name, version, entities with readable values.
TEST(SceneFile, Text_IsTheDocumentedJson) {
    World world{ecs_test::types()};
    buildScene(world);

    const nlohmann::json document = nlohmann::json::parse(engine::saveScene(world, levelOne).text);

    EXPECT_EQ(document["format"], "aegis-scene");
    EXPECT_EQ(document["version"], 1);
    ASSERT_EQ(document["entities"].size(), 4u);
    const nlohmann::json& door = document["entities"][0];
    EXPECT_EQ(door["id"], 10);
    EXPECT_EQ(door["name"], "Door");
    EXPECT_EQ(door["parent"], 0);
    EXPECT_EQ(door["components"][0]["type"], "Position");
    EXPECT_EQ(door["components"][0]["fields"]["x"], 1.5);
    EXPECT_EQ(door["components"][1]["type"], "Health");
    EXPECT_EQ(door["components"][1]["enabled"], false); // a disabled component
    // Parents come before their children, children in sibling order.
    EXPECT_EQ(document["entities"][1]["id"], 12);
    EXPECT_EQ(document["entities"][1]["parent"], 10);
    const nlohmann::json& lock = document["entities"][2];
    EXPECT_EQ(lock["components"][0]["fields"]["mood"], "Angry"); // enums by name
}

// srs.fr.2.83: saving a scene writes only the entities of that scene.
TEST(SceneFile, Save_WritesOnlyTheEntitiesOfThatScene) {
    World world{ecs_test::types()};
    make(world, 1, "Here", levelOne);
    make(world, 2, "Elsewhere", levelTwo);

    const nlohmann::json document = nlohmann::json::parse(engine::saveScene(world, levelOne).text);

    ASSERT_EQ(document["entities"].size(), 1u);
    EXPECT_EQ(document["entities"][0]["name"], "Here");
}

// srs.fr.2.43 (US-2.8): an entity reference saved in a scene points at the same entity after
// the scene is loaded, because entities keep their IDs.
TEST(SceneFile, EntityReference_PointsAtTheSameEntityAfterSaveAndLoad) {
    World original{ecs_test::types()};
    make(original, 30, "Leader");
    const Entity follower = make(original, 31, "Follower");
    original.add(follower, ecs_test::FollowComponent{editorId(30), 3.0f});
    const std::string text = engine::saveScene(original, levelOne).text;

    World loaded{ecs_test::types()};
    ASSERT_FALSE(engine::loadScene(loaded, text, levelOne).problem.has_value());

    const EntityId target =
        loaded.get<ecs_test::FollowComponent>(*loaded.find(editorId(31))).target;
    EXPECT_EQ(target, editorId(30));
    EXPECT_EQ(loaded.get<engine::NameComponent>(*loaded.find(target)).name.view(), "Leader");
}

// srs.fr.2.104: a runtime-range ID cannot be kept in a scene file.
TEST(SceneFile, SaveWithARuntimeEntity_IsRefused) {
    World world{ecs_test::types()};
    make(world, 1, "Placed");
    const Entity spawned = world.createEntity();
    world.get<engine::EntityInfoComponent>(spawned).sourceScene = levelOne;

    const engine::SceneSaveResult saved = engine::saveScene(world, levelOne);

    ASSERT_TRUE(saved.problem.has_value());
    EXPECT_NE(saved.problem->find("runtime"), std::string::npos);
    EXPECT_TRUE(saved.text.empty());
}

// srs.fr.2.21: an unregistered component type is kept as a placeholder, logged with the entity
// and the type, and written back unchanged.
TEST(SceneFile, UnregisteredComponentType_IsKeptAndWrittenBackUnchanged) {
    const std::string text = R"({"format": "aegis-scene", "version": 1, "entities": [
        {"id": 5, "name": "Crate", "components": [
            {"type": "Health", "enabled": true, "fields": {"points": 7}},
            {"type": "Wobble", "fields": {"speed": 2.5, "axis": "x"}}]}]})";
    World world{ecs_test::types()};
    ecs_test::RecordingLogSink log;
    world.setLogSink(&log);

    const engine::SceneLoadResult result = engine::loadScene(world, text, levelOne);

    ASSERT_FALSE(result.problem.has_value());
    const Entity crate = *world.find(editorId(5));
    EXPECT_EQ(world.get<HealthComponent>(crate).points, 7);
    ASSERT_EQ(world.missingComponents(crate).size(), 1u);
    EXPECT_EQ(world.missingComponents(crate)[0].typeName, "Wobble");
    ASSERT_EQ(log.entries.size(), 1u);
    EXPECT_EQ(log.entries[0].entity, editorId(5));
    EXPECT_NE(log.entries[0].message.find("Wobble"), std::string::npos);

    const nlohmann::json resaved = nlohmann::json::parse(engine::saveScene(world, levelOne).text);
    EXPECT_EQ(
        resaved["entities"][0]["components"][1],
        nlohmann::json::parse(R"({"type": "Wobble", "fields": {"speed": 2.5, "axis": "x"}})"));
}

// Until US-2.12 remaps colliding IDs (srs.fr.2.64), a scene whose IDs are in use is refused,
// and nothing is loaded.
TEST(SceneFile, LoadOverAnIdInUse_IsRefusedAndChangesNothing) {
    World source{ecs_test::types()};
    make(source, 1, "One");
    make(source, 2, "Two");
    const std::string text = engine::saveScene(source, levelOne).text;
    World world{ecs_test::types()};
    world.createEntity(editorId(2));

    const engine::SceneLoadResult result = engine::loadScene(world, text, levelOne);

    ASSERT_TRUE(result.problem.has_value());
    EXPECT_TRUE(result.entities.empty());
    EXPECT_EQ(world.entityCount(), 1u);
}

TEST(SceneFile, InvalidFiles_AreRefusedAndChangeNothing) {
    World world{ecs_test::types()};
    const std::vector<std::string> invalid = {
        "not json at all",
        R"({"format": "something-else", "version": 1, "entities": []})",
        R"({"format": "aegis-scene", "version": 2, "entities": []})",
        R"({"format": "aegis-scene", "version": 1, "entities": [{"name": "No id"}]})",
        R"({"format": "aegis-scene", "version": 1, "entities": [{"id": 4294967296}]})",
        R"({"format": "aegis-scene", "version": 1, "entities": [{"id": 3}, {"id": 3}]})",
        R"({"format": "aegis-scene", "version": 1, "entities": [
            {"id": 1, "parent": 2}, {"id": 2, "parent": 1}]})",
    };

    for (const std::string& text : invalid) {
        const engine::SceneLoadResult result = engine::loadScene(world, text, levelOne);
        EXPECT_TRUE(result.problem.has_value()) << text;
        EXPECT_EQ(world.entityCount(), 0u) << text;
    }
}

// A value that does not fit its field keeps the default and is logged; the rest loads.
TEST(SceneFile, FieldValueOfTheWrongKind_KeepsTheDefaultWithAWarning) {
    const std::string text = R"({"format": "aegis-scene", "version": 1, "entities": [
        {"id": 8, "components": [
            {"type": "Position", "fields": {"x": "far", "y": 3}},
            {"type": "Mood", "fields": {"mood": "Sleepy", "label": "ok", "extra": 1}}]}]})";
    World world{ecs_test::types()};

    const engine::SceneLoadResult result = engine::loadScene(world, text, levelOne);

    ASSERT_FALSE(result.problem.has_value());
    const Entity e = *world.find(editorId(8));
    EXPECT_EQ(world.get<PositionComponent>(e).xMeters, 0.0f);
    EXPECT_EQ(world.get<PositionComponent>(e).yMeters, 3.0f);
    EXPECT_EQ(world.get<MoodComponent>(e).mood, MoodKind::Calm);
    EXPECT_EQ(world.get<MoodComponent>(e).label.view(), "ok");
    EXPECT_EQ(result.warnings.size(), 3u); // x, mood, extra
}

TEST(SceneFile, SaveFileAndLoadFile_RoundTripThroughTheDisk) {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "aegis-scene-file-test.scene";
    std::filesystem::remove(path);
    World original{ecs_test::types()};
    buildScene(original);

    const engine::SceneSaveResult saved = engine::saveSceneFile(original, levelOne, path);
    ASSERT_FALSE(saved.problem.has_value()) << *saved.problem;
    EXPECT_FALSE(std::filesystem::exists(path.string() + ".tmp"));
    World loaded{ecs_test::types()};
    const engine::SceneLoadResult result = engine::loadSceneFile(loaded, path, levelOne);

    ASSERT_FALSE(result.problem.has_value()) << *result.problem;
    EXPECT_EQ(result.entities.size(), 4u);
    EXPECT_TRUE(
        engine::loadSceneFile(loaded, path.string() + ".missing", levelOne).problem.has_value());
    std::filesystem::remove(path);
}
