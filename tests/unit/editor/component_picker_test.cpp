// Adding components without a window (US-22.5, srs.fr.22.47 to 22.55): the Component menu's
// categories, the Add Component picker's rows, search, categories, highlight and choices, and
// adding a component to several entities.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "editor/component_picker.hpp"
#include "editor/editor_types.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/game/standard_types.hpp"

namespace {

using editor::ComponentCategory;
using editor::ComponentChoice;
using editor::ComponentPickerModel;
using engine::Entity;
using engine::EntityId;

// A project-script component (US-2.7), for the picker's Custom category.
struct HealthComponent {
    static constexpr std::string_view typeName = "Health";
    float maxHp = 30.0F;
};

engine::TypeRegistry typesWithHealth() {
    engine::TypeRegistry types;
    engine::registerStandardComponents(types);
    types.component<HealthComponent>()
        .describe("Hit points of the entity.")
        .field("maxHp", &HealthComponent::maxHp, engine::Unit::None, "Most hit points");
    types.finalize();
    return types;
}

std::vector<std::string> labelsOf(const std::vector<ComponentPickerModel::Row>& rows) {
    std::vector<std::string> labels;
    for (const ComponentPickerModel::Row& row : rows) {
        labels.push_back(row.label + (row.enabled ? "" : " (disabled)"));
    }
    return labels;
}

class ComponentPickerTest : public testing::Test {
protected:
    Entity entity(std::uint64_t id, const std::string& name) {
        const Entity e = world_.createEntity(EntityId{id});
        (void)world_.get<engine::NameComponent>(e).name.assign(name);
        return e;
    }

    std::vector<engine::TypeId> orderOf(std::uint64_t id) {
        return world_.componentOrder(*world_.find(EntityId{id}));
    }

    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
    std::vector<ComponentCategory> catalog_ = editor::componentCatalog(types_);
};

// srs.fr.22.53: the menu's categories and components, in order; Audio Source and Inventory come
// with their own stories and have no type yet. Tag is not a component.
TEST_F(ComponentPickerTest, MenuCategories_FollowTheRequirementOrder) {
    const std::vector<ComponentCategory> categories = editor::componentMenuCategories(types_);

    std::vector<std::string> names;
    for (const ComponentCategory& category : categories) {
        std::string line = category.name + ":";
        for (const ComponentChoice& choice : category.components) {
            line += " " + choice.label + (choice.type ? "" : "*");
        }
        names.push_back(line);
    }
    EXPECT_EQ(names, (std::vector<std::string>{
                         "Core: Position Velocity",
                         "Rendering: Sprite Camera",
                         "Audio: Audio Source*",
                         "Physics: RigidBody Box Collider Circle Collider Polygon Collider",
                         "Input: Player Input",
                         "Gameplay: Inventory* Collectible Unlockable Objective",
                     }));
    // srs.fr.22.50: each built component carries its semantic description.
    EXPECT_FALSE(categories[3].components[1].description.empty());
}

// The standard types give no Custom category; InputState, a runtime-only type, is never listed.
TEST_F(ComponentPickerTest, Catalog_WithStandardTypes_HasNoCustomCategory) {
    ASSERT_EQ(catalog_.size(), 6U);
    for (const ComponentCategory& category : catalog_) {
        for (const ComponentChoice& choice : category.components) {
            EXPECT_NE(choice.typeName, "InputState");
        }
    }
}

// DEC-101.1: a project-script component is listed under Custom with its description.
TEST_F(ComponentPickerTest, Catalog_WithProjectTypes_ListsThemUnderCustom) {
    const engine::TypeRegistry types = typesWithHealth();

    const std::vector<ComponentCategory> catalog = editor::componentCatalog(types);

    ASSERT_EQ(catalog.size(), 7U);
    EXPECT_EQ(catalog.back().name, "Custom");
    ASSERT_EQ(catalog.back().components.size(), 1U);
    EXPECT_EQ(catalog.back().components[0].label, "Health");
    EXPECT_EQ(catalog.back().components[0].description, "Hit points of the entity.");
}

// srs.fr.22.47, 22.49: the picker opens on the categories; a category lists its components and
// Back returns to the category list.
TEST_F(ComponentPickerTest, Picker_OpensOnCategoriesAndBrowsesOne) {
    entity(1, "Player");
    ComponentPickerModel picker;
    picker.open({EntityId{1}});

    EXPECT_TRUE(picker.isOpen());
    EXPECT_EQ(
        labelsOf(picker.rows(world_, catalog_)),
        (std::vector<std::string>{"Core", "Rendering", "Audio", "Physics", "Input", "Gameplay"}));
    EXPECT_FALSE(picker.canGoBack());

    const ComponentPickerModel::Choice choice = picker.choose(picker.rows(world_, catalog_)[3]);

    EXPECT_EQ(choice.category, "Physics");
    EXPECT_FALSE(choice.component.has_value());
    EXPECT_TRUE(picker.isOpen());
    EXPECT_TRUE(picker.canGoBack());
    EXPECT_EQ(labelsOf(picker.rows(world_, catalog_)),
              (std::vector<std::string>{"RigidBody", "Box Collider", "Circle Collider",
                                        "Polygon Collider"}));

    picker.back();
    EXPECT_EQ(picker.rows(world_, catalog_).size(), 6U);
}

// srs.fr.22.48: the search lists the components of every category whose names contain the text,
// ignoring case, and an empty search goes back.
TEST_F(ComponentPickerTest, Search_ListsMatchingComponentsFromEveryCategory) {
    entity(1, "Player");
    ComponentPickerModel picker;
    picker.open({EntityId{1}});

    picker.setSearch("COLL");
    EXPECT_EQ(labelsOf(picker.rows(world_, catalog_)),
              (std::vector<std::string>{"Box Collider", "Circle Collider", "Polygon Collider",
                                        "Collectible"}));
    EXPECT_FALSE(picker.canGoBack());

    picker.setSearch("boxcoll"); // the registered name matches too
    EXPECT_EQ(labelsOf(picker.rows(world_, catalog_)), (std::vector<std::string>{"Box Collider"}));

    picker.setSearch("zzz");
    EXPECT_TRUE(picker.rows(world_, catalog_).empty());
    EXPECT_EQ(picker.highlighted(0), -1);

    picker.setSearch("");
    EXPECT_EQ(picker.rows(world_, catalog_).size(), 6U);
}

// srs.fr.22.52: components the entity already has are disabled, and so are those not built yet;
// choosing a disabled one does nothing.
TEST_F(ComponentPickerTest, Rows_DisableComponentsTheEntityHasOrThatAreNotBuilt) {
    const Entity player = entity(1, "Player");
    world_.add(player, engine::PositionComponent{});
    ComponentPickerModel picker;
    picker.open({EntityId{1}});
    picker.openCategory("Core");

    const std::vector<ComponentPickerModel::Row> rows = picker.rows(world_, catalog_);
    EXPECT_EQ(labelsOf(rows), (std::vector<std::string>{"Position (disabled)", "Velocity"}));

    const ComponentPickerModel::Choice none = picker.choose(rows[0]);
    EXPECT_FALSE(none.component.has_value());
    EXPECT_TRUE(picker.isOpen());

    picker.openCategory("Audio");
    EXPECT_EQ(labelsOf(picker.rows(world_, catalog_)),
              (std::vector<std::string>{"Audio Source (disabled)"}));
}

// With several entities, a component is disabled only when every one of them has it.
TEST_F(ComponentPickerTest, Rows_ForSeveralEntities_EnableWhatOneOfThemLacks) {
    const Entity a = entity(1, "A");
    const Entity b = entity(2, "B");
    world_.add(a, engine::PositionComponent{});
    world_.add(b, engine::PositionComponent{});
    world_.add(a, engine::VelocityComponent{});
    ComponentPickerModel picker;
    picker.open({EntityId{1}, EntityId{2}});
    picker.openCategory("Core");

    EXPECT_EQ(labelsOf(picker.rows(world_, catalog_)),
              (std::vector<std::string>{"Position (disabled)", "Velocity"}));
}

// srs.fr.22.50, 22.51: the arrow keys move the highlight within the rows; choosing an enabled
// component returns it and closes the picker.
TEST_F(ComponentPickerTest, Highlight_MovesWithinRowsAndChoosingAddsAndCloses) {
    entity(1, "Player");
    ComponentPickerModel picker;
    picker.open({EntityId{1}});
    picker.setSearch("collider");
    const std::vector<ComponentPickerModel::Row> rows = picker.rows(world_, catalog_);
    ASSERT_EQ(rows.size(), 3U);

    EXPECT_EQ(picker.highlighted(rows.size()), 0);
    picker.moveHighlight(+1, rows.size());
    picker.moveHighlight(+1, rows.size());
    picker.moveHighlight(+1, rows.size());
    EXPECT_EQ(picker.highlighted(rows.size()), 2);
    picker.moveHighlight(-1, rows.size());
    EXPECT_EQ(picker.highlighted(rows.size()), 1);

    const ComponentPickerModel::Choice choice = picker.choose(rows[1]);

    ASSERT_TRUE(choice.component.has_value());
    EXPECT_EQ(choice.component->typeName, "CircleCollider");
    EXPECT_FALSE(picker.isOpen());
}

// srs.fr.22.50: the right pane shows the description, why a row is disabled, or a category's
// components.
TEST_F(ComponentPickerTest, Description_ExplainsRows) {
    const Entity player = entity(1, "Player");
    world_.add(player, engine::PositionComponent{});
    ComponentPickerModel picker;
    picker.open({EntityId{1}});

    const std::vector<ComponentPickerModel::Row> categories = picker.rows(world_, catalog_);
    EXPECT_EQ(editor::pickerDescription(categories[0], catalog_),
              "Core components: Position, Velocity.");

    picker.openCategory("Core");
    const std::vector<ComponentPickerModel::Row> rows = picker.rows(world_, catalog_);
    const std::string position = editor::pickerDescription(rows[0], catalog_);
    EXPECT_NE(position.find("Where the entity is"), std::string::npos);
    EXPECT_NE(position.find("already have this component"), std::string::npos);

    picker.openCategory("Gameplay");
    EXPECT_NE(editor::pickerDescription(picker.rows(world_, catalog_)[0], catalog_)
                  .find("not available yet"),
              std::string::npos);
}

// srs.fr.22.51, 22.54: the component is added with its default values to each entity that lacks
// it and goes last in its order; the others are skipped.
TEST_F(ComponentPickerTest, AddComponent_AddsLastAndSkipsEntitiesThatHaveIt) {
    const Entity a = entity(1, "A");
    const Entity b = entity(2, "B");
    world_.add(a, engine::BoxColliderComponent{});
    world_.add(a, engine::PositionComponent{});
    world_.setComponentOrder(
        a, std::vector<engine::TypeId>{engine::typeIdOf<engine::BoxColliderComponent>(),
                                       engine::typeIdOf<engine::PositionComponent>()});
    world_.add(b, engine::VelocityComponent{});
    const engine::TypeId velocity = engine::typeIdOf<engine::VelocityComponent>();

    const editor::AddComponentResult result =
        editor::addComponentToEntities(world_, {EntityId{1}, EntityId{2}, EntityId{99}}, velocity);

    EXPECT_EQ(result.added, std::vector<EntityId>{EntityId{1}});
    EXPECT_EQ(result.skipped, std::vector<EntityId>{EntityId{2}});
    // Registration order would put Velocity before BoxCollider; it goes to the bottom instead.
    EXPECT_EQ(orderOf(1), (std::vector<engine::TypeId>{
                              engine::typeIdOf<engine::BoxColliderComponent>(),
                              engine::typeIdOf<engine::PositionComponent>(), velocity}));
    EXPECT_EQ(world_.get<engine::VelocityComponent>(a).xMetersPerSecond, 0.0F);
}

// srs.fr.3.35: what the component needs is added too, above it, so its foldout is the last.
TEST_F(ComponentPickerTest, AddComponent_AddsWhatItNeedsJustAboveIt) {
    const Entity a = entity(1, "A");
    world_.add(a, engine::PositionComponent{});
    const engine::TypeId rigidBody = engine::typeIdOf<engine::RigidBodyComponent>();

    (void)editor::addComponentToEntities(world_, {EntityId{1}}, rigidBody);

    EXPECT_EQ(orderOf(1), (std::vector<engine::TypeId>{
                              engine::typeIdOf<engine::PositionComponent>(),
                              engine::typeIdOf<engine::VelocityComponent>(),
                              engine::typeIdOf<engine::BoxColliderComponent>(), rigidBody}));
}

// srs.fr.22.54: the Console warning names the entity and the component.
TEST_F(ComponentPickerTest, SkippedWarning_NamesEntityAndComponent) {
    entity(1, "Player");

    EXPECT_EQ(editor::skippedComponentWarning(world_, EntityId{1}, "Box Collider"),
              "Player already has a Box Collider; it was not added again.");
    EXPECT_EQ(editor::skippedComponentWarning(world_, EntityId{1}, "Objective"),
              "Player already has an Objective; it was not added again.");
}

// canAddComponent: built, and at least one existing entity lacks it.
TEST_F(ComponentPickerTest, CanAddComponent_NeedsATypeAndAnEntityThatLacksIt) {
    const Entity a = entity(1, "A");
    world_.add(a, engine::PositionComponent{});
    const std::vector<ComponentCategory> menu = editor::componentMenuCategories(types_);
    const ComponentChoice& position = menu[0].components[0];
    const ComponentChoice& audio = menu[2].components[0];

    EXPECT_FALSE(editor::canAddComponent(world_, {EntityId{1}}, position));
    EXPECT_FALSE(editor::canAddComponent(world_, {EntityId{99}}, menu[0].components[1]));
    EXPECT_TRUE(editor::canAddComponent(world_, {EntityId{1}}, menu[0].components[1]));
    EXPECT_FALSE(editor::canAddComponent(world_, {EntityId{1}}, audio));
}

} // namespace
