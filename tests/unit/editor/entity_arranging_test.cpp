// Set as Camera Target, Move to Front and Move to Back (US-21.2; srs.fr.18.31, 21.9 to 21.11).
#include <cstdint>
#include <limits>

#include <gtest/gtest.h>

#include "editor/editor_types.hpp"
#include "editor/entity_arranging.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"

namespace {

using editor::SpriteEnd;
using engine::EntityId;

constexpr engine::AssetId level = engine::assetIdFromName("Level");

class EntityArrangingTest : public testing::Test {
protected:
    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
    engine::rendering::SceneOrder order_;

    engine::Entity entity(std::uint64_t id, engine::AssetId scene = level) {
        const engine::Entity e = world_.createEntity(EntityId{id});
        world_.get<engine::EntityInfoComponent>(e).sourceScene = scene;
        return e;
    }
    void sprite(std::uint64_t id, std::int32_t order, engine::AssetId scene = level) {
        engine::SpriteComponent sprite;
        sprite.orderInLayer = order;
        world_.add(entity(id, scene), sprite);
    }
    std::int32_t orderOf(std::uint64_t id) {
        return world_.get<engine::SpriteComponent>(*world_.find(EntityId{id})).orderInLayer;
    }
};

TEST_F(EntityArrangingTest, MoveToFrontAndBack_GoPastEverySpriteOfTheScene) {
    sprite(1, 0);
    sprite(2, 7);
    sprite(3, -4);
    sprite(4, 50, engine::assetIdFromName("Other")); // another scene doesn't count
    world_.setEnabled(*world_.find(EntityId{2}), false);

    EXPECT_TRUE(editor::moveSpriteTo(world_, level, EntityId{1}, SpriteEnd::Front));
    EXPECT_EQ(orderOf(1), 8);
    EXPECT_TRUE(editor::moveSpriteTo(world_, level, EntityId{1}, SpriteEnd::Back));
    EXPECT_EQ(orderOf(1), -5);
    EXPECT_EQ(orderOf(2), 7);
    EXPECT_EQ(orderOf(3), -4);
}

TEST_F(EntityArrangingTest, MoveToFront_NeedsASpriteAndAFreeOrder) {
    entity(1);
    EXPECT_FALSE(editor::moveSpriteTo(world_, level, EntityId{1}, SpriteEnd::Front));
    sprite(2, std::numeric_limits<std::int32_t>::max());
    sprite(3, 0);
    EXPECT_FALSE(editor::moveSpriteTo(world_, level, EntityId{3}, SpriteEnd::Front));
    EXPECT_EQ(orderOf(3), 0);
}

TEST_F(EntityArrangingTest, SetCameraTarget_ChangesTheActiveCamera) {
    entity(1);
    order_.scenes = {level};
    EXPECT_FALSE(editor::setCameraTarget(world_, order_, EntityId{1})); // no camera

    const engine::Entity off = entity(2);
    world_.add(off, engine::CameraComponent{});
    world_.setEnabled(off, false);
    const engine::Entity active = entity(3);
    world_.add(active, engine::CameraComponent{});
    EXPECT_TRUE(editor::setCameraTarget(world_, order_, EntityId{1}));
    EXPECT_EQ(world_.get<engine::CameraComponent>(active).followTarget, EntityId{1});
    EXPECT_EQ(world_.get<engine::CameraComponent>(off).followTarget, engine::noEntity);
    EXPECT_FALSE(editor::setCameraTarget(world_, order_, EntityId{1})); // already is
}

} // namespace
