// Picking sprites and box selection in the Scene view (US-19.2; srs.fr.19.7 to 19.9).
#include <numbers>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "editor/scene_picking.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"
#include "engine/rendering/sprite_draw_list.hpp"

namespace {

using editor::WorldRect;
using engine::EntityId;
using engine::Vec2;
using engine::World;
using engine::rendering::SceneOrder;

const engine::AssetId square = engine::assetIdFromName("square");   // 32 x 32 pixels: 1 m
const engine::AssetId wide = engine::assetIdFromName("wide");       // 64 x 32 pixels: 2 m x 1 m
const engine::AssetId unknown = engine::assetIdFromName("missing"); // the 1 m placeholder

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

std::optional<Vec2> imageSize(engine::AssetId id) {
    if (id == square) {
        return Vec2{32.0F, 32.0F};
    }
    if (id == wide) {
        return Vec2{64.0F, 32.0F};
    }
    return std::nullopt;
}

bool everyone(EntityId /*id*/) {
    return true;
}

class ScenePickingTest : public testing::Test {
protected:
    World world_{types()};
    SceneOrder order_;

    engine::Entity sprite(Vec2 at, engine::AssetId asset = square, std::int32_t orderInLayer = 0,
                          float rotation = 0.0F, Vec2 scale = {1.0F, 1.0F}) {
        const engine::Entity e = world_.createEntity();
        world_.add<engine::PositionComponent>(
            e, engine::PositionComponent{at.x, at.y, rotation, scale.x, scale.y});
        engine::SpriteComponent s;
        s.sprite = asset;
        s.orderInLayer = orderInLayer;
        world_.add<engine::SpriteComponent>(e, s);
        return e;
    }

    engine::Entity positionOnly(Vec2 at) {
        const engine::Entity e = world_.createEntity();
        world_.add<engine::PositionComponent>(e, engine::PositionComponent{at.x, at.y});
        return e;
    }

    EntityId id(engine::Entity e) const { return world_.idOf(e); }

    std::optional<EntityId> pick(Vec2 at, const editor::PickableFilter& pickable = everyone) {
        return editor::pickSprite(engine::rendering::buildSpriteDrawList(world_, order_), at,
                                  imageSize, pickable);
    }

    std::vector<EntityId> box(Vec2 min, Vec2 max,
                              const editor::PickableFilter& pickable = everyone) {
        return editor::boxSelect(world_, order_, WorldRect{min, max}, imageSize, pickable);
    }
};

TEST_F(ScenePickingTest, ClickInsideASpriteSelectsItsEntity) {
    const engine::Entity a = sprite({0.0F, 0.0F});
    EXPECT_EQ(pick({0.4F, -0.4F}), id(a));
    EXPECT_EQ(pick({0.6F, 0.0F}), std::nullopt); // srs.fr.19.7: no hit, no change
}

TEST_F(ScenePickingTest, OverlappingSpritesPickTheOneDrawnLast) {
    const engine::Entity front = sprite({0.0F, 0.0F}, square, 1);
    (void)sprite({0.2F, 0.0F}, square, 0); // later in the Hierarchy, but a lower order in layer
    EXPECT_EQ(pick({0.1F, 0.0F}), id(front));

    // The same order in layer: the later one in Hierarchy order is drawn last (srs.fr.4.2).
    const engine::Entity a = sprite({10.0F, 0.0F});
    const engine::Entity b = sprite({10.2F, 0.0F});
    EXPECT_EQ(pick({10.1F, 0.0F}), id(b));
    EXPECT_NE(pick({10.1F, 0.0F}), id(a));
}

TEST_F(ScenePickingTest, HiddenAndLockedEntitiesAreLeftOut) {
    const engine::Entity below = sprite({0.0F, 0.0F}, square, 0);
    const engine::Entity above = sprite({0.0F, 0.0F}, square, 1);
    const EntityId aboveId = id(above);
    // srs.fr.19.7: the hit under a left-out entity is selected instead.
    EXPECT_EQ(pick({0.0F, 0.0F}, [&](EntityId e) { return e != aboveId; }), id(below));
    // srs.fr.19.8: a click on a locked entity's sprite selects nothing.
    EXPECT_EQ(pick({0.0F, 0.0F}, [](EntityId) { return false; }), std::nullopt);
}

TEST_F(ScenePickingTest, TheDisplayedSizeFollowsTheImageAndTheScale) {
    const engine::Entity a = sprite({0.0F, 0.0F}, wide); // 2 m x 1 m
    EXPECT_EQ(pick({0.9F, 0.0F}), id(a));
    EXPECT_EQ(pick({0.0F, 0.6F}), std::nullopt);

    const engine::Entity big = sprite({10.0F, 0.0F}, square, 0, 0.0F, {2.0F, -2.0F}); // 2 m
    EXPECT_EQ(pick({10.9F, 0.9F}), id(big));

    const engine::Entity placeholder = sprite({20.0F, 0.0F}, unknown);
    EXPECT_EQ(pick({20.45F, 0.45F}), id(placeholder));
    EXPECT_EQ(pick({20.55F, 0.0F}), std::nullopt);
}

TEST_F(ScenePickingTest, ARotatedSpriteIsPickedWhereItIsDrawn) {
    const engine::Entity a =
        sprite({0.0F, 0.0F}, wide, 0, std::numbers::pi_v<float> / 2.0F); // now 1 m x 2 m
    EXPECT_EQ(pick({0.0F, 0.9F}), id(a));
    EXPECT_EQ(pick({0.9F, 0.0F}), std::nullopt);
}

TEST_F(ScenePickingTest, AChildIsPickedAtItsWorldPosition) {
    const engine::Entity parent = positionOnly({5.0F, 0.0F});
    const engine::Entity child = sprite({1.0F, 0.0F});
    world_.setParent(child, parent);
    EXPECT_EQ(pick({6.0F, 0.0F}), id(child));
    EXPECT_EQ(pick({1.0F, 0.0F}), std::nullopt);
}

TEST_F(ScenePickingTest, ABoxSelectsTheSpritesEntirelyInsideIt) {
    const engine::Entity inside = sprite({0.0F, 0.0F});
    (void)sprite({2.0F, 0.0F}); // half inside: left out
    EXPECT_EQ(box({-1.0F, -1.0F}, {2.0F, 1.0F}), std::vector<EntityId>{id(inside)});
}

TEST_F(ScenePickingTest, ABoxSelectsAnEntityWithoutASpriteByItsPosition) {
    const engine::Entity point = positionOnly({1.0F, 1.0F});
    (void)positionOnly({5.0F, 5.0F});
    (void)world_.createEntity(); // no Position: nowhere on the canvas
    EXPECT_EQ(box({0.0F, 0.0F}, {2.0F, 2.0F}), std::vector<EntityId>{id(point)});
}

TEST_F(ScenePickingTest, ABoxLeavesOutHiddenLockedAndDisabledEntities) {
    const engine::Entity a = sprite({0.0F, 0.0F});
    const engine::Entity b = sprite({0.0F, 0.0F});
    const engine::Entity c = positionOnly({0.2F, 0.2F});
    world_.setEnabled(c, false);
    const EntityId bId = id(b);
    EXPECT_EQ(box({-1.0F, -1.0F}, {1.0F, 1.0F}, [&](EntityId e) { return e != bId; }),
              std::vector<EntityId>{id(a)});
}

TEST_F(ScenePickingTest, ABoxListsEntitiesInHierarchyOrderAndCanBeEmpty) {
    const engine::Entity first = positionOnly({0.0F, 0.0F});
    const engine::Entity second = sprite({0.0F, 0.0F});
    EXPECT_EQ(box({-1.0F, -1.0F}, {1.0F, 1.0F}), (std::vector<EntityId>{id(first), id(second)}));
    EXPECT_TRUE(box({10.0F, 10.0F}, {11.0F, 11.0F}).empty());
}

} // namespace
