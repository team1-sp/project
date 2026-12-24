// Saving a scene to a .scene file and loading it back (US-2.4; srs.fr.2.19 to 2.21, 2.83, 2.104;
// docs/design/scene-file-format.md), with stable IDs across loads (US-2.12; srs.fr.2.63 to 2.65).
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "../ecs/ecs_test_helpers.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/scene/editor_ids.hpp"
#include "engine/scene/scene_file.hpp"
#include <nlohmann/json.hpp>

namespace {

using ecs_test::editorId;
using ecs_test::FollowComponent;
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
    // srs.fr.2.84: loaded entities belong to the scene they were loaded as.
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
    EXPECT_EQ(document["highestId"], 20);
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

// srs.fr.2.84: saving a scene writes only the entities of that scene.
TEST(SceneFile, Save_WritesOnlyTheEntitiesOfThatScene) {
    World world{ecs_test::types()};
    make(world, 1, "Here", levelOne);
    make(world, 2, "Elsewhere", levelTwo);

    const nlohmann::json document = nlohmann::json::parse(engine::saveScene(world, levelOne).text);

    ASSERT_EQ(document["entities"].size(), 1u);
    EXPECT_EQ(document["entities"][0]["name"], "Here");
}

// srs.fr.2.44 (US-2.8): an entity reference saved in a scene points at the same entity after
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

// srs.fr.2.105: a runtime-range ID cannot be kept in a scene file.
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

// srs.fr.2.22: an unregistered component type is kept as a placeholder, logged with the entity
// and the type, and written back unchanged.
TEST(SceneFile, UnregisteredComponentType_IsKeptAndWrittenBackUnchanged) {
    const std::string text =
        R"({"format": "aegis-scene", "version": 1, "highestId": 0, "entities": [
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

// srs.fr.2.65 at runtime: an entity whose ID a loaded entity already uses is a different entity.
// It gets the next runtime ID, every reference of its scene follows, and a warning names the
// scene and both IDs.
TEST(SceneFile, LoadOverAnIdInUse_GivesTheIncomingEntityANewRuntimeId) {
    World source{ecs_test::types()};
    const Entity leader = make(source, 1, "Leader");
    const Entity child = make(source, 2, "Child");
    source.setParent(child, leader);
    source.add(child, FollowComponent{editorId(1), 1.0f});
    const std::string text = engine::saveScene(source, levelOne).text;
    World world{ecs_test::types()};
    const Entity resident = make(world, 1, "Resident", levelTwo);
    ecs_test::RecordingLogSink log;
    world.setLogSink(&log);
    engine::SceneLoadOptions options;
    options.sceneName = "LevelOne";

    const engine::SceneLoadResult result = engine::loadScene(world, text, levelOne, options);

    ASSERT_FALSE(result.problem.has_value()) << *result.problem;
    const EntityId moved = ecs_test::runtimeId(0);
    EXPECT_EQ(result.changedIds,
              (std::vector<engine::EntityIdChange>{engine::EntityIdChange{editorId(1), moved}}));
    EXPECT_EQ(world.get<engine::NameComponent>(resident).name.view(), "Resident");
    EXPECT_EQ(world.get<engine::NameComponent>(*world.find(moved)).name.view(), "Leader");
    const Entity loadedChild = *world.find(editorId(2));
    EXPECT_EQ(world.get<HierarchyComponent>(loadedChild).parent, moved);
    EXPECT_EQ(world.get<FollowComponent>(loadedChild).target, moved);
    ASSERT_EQ(log.entries.size(), 1u);
    EXPECT_EQ(log.entries[0].message, "scene LevelOne: entity 1 got the new ID 4294967296, "
                                      "because a loaded entity already uses its ID");
    EXPECT_EQ(log.entries[0].entity, moved);
    EXPECT_EQ(result.highestId, editorId(2));
}

// srs.fr.2.65 in Edit mode: the new ID comes from the Editor's watermark, raised first to the
// highest ID the file has used, and the scene's highest ID follows it.
TEST(SceneFile, LoadOverAnIdInUseInEditMode_TakesTheNextEditorId) {
    World source{ecs_test::types()};
    make(source, 5, "Crate");
    const std::string text = engine::saveScene(source, levelOne, editorId(9)).text;
    World world{ecs_test::types()};
    make(world, 5, "Other", levelTwo);
    engine::EditorIdAllocator ids{editorId(3)};
    engine::SceneLoadOptions options;
    options.editorIds = &ids;

    const engine::SceneLoadResult result = engine::loadScene(world, text, levelOne, options);

    ASSERT_FALSE(result.problem.has_value()) << *result.problem;
    EXPECT_EQ(result.changedIds, (std::vector<engine::EntityIdChange>{
                                     engine::EntityIdChange{editorId(5), editorId(10)}}));
    EXPECT_EQ(world.get<engine::NameComponent>(*world.find(editorId(10))).name.view(), "Crate");
    EXPECT_EQ(ids.watermark(), editorId(10));
    EXPECT_EQ(result.highestId, editorId(10));
}

// srs.fr.2.63, 2.64: when the new Editor ID cannot be issued, the load is refused and nothing is
// created.
TEST(SceneFile, NewIdThatCannotBeIssued_RefusesTheLoad) {
    World source{ecs_test::types()};
    make(source, 5, "Crate");
    make(source, 6, "Barrel");
    const std::string text = engine::saveScene(source, levelOne).text;
    World world{ecs_test::types()};
    make(world, 6, "Other", levelTwo);
    engine::EditorIdAllocator ids{editorId(3), [](EntityId) { return false; }};
    engine::SceneLoadOptions options;
    options.editorIds = &ids;

    const engine::SceneLoadResult result = engine::loadScene(world, text, levelOne, options);

    ASSERT_TRUE(result.problem.has_value());
    EXPECT_NE(result.problem->find("entity 6 needs a new ID"), std::string::npos);
    EXPECT_EQ(world.entityCount(), 1u);
}

// srs.fr.2.63: the file records the highest ID the scene has used, also one its entities no
// longer have, and the Editor can read it without loading the scene.
TEST(SceneFile, HighestId_IsRecordedAndReadBack) {
    World world{ecs_test::types()};
    make(world, 3, "A");
    make(world, 8, "B");

    EXPECT_EQ(nlohmann::json::parse(engine::saveScene(world, levelOne).text)["highestId"], 8);
    const std::string text = engine::saveScene(world, levelOne, editorId(20)).text;
    EXPECT_EQ(nlohmann::json::parse(text)["highestId"], 20);
    EXPECT_EQ(engine::sceneHighestId(text), editorId(20));
    World loaded{ecs_test::types()};
    EXPECT_EQ(engine::loadScene(loaded, text, levelOne).highestId, editorId(20));
    EXPECT_FALSE(engine::sceneHighestId("not a scene").has_value());
    EXPECT_EQ(engine::sceneHighestId(
                  R"({"format": "aegis-scene", "version": 1, "highestId": 0, "entities": [
        {"id": 12}]})"),
              editorId(12));
    EXPECT_FALSE(engine::sceneHighestId(R"({"format": "aegis-scene", "version": 1, "entities": [
        {"id": 12}]})")
                     .has_value());
}

// srs.fr.2.66: a scene file refers only to entities of its scene. A reference to another
// scene's entity or to a runtime entity is saved as empty, with a warning; the World keeps it.
TEST(SceneFile, ReferenceOutsideTheScene_IsSavedAsEmpty) {
    World world{ecs_test::types()};
    make(world, 1, "Here");
    make(world, 2, "Elsewhere", levelTwo);
    const Entity toOther = make(world, 3, "ToOther");
    world.add(toOther, FollowComponent{editorId(2), 1.0f});
    const Entity spawned = world.createEntity();
    const Entity toRuntime = make(world, 4, "ToRuntime");
    world.add(toRuntime, FollowComponent{world.idOf(spawned), 1.0f});
    const Entity toHere = make(world, 5, "ToHere");
    world.add(toHere, FollowComponent{editorId(1), 1.0f});

    const engine::SceneSaveResult saved = engine::saveScene(world, levelOne);

    ASSERT_FALSE(saved.problem.has_value()) << *saved.problem;
    const nlohmann::json document = nlohmann::json::parse(saved.text);
    const auto targetOf = [&document](std::size_t entity) {
        return document["entities"][entity]["components"][0]["fields"]["target"];
    };
    EXPECT_EQ(targetOf(1), 0);
    EXPECT_EQ(targetOf(2), 0);
    EXPECT_EQ(targetOf(3), 1);
    EXPECT_EQ(saved.warnings.size(), 2u);
    EXPECT_EQ(world.get<FollowComponent>(toOther).target, editorId(2));
}

// srs.fr.2.66, 36.75: a reference to an entity that is not in the file is emptied when it loads,
// also when a loaded entity has that ID, and reported so the Editor can show it as Missing.
TEST(SceneFile, ReferenceToAnEntityNotInTheFile_IsEmptiedOnLoad) {
    const std::string text =
        R"({"format": "aegis-scene", "version": 1, "highestId": 0, "entities": [
        {"id": 4, "components": [{"type": "Follow", "fields": {"target": 99, "distance": 2.0}}]}]})";
    World world{ecs_test::types()};
    make(world, 99, "Elsewhere", levelTwo);

    const engine::SceneLoadResult result = engine::loadScene(world, text, levelOne);

    ASSERT_FALSE(result.problem.has_value());
    EXPECT_EQ(world.get<FollowComponent>(*world.find(editorId(4))).target, engine::noEntity);
    ASSERT_EQ(result.emptiedReferences.size(), 1u);
    EXPECT_EQ(result.emptiedReferences[0].entity, editorId(4));
    EXPECT_EQ(result.emptiedReferences[0].field, "Follow.target");
    EXPECT_EQ(result.emptiedReferences[0].was, editorId(99));
    EXPECT_EQ(result.warnings.size(), 1u);
}

TEST(SceneFile, InvalidFiles_AreRefusedAndChangeNothing) {
    World world{ecs_test::types()};
    const std::vector<std::string> invalid = {
        "not json at all",
        R"({"format": "something-else", "version": 1, "entities": []})",
        R"({"format": "aegis-scene", "version": 2, "entities": []})",
        R"({"format": "aegis-scene", "version": 1, "highestId": 0, "entities": [{"name": "No id"}]})",
        R"({"format": "aegis-scene", "version": 1, "highestId": 0, "entities": [{"id": 4294967296}]})",
        R"({"format": "aegis-scene", "version": 1, "highestId": 0, "entities": [{"id": 3}, {"id": 3}]})",
        R"({"format": "aegis-scene", "version": 1, "highestId": 0, "entities": [
            {"id": 1, "parent": 2}, {"id": 2, "parent": 1}]})",
        R"({"format": "aegis-scene", "version": 1, "entities": [{"id": 3}]})",
        R"({"format": "aegis-scene", "version": 1, "highestId": -1, "entities": [{"id": 3}]})",
        R"({"format": "aegis-scene", "version": 1, "highestId": 4294967296, "entities": []})",
    };

    for (const std::string& text : invalid) {
        const engine::SceneLoadResult result = engine::loadScene(world, text, levelOne);
        EXPECT_TRUE(result.problem.has_value()) << text;
        EXPECT_EQ(world.entityCount(), 0u) << text;
    }
}

// A value that does not fit its field keeps the default and is logged; the rest loads.
TEST(SceneFile, FieldValueOfTheWrongKind_KeepsTheDefaultWithAWarning) {
    const std::string text =
        R"({"format": "aegis-scene", "version": 1, "highestId": 0, "entities": [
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

// DEC-89.1: the roots are saved in root order, and loading the file keeps that order.
TEST(SceneFile, RootOrder_IsSavedAndLoaded) {
    World original{ecs_test::types()};
    const Entity b = make(original, 20, "B");
    make(original, 10, "A");
    const Entity c = make(original, 30, "C");
    original.setParent(c, engine::nullEntity, b); // C, B, A
    const engine::SceneSaveResult saved = engine::saveScene(original, levelOne);
    ASSERT_FALSE(saved.problem.has_value()) << *saved.problem;

    World loaded{ecs_test::types()};
    ASSERT_FALSE(engine::loadScene(loaded, saved.text, levelOne).problem.has_value());

    std::vector<EntityId> roots;
    for (const Entity root : loaded.roots()) {
        roots.push_back(loaded.idOf(root));
    }
    EXPECT_EQ(roots, (std::vector<EntityId>{editorId(30), editorId(20), editorId(10)}));
    EXPECT_EQ(engine::saveScene(loaded, levelOne).text, saved.text);
}

// srs.fr.22.16, DEC-99.1: a scene file keeps each entity's component order.
TEST(SceneFile, ComponentOrder_IsWrittenAndLoadedBack) {
    World original{ecs_test::types()};
    const Entity door = make(original, 10, "Door");
    original.add(door, PositionComponent{});
    original.add(door, HealthComponent{40});
    const std::vector<engine::TypeId> order{engine::typeIdOf<HealthComponent>(),
                                            engine::typeIdOf<PositionComponent>()};
    original.setComponentOrder(door, order);
    const std::string text = engine::saveScene(original, levelOne).text;
    const nlohmann::json file = nlohmann::json::parse(text);
    EXPECT_EQ(file["entities"][0]["components"][0]["type"], "Health");

    World loaded{ecs_test::types()};
    ASSERT_FALSE(engine::loadScene(loaded, text, levelOne).problem.has_value());
    EXPECT_EQ(loaded.componentOrder(*loaded.find(editorId(10))), order);
    EXPECT_EQ(engine::saveScene(loaded, levelOne).text, text);
}

namespace {

// A scene file with one entity, which holds `component`.
std::string sceneWith(const std::string& component) {
    return R"({"format": "aegis-scene", "version": 1, "highestId": 0, "entities": [
        {"id": 8, "components": [)" +
           component + "]}]}";
}

std::string sceneWithMapBounds(const std::string& bounds) {
    return R"({"format": "aegis-scene", "version": 1, "highestId": 0, "mapBounds": )" + bounds +
           R"(, "entities": []})";
}

const engine::TypeRegistry& gameplayTypes() {
    static const engine::TypeRegistry registry = [] {
        engine::TypeRegistry r;
        engine::registerGameplayComponents(r);
        r.finalize();
        return r;
    }();
    return registry;
}

} // namespace

// srs.fr.22.42: a list of assets is an array of asset IDs.
TEST(SceneFile, Inventory_IsSavedAndLoadedWithItsItems) {
    World world{gameplayTypes()};
    engine::InventoryComponent inventory;
    ASSERT_TRUE(inventory.items.add(AssetId{0x2a}));
    ASSERT_TRUE(inventory.items.add(AssetId{7}));
    world.add(make(world, 1, "Player"), inventory);

    const std::string text = engine::saveScene(world, levelOne).text;
    World loaded{gameplayTypes()};
    const engine::SceneLoadResult result = engine::loadScene(loaded, text, levelOne);

    EXPECT_EQ(nlohmann::json::parse(text)["entities"][0]["components"][0]["fields"]["items"],
              nlohmann::json({"0x000000000000002a", "0x0000000000000007"}));
    EXPECT_TRUE(result.warnings.empty());
    EXPECT_EQ(loaded.get<engine::InventoryComponent>(*loaded.find(editorId(1))).items,
              inventory.items);
}

TEST(SceneFile, InventoryItemsThatDoNotFit_KeepTheDefaultWithAWarning) {
    for (const char* items : {R"("0x01")", R"(["0x01", 2])",
                              R"(["0x1","0x2","0x3","0x4","0x5","0x6","0x7","0x8","0x9"])"}) {
        World world{gameplayTypes()};
        const engine::SceneLoadResult result = engine::loadScene(
            world,
            sceneWith(R"({"type": "Inventory", "fields": {"items": )" + std::string(items) + "}}"),
            levelOne);

        ASSERT_FALSE(result.problem) << items;
        EXPECT_EQ(result.warnings.size(), 1U) << items;
        EXPECT_TRUE(world.get<engine::InventoryComponent>(*world.find(editorId(8))).items.empty());
    }
}

// srs.fr.2.87: the optional Map Bounds are part of the scene file.
TEST(SceneFile, MapBounds_AreSavedAndLoaded_AndLeftOutWithoutThem) {
    World world{ecs_test::types()};
    const engine::MapBounds bounds{{-4.0F, -2.5F}, {10.0F, 6.0F}};

    const std::string text = engine::saveScene(world, levelOne, engine::noEntity, bounds).text;
    const engine::SceneLoadResult result = engine::loadScene(world, text, levelOne);

    EXPECT_EQ(nlohmann::json::parse(text)["mapBounds"],
              nlohmann::json::parse(R"({"min": [-4.0, -2.5], "max": [10.0, 6.0]})"));
    EXPECT_EQ(result.mapBounds, bounds);
    const std::string without = engine::saveScene(world, levelOne).text;
    EXPECT_FALSE(nlohmann::json::parse(without).contains("mapBounds"));
    EXPECT_EQ(engine::loadScene(world, without, levelOne).mapBounds, std::nullopt);
}

// srs.fr.22.56: the minimum is below the maximum on both axes.
TEST(SceneFile, InvalidMapBounds_AreIgnoredWithAWarning) {
    for (const char* bounds :
         {"[0, 0, 1, 1]", R"({"min": [0, 0]})", R"({"min": [0, "a"], "max": [1, 1]})",
          R"({"min": [0, 0], "max": [1, 0]})", R"({"min": [2, 0], "max": [1, 1]})",
          R"({"min": [0, 0], "max": [1e39, 1]})"}) {
        World world{ecs_test::types()};
        const engine::SceneLoadResult result =
            engine::loadScene(world, sceneWithMapBounds(bounds), levelOne);

        ASSERT_FALSE(result.problem) << bounds;
        EXPECT_FALSE(result.mapBounds) << bounds;
        EXPECT_EQ(result.warnings.size(), 1U) << bounds;
    }
}
