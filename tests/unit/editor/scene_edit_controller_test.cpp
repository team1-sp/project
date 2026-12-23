// Selecting and transforming entities with the mouse in the Scene view (US-19.2; srs.fr.19.7 to
// 19.12), with the Hand and Rect tools and Local axes (US-17.1; srs.fr.17.1, 17.5, 17.7, 17.8).
// The canvas is 800 x 600 pixels with the world origin at its centre, 32 pixels a meter.
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "editor/entity_navigation.hpp"
#include "editor/scene_edit_controller.hpp"
#include "editor/scene_view.hpp"
#include "editor/transform_gizmo.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/camera_view.hpp"
#include "engine/rendering/scene_order.hpp"

namespace {

using editor::SceneEditController;
using editor::SceneEditInput;
using editor::TransformTool;
using engine::EntityId;
using engine::Vec2;
using engine::World;

constexpr Vec2 canvas{800.0F, 600.0F};
constexpr float perMeter = 32.0F;

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = [] {
        engine::TypeRegistry r;
        engine::registerCoreComponents(r);
        engine::registerPhysicsComponents(r);
        engine::registerRenderComponents(r);
        r.finalize();
        return r;
    }();
    return registry;
}

// The canvas pixel of a world point at 100 % zoom around the origin.
Vec2 pixelOf(Vec2 world) {
    return Vec2{canvas.x / 2.0F + world.x * perMeter, canvas.y / 2.0F - world.y * perMeter};
}

class SceneEditControllerTest : public testing::Test {
protected:
    struct Step {
        std::string name;
        engine::PositionComponent before;
        engine::PositionComponent after;
    };

    World world_{types()};
    engine::rendering::SceneOrder order_;
    editor::EntityNavigation selection_;
    editor::TransformToolState tools_;
    engine::rendering::ViewTransform view_{};
    SceneEditController controller_;
    std::vector<Step> steps_;
    EntityId watched_ = engine::noEntity;
    editor::PickableFilter pickable_ = [](EntityId) { return true; };

    editor::SceneEditContext context() {
        return editor::SceneEditContext{
            world_,
            order_,
            selection_,
            tools_,
            [](engine::AssetId) { return std::optional<Vec2>(Vec2{32.0F, 32.0F}); },
            pickable_,
            [this](const std::string& name, const std::function<void()>& change) {
                Step step{name, position(watched_), {}};
                change();
                step.after = position(watched_);
                steps_.push_back(step);
            }};
    }

    EntityId sprite(const char* name, Vec2 at) {
        const engine::Entity e = world_.createEntity();
        (void)world_.get<engine::NameComponent>(e).name.assign(name);
        world_.add<engine::PositionComponent>(e, engine::PositionComponent{at.x, at.y});
        engine::SpriteComponent s;
        s.sprite = engine::assetIdFromName("square");
        world_.add<engine::SpriteComponent>(e, s);
        return world_.idOf(e);
    }

    engine::PositionComponent position(EntityId id) {
        if (id == engine::noEntity) {
            return {};
        }
        return world_.get<engine::PositionComponent>(*world_.find(id));
    }

    void frame(Vec2 mouse, bool leftDown, bool panGesture = false) {
        SceneEditInput input;
        input.canvasPixels = canvas;
        input.mousePixels = mouse;
        input.hovered = true;
        input.leftDown = leftDown;
        input.panGesture = panGesture;
        editor::SceneEditContext c = context();
        controller_.update(input, view_, c);
    }

    void click(Vec2 at) {
        frame(at, false);
        frame(at, true);
        frame(at, false);
    }

    // Presses at `from`, moves to `to` in a few frames and releases there.
    void drag(Vec2 from, Vec2 to, bool release = true) {
        frame(from, false);
        frame(from, true);
        for (int i = 1; i <= 4; ++i) {
            const float t = static_cast<float>(i) / 4.0F;
            frame(Vec2{from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t}, true);
        }
        if (release) {
            frame(to, false);
        }
    }
};

TEST_F(SceneEditControllerTest, ClickingASpriteSelectsItsEntityAlone) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    const EntityId b = sprite("B", {3.0F, 0.0F});
    selection_.selectEntities({a});
    click(pixelOf({3.2F, 0.2F}));
    EXPECT_EQ(selection_.selectedEntities(), std::vector<EntityId>{b});
}

TEST_F(SceneEditControllerTest, ClickingTheEmptyAreaKeepsTheSelection) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    selection_.selectEntities({a});
    click(pixelOf({5.0F, 5.0F}));
    EXPECT_EQ(selection_.selectedEntities(), std::vector<EntityId>{a});
}

TEST_F(SceneEditControllerTest, ALockedEntityIsNotSelectedByAClick) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    pickable_ = [a](EntityId id) { return id != a; };
    click(pixelOf({0.2F, 0.2F}));
    EXPECT_TRUE(selection_.selectedEntities().empty());
}

TEST_F(SceneEditControllerTest, ABoxDragSelectsWhatItCoversOnRelease) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    const EntityId b = sprite("B", {2.0F, 0.0F});
    (void)sprite("C", {4.0F, 0.0F}); // only half inside
    drag(pixelOf({-1.0F, 1.0F}), pixelOf({4.0F, -1.0F}), false);
    ASSERT_TRUE(controller_.selectionBox().has_value()); // srs.fr.19.9: the box is drawn
    EXPECT_TRUE(selection_.selectedEntities().empty());  // nothing selected yet

    frame(pixelOf({4.0F, -1.0F}), false);
    EXPECT_FALSE(controller_.selectionBox().has_value());
    EXPECT_EQ(selection_.selectedEntities(), (std::vector<EntityId>{a, b}));
}

TEST_F(SceneEditControllerTest, ASmallMovementIsStillAClick) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    selection_.selectEntities({a});
    drag(pixelOf({5.0F, 5.0F}), Vec2{pixelOf({5.0F, 5.0F}).x + 3.0F, pixelOf({5.0F, 5.0F}).y});
    EXPECT_EQ(selection_.selectedEntities(), std::vector<EntityId>{a});
}

TEST_F(SceneEditControllerTest, APanGestureNeitherSelectsNorDrags) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    frame(pixelOf({0.2F, 0.2F}), false, true);
    frame(pixelOf({0.2F, 0.2F}), true, true);
    frame(pixelOf({2.0F, 2.0F}), true, true);
    frame(pixelOf({2.0F, 2.0F}), false, true);
    EXPECT_TRUE(selection_.selectedEntities().empty());
    EXPECT_FALSE(controller_.selectionBox().has_value());
    EXPECT_FLOAT_EQ(position(a).xMeters, 0.0F);
}

TEST_F(SceneEditControllerTest, TheGizmoOfTheActiveToolIsShownOnTheSelection) {
    const EntityId a = sprite("A", {2.0F, 1.0F});
    frame(pixelOf({8.0F, 8.0F}), false);
    EXPECT_FALSE(controller_.gizmo().has_value()); // nothing selected

    selection_.selectEntities({a});
    frame(pixelOf({8.0F, 8.0F}), false);
    ASSERT_TRUE(controller_.gizmo().has_value());
    EXPECT_EQ(controller_.gizmo()->tool, TransformTool::Move);
    EXPECT_FLOAT_EQ(controller_.gizmo()->originPixels.x, pixelOf({2.0F, 1.0F}).x);
    EXPECT_FLOAT_EQ(controller_.gizmo()->originPixels.y, pixelOf({2.0F, 1.0F}).y);

    tools_.tool = TransformTool::Hand;
    frame(pixelOf({8.0F, 8.0F}), false);
    EXPECT_FALSE(controller_.gizmo().has_value());
}

TEST_F(SceneEditControllerTest, AMoveDragChangesThePositionLiveAndIsOneUndoStep) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    watched_ = a;
    selection_.selectEntities({a});
    const Vec2 onXArrow{pixelOf({0.0F, 0.0F}).x + 40.0F, pixelOf({0.0F, 0.0F}).y};
    drag(onXArrow, Vec2{onXArrow.x + 2.0F * perMeter, onXArrow.y + 50.0F}, false);

    // srs.fr.19.10: the World, which the Inspector shows, changes during the drag.
    EXPECT_TRUE(controller_.dragging());
    EXPECT_NEAR(position(a).xMeters, 2.0F, 1e-4F);
    EXPECT_FLOAT_EQ(position(a).yMeters, 0.0F); // the X arrow moves along x only
    EXPECT_TRUE(steps_.empty());

    frame(Vec2{onXArrow.x + 2.0F * perMeter, onXArrow.y + 50.0F}, false);
    // srs.fr.19.11: from mouse down to mouse up, one step, from the start to the end.
    ASSERT_EQ(steps_.size(), 1U);
    EXPECT_EQ(steps_[0].name, "Move A");
    EXPECT_FLOAT_EQ(steps_[0].before.xMeters, 0.0F);
    EXPECT_NEAR(steps_[0].after.xMeters, 2.0F, 1e-4F);
    EXPECT_NEAR(position(a).xMeters, 2.0F, 1e-4F);
    EXPECT_FALSE(controller_.dragging());
}

TEST_F(SceneEditControllerTest, ADragThatEndsWhereItStartedMakesNoStep) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    selection_.selectEntities({a});
    const Vec2 onXArrow{pixelOf({0.0F, 0.0F}).x + 40.0F, pixelOf({0.0F, 0.0F}).y};
    frame(onXArrow, false);
    frame(onXArrow, true);
    frame(Vec2{onXArrow.x + 30.0F, onXArrow.y}, true);
    frame(onXArrow, true);
    frame(onXArrow, false);
    EXPECT_TRUE(steps_.empty());
    EXPECT_FLOAT_EQ(position(a).xMeters, 0.0F);
}

TEST_F(SceneEditControllerTest, MovingSeveralEntitiesAddsTheSameOffsetToEach) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    const EntityId b = sprite("B", {3.0F, 2.0F});
    selection_.selectEntities({a, b}); // Pivot: the gizmo is on B, the last selected
    const Vec2 centre = pixelOf({3.0F, 2.0F});
    drag(centre, Vec2{centre.x + perMeter, centre.y + perMeter});
    ASSERT_EQ(steps_.size(), 1U);
    EXPECT_EQ(steps_[0].name, "Move 2 Entities");
    EXPECT_NEAR(position(a).xMeters, 1.0F, 1e-4F);
    EXPECT_NEAR(position(a).yMeters, -1.0F, 1e-4F);
    EXPECT_NEAR(position(b).xMeters, 4.0F, 1e-4F);
    EXPECT_NEAR(position(b).yMeters, 1.0F, 1e-4F);
}

TEST_F(SceneEditControllerTest, SnappingRoundsTheMovedPositionToTheGridStep) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    selection_.selectEntities({a});
    tools_.snap = true; // srs.fr.19.12; the toolbar's Snap toggle sets it (srs.fr.17.8)
    const Vec2 centre = pixelOf({0.0F, 0.0F});
    drag(centre, Vec2{centre.x + 1.3F * perMeter, centre.y - 0.4F * perMeter});
    EXPECT_FLOAT_EQ(position(a).xMeters, 1.0F);
    EXPECT_FLOAT_EQ(position(a).yMeters, 0.0F);
}

TEST_F(SceneEditControllerTest, ARotateDragTurnsTheSelection) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    watched_ = a;
    selection_.selectEntities({a});
    tools_.tool = TransformTool::Rotate;
    const Vec2 o = pixelOf({0.0F, 0.0F});
    // A quarter turn counter-clockwise along the ring, past several frames.
    frame(Vec2{o.x + 70.0F, o.y}, false);
    frame(Vec2{o.x + 70.0F, o.y}, true);
    for (int i = 1; i <= 6; ++i) {
        const float a6 = std::numbers::pi_v<float> / 2.0F * static_cast<float>(i) / 6.0F;
        frame(Vec2{o.x + 70.0F * std::cos(a6), o.y - 70.0F * std::sin(a6)}, true);
    }
    frame(Vec2{o.x, o.y - 70.0F}, false);
    ASSERT_EQ(steps_.size(), 1U);
    EXPECT_EQ(steps_[0].name, "Rotate A");
    EXPECT_NEAR(position(a).rotationRadians, std::numbers::pi_v<float> / 2.0F, 1e-3F);
}

// srs.fr.17.3, DEC-84.7: dragging the Rotate handle turns the selection, and the handle and the
// shaded turn follow it.
TEST_F(SceneEditControllerTest, DraggingTheRotateHandleTurnsTheSelection) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    world_.get<engine::PositionComponent>(*world_.find(a)).rotationRadians =
        std::numbers::pi_v<float> / 2.0F;
    watched_ = a;
    selection_.selectEntities({a});
    tools_.tool = TransformTool::Rotate;
    const Vec2 o = pixelOf({0.0F, 0.0F});
    const Vec2 knob{o.x, o.y - 70.0F}; // a quarter turn: above the centre

    frame(knob, false);
    ASSERT_TRUE(controller_.gizmo().has_value());
    EXPECT_EQ(controller_.gizmo()->hovered, editor::GizmoHandle::RotateHandle);
    EXPECT_NEAR(controller_.gizmo()->handleRadians, std::numbers::pi_v<float> / 2.0F, 1e-4F);
    EXPECT_FALSE(controller_.gizmo()->turnRadians.has_value());

    // Drag the knob an eighth of a turn counter-clockwise, to the upper left.
    frame(knob, true);
    const float eighth = std::numbers::pi_v<float> / 4.0F;
    for (int i = 1; i <= 4; ++i) {
        const float angle =
            std::numbers::pi_v<float> / 2.0F + eighth * static_cast<float>(i) / 4.0F;
        frame(Vec2{o.x + 70.0F * std::cos(angle), o.y - 70.0F * std::sin(angle)}, true);
    }
    ASSERT_TRUE(controller_.gizmo().has_value());
    EXPECT_EQ(controller_.gizmo()->active, editor::GizmoHandle::RotateHandle);
    ASSERT_TRUE(controller_.gizmo()->turnRadians.has_value());
    EXPECT_NEAR(*controller_.gizmo()->turnRadians, eighth, 1e-3F);
    EXPECT_NEAR(controller_.gizmo()->handleRadians, 3.0F * eighth, 1e-3F);

    const float end = 3.0F * eighth;
    frame(Vec2{o.x + 70.0F * std::cos(end), o.y - 70.0F * std::sin(end)}, false);
    ASSERT_EQ(steps_.size(), 1U);
    EXPECT_EQ(steps_[0].name, "Rotate A");
    EXPECT_NEAR(position(a).rotationRadians, 3.0F * eighth, 1e-3F);
}

TEST_F(SceneEditControllerTest, AScaleDragChangesTheScale) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    selection_.selectEntities({a});
    tools_.tool = TransformTool::Scale;
    const Vec2 xEnd{pixelOf({0.0F, 0.0F}).x + 80.0F, pixelOf({0.0F, 0.0F}).y};
    drag(xEnd, Vec2{xEnd.x + 80.0F, xEnd.y});
    ASSERT_EQ(steps_.size(), 1U);
    EXPECT_EQ(steps_[0].name, "Scale A");
    EXPECT_NEAR(position(a).scaleX, 2.0F, 1e-4F);
    EXPECT_FLOAT_EQ(position(a).scaleY, 1.0F);
}

TEST_F(SceneEditControllerTest, CancelPutsBackWhatARunningDragChanged) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    selection_.selectEntities({a});
    const Vec2 centre = pixelOf({0.0F, 0.0F});
    drag(centre, Vec2{centre.x + 64.0F, centre.y}, false);
    EXPECT_NEAR(position(a).xMeters, 2.0F, 1e-4F);

    controller_.cancel(world_); // Play mode starts (DEC-92.2)
    EXPECT_FLOAT_EQ(position(a).xMeters, 0.0F);
    EXPECT_FALSE(controller_.dragging());
    frame(centre, false);
    EXPECT_TRUE(steps_.empty());
}

TEST_F(SceneEditControllerTest, AChildMovesInWorldSpaceUnderAScaledParent) {
    const EntityId parentId = sprite("P", {10.0F, 0.0F});
    world_.get<engine::PositionComponent>(*world_.find(parentId)).scaleX = 2.0F;
    const EntityId child = sprite("C", {1.0F, 0.0F}); // world x 12
    world_.setParent(*world_.find(child), *world_.find(parentId));
    selection_.selectEntities({child});
    const Vec2 centre = pixelOf({12.0F, 0.0F});
    drag(centre, Vec2{centre.x + 2.0F * perMeter, centre.y});
    EXPECT_NEAR(position(child).xMeters, 2.0F, 1e-4F); // world x 14 under a 2x parent
}

// --- US-17.1 ---

void expectNear(Vec2 actual, Vec2 expected) {
    EXPECT_NEAR(actual.x, expected.x, 1e-3F);
    EXPECT_NEAR(actual.y, expected.y, 1e-3F);
}

constexpr float quarterTurn = std::numbers::pi_v<float> / 2.0F;

TEST_F(SceneEditControllerTest, TheHandToolNeitherSelectsNorDrags) {
    // srs.fr.17.1: a left drag pans (SceneViewModel), so it does not select or move.
    const EntityId a = sprite("A", {0.0F, 0.0F});
    tools_.tool = TransformTool::Hand;
    click(pixelOf({0.2F, 0.2F}));
    EXPECT_TRUE(selection_.selectedEntities().empty());
    selection_.selectEntities({a});
    drag(pixelOf({0.0F, 0.0F}), pixelOf({2.0F, 2.0F}), false);
    EXPECT_FALSE(controller_.selectionBox().has_value());
    EXPECT_FALSE(controller_.dragging());
    EXPECT_FLOAT_EQ(position(a).xMeters, 0.0F);
}

TEST_F(SceneEditControllerTest, ARectDragResizesTheLastSelectedSpriteAsOneUndoStep) {
    // srs.fr.17.5, DEC-84.1, DEC-84.2: the 1 m sprite of B, the last selected.
    const EntityId a = sprite("A", {0.0F, 0.0F});
    const EntityId b = sprite("B", {5.0F, 0.0F});
    watched_ = b;
    selection_.selectEntities({a, b});
    tools_.tool = TransformTool::Rect;
    frame(pixelOf({8.0F, 8.0F}), false);
    ASSERT_TRUE(controller_.gizmo().has_value());
    EXPECT_EQ(controller_.gizmo()->tool, TransformTool::Rect);
    expectNear(controller_.gizmo()->rectPixels[2], pixelOf({5.5F, 0.5F}));

    drag(pixelOf({5.5F, 0.5F}), pixelOf({6.5F, 1.5F}), false);
    EXPECT_NEAR(position(b).scaleX, 2.0F, 1e-3F); // live, srs.fr.19.10
    EXPECT_TRUE(steps_.empty());
    frame(pixelOf({6.5F, 1.5F}), false);

    ASSERT_EQ(steps_.size(), 1U);
    EXPECT_EQ(steps_[0].name, "Resize B");
    EXPECT_FLOAT_EQ(steps_[0].before.scaleX, 1.0F);
    expectNear({position(b).xMeters, position(b).yMeters}, {5.5F, 0.5F});
    expectNear({position(b).scaleX, position(b).scaleY}, {2.0F, 2.0F});
    EXPECT_FLOAT_EQ(position(a).xMeters, 0.0F); // the others stay as they are
    EXPECT_FLOAT_EQ(position(a).scaleX, 1.0F);
    // The opposite corner stayed.
    expectNear(controller_.gizmo()->rectPixels[0], pixelOf({4.5F, -0.5F}));
}

TEST_F(SceneEditControllerTest, TheRectToolResizesTheColliderThroughTheScaleOnly) {
    // srs.fr.17.5: the collider follows the entity's scale (srs.fr.3.60); its fields stay.
    const EntityId b = sprite("B", {0.0F, 0.0F});
    engine::BoxColliderComponent box;
    box.offsetXMeters = 0.25F;
    world_.add<engine::BoxColliderComponent>(*world_.find(b), box);
    selection_.selectEntities({b});
    tools_.tool = TransformTool::Rect;
    drag(pixelOf({0.5F, 0.5F}), pixelOf({2.5F, 1.5F}));

    const auto& after = world_.get<engine::BoxColliderComponent>(*world_.find(b));
    EXPECT_FLOAT_EQ(after.widthMeters, 1.0F);
    EXPECT_FLOAT_EQ(after.heightMeters, 1.0F);
    EXPECT_FLOAT_EQ(after.offsetXMeters, 0.25F);
    // The outline is now 3 m x 2 m, like the sprite, its offset scaled with it.
    float lo = 1e9F;
    float hi = -1e9F;
    float bottom = 1e9F;
    float top = -1e9F;
    for (const engine::rendering::WorldLine& line : editor::colliderOutlines(world_, order_)) {
        for (const Vec2 p : {line.fromMeters, line.toMeters}) {
            lo = std::min(lo, p.x);
            hi = std::max(hi, p.x);
            bottom = std::min(bottom, p.y);
            top = std::max(top, p.y);
        }
    }
    EXPECT_NEAR(hi - lo, 3.0F, 1e-3F);
    EXPECT_NEAR(top - bottom, 2.0F, 1e-3F);
    EXPECT_NEAR(lo, -0.5F + 0.75F, 1e-3F); // centre 1, offset 0.25 x 3
}

TEST_F(SceneEditControllerTest, ARectDragUnderATurnedScaledParentKeepsTheOppositeCorner) {
    const engine::Entity p = world_.createEntity();
    world_.add<engine::PositionComponent>(
        p, engine::PositionComponent{10.0F, 0.0F, quarterTurn, 2.0F, 2.0F});
    const EntityId child = sprite("C", {1.0F, 0.0F}); // world (10, 2), turned, 2 m square
    world_.setParent(*world_.find(child), p);
    selection_.selectEntities({child});
    tools_.tool = TransformTool::Rect;
    const auto lookup = [](engine::AssetId) { return std::optional<Vec2>(Vec2{32.0F, 32.0F}); };
    const std::array<Vec2, 4> before =
        editor::rectCorners(*editor::rectFrameOf(world_, order_, {child}, lookup));
    const Vec2 centre{10.0F, 2.0F};
    const Vec2 pointer{before[2].x + (before[2].x - centre.x) * 0.5F,
                       before[2].y + (before[2].y - centre.y) * 0.5F};

    drag(pixelOf(before[2]), pixelOf(pointer));
    const std::array<Vec2, 4> after =
        editor::rectCorners(*editor::rectFrameOf(world_, order_, {child}, lookup));
    expectNear(after[0], before[0]);
    expectNear(after[2], pointer);
    EXPECT_NEAR(position(child).rotationRadians, 0.0F, 1e-4F);
    // The diagonal grew from 2 to 2.5 half-diagonals: the own scale by 1.25.
    EXPECT_NEAR(position(child).scaleX, 1.25F, 1e-3F);
    EXPECT_NEAR(position(child).scaleY, 1.25F, 1e-3F);
}

TEST_F(SceneEditControllerTest, AnEntityWithoutASpriteHasNoRectHandles) {
    const engine::Entity e = world_.createEntity();
    world_.add<engine::PositionComponent>(e, engine::PositionComponent{0.0F, 0.0F});
    selection_.selectEntities({world_.idOf(e)});
    tools_.tool = TransformTool::Rect;
    frame(pixelOf({0.5F, 0.5F}), false);
    EXPECT_FALSE(controller_.gizmo().has_value());
    drag(pixelOf({0.5F, 0.5F}), pixelOf({2.0F, 2.0F}), false);
    EXPECT_FALSE(controller_.dragging());
}

TEST_F(SceneEditControllerTest, OnLocalAxesTheMoveArrowsFollowTheEntitysRotation) {
    // srs.fr.17.7: a quarter turn puts the X arrow up on the canvas.
    const EntityId a = sprite("A", {0.0F, 0.0F});
    world_.get<engine::PositionComponent>(*world_.find(a)).rotationRadians = quarterTurn;
    selection_.selectEntities({a});
    tools_.axes = editor::GizmoAxes::Local;
    frame(pixelOf({8.0F, 8.0F}), false);
    ASSERT_TRUE(controller_.gizmo().has_value());
    EXPECT_NEAR(controller_.gizmo()->axesRadians, quarterTurn, 1e-5F);

    const Vec2 onXArrow{pixelOf({0.0F, 0.0F}).x, pixelOf({0.0F, 0.0F}).y - 40.0F};
    drag(onXArrow, Vec2{onXArrow.x + 20.0F, onXArrow.y - 2.0F * perMeter});
    ASSERT_EQ(steps_.size(), 1U);
    EXPECT_EQ(steps_[0].name, "Move A");
    expectNear({position(a).xMeters, position(a).yMeters}, {0.0F, 2.0F}); // on its own x only

    tools_.axes = editor::GizmoAxes::Global; // the same arrow position is no handle now
    frame(pixelOf({8.0F, 8.0F}), false);
    EXPECT_FLOAT_EQ(controller_.gizmo()->axesRadians, 0.0F);
}

// srs.fr.17.29: the gizmo follows the last selected entity, even when only its ancestor changes,
// and a selected entity below another selected one is changed through that one alone.
TEST_F(SceneEditControllerTest, ASelectedDescendantMovesOnceThroughItsSelectedAncestor) {
    const EntityId top = sprite("Top", {1.0F, 0.0F});
    const EntityId between = sprite("Between", {1.0F, 0.0F}); // not selected
    const EntityId below = sprite("Below", {1.0F, 0.0F});     // world (3, 0)
    world_.setParent(*world_.find(between), *world_.find(top));
    world_.setParent(*world_.find(below), *world_.find(between));
    world_.get<engine::PositionComponent>(*world_.find(below)).rotationRadians = quarterTurn;
    selection_.selectEntities({top, below});
    tools_.axes = editor::GizmoAxes::Local;
    frame(pixelOf({8.0F, 8.0F}), false);
    ASSERT_TRUE(controller_.gizmo().has_value());
    EXPECT_NEAR(controller_.gizmo()->axesRadians, quarterTurn, 1e-5F); // Below's, not Top's

    const Vec2 onXArrow{pixelOf({3.0F, 0.0F}).x, pixelOf({3.0F, 0.0F}).y - 40.0F};
    drag(onXArrow, Vec2{onXArrow.x, onXArrow.y - 2.0F * perMeter});

    ASSERT_EQ(steps_.size(), 1U);
    EXPECT_EQ(steps_[0].name, "Move Top");
    expectNear({position(top).xMeters, position(top).yMeters}, {1.0F, 2.0F});
    expectNear({position(below).xMeters, position(below).yMeters}, {1.0F, 0.0F});
}

// srs.fr.17.29, 17.6: in Center mode a selected child counts for the gizmo's origin, and a rotation
// turns it once, with its parent.
TEST_F(SceneEditControllerTest, ASelectedChildTurnsOnceWithItsParentAboutTheCenter) {
    const EntityId parent = sprite("P", {0.0F, 0.0F});
    const EntityId child = sprite("C", {4.0F, 0.0F});
    world_.setParent(*world_.find(child), *world_.find(parent));
    selection_.selectEntities({parent, child});
    tools_.tool = TransformTool::Rotate;
    tools_.origin = editor::GizmoOrigin::Center;
    const Vec2 o = pixelOf({2.0F, 0.0F}); // the middle of both
    const auto onRing = [&](float radians) {
        return Vec2{o.x + 70.0F * std::cos(radians), o.y - 70.0F * std::sin(radians)};
    };
    frame(onRing(0.5F), false);
    frame(onRing(0.5F), true);
    for (int i = 1; i <= 4; ++i) {
        frame(onRing(0.5F + quarterTurn * static_cast<float>(i) / 4.0F), true);
    }
    frame(onRing(0.5F + quarterTurn), false);

    expectNear({position(parent).xMeters, position(parent).yMeters}, {2.0F, -2.0F});
    EXPECT_NEAR(position(parent).rotationRadians, quarterTurn, 1e-3F);
    expectNear({position(child).xMeters, position(child).yMeters}, {4.0F, 0.0F});
    EXPECT_FLOAT_EQ(position(child).rotationRadians, 0.0F);
}

TEST_F(SceneEditControllerTest, LocalSnappingKeepsTheMoveOnItsAxis) {
    // DEC-84.4: whole grid steps along the entity's own axis.
    const EntityId a = sprite("A", {0.3F, 0.2F});
    world_.get<engine::PositionComponent>(*world_.find(a)).rotationRadians = quarterTurn;
    selection_.selectEntities({a});
    tools_.axes = editor::GizmoAxes::Local;
    tools_.snap = true;
    const Vec2 onXArrow{pixelOf({0.3F, 0.2F}).x, pixelOf({0.3F, 0.2F}).y - 40.0F};
    drag(onXArrow, Vec2{onXArrow.x, onXArrow.y - 1.3F * perMeter});
    expectNear({position(a).xMeters, position(a).yMeters}, {0.3F, 1.2F});
}

TEST_F(SceneEditControllerTest, OnLocalAxesTheScaleHandlesFollowTheEntitysRotation) {
    const EntityId a = sprite("A", {0.0F, 0.0F});
    world_.get<engine::PositionComponent>(*world_.find(a)).rotationRadians = quarterTurn;
    selection_.selectEntities({a});
    tools_.tool = TransformTool::Scale;
    tools_.axes = editor::GizmoAxes::Local;
    const Vec2 xEnd{pixelOf({0.0F, 0.0F}).x, pixelOf({0.0F, 0.0F}).y - 80.0F};
    drag(xEnd, Vec2{xEnd.x, xEnd.y - 80.0F});
    ASSERT_EQ(steps_.size(), 1U);
    EXPECT_NEAR(position(a).scaleX, 2.0F, 1e-3F);
    EXPECT_NEAR(position(a).scaleY, 1.0F, 1e-3F);
}

} // namespace
