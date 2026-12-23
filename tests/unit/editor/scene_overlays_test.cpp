// The Scene view's overlay choices (US-19.3; srs.fr.19.13, 19.14).
#include <vector>

#include <gtest/gtest.h>

#include "editor/editor_types.hpp"
#include "editor/scene_overlays.hpp"
#include "editor/transform_gizmo.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"

namespace {

using engine::EntityId;
using engine::Vec2;
using engine::rendering::SceneOrder;

TEST(GridStepTest, OnlyAFiniteNumberAboveZeroIsAStep) {
    EXPECT_EQ(editor::parseGridStep("0.5"), 0.5F);
    EXPECT_EQ(editor::parseGridStep(" 2 "), 2.0F);
    for (const char* text : {"", " ", "0", "-1", "abc", "1x", "1 2", "0,5", "inf", "nan", "1e99"}) {
        EXPECT_FALSE(editor::parseGridStep(text)) << '"' << text << '"';
    }
}

TEST(GridStepTest, ATinyStepKeepsAMovedEntityFinite) {
    editor::GizmoTarget target;
    target.id = EntityId{1};
    const auto poses = editor::moveTargets({target}, Vec2{1000.0F, 0.0F},
                                           editor::MoveAxes{true, false}, true, 1e-38F);
    ASSERT_EQ(poses.size(), 1U);
    EXPECT_FLOAT_EQ(poses[0].worldPosition.x, 1000.0F);
}

class SceneOverlaysTest : public testing::Test {
protected:
    SceneOverlaysTest() {
        for (const std::uint64_t id : {1U, 2U}) {
            const engine::Entity e = world_.createEntity(EntityId{id});
            world_.add(e, engine::PositionComponent{1.0F, 2.0F});
            world_.add(e, engine::VelocityComponent{id == 1 ? 3.0F : 0.0F, 0.0F});
        }
    }
    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
};

TEST_F(SceneOverlaysTest, VelocityArrow_ReachesWhereTheEntityIsInASecond) {
    const auto lines = editor::velocityArrows(world_, SceneOrder{});
    ASSERT_EQ(lines.size(), 3U); // entity 1's shaft and head; entity 2 stands still
    EXPECT_EQ(lines[0].fromMeters, (Vec2{1.0F, 2.0F}));
    EXPECT_EQ(lines[0].toMeters, (Vec2{4.0F, 2.0F}));
    EXPECT_EQ(lines[1].fromMeters, lines[0].toMeters);
    EXPECT_FLOAT_EQ(lines[1].toMeters.x, 3.75F);

    EXPECT_TRUE(
        editor::velocityArrows(world_, SceneOrder{}, [](EntityId) { return false; }).empty());
    world_.setEnabled(*world_.find(EntityId{1}), false);
    EXPECT_TRUE(editor::velocityArrows(world_, SceneOrder{}).empty());
}

TEST_F(SceneOverlaysTest, EntityIds_LabelTheShownEntities) {
    const auto labels =
        editor::entityIdLabels(world_, SceneOrder{}, [](EntityId id) { return id == EntityId{2}; });
    ASSERT_EQ(labels.size(), 1U);
    EXPECT_EQ(labels[0].text, "2");
    EXPECT_EQ(labels[0].worldMeters, (Vec2{1.0F, 2.0F}));
}

} // namespace
