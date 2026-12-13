// The Scene view's gizmo: targets, origin, move, rotate, scale and handles (US-19.2;
// srs.fr.19.10, 19.12), Local axes, the toggles and the Rect tool (US-17.1; srs.fr.17.5 to 17.8).
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "editor/transform_gizmo.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/transform.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"

namespace {

using editor::GizmoHandle;
using editor::GizmoOrigin;
using editor::GizmoPose;
using editor::GizmoTarget;
using editor::TransformTool;
using engine::EntityId;
using engine::Vec2;
using engine::World;

constexpr float halfTurn = std::numbers::pi_v<float>;
constexpr float tolerance = 1e-4F;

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

void expectNear(Vec2 actual, Vec2 expected) {
    EXPECT_NEAR(actual.x, expected.x, tolerance);
    EXPECT_NEAR(actual.y, expected.y, tolerance);
}

GizmoTarget rootAt(Vec2 at, float rotation = 0.0F, Vec2 scale = {1.0F, 1.0F}) {
    GizmoTarget t;
    t.local = engine::PositionComponent{at.x, at.y, rotation, scale.x, scale.y};
    t.world = engine::compose(engine::worldOrigin, t.local);
    return t;
}

class TransformGizmoTest : public testing::Test {
protected:
    World world_{types()};

    EntityId at(Vec2 position) {
        const engine::Entity e = world_.createEntity();
        world_.add<engine::PositionComponent>(e, engine::PositionComponent{position.x, position.y});
        return world_.idOf(e);
    }

    void parent(EntityId child, EntityId parentId) {
        world_.setParent(*world_.find(child), *world_.find(parentId));
    }
};

TEST_F(TransformGizmoTest, TargetsLeaveOutDescendantsOfSelectedEntities) {
    const EntityId a = at({1.0F, 0.0F});
    const EntityId child = at({1.0F, 0.0F});
    parent(child, a);
    const EntityId noPosition = world_.idOf(world_.createEntity());
    const EntityId gone = EntityId{999};

    const std::vector<GizmoTarget> targets =
        editor::gizmoTargets(world_, {child, a, noPosition, gone});
    ASSERT_EQ(targets.size(), 1U);
    EXPECT_EQ(targets[0].id, a);
}

TEST_F(TransformGizmoTest, AChildTargetKnowsItsParentsWorldTransform) {
    const EntityId p = at({5.0F, 0.0F});
    const EntityId child = at({1.0F, 0.0F});
    parent(child, p);
    const std::vector<GizmoTarget> targets = editor::gizmoTargets(world_, {child});
    ASSERT_EQ(targets.size(), 1U);
    expectNear(targets[0].parent.position, {5.0F, 0.0F});
    expectNear(targets[0].world.position, {6.0F, 0.0F});
}

TEST_F(TransformGizmoTest, PivotIsTheLastSelectedAndCenterTheMiddleOfTheBounds) {
    const EntityId a = at({0.0F, 0.0F});
    const EntityId b = at({4.0F, 2.0F});
    const EntityId c = at({1.0F, -2.0F});
    const EntityId noPosition = world_.idOf(world_.createEntity());

    expectNear(*editor::gizmoOriginOf(world_, {a, c, b, noPosition}, GizmoOrigin::Pivot),
               {4.0F, 2.0F});
    expectNear(*editor::gizmoOriginOf(world_, {a, b, c}, GizmoOrigin::Center), {2.0F, 0.0F});
    EXPECT_EQ(editor::gizmoOriginOf(world_, {noPosition}, GizmoOrigin::Pivot), std::nullopt);
    EXPECT_EQ(editor::gizmoOriginOf(world_, {}, GizmoOrigin::Center), std::nullopt);
}

TEST(TransformGizmo, AMoveAddsTheSameWorldOffsetToEachTarget) {
    const std::vector<GizmoPose> poses = editor::moveTargets(
        {rootAt({0.0F, 0.0F}), rootAt({3.0F, -1.0F}, 1.0F)}, {1.5F, 2.0F}, {}, false, 1.0F);
    ASSERT_EQ(poses.size(), 2U);
    expectNear(poses[0].worldPosition, {1.5F, 2.0F});
    expectNear(poses[1].worldPosition, {4.5F, 1.0F});
    EXPECT_FLOAT_EQ(poses[1].worldRotationRadians, 1.0F); // unchanged
}

TEST(TransformGizmo, AnAxisHandleMovesAlongItsAxisOnly) {
    const std::vector<GizmoPose> poses =
        editor::moveTargets({rootAt({0.0F, 0.0F})}, {1.5F, 2.0F}, {true, false}, false, 1.0F);
    expectNear(poses[0].worldPosition, {1.5F, 0.0F});
}

TEST(TransformGizmo, SnappingRoundsMovedAxesToTheNearestGridStep) {
    // srs.fr.19.12, including negative positions and a step other than 1.
    std::vector<GizmoPose> poses =
        editor::moveTargets({rootAt({0.0F, 0.3F})}, {-1.6F, -1.4F}, {}, true, 1.0F);
    expectNear(poses[0].worldPosition, {-2.0F, -1.0F});

    poses = editor::moveTargets({rootAt({0.0F, 0.3F})}, {1.3F, 0.0F}, {true, false}, true, 0.5F);
    expectNear(poses[0].worldPosition, {1.5F, 0.3F}); // y was not moved, so it is not snapped

    poses = editor::moveTargets({rootAt({0.2F, 0.0F})}, {1.0F, 0.0F}, {}, false, 1.0F);
    expectNear(poses[0].worldPosition, {1.2F, 0.0F}); // snapping off
}

TEST(TransformGizmo, PivotRotationTurnsEachTargetInPlace) {
    const std::vector<GizmoPose> poses =
        editor::rotateTargets({rootAt({2.0F, 0.0F}), rootAt({0.0F, 1.0F}, 0.5F)}, {0.0F, 0.0F},
                              halfTurn / 2.0F, GizmoOrigin::Pivot);
    expectNear(poses[0].worldPosition, {2.0F, 0.0F});
    EXPECT_NEAR(poses[0].worldRotationRadians, halfTurn / 2.0F, tolerance);
    EXPECT_NEAR(poses[1].worldRotationRadians, 0.5F + halfTurn / 2.0F, tolerance);
}

TEST(TransformGizmo, CenterRotationTurnsTheSelectionAboutTheOrigin) {
    const std::vector<GizmoPose> poses =
        editor::rotateTargets({rootAt({3.0F, 1.0F}), rootAt({1.0F, 1.0F})}, {2.0F, 1.0F},
                              halfTurn / 2.0F, GizmoOrigin::Center);
    expectNear(poses[0].worldPosition, {2.0F, 2.0F});
    expectNear(poses[1].worldPosition, {2.0F, 0.0F});
    EXPECT_NEAR(poses[0].worldRotationRadians, halfTurn / 2.0F, tolerance);
}

TEST(TransformGizmo, PivotScaleChangesEachTargetsOwnScale) {
    const std::vector<GizmoPose> poses =
        editor::scaleTargets({rootAt({2.0F, 0.0F}, 0.0F, {1.0F, -3.0F})}, {0.0F, 0.0F},
                             {2.0F, 0.5F}, GizmoOrigin::Pivot);
    expectNear(poses[0].worldPosition, {2.0F, 0.0F});
    expectNear(poses[0].localScale, {2.0F, -1.5F});
}

TEST(TransformGizmo, CenterScaleAlsoSpreadsThePositionsFromTheOrigin) {
    const std::vector<GizmoPose> poses =
        editor::scaleTargets({rootAt({3.0F, 1.0F}), rootAt({1.0F, -1.0F})}, {2.0F, 0.0F},
                             {2.0F, 3.0F}, GizmoOrigin::Center);
    expectNear(poses[0].worldPosition, {4.0F, 3.0F});
    expectNear(poses[1].worldPosition, {0.0F, -3.0F});
    expectNear(poses[1].localScale, {2.0F, 3.0F});
}

TEST(TransformGizmo, TheLocalPositionPutsAChildWhereThePoseSays) {
    // A child of a rotated, scaled parent ends up at the pose's world position and rotation.
    GizmoTarget child;
    child.parent = engine::WorldTransform{{5.0F, 1.0F}, halfTurn / 2.0F, {2.0F, 2.0F}};
    child.local = engine::PositionComponent{1.0F, 0.0F, 0.0F, 1.0F, 1.0F};
    child.world = engine::compose(child.parent, child.local);

    const GizmoPose pose{{7.0F, 4.0F}, 1.0F, {3.0F, 1.0F}};
    const engine::PositionComponent local = editor::localPositionFor(child, pose);
    const engine::WorldTransform back = engine::compose(child.parent, local);
    expectNear(back.position, pose.worldPosition);
    EXPECT_NEAR(back.rotationRadians, pose.worldRotationRadians, tolerance);
    EXPECT_FLOAT_EQ(local.scaleX, 3.0F);
    EXPECT_FLOAT_EQ(local.scaleY, 1.0F);
}

TEST(TransformGizmo, MoveHandlesAreTheCentreSquareAndTheTwoArrows) {
    const Vec2 o{100.0F, 100.0F};
    EXPECT_EQ(editor::hitGizmo(TransformTool::Move, o, {102.0F, 98.0F}, 1.0F),
              GizmoHandle::MoveFree);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Move, o, {150.0F, 103.0F}, 1.0F), GizmoHandle::MoveX);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Move, o, {97.0F, 40.0F}, 1.0F),
              GizmoHandle::MoveY); // y up is up on the canvas
    EXPECT_EQ(editor::hitGizmo(TransformTool::Move, o, {97.0F, 160.0F}, 1.0F), std::nullopt);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Move, o, {150.0F, 150.0F}, 1.0F), std::nullopt);
}

TEST(TransformGizmo, RotateAndScaleHandles) {
    const Vec2 o{100.0F, 100.0F};
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rotate, o, {100.0F, 170.0F}, 1.0F),
              GizmoHandle::RotateRing);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rotate, o, {100.0F, 100.0F}, 1.0F), std::nullopt);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Scale, o, {180.0F, 100.0F}, 1.0F),
              GizmoHandle::ScaleX);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Scale, o, {100.0F, 20.0F}, 1.0F),
              GizmoHandle::ScaleY);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Scale, o, {100.0F, 100.0F}, 1.0F),
              GizmoHandle::ScaleUniform);
}

// srs.fr.17.3, DEC-84.7: the Rotate handle is a knob on the ring at the entity's rotation; it
// comes before the ring, and the rest of the ring still turns the selection.
TEST(TransformGizmo, TheRotateHandleSitsOnTheRingAtTheGivenAngle) {
    const Vec2 o{100.0F, 100.0F};
    const float quarter = std::numbers::pi_v<float> / 2.0F;
    // At 0 the knob is right of the centre.
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rotate, o, {170.0F, 100.0F}, 1.0F),
              GizmoHandle::RotateHandle);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rotate, o, {176.0F, 104.0F}, 1.0F),
              GizmoHandle::RotateHandle);
    // At a quarter turn counter-clockwise it is above (the canvas has y down).
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rotate, o, {100.0F, 30.0F}, 1.0F, 0.0F, quarter),
              GizmoHandle::RotateHandle);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rotate, o, {170.0F, 100.0F}, 1.0F, 0.0F, quarter),
              GizmoHandle::RotateRing);
    // The Local axes angle does not move it.
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rotate, o, {170.0F, 100.0F}, 1.0F, quarter, 0.0F),
              GizmoHandle::RotateHandle);
    // It grows with the handle scale.
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rotate, o, {240.0F, 113.0F}, 2.0F),
              GizmoHandle::RotateHandle);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rotate, o, {100.0F, 100.0F}, 1.0F), std::nullopt);
}

TEST_F(TransformGizmoTest, TheRotateHandleFollowsTheLastSelectedEntitysRotation) {
    const EntityId p = at({0.0F, 0.0F});
    world_.get<engine::PositionComponent>(*world_.find(p)).rotationRadians = 0.25F;
    const EntityId child = at({1.0F, 0.0F});
    world_.get<engine::PositionComponent>(*world_.find(child)).rotationRadians = 0.5F;
    parent(child, p);
    const EntityId other = at({3.0F, 0.0F});

    EXPECT_NEAR(editor::rotateHandleRadians(world_, {other, child}), 0.75F, tolerance);
    EXPECT_FLOAT_EQ(editor::rotateHandleRadians(world_, {child, other}), 0.0F);
    EXPECT_FLOAT_EQ(editor::rotateHandleRadians(world_, {}), 0.0F);
}

TEST(TransformGizmo, HandlesGrowWithTheHandleScale) {
    const Vec2 o{100.0F, 100.0F};
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rotate, o, {100.0F, 240.0F}, 2.0F),
              GizmoHandle::RotateRing);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rotate, o, {170.0F, 100.0F}, 2.0F), std::nullopt);
}

TEST(TransformGizmo, OnlyMoveRotateAndScaleHaveAGizmoInThisStory) {
    // The Hand tool pans; the Rect tool's corner handles sit on the sprite (srs.fr.17.5).
    EXPECT_FALSE(editor::hasGizmo(TransformTool::Hand));
    EXPECT_FALSE(editor::hasGizmo(TransformTool::Rect));
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rect, {0.0F, 0.0F}, {0.0F, 0.0F}, 1.0F),
              std::nullopt);
    EXPECT_TRUE(editor::hasGizmo(TransformTool::Move));
    EXPECT_TRUE(editor::hasGizmo(TransformTool::Rotate));
    EXPECT_TRUE(editor::hasGizmo(TransformTool::Scale));
}

// --- US-17.1 ---

// The frame a Rect resize leaves: its sides scaled by the change of the own scale.
editor::RectFrame frameAfter(const editor::RectFrame& start, const GizmoTarget& target,
                             const GizmoPose& pose) {
    return editor::RectFrame{
        start.id, pose.worldPosition, start.rotationRadians,
        Vec2{start.halfSize.x * std::fabs(pose.localScale.x / target.local.scaleX),
             start.halfSize.y * std::fabs(pose.localScale.y / target.local.scaleY)}};
}

TEST(TransformGizmo, TogglesFlipTheOptionAndNameIt) {
    // srs.fr.17.6, 17.7
    EXPECT_EQ(editor::toggled(GizmoOrigin::Pivot), GizmoOrigin::Center);
    EXPECT_EQ(editor::toggled(GizmoOrigin::Center), GizmoOrigin::Pivot);
    EXPECT_EQ(editor::toggled(editor::GizmoAxes::Global), editor::GizmoAxes::Local);
    EXPECT_EQ(editor::toggled(editor::GizmoAxes::Local), editor::GizmoAxes::Global);
    EXPECT_STREQ(editor::labelOf(GizmoOrigin::Pivot), "Pivot");
    EXPECT_STREQ(editor::labelOf(GizmoOrigin::Center), "Center");
    EXPECT_STREQ(editor::labelOf(editor::GizmoAxes::Global), "Global");
    EXPECT_STREQ(editor::labelOf(editor::GizmoAxes::Local), "Local");
}

TEST_F(TransformGizmoTest, LocalAxesFollowTheLastSelectedEntitysWorldRotation) {
    // srs.fr.17.7, DEC-84.3: the entity's own axes, including its parent's rotation.
    const EntityId p = at({0.0F, 0.0F});
    world_.get<engine::PositionComponent>(*world_.find(p)).rotationRadians = 0.25F;
    const EntityId child = at({1.0F, 0.0F});
    world_.get<engine::PositionComponent>(*world_.find(child)).rotationRadians = 0.5F;
    parent(child, p);
    const EntityId other = at({3.0F, 0.0F});
    const EntityId noPosition = world_.idOf(world_.createEntity());

    EXPECT_NEAR(
        editor::gizmoAxesRadians(world_, {other, child, noPosition}, editor::GizmoAxes::Local),
        0.75F, tolerance);
    EXPECT_FLOAT_EQ(editor::gizmoAxesRadians(world_, {child}, editor::GizmoAxes::Global), 0.0F);
    EXPECT_FLOAT_EQ(editor::gizmoAxesRadians(world_, {noPosition}, editor::GizmoAxes::Local), 0.0F);
}

TEST(TransformGizmo, ALocalAxisMoveStaysOnTheAxis) {
    const Vec2 axis{std::cos(halfTurn / 4.0F), std::sin(halfTurn / 4.0F)}; // 45 degrees
    const std::vector<GizmoPose> poses = editor::moveAlongAxis(
        {rootAt({1.0F, 0.0F}), rootAt({0.0F, 2.0F})}, axis, 2.0F, false, 1.0F);
    ASSERT_EQ(poses.size(), 2U);
    expectNear(poses[0].worldPosition, {1.0F + std::sqrt(2.0F), std::sqrt(2.0F)});
    expectNear(poses[1].worldPosition, {std::sqrt(2.0F), 2.0F + std::sqrt(2.0F)});
}

TEST(TransformGizmo, LocalSnappingRoundsTheDistanceAlongTheAxis) {
    // DEC-84.4: whole grid steps along the axis, so an entity off the grid stays on its axis.
    const Vec2 up{0.0F, 1.0F};
    std::vector<GizmoPose> poses =
        editor::moveAlongAxis({rootAt({0.3F, 0.2F})}, up, 1.3F, true, 1.0F);
    expectNear(poses[0].worldPosition, {0.3F, 1.2F});
    poses = editor::moveAlongAxis({rootAt({0.3F, 0.2F})}, up, -0.8F, true, 0.5F);
    expectNear(poses[0].worldPosition, {0.3F, -0.8F});
    poses = editor::moveAlongAxis({rootAt({0.3F, 0.2F})}, up, 1.3F, false, 1.0F);
    expectNear(poses[0].worldPosition, {0.3F, 1.5F}); // snapping off
}

TEST(TransformGizmo, LocalCenterScaleSpreadsAlongTheTurnedAxes) {
    // Axes turned a quarter: the gizmo's X axis is world y.
    const std::vector<GizmoPose> poses =
        editor::scaleTargets({rootAt({0.0F, 1.0F}), rootAt({1.0F, 0.0F})}, {0.0F, 0.0F},
                             {2.0F, 3.0F}, GizmoOrigin::Center, halfTurn / 2.0F);
    expectNear(poses[0].worldPosition, {0.0F, 2.0F});
    expectNear(poses[1].worldPosition, {3.0F, 0.0F});
    expectNear(poses[0].localScale, {2.0F, 3.0F}); // the own scale, as on Global axes
}

TEST(TransformGizmo, HandlesTurnWithLocalAxes) {
    // srs.fr.17.7: a quarter turn puts the X arrow up and the Y arrow left on the canvas.
    const Vec2 o{100.0F, 100.0F};
    const float quarter = halfTurn / 2.0F;
    EXPECT_EQ(editor::hitGizmo(TransformTool::Move, o, {103.0F, 50.0F}, 1.0F, quarter),
              GizmoHandle::MoveX);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Move, o, {50.0F, 97.0F}, 1.0F, quarter),
              GizmoHandle::MoveY);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Move, o, {150.0F, 100.0F}, 1.0F, quarter),
              std::nullopt);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Scale, o, {100.0F, 20.0F}, 1.0F, quarter),
              GizmoHandle::ScaleX);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Scale, o, {20.0F, 100.0F}, 1.0F, quarter),
              GizmoHandle::ScaleY);
}

TEST_F(TransformGizmoTest, TheRectFrameIsTheLastSelectedEntitysDisplayedSprite) {
    const auto lookup = [](engine::AssetId) { return std::optional<Vec2>(Vec2{64.0F, 32.0F}); };
    const engine::rendering::SceneOrder order;
    const EntityId first = at({9.0F, 9.0F});
    const EntityId shown = at({1.0F, 2.0F});
    for (const EntityId id : {first, shown}) {
        world_.add<engine::SpriteComponent>(*world_.find(id), engine::SpriteComponent{});
    }
    engine::PositionComponent& p = world_.get<engine::PositionComponent>(*world_.find(shown));
    p.rotationRadians = 0.3F;
    p.scaleX = 2.0F;
    p.scaleY = -1.0F;
    const EntityId noSprite = at({0.0F, 0.0F});

    const std::optional<editor::RectFrame> frame =
        editor::rectFrameOf(world_, order, {first, shown}, lookup);
    ASSERT_TRUE(frame.has_value());
    EXPECT_EQ(frame->id, shown);
    expectNear(frame->centre, {1.0F, 2.0F});
    EXPECT_NEAR(frame->rotationRadians, 0.3F, tolerance);
    expectNear(frame->halfSize, {2.0F, 0.5F}); // 64 x 32 pixels, 32 a meter, |scale| 2 x 1
    // DEC-84.1: no handles when the last selected entity has no sprite, or nothing is selected.
    EXPECT_EQ(editor::rectFrameOf(world_, order, {shown, noSprite}, lookup), std::nullopt);
    EXPECT_EQ(editor::rectFrameOf(world_, order, {}, lookup), std::nullopt);
}

TEST(TransformGizmo, ARectCornerFollowsThePointerWhileTheOppositeStays) {
    // srs.fr.17.5 on a 2 m square at the origin.
    const GizmoTarget target = rootAt({0.0F, 0.0F});
    const editor::RectFrame frame{EntityId{1}, {0.0F, 0.0F}, 0.0F, {1.0F, 1.0F}};
    const GizmoPose pose =
        editor::rectResize(target, frame, GizmoHandle::RectUpperRight, {3.0F, 2.0F});
    expectNear(pose.worldPosition, {1.0F, 0.5F});
    expectNear(pose.localScale, {2.0F, 1.5F});
    EXPECT_FLOAT_EQ(pose.worldRotationRadians, 0.0F);
    const std::array<Vec2, 4> corners = editor::rectCorners(frameAfter(frame, target, pose));
    expectNear(corners[0], {-1.0F, -1.0F}); // the opposite corner stays
    expectNear(corners[2], {3.0F, 2.0F});   // the dragged corner is at the pointer
}

TEST(TransformGizmo, ARotatedMirroredRectResizesOnItsOwnAxes) {
    // A quarter turn and a mirrored own x: the sprite's own axes still decide the corners.
    const float quarter = halfTurn / 2.0F;
    const GizmoTarget target = rootAt({2.0F, 1.0F}, quarter, {-1.0F, 2.0F});
    const editor::RectFrame frame{EntityId{1}, {2.0F, 1.0F}, quarter, {0.5F, 1.0F}};
    const std::array<Vec2, 4> before = editor::rectCorners(frame);
    const Vec2 pointer{before[1].x - 1.0F, before[1].y + 0.5F}; // the lower right corner moved

    const GizmoPose pose = editor::rectResize(target, frame, GizmoHandle::RectLowerRight, pointer);
    const std::array<Vec2, 4> after = editor::rectCorners(frameAfter(frame, target, pose));
    expectNear(after[3], before[3]); // upper left, the opposite corner
    expectNear(after[1], pointer);
    EXPECT_LT(pose.localScale.x, 0.0F); // still mirrored
    EXPECT_GT(pose.localScale.y, 0.0F);
    EXPECT_NEAR(pose.worldRotationRadians, quarter, tolerance);
}

TEST(TransformGizmo, ARectNeverCollapsesOrMirrors) {
    // DEC-84.2: dragged past the opposite corner, each side keeps 1 % of its length.
    const GizmoTarget target = rootAt({0.0F, 0.0F}, 0.0F, {3.0F, 1.0F});
    const editor::RectFrame frame{EntityId{1}, {0.0F, 0.0F}, 0.0F, {1.0F, 1.0F}};
    const GizmoPose pose =
        editor::rectResize(target, frame, GizmoHandle::RectUpperRight, {-5.0F, -5.0F});
    expectNear(pose.localScale, {0.03F, 0.01F});
    const std::array<Vec2, 4> corners = editor::rectCorners(frameAfter(frame, target, pose));
    expectNear(corners[0], {-1.0F, -1.0F});
    expectNear(corners[2], {-0.98F, -0.98F});
}

TEST(TransformGizmo, RectCornerHandles) {
    const std::array<Vec2, 4> corners{Vec2{100.0F, 200.0F}, Vec2{200.0F, 200.0F},
                                      Vec2{200.0F, 100.0F}, Vec2{100.0F, 100.0F}};
    EXPECT_EQ(editor::hitRectCorner(corners, {104.0F, 196.0F}, 1.0F), GizmoHandle::RectLowerLeft);
    EXPECT_EQ(editor::hitRectCorner(corners, {200.0F, 200.0F}, 1.0F), GizmoHandle::RectLowerRight);
    EXPECT_EQ(editor::hitRectCorner(corners, {195.0F, 105.0F}, 1.0F), GizmoHandle::RectUpperRight);
    EXPECT_EQ(editor::hitRectCorner(corners, {100.0F, 100.0F}, 1.0F), GizmoHandle::RectUpperLeft);
    EXPECT_EQ(editor::hitRectCorner(corners, {150.0F, 150.0F}, 1.0F), std::nullopt);
    EXPECT_EQ(editor::hitRectCorner(corners, {115.0F, 100.0F}, 1.0F), std::nullopt);
    EXPECT_EQ(editor::hitRectCorner(corners, {115.0F, 100.0F}, 2.0F), GizmoHandle::RectUpperLeft);
}

} // namespace
