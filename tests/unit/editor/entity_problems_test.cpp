// The error badge of a Hierarchy row and the Inspector's warning (US-18.3; srs.fr.18.14, 18.15).
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "editor/editor_types.hpp"
#include "editor/entity_problems.hpp"
#include "editor/hierarchy_panel.hpp"
#include "editor/inspector.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace {

using Problems = std::vector<std::string>;

class EntityProblemsTest : public testing::Test {
protected:
    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
    engine::Entity entity_ = world_.createEntity(engine::EntityId{1});
};

TEST_F(EntityProblemsTest, EachProblemNamesItsComponent) {
    EXPECT_EQ(editor::entityProblems(world_, entity_), Problems{});

    world_.addMissingComponent(entity_, {"PatrolPath", "{}"});
    world_.add(entity_, engine::RigidBodyComponent{}); // srs.fr.3.34
    engine::UnlockableComponent unlockable;
    world_.add(entity_, unlockable);
    const Problems expected{
        "Patrol Path: this component type is missing",
        "Rigid Body: needs Position",
        "Rigid Body: needs Velocity",
        "Rigid Body: needs Box Collider or Circle Collider or Polygon Collider",
        "Unlockable: needs Position",
        "Unlockable: no required item",
    };
    EXPECT_EQ(editor::entityProblems(world_, entity_), expected);

    world_.add(entity_, engine::PositionComponent{});
    world_.add(entity_, engine::VelocityComponent{});
    world_.add(entity_, engine::CircleColliderComponent{});
    world_.get<engine::UnlockableComponent>(entity_).requiredItem = engine::assetIdFromName("Key");
    EXPECT_EQ(editor::entityProblems(world_, entity_),
              Problems{"Patrol Path: this component type is missing"});
}

TEST_F(EntityProblemsTest, TheRowAndTheInspectorShowThem) {
    world_.addMissingComponent(entity_, {"PatrolPath", "{}"});
    const Problems expected{"Patrol Path: this component type is missing"};
    const editor::HierarchyView view = editor::HierarchyPanelModel().build(world_, "Level1");
    ASSERT_EQ(view.rows.size(), 1U);
    EXPECT_EQ(view.rows[0].problems, expected);
    const auto header = editor::buildEntityHeader(world_, {engine::EntityId{1}});
    ASSERT_TRUE(header.has_value());
    EXPECT_EQ(header->problems, expected);
}

} // namespace
