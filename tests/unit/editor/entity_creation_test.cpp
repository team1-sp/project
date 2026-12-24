// Entity menu creation tests (US-21.1; srs.fr.21.1 to 21.7 and 21.13). They use the window-free
// creation functions, so they need neither raylib nor Dear ImGui.
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "editor/editor_types.hpp"
#include "editor/entity_creation.hpp"
#include "editor/entity_navigation.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/world.hpp"

namespace {

using editor::NewEntityKind;
using editor::Placement;
using engine::EntityId;

constexpr engine::AssetId scene = engine::assetIdFromName("Assets/Level.scene");

class EntityCreationTest : public testing::Test {
protected:
    // A new entity of `kind` at `placement`, created as the Editor does.
    engine::Entity create(NewEntityKind kind, const Placement& placement = {}) {
        const engine::Entity e = world_.createEntity(EntityId{nextId_++});
        world_.get<engine::EntityInfoComponent>(e).sourceScene = scene;
        editor::buildNewEntity(world_, world_.idOf(e), kind, placement);
        return e;
    }

    // The type names of `e`'s components that are not built in, in registration order.
    std::vector<std::string_view> componentsOf(engine::Entity e) const {
        std::vector<std::string_view> names;
        world_.forEachComponent(e, [&](const engine::ComponentTypeInfo& info, const void*) {
            if (info.name != "Name" && info.name != "EntityInfo" && info.name != "Hierarchy") {
                names.push_back(info.name);
            }
        });
        return names;
    }

    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
    std::uint64_t nextId_ = 1;
};

} // namespace

// srs.fr.21.1 to 21.6: each item adds exactly the components its requirement names, plus the
// Velocity every RigidBody requires (srs.fr.3.34).
TEST_F(EntityCreationTest, MenuItems_AddTheirComponents) {
    using Names = std::vector<std::string_view>;
    EXPECT_EQ(componentsOf(create(NewEntityKind::Empty)), Names{"Position"});
    EXPECT_EQ(componentsOf(create(NewEntityKind::Sprite)), (Names{"Position", "Sprite"}));
    EXPECT_EQ(componentsOf(create(NewEntityKind::Box)),
              (Names{"Position", "Velocity", "RigidBody", "BoxCollider", "Sprite"}));
    EXPECT_EQ(componentsOf(create(NewEntityKind::Circle)),
              (Names{"Position", "Velocity", "RigidBody", "CircleCollider", "Sprite"}));
    EXPECT_EQ(componentsOf(create(NewEntityKind::Polygon)),
              (Names{"Position", "Velocity", "RigidBody", "PolygonCollider", "Sprite"}));
    EXPECT_EQ(componentsOf(create(NewEntityKind::Camera)), (Names{"Position", "Camera"}));
}

TEST_F(EntityCreationTest, NewEntity_IsNamedAfterItsItem) {
    EXPECT_EQ(world_.get<engine::NameComponent>(create(NewEntityKind::Empty)).name.view(),
              "Entity");
    EXPECT_EQ(world_.get<engine::NameComponent>(create(NewEntityKind::Circle)).name.view(),
              "Circle");
    EXPECT_EQ(world_.get<engine::NameComponent>(create(NewEntityKind::DemoPlayer)).name.view(),
              "Player");
}

// srs.fr.21.7: the Demo items create the reference scenario's roles.
TEST_F(EntityCreationTest, DemoItems_CreateTheirGameplayRoles) {
    const engine::Entity player = create(NewEntityKind::DemoPlayer);
    EXPECT_TRUE(world_.has<engine::PlayerInputComponent>(player));
    EXPECT_TRUE(world_.has<engine::InventoryComponent>(player)); // srs.fr.3.34
    const auto& body = world_.get<engine::RigidBodyComponent>(player);
    EXPECT_EQ(body.bodyType, engine::RigidBodyType::Dynamic);
    EXPECT_EQ(body.gravityScale, 0.0f);
    EXPECT_TRUE(body.fixedRotation);

    // srs.fr.12.14: an obstacle is tagged Obstacle, has a collider and no RigidBody.
    const engine::Entity obstacle = create(NewEntityKind::DemoObstacle);
    EXPECT_EQ(world_.get<engine::EntityInfoComponent>(obstacle).tag, engine::TagId{1});
    EXPECT_TRUE(world_.has<engine::BoxColliderComponent>(obstacle));
    EXPECT_FALSE(world_.has<engine::RigidBodyComponent>(obstacle));

    // The Collectible carries the item the Unlockable needs.
    const engine::Entity collectible = create(NewEntityKind::DemoCollectible);
    const engine::Entity unlockable = create(NewEntityKind::DemoUnlockable);
    EXPECT_TRUE(world_.get<engine::CircleColliderComponent>(collectible).isSensor);
    EXPECT_EQ(world_.get<engine::CollectibleComponent>(collectible).itemId, editor::demoItem());
    EXPECT_EQ(world_.get<engine::UnlockableComponent>(unlockable).requiredItem, editor::demoItem());
    EXPECT_NE(editor::demoItem(), engine::noAsset);

    const engine::Entity objective = create(NewEntityKind::DemoObjective);
    EXPECT_TRUE(world_.has<engine::ObjectiveComponent>(objective));
    EXPECT_TRUE(world_.get<engine::BoxColliderComponent>(objective).isSensor);
}

TEST_F(EntityCreationTest, Placement_SetsParentAndLocalPosition) {
    const engine::Entity parent = create(NewEntityKind::Empty);
    const engine::Entity child =
        create(NewEntityKind::Sprite, {world_.idOf(parent), engine::Vec2{}});
    const engine::Entity root = create(NewEntityKind::Box, {engine::noEntity, {3.0f, -2.0f}});

    EXPECT_EQ(world_.get<engine::HierarchyComponent>(child).parent, world_.idOf(parent));
    EXPECT_EQ(world_.get<engine::PositionComponent>(child).xMeters, 0.0f);
    EXPECT_EQ(world_.get<engine::HierarchyComponent>(root).parent, engine::noEntity);
    EXPECT_EQ(world_.get<engine::PositionComponent>(root).xMeters, 3.0f);
    EXPECT_EQ(world_.get<engine::PositionComponent>(root).yMeters, -2.0f);
}

// srs.fr.21.13: one selected entity of the active scene becomes the parent at local zero.
TEST_F(EntityCreationTest, MenuPlacement_OneSelectedSceneEntity_IsChildAtZero) {
    const engine::Entity parent = create(NewEntityKind::Empty);
    editor::EntityNavigation selection;
    selection.selectEntities({world_.idOf(parent)});

    const Placement placement =
        editor::entityMenuPlacement(world_, selection, scene, engine::Vec2{5.0f, 6.0f});

    EXPECT_EQ(placement, (Placement{world_.idOf(parent), engine::Vec2{}}));
}

// srs.fr.21.13: no selection, several selected entities or one from another scene give the scene
// root at the centre of the Scene view.
TEST_F(EntityCreationTest, MenuPlacement_OtherwiseSceneRootAtViewCentre) {
    const engine::Entity a = create(NewEntityKind::Empty);
    const engine::Entity b = create(NewEntityKind::Empty);
    const engine::Vec2 centre{5.0f, 6.0f};
    const Placement atCentre{engine::noEntity, centre};
    editor::EntityNavigation selection;

    EXPECT_EQ(editor::entityMenuPlacement(world_, selection, scene, centre), atCentre);
    selection.selectEntities({world_.idOf(a), world_.idOf(b)});
    EXPECT_EQ(editor::entityMenuPlacement(world_, selection, scene, centre), atCentre);
    selection.selectEntities({world_.idOf(a)});
    EXPECT_EQ(editor::entityMenuPlacement(world_, selection,
                                          engine::assetIdFromName("Assets/Other.scene"), centre),
              atCentre);
}
