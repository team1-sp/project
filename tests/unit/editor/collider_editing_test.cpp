// US-22.3 Edit Collider (srs.fr.22.32, 22.33, DEC-100.1): handles and their drags, headless.
#include <functional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "editor/collider_editing.hpp"
#include "editor/editor_types.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/camera_view.hpp"
#include "engine/rendering/sprite_view.hpp"

namespace {

using editor::ColliderHandle;
using engine::BoxColliderComponent;
using engine::CircleColliderComponent;
using engine::EntityId;
using engine::typeIdOf;
using engine::Vec2;

class ColliderEditingTest : public testing::Test {
protected:
    engine::Entity crate(Vec2 at, Vec2 scale = {1.0F, 1.0F}) {
        const engine::Entity e = world_.createEntity(EntityId{1});
        world_.add(e, engine::PositionComponent{at.x, at.y, 0.0F, scale.x, scale.y});
        return e;
    }
    Vec2 handle(engine::TypeId type, ColliderHandle which) {
        for (const editor::ColliderHandleView& view :
             editor::colliderHandles(world_, EntityId{1}, type)) {
            if (view.handle == which) {
                return view.world;
            }
        }
        ADD_FAILURE() << "no such handle";
        return {};
    }

    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
};

} // namespace

TEST_F(ColliderEditingTest, Box_HasEdgeAndCentreHandlesInWorldSpace) {
    const engine::Entity e = crate({10.0F, 5.0F}, {2.0F, 1.0F});
    world_.add(e, BoxColliderComponent{1.0F, 3.0F, 0.5F, 0.0F, 0.6F, 0.0F, false});
    const engine::TypeId box = typeIdOf<BoxColliderComponent>();
    EXPECT_EQ(editor::colliderHandles(world_, EntityId{1}, box).size(), 5U);
    // Width 1 at scale 2 is 2 m wide; offset 0.5 at scale 2 moves the centre 1 m right.
    EXPECT_EQ(handle(box, ColliderHandle::Centre), (Vec2{11.0F, 5.0F}));
    EXPECT_EQ(handle(box, ColliderHandle::Right), (Vec2{12.0F, 5.0F}));
    EXPECT_EQ(handle(box, ColliderHandle::Top), (Vec2{11.0F, 6.5F}));
}

TEST_F(ColliderEditingTest, BoxEdge_MovesWhileTheOppositeEdgeStays) {
    const engine::Entity e = crate({0.0F, 0.0F});
    world_.add(e, BoxColliderComponent{});
    const engine::TypeId box = typeIdOf<BoxColliderComponent>();
    editor::moveColliderHandle(world_, EntityId{1}, box, ColliderHandle::Right, Vec2{2.5F, 0.3F});
    const BoxColliderComponent& c = world_.get<BoxColliderComponent>(e);
    EXPECT_FLOAT_EQ(c.widthMeters, 3.0F); // from -0.5 to 2.5
    EXPECT_FLOAT_EQ(c.offsetXMeters, 1.0F);
    EXPECT_FLOAT_EQ(c.heightMeters, 1.0F);
    EXPECT_EQ(handle(box, ColliderHandle::Left), (Vec2{-0.5F, 0.0F}));

    // Past the opposite edge it stops at the smallest size (srs.fr.22.56).
    editor::moveColliderHandle(world_, EntityId{1}, box, ColliderHandle::Right, Vec2{-4.0F, 0.0F});
    EXPECT_NEAR(world_.get<BoxColliderComponent>(e).widthMeters, 0.001F, 1e-5F);
}

TEST_F(ColliderEditingTest, Circle_RadiusAndCentreHandles) {
    const engine::Entity e = crate({1.0F, 1.0F});
    world_.add(e, CircleColliderComponent{});
    const engine::TypeId circle = typeIdOf<CircleColliderComponent>();
    editor::moveColliderHandle(world_, EntityId{1}, circle, ColliderHandle::Radius,
                               Vec2{1.0F, 3.0F});
    EXPECT_FLOAT_EQ(world_.get<CircleColliderComponent>(e).radiusMeters, 2.0F);
    editor::moveColliderHandle(world_, EntityId{1}, circle, ColliderHandle::Centre,
                               Vec2{1.5F, 0.0F});
    EXPECT_FLOAT_EQ(world_.get<CircleColliderComponent>(e).offsetXMeters, 0.5F);
    EXPECT_FLOAT_EQ(world_.get<CircleColliderComponent>(e).offsetYMeters, -1.0F);
}

TEST_F(ColliderEditingTest, DisabledCollider_HasNoHandles) {
    const engine::Entity e = crate({0.0F, 0.0F});
    world_.add(e, BoxColliderComponent{});
    world_.setComponentEnabled<BoxColliderComponent>(e, false);
    EXPECT_TRUE(
        editor::colliderHandles(world_, EntityId{1}, typeIdOf<BoxColliderComponent>()).empty());
}

// srs.fr.22.33: a handle drag is one undo step, committed when the mouse is released.
TEST_F(ColliderEditingTest, Drag_IsCommittedOnceWhenReleased) {
    const engine::Entity e = crate({0.0F, 0.0F});
    world_.add(e, BoxColliderComponent{});
    const engine::TypeId box = typeIdOf<BoxColliderComponent>();
    const engine::rendering::ViewTransform view{};
    const Vec2 canvas{800.0F, 600.0F};
    editor::SceneEditInput input;
    input.canvasPixels = canvas;
    input.hovered = true;
    input.mousePixels = engine::rendering::worldToScreen(Vec2{0.5F, 0.0F}, canvas, view);

    std::vector<std::string> steps;
    const editor::CommitChange commit = [&steps](const std::string& name,
                                                 const std::function<void()>& change) {
        steps.push_back(name);
        change();
    };
    editor::ColliderEditController controller;
    EXPECT_FALSE(controller.update(input, view, world_, EntityId{1}, box, commit)); // hover
    input.leftDown = true;
    EXPECT_TRUE(controller.update(input, view, world_, EntityId{1}, box, commit)); // press
    input.mousePixels = engine::rendering::worldToScreen(Vec2{1.5F, 0.0F}, canvas, view);
    EXPECT_TRUE(controller.update(input, view, world_, EntityId{1}, box, commit)); // drag
    EXPECT_FLOAT_EQ(world_.get<BoxColliderComponent>(e).widthMeters, 2.0F);
    EXPECT_TRUE(steps.empty());
    input.leftDown = false;
    EXPECT_TRUE(controller.update(input, view, world_, EntityId{1}, box, commit)); // release
    ASSERT_EQ(steps.size(), 1U);
    EXPECT_FLOAT_EQ(world_.get<BoxColliderComponent>(e).widthMeters, 2.0F);
}
