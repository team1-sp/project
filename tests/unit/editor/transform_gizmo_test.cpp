// The Scene view's gizmo: targets, origin, move, rotate, scale and handles (US-19.2;
// srs.fr.19.10, 19.12).
#include <cmath>
#include <numbers>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "editor/transform_gizmo.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/transform.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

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

TEST(TransformGizmo, HandlesGrowWithTheHandleScale) {
    const Vec2 o{100.0F, 100.0F};
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rotate, o, {240.0F, 100.0F}, 2.0F),
              GizmoHandle::RotateRing);
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rotate, o, {170.0F, 100.0F}, 2.0F), std::nullopt);
}

TEST(TransformGizmo, OnlyMoveRotateAndScaleHaveAGizmoInThisStory) {
    // The Hand tool pans; the Rect tool's handles come with US-17.1 (srs.fr.17.5).
    EXPECT_FALSE(editor::hasGizmo(TransformTool::Hand));
    EXPECT_FALSE(editor::hasGizmo(TransformTool::Rect));
    EXPECT_EQ(editor::hitGizmo(TransformTool::Rect, {0.0F, 0.0F}, {0.0F, 0.0F}, 1.0F),
              std::nullopt);
    EXPECT_TRUE(editor::hasGizmo(TransformTool::Move));
    EXPECT_TRUE(editor::hasGizmo(TransformTool::Rotate));
    EXPECT_TRUE(editor::hasGizmo(TransformTool::Scale));
}

} // namespace
