// Copy, paste and duplicate of entities (US-2.12; srs.fr.2.62, 2.63, 2.66).
#include <cstdint>
#include <map>
#include <vector>

#include <gtest/gtest.h>

#include "../ecs/ecs_test_helpers.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/world.hpp"
#include "engine/scene/editor_ids.hpp"
#include "engine/scene/entity_copy.hpp"

namespace {

using ecs_test::editorId;
using ecs_test::FollowComponent;
using ecs_test::HealthComponent;
using ecs_test::MoodComponent;
using ecs_test::MoodKind;
using engine::AssetId;
using engine::CopyOptions;
using engine::CopyResult;
using engine::Entity;
using engine::EntityId;
using engine::HierarchyComponent;
using engine::World;

const AssetId levelOne = engine::assetIdFromName("Scenes/LevelOne.scene");
const AssetId levelTwo = engine::assetIdFromName("Scenes/LevelTwo.scene");

Entity make(World& world, std::uint64_t id, const char* name, AssetId scene = levelOne) {
    const Entity e = world.createEntity(editorId(id));
    EXPECT_TRUE(world.get<engine::NameComponent>(e).name.assign(name));
    world.get<engine::EntityInfoComponent>(e).sourceScene = scene;
    return e;
}

std::vector<EntityId> childrenOf(const World& world, Entity parent) {
    std::vector<EntityId> children;
    for (EntityId child = world.get<HierarchyComponent>(parent).firstChild;
         child != engine::noEntity;
         child = world.get<HierarchyComponent>(*world.find(child)).nextSibling) {
        children.push_back(child);
    }
    return children;
}

// original ID -> copy ID
std::map<EntityId, EntityId> copiesOf(const CopyResult& result) {
    std::map<EntityId, EntityId> copies;
    for (const engine::EntityIdChange& change : result.ids) {
        copies[change.from] = change.to;
    }
    return copies;
}

} // namespace

// srs.fr.2.62, 2.66: Duplicate copies an entity with its descendants, components, field values
// and flags; each copy gets a new Editor ID, and the copy joins its original's parent.
TEST(EntityCopy, Duplicate_CopiesTheSubtreeWithNewIds) {
    World world{ecs_test::types()};
    const Entity room = make(world, 1, "Room");
    const Entity door = make(world, 10, "Door");
    const Entity hinge = make(world, 11, "Hinge");
    const Entity lock = make(world, 12, "Lock");
    world.setParent(door, room);
    world.setParent(hinge, door);
    world.setParent(lock, door);
    world.add(door, HealthComponent{40});
    world.setComponentEnabled<HealthComponent>(door, false);
    world.get<engine::EntityInfoComponent>(door).layer = 3;
    world.add(hinge, MoodComponent{MoodKind::Angry, {}});
    world.setEnabled(lock, false);
    engine::EditorIdAllocator ids{editorId(30)};
    CopyOptions options;
    options.editorIds = &ids;

    const CopyResult result = engine::copyEntities(world, std::vector<Entity>{door}, options);

    ASSERT_FALSE(result.problem.has_value()) << *result.problem;
    ASSERT_EQ(result.roots.size(), 1u);
    const Entity copy = result.roots[0];
    EXPECT_EQ(world.idOf(copy), editorId(31));
    EXPECT_EQ(result.ids, (std::vector<engine::EntityIdChange>{{editorId(10), editorId(31)},
                                                               {editorId(11), editorId(32)},
                                                               {editorId(12), editorId(33)}}));
    EXPECT_EQ(world.get<engine::NameComponent>(copy).name.view(), "Door");
    EXPECT_EQ(world.get<HealthComponent>(copy).points, 40);
    EXPECT_FALSE(world.isComponentEnabled<HealthComponent>(copy));
    EXPECT_EQ(world.get<engine::EntityInfoComponent>(copy).layer, 3);
    EXPECT_EQ(world.get<engine::EntityInfoComponent>(copy).sourceScene, levelOne);
    EXPECT_EQ(childrenOf(world, room), (std::vector<EntityId>{editorId(10), editorId(31)}));
    EXPECT_EQ(childrenOf(world, copy), (std::vector<EntityId>{editorId(32), editorId(33)}));
    EXPECT_EQ(world.get<MoodComponent>(*world.find(editorId(32))).mood, MoodKind::Angry);
    EXPECT_FALSE(world.isEnabled(*world.find(editorId(33))));
    EXPECT_EQ(childrenOf(world, door), (std::vector<EntityId>{editorId(11), editorId(12)}));
}

// srs.fr.2.66: a reference between copied entities points to the copy; one to an entity outside
// the copied set is kept when that entity is in the copy's scene and emptied otherwise. At
// runtime the copies get runtime IDs (srs.fr.2.63).
TEST(EntityCopy, References_PointAtCopiesOrAreKeptOrEmptied) {
    World world{ecs_test::types()};
    const Entity leader = make(world, 1, "Leader");
    const Entity follower = make(world, 2, "Follower");
    world.add(follower, FollowComponent{editorId(1), 1.0f});
    make(world, 3, "Outsider");
    const Entity watcher = make(world, 4, "Watcher");
    world.add(watcher, FollowComponent{editorId(3), 1.0f});
    make(world, 5, "Stranger", levelTwo);
    const Entity spy = make(world, 6, "Spy");
    world.add(spy, FollowComponent{editorId(5), 1.0f});

    const CopyResult result =
        engine::copyEntities(world, std::vector<Entity>{leader, follower, watcher, spy});

    ASSERT_FALSE(result.problem.has_value());
    const std::map<EntityId, EntityId> copies = copiesOf(result);
    EXPECT_EQ(copies.at(editorId(1)), ecs_test::runtimeId(0));
    const auto targetOfCopy = [&](std::uint64_t original) {
        return world.get<FollowComponent>(*world.find(copies.at(editorId(original)))).target;
    };
    EXPECT_EQ(targetOfCopy(2), copies.at(editorId(1)));
    EXPECT_EQ(targetOfCopy(4), editorId(3));
    EXPECT_EQ(targetOfCopy(6), engine::noEntity);
    EXPECT_EQ(world.get<FollowComponent>(follower).target, editorId(1)); // the original stays
}

// srs.fr.2.66: pasted into another scene, a copy keeps no reference to the old scene and no
// parent there.
TEST(EntityCopy, PasteIntoAnotherScene_LeavesNoLinkToTheOldScene) {
    World world{ecs_test::types()};
    const Entity parent = make(world, 1, "Parent");
    const Entity target = make(world, 2, "Target");
    const Entity item = make(world, 3, "Item");
    world.setParent(item, parent);
    world.add(item, FollowComponent{world.idOf(target), 1.0f});
    CopyOptions options;
    options.scene = levelTwo;

    const CopyResult result = engine::copyEntities(world, std::vector<Entity>{item}, options);

    ASSERT_FALSE(result.problem.has_value());
    const Entity copy = result.roots[0];
    EXPECT_EQ(world.get<engine::EntityInfoComponent>(copy).sourceScene, levelTwo);
    EXPECT_EQ(world.get<HierarchyComponent>(copy).parent, engine::noEntity);
    EXPECT_EQ(world.get<FollowComponent>(copy).target, engine::noEntity);
}

// An entity given together with its ancestor is copied once, with the ancestor.
TEST(EntityCopy, EntityGivenWithItsAncestor_IsCopiedOnce) {
    World world{ecs_test::types()};
    const Entity parent = make(world, 1, "Parent");
    const Entity child = make(world, 2, "Child");
    world.setParent(child, parent);

    const CopyResult result = engine::copyEntities(world, std::vector<Entity>{child, parent});

    ASSERT_EQ(result.roots.size(), 1u);
    EXPECT_EQ(world.get<engine::NameComponent>(result.roots[0]).name.view(), "Parent");
    EXPECT_EQ(result.ids.size(), 2u);
    EXPECT_EQ(world.entityCount(), 4u);
}

// srs.fr.2.62: when an Editor ID cannot be issued, nothing is copied.
TEST(EntityCopy, IdThatCannotBeIssued_CreatesNothing) {
    World world{ecs_test::types()};
    const Entity crate = make(world, 1, "Crate");
    engine::EditorIdAllocator ids{editorId(5), [](EntityId) { return false; }};
    CopyOptions options;
    options.editorIds = &ids;

    const CopyResult result = engine::copyEntities(world, std::vector<Entity>{crate}, options);

    EXPECT_TRUE(result.problem.has_value());
    EXPECT_TRUE(result.roots.empty());
    EXPECT_EQ(world.entityCount(), 1u);
}
