// Which sprites a frame draws, where and in what order (US-4.1; srs.fr.4.1 to 4.5).
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/sprite_assets.hpp"
#include "engine/rendering/sprite_draw_list.hpp"

namespace {

using engine::AssetId;
using engine::assetIdFromName;
using engine::Entity;
using engine::EntityId;
using engine::PositionComponent;
using engine::SpriteComponent;
using engine::UnlockableComponent;
using engine::World;
using engine::rendering::buildSpriteDrawList;
using engine::rendering::SceneOrder;
using engine::rendering::SpriteDraw;
using engine::rendering::spriteToDraw;

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = [] {
        engine::TypeRegistry r;
        engine::registerCoreComponents(r);
        engine::registerRenderComponents(r);
        r.finalize();
        return r;
    }();
    return registry;
}

const AssetId hero = assetIdFromName("hero");
const AssetId sceneA = assetIdFromName("A.scene");
const AssetId sceneB = assetIdFromName("B.scene");
const AssetId sceneC = assetIdFromName("C.scene");

// An entity with an Editor ID, a Position and a Sprite.
Entity spriteEntity(World& world, std::uint64_t id, PositionComponent position = {},
                    SpriteComponent sprite = SpriteComponent{hero}) {
    const Entity e = world.createEntity(EntityId{id});
    world.add(e, position);
    world.add(e, sprite);
    return e;
}

std::vector<std::uint64_t> idsOf(const std::vector<SpriteDraw>& draws) {
    std::vector<std::uint64_t> ids;
    for (const SpriteDraw& d : draws) {
        ids.push_back(static_cast<std::uint64_t>(d.entity));
    }
    return ids;
}

SpriteComponent ordered(std::int32_t orderInLayer) {
    SpriteComponent s{hero};
    s.orderInLayer = orderInLayer;
    return s;
}

} // namespace

// srs.fr.4.1: enabled entity, Position and enabled Sprite; anything else is not drawn.
TEST(SpriteDrawList, BuildSpriteDrawList_DisabledOrMissingParts_SkipsThoseEntities) {
    World world{types()};
    spriteEntity(world, 1);
    world.setEnabled(spriteEntity(world, 2), false);
    world.setComponentEnabled<SpriteComponent>(spriteEntity(world, 3), false);
    world.add(world.createEntity(EntityId{4}), SpriteComponent{hero}); // no Position
    world.add(world.createEntity(EntityId{5}), PositionComponent{});   // no Sprite

    EXPECT_EQ(idsOf(buildSpriteDrawList(world, SceneOrder{})), std::vector<std::uint64_t>{1});
}

// DEC-48.1, DEC-58.1: an entity's enabled flag affects only that entity, so a disabled parent is
// not drawn but its enabled child is, still placed through the parent's transform.
TEST(SpriteDrawList, BuildSpriteDrawList_DisabledParent_StillDrawsItsEnabledChild) {
    World world{types()};
    const Entity parent = spriteEntity(world, 1, PositionComponent{3.0f, 0.0f, 0.0f, 1.0f, 1.0f});
    world.setEnabled(parent, false);
    world.setParent(spriteEntity(world, 2, PositionComponent{1.0f, 0.0f, 0.0f, 1.0f, 1.0f}),
                    parent);

    const std::vector<SpriteDraw> draws = buildSpriteDrawList(world, SceneOrder{});

    ASSERT_EQ(idsOf(draws), std::vector<std::uint64_t>{2});
    EXPECT_FLOAT_EQ(draws[0].transform.position.x, 4.0f);
}

// srs.fr.4.1, srs.fr.3.37: the world transform is composed through the parents, also through a
// parent without a Position, which passes its own parent's transform on.
TEST(SpriteDrawList, BuildSpriteDrawList_ChildOfTurnedScaledParent_GetsComposedWorldTransform) {
    World world{types()};
    const float quarter = std::numbers::pi_v<float> / 2.0f;
    const Entity parent = world.createEntity(EntityId{1});
    world.add(parent, PositionComponent{10.0f, 0.0f, quarter, 2.0f, 2.0f});
    const Entity group = world.createEntity(EntityId{2}); // no Position
    world.setParent(group, parent);
    const Entity child = spriteEntity(world, 3, PositionComponent{1.0f, 0.0f, 0.0f, 1.0f, 1.0f});
    world.setParent(child, group);

    const std::vector<SpriteDraw> draws = buildSpriteDrawList(world, SceneOrder{});

    ASSERT_EQ(draws.size(), 1u);
    EXPECT_NEAR(draws[0].transform.position.x, 10.0f, 1e-5f);
    EXPECT_NEAR(draws[0].transform.position.y, 2.0f, 1e-5f); // 1 m scaled by 2, turned 90°
    EXPECT_NEAR(draws[0].transform.rotationRadians, quarter, 1e-6f);
    EXPECT_FLOAT_EQ(draws[0].transform.scale.x, 2.0f);
}

// srs.fr.4.2: ascending order in layer first, whatever the Hierarchy order.
TEST(SpriteDrawList, BuildSpriteDrawList_DifferentOrderInLayer_SortsAscending) {
    World world{types()};
    spriteEntity(world, 1, {}, ordered(5));
    spriteEntity(world, 2, {}, ordered(-3));
    spriteEntity(world, 3, {}, ordered(0));

    EXPECT_EQ(idsOf(buildSpriteDrawList(world, SceneOrder{})),
              (std::vector<std::uint64_t>{2, 3, 1}));
}

// srs.fr.4.2: equal order in layer: the active scene, then persistent entities (with their
// descendants), then the other loaded scenes in load order; unlisted scenes come last.
TEST(SpriteDrawList,
     BuildSpriteDrawList_EqualOrderInLayer_SortsActiveThenPersistentThenLoadedScenes) {
    World world{types()};
    const auto inScene = [&](std::uint64_t id, AssetId scene) {
        const Entity e = spriteEntity(world, id);
        world.get<engine::EntityInfoComponent>(e).sourceScene = scene;
        return e;
    };
    inScene(1, sceneC);                              // loaded third
    inScene(2, assetIdFromName("unlisted.scene"));   // not loaded
    inScene(3, sceneB);                              // loaded second
    const Entity persistent = inScene(4, sceneC);    // persistent root from another scene
    world.setParent(inScene(6, sceneC), persistent); // its descendant
    inScene(5, sceneA);                              // the active scene

    const SceneOrder order{{sceneA, sceneB, sceneC}, {EntityId{4}}};

    EXPECT_EQ(idsOf(buildSpriteDrawList(world, order)),
              (std::vector<std::uint64_t>{5, 4, 6, 3, 1, 2}));
}

// srs.fr.4.2: equal order in layer and scene: Hierarchy order, which is the roots in root order
// (creation order here, DEC-89.1), each followed by its subtree depth first in sibling order.
TEST(SpriteDrawList, BuildSpriteDrawList_EqualOrderAndScene_SortsInHierarchyOrder) {
    World world{types()};
    const Entity root = spriteEntity(world, 10);
    const Entity first = spriteEntity(world, 30);
    const Entity second = spriteEntity(world, 20);
    world.setParent(first, root);
    world.setParent(second, root);
    world.setParent(spriteEntity(world, 40), first);
    spriteEntity(world, 5);

    EXPECT_EQ(idsOf(buildSpriteDrawList(world, SceneOrder{})),
              (std::vector<std::uint64_t>{10, 30, 40, 20, 5}));
}

// srs.fr.4.3: the tint and flips reach the draw.
TEST(SpriteDrawList, BuildSpriteDrawList_TintAndFlips_ArePassedOn) {
    World world{types()};
    SpriteComponent sprite{hero};
    sprite.tint = 0xFF000080u;
    sprite.flipX = true;
    spriteEntity(world, 1, {}, sprite);

    const std::vector<SpriteDraw> draws = buildSpriteDrawList(world, SceneOrder{});

    ASSERT_EQ(draws.size(), 1u);
    EXPECT_EQ(draws[0].tint, 0xFF000080u);
    EXPECT_TRUE(draws[0].flipX);
    EXPECT_FALSE(draws[0].flipY);
}

// srs.fr.4.4: Unlockable sprite, then the Sprite's state sprite, then the sprite asset.
TEST(SpriteDrawList, SpriteToDraw_UnlockableSpritesEmpty_FallsBackToStateSpriteThenAsset) {
    SpriteComponent sprite{hero};
    UnlockableComponent door;
    door.lockedSprite = assetIdFromName("door-locked");
    EXPECT_EQ(spriteToDraw(sprite, &door), assetIdFromName("door-locked"));

    door.isUnlocked = true; // unlocked sprite empty: the Unlocked state sprite
    sprite.unlockedStateSprite = assetIdFromName("state-unlocked");
    EXPECT_EQ(spriteToDraw(sprite, &door), assetIdFromName("state-unlocked"));

    sprite.unlockedStateSprite = engine::noAsset; // both empty: the sprite asset
    EXPECT_EQ(spriteToDraw(sprite, &door), hero);

    door.unlockedSprite = assetIdFromName("door-open");
    EXPECT_EQ(spriteToDraw(sprite, &door), assetIdFromName("door-open"));
}

// srs.fr.4.4: without an enabled Unlockable the state sprites are ignored.
TEST(SpriteDrawList, BuildSpriteDrawList_NoEnabledUnlockable_IgnoresStateSprites) {
    World world{types()};
    SpriteComponent sprite{hero};
    sprite.lockedStateSprite = assetIdFromName("state-locked");
    spriteEntity(world, 1, {}, sprite);
    const Entity disabled = spriteEntity(world, 2, {}, sprite);
    world.add(disabled, UnlockableComponent{});
    world.setComponentEnabled<UnlockableComponent>(disabled, false);
    world.add(spriteEntity(world, 3, {}, sprite), UnlockableComponent{});

    const std::vector<SpriteDraw> draws = buildSpriteDrawList(world, SceneOrder{});

    ASSERT_EQ(draws.size(), 3u);
    EXPECT_EQ(draws[0].sprite, hero);
    EXPECT_EQ(draws[1].sprite, hero);
    EXPECT_EQ(draws[2].sprite, assetIdFromName("state-locked"));
}

// srs.fr.4.5: building the draw list changes nothing in the World, pending writes included.
TEST(SpriteDrawList, BuildSpriteDrawList_AnyWorld_LeavesTheWorldUnchanged) {
    World world{types()};
    const Entity e = spriteEntity(world, 1, PositionComponent{1.0f, 2.0f, 0.5f, 1.0f, 1.0f});
    world.add(e, UnlockableComponent{});
    const PositionComponent before = world.get<PositionComponent>(e);
    const std::size_t entities = world.entityCount();

    const World& readOnly = world;
    (void)buildSpriteDrawList(readOnly, SceneOrder{});

    const PositionComponent& after = world.get<PositionComponent>(e);
    EXPECT_EQ(after.xMeters, before.xMeters);
    EXPECT_EQ(after.rotationRadians, before.rotationRadians);
    EXPECT_FALSE(world.hasPendingWrite<PositionComponent>(e));
    EXPECT_FALSE(world.get<UnlockableComponent>(e).isUnlocked);
    EXPECT_EQ(world.entityCount(), entities);
}

// DEC-58.1: sprite images are found by the asset ID of their name.
TEST(SpriteAssets, MapSpriteAssets_RegisteredName_FindsImageByAssetId) {
    engine::rendering::MapSpriteAssets assets;
    const AssetId id = assets.add("hero", "sprites/hero.png");

    EXPECT_EQ(id, hero);
    EXPECT_EQ(assets.imagePathOf(hero), std::optional<std::string>{"sprites/hero.png"});
    EXPECT_EQ(assets.imagePathOf(assetIdFromName("missing")), std::nullopt);
}
