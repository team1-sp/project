// US-22.3 field editing in the Inspector (srs.fr.22.22 to 22.33, DEC-100.1), without a window.
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "editor/editor_types.hpp"
#include "editor/field_editing.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace {

using engine::BoxColliderComponent;
using engine::CameraComponent;
using engine::Entity;
using engine::EntityId;
using engine::FieldValue;
using engine::RigidBodyComponent;
using engine::RigidBodyType;
using engine::typeIdOf;
using engine::Vec2;

class FieldEditingTest : public testing::Test {
protected:
    Entity entity(std::uint64_t id) {
        const Entity e = world_.createEntity(EntityId{id});
        world_.add(e, engine::PositionComponent{});
        return e;
    }

    const engine::ComponentTypeInfo& typeOf(engine::TypeId type) const {
        return *types_.find(type);
    }

    std::size_t fieldIndex(engine::TypeId type, std::string_view name) const {
        const auto& fields = typeOf(type).fields;
        for (std::size_t i = 0; i < fields.size(); ++i) {
            if (fields[i].name == name) {
                return i;
            }
        }
        ADD_FAILURE() << "no field " << name;
        return 0;
    }

    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
    std::vector<EntityId> one{EntityId{1}};
    std::vector<EntityId> both{EntityId{1}, EntityId{2}};
};

} // namespace

// srs.fr.22.25: X and Y pairs share a row, shown as one number field per axis.
TEST_F(FieldEditingTest, Rows_PairXAndYFields) {
    const std::vector<editor::FieldRow> box =
        editor::fieldRows(typeOf(typeIdOf<BoxColliderComponent>()));
    std::vector<std::string> labels;
    for (const editor::FieldRow& row : box) {
        labels.push_back(row.label + (row.second ? " (X, Y)" : ""));
    }
    EXPECT_EQ(labels, (std::vector<std::string>{"Width", "Height", "Offset (X, Y)", "Friction",
                                                "Restitution", "Is sensor"}));
    const std::vector<editor::FieldRow> position =
        editor::fieldRows(typeOf(typeIdOf<engine::PositionComponent>()));
    EXPECT_EQ(position.front().label, "Position");
    EXPECT_TRUE(position.front().second.has_value());
}

// srs.fr.22.29: a static or kinematic body hides what does not apply and greys out mass.
TEST_F(FieldEditingTest, RigidBody_ShowsOnlyTheFieldsOfItsBodyType) {
    const engine::ComponentTypeInfo& type = typeOf(typeIdOf<RigidBodyComponent>());
    RigidBodyComponent body{};
    const auto stateOf = [&](std::string_view name) {
        return editor::fieldState(type, type.fields[fieldIndex(type.id, name)], &body);
    };
    body.bodyType = RigidBodyType::Dynamic;
    EXPECT_EQ(stateOf("mass"), editor::FieldState::Shown);
    EXPECT_EQ(stateOf("gravityScale"), editor::FieldState::Shown);

    body.bodyType = RigidBodyType::Static;
    EXPECT_EQ(stateOf("bodyType"), editor::FieldState::Shown);
    EXPECT_EQ(stateOf("mass"), editor::FieldState::Greyed);
    EXPECT_EQ(stateOf("gravityScale"), editor::FieldState::Hidden);
    EXPECT_EQ(stateOf("fixedRotation"), editor::FieldState::Hidden);
    body.bodyType = RigidBodyType::Kinematic;
    EXPECT_EQ(stateOf("linearDamping"), editor::FieldState::Hidden);
}

// srs.fr.22.22, 22.24, 22.56: a valid value is stored; an invalid one changes nothing.
TEST_F(FieldEditingTest, SetField_StoresValidValuesAndRefusesOthers) {
    const Entity e = entity(1);
    world_.add(e, BoxColliderComponent{});
    const engine::TypeId box = typeIdOf<BoxColliderComponent>();

    EXPECT_TRUE(editor::setFieldValue(world_, one, box, fieldIndex(box, "width"), 2.5F).changed);
    EXPECT_EQ(world_.get<BoxColliderComponent>(e).widthMeters, 2.5F);

    const editor::FieldEdit tooSmall =
        editor::setFieldValue(world_, one, box, fieldIndex(box, "width"), 0.0F);
    EXPECT_FALSE(tooSmall.changed);
    EXPECT_EQ(tooSmall.problem, "Width must be 0.001 m or more");
    EXPECT_EQ(world_.get<BoxColliderComponent>(e).widthMeters, 2.5F);

    EXPECT_TRUE(editor::setFieldValue(world_, one, box, fieldIndex(box, "restitution"), 1.5F)
                    .problem.has_value());
    EXPECT_TRUE(editor::setFieldValue(world_, one, box, fieldIndex(box, "friction"),
                                      std::numeric_limits<float>::infinity())
                    .problem.has_value());
}

TEST_F(FieldEditingTest, Mass_HasItsRangeOnlyOnADynamicBody) {
    const Entity e = entity(1);
    world_.add(e, RigidBodyComponent{});
    const engine::TypeId body = typeIdOf<RigidBodyComponent>();
    const std::size_t mass = fieldIndex(body, "mass");
    EXPECT_EQ(editor::setFieldValue(world_, one, body, mass, 2'000'000.0F).problem,
              "Mass must be from 0.001 to 1 000 000 kg");
    world_.get<RigidBodyComponent>(e).bodyType = RigidBodyType::Static;
    EXPECT_FALSE(editor::setFieldValue(world_, one, body, mass, 2'000'000.0F).problem);
}

// srs.fr.22.56: a mass that a static body may hold doesn't get into a dynamic one.
TEST_F(FieldEditingTest, BodyType_BecomesDynamicOnlyWithAValidMass) {
    const Entity e = entity(1);
    RigidBodyComponent settings;
    settings.bodyType = RigidBodyType::Static;
    settings.massKilograms = 0.0F;
    world_.add(e, settings);
    const engine::TypeId body = typeIdOf<RigidBodyComponent>();
    const std::size_t bodyType = fieldIndex(body, "bodyType");
    const FieldValue dynamic{static_cast<std::int64_t>(RigidBodyType::Dynamic)};
    EXPECT_EQ(editor::setFieldValue(world_, one, body, bodyType, dynamic).problem,
              "Mass must be from 0.001 to 1 000 000 kg");
    EXPECT_EQ(world_.get<RigidBodyComponent>(e).bodyType, RigidBodyType::Static);
    world_.get<RigidBodyComponent>(e).massKilograms = 2.0F;
    EXPECT_TRUE(editor::setFieldValue(world_, one, body, bodyType, dynamic).changed);
}

// srs.fr.22.57: an edit that Box2D would not keep is refused with the vertex's name; a vertex past
// the count is free until the count includes it.
TEST_F(FieldEditingTest, PolygonVertices_RefuseAnInvalidPolygonNamingTheVertex) {
    const Entity e = entity(1);
    world_.add(e, engine::PolygonColliderComponent{}); // a 1 m square
    const engine::TypeId type = typeIdOf<engine::PolygonColliderComponent>();
    const auto set = [&](std::string_view field, const FieldValue& value) {
        return editor::setFieldValue(world_, one, type, fieldIndex(type, field), value).problem;
    };
    EXPECT_EQ(set("vertex2", Vec2{-0.2F, -0.2F}), "Vertex2 lies inside the polygon of the others");
    EXPECT_EQ(set("vertex2", Vec2{0.5F, -0.49F}),
              "Vertex2 is less than 0.02 m from another vertex");
    EXPECT_EQ(world_.get<engine::PolygonColliderComponent>(e).vertex2, (Vec2{0.5F, 0.5F}));
    EXPECT_EQ(set("vertex2", Vec2{0.7F, 0.6F}), std::nullopt);

    EXPECT_EQ(set("vertexCount", std::uint32_t{5}),
              "Vertex4 lies inside the polygon of the others"); // still (0, 0)
    EXPECT_EQ(set("vertex4", Vec2{-1.0F, 0.0F}), std::nullopt);
    EXPECT_EQ(set("vertexCount", std::uint32_t{5}), std::nullopt);
    EXPECT_EQ(set("vertexCount", std::uint32_t{9}), "Vertex count must be from 3 to 8");
    EXPECT_EQ(set("vertexCount", std::uint32_t{2}), "Vertex count must be from 3 to 8");
}

// srs.fr.22.57: accepted vertices are stored counter-clockwise, from the first one on.
TEST_F(FieldEditingTest, PolygonVertices_AreStoredCounterClockwise) {
    const Entity e = entity(1);
    engine::PolygonColliderComponent clockwise;
    clockwise.vertex0 = Vec2{0.0F, 0.0F};
    clockwise.vertex1 = Vec2{0.0F, 1.0F};
    clockwise.vertex2 = Vec2{1.0F, 1.0F};
    clockwise.vertex3 = Vec2{1.0F, 0.0F};
    world_.add(e, clockwise);
    const engine::TypeId type = typeIdOf<engine::PolygonColliderComponent>();

    EXPECT_TRUE(
        editor::setFieldValue(world_, one, type, fieldIndex(type, "vertex2"), Vec2{2.0F, 2.0F})
            .changed);

    const auto& stored = world_.get<engine::PolygonColliderComponent>(e);
    EXPECT_EQ(stored.vertex0, (Vec2{0.0F, 0.0F}));
    EXPECT_EQ(stored.vertex1, (Vec2{1.0F, 0.0F}));
    EXPECT_EQ(stored.vertex2, (Vec2{2.0F, 2.0F}));
    EXPECT_EQ(stored.vertex3, (Vec2{0.0F, 1.0F}));
}

TEST_F(FieldEditingTest, CameraBounds_NeedMinBelowMaxOnBothAxes) {
    const Entity e = entity(1);
    world_.add(e, CameraComponent{});
    world_.get<CameraComponent>(e).boundsMin = Vec2{-5.0F, -5.0F};
    world_.get<CameraComponent>(e).boundsMax = Vec2{5.0F, 5.0F};
    const engine::TypeId camera = typeIdOf<CameraComponent>();
    EXPECT_TRUE(editor::setFieldValue(world_, one, camera, fieldIndex(camera, "boundsMin"),
                                      Vec2{-1.0F, 6.0F})
                    .problem.has_value());
    EXPECT_TRUE(editor::setFieldValue(world_, one, camera, fieldIndex(camera, "boundsMax"),
                                      Vec2{9.0F, 9.0F})
                    .changed);
    EXPECT_EQ(editor::setFieldValue(world_, one, camera, fieldIndex(camera, "zoom"), 0.0F).problem,
              "Zoom must be from 0.01 to 100");
}

// srs.fr.22.9: several entities share a value or show "—"; one refusal changes none of them.
TEST_F(FieldEditingTest, SeveralEntities_ShareAValueAndAreRefusedTogether) {
    const Entity a = entity(1);
    const Entity b = entity(2);
    world_.add(a, BoxColliderComponent{});
    world_.add(b, BoxColliderComponent{});
    const engine::TypeId box = typeIdOf<BoxColliderComponent>();
    const std::size_t width = fieldIndex(box, "width");
    EXPECT_EQ(editor::sharedFieldValue(world_, both, box, width), FieldValue{1.0F});

    world_.get<BoxColliderComponent>(b).widthMeters = 3.0F;
    EXPECT_EQ(editor::sharedFieldValue(world_, both, box, width), std::nullopt);

    EXPECT_TRUE(editor::setFieldValue(world_, both, box, width, 4.0F).changed);
    EXPECT_EQ(editor::sharedFieldValue(world_, both, box, width), FieldValue{4.0F});
}

// srs.fr.22.23, 22.33: a drag changes the World live and restores it before its undo step.
TEST_F(FieldEditingTest, Drag_RestoresTheValuesFromBeforeIt) {
    const Entity e = entity(1);
    world_.add(e, BoxColliderComponent{});
    const engine::TypeId box = typeIdOf<BoxColliderComponent>();
    const editor::FieldDrag drag(world_, one, box);
    (void)editor::setFieldValue(world_, one, box, fieldIndex(box, "height"), 6.0F);
    drag.restore(world_);
    EXPECT_EQ(world_.get<BoxColliderComponent>(e).heightMeters, 1.0F);
}

// srs.fr.22.30.
// srs.fr.3.44: a negative scale mirrors; one closer to 0 than 0.001 is refused.
TEST_F(FieldEditingTest, Scale_RefusesValuesNearZero) {
    entity(1);
    const engine::TypeId type = typeIdOf<engine::PositionComponent>();
    for (const std::string_view name : {"scaleX", "scaleY"}) {
        const std::size_t field = fieldIndex(type, name);
        for (const float refused : {0.0F, 0.0009F, -0.0009F}) {
            EXPECT_TRUE(
                editor::setFieldValue(world_, one, type, field, FieldValue{refused}).problem);
        }
        for (const float accepted : {0.001F, -0.001F, -2.0F}) {
            EXPECT_TRUE(
                editor::setFieldValue(world_, one, type, field, FieldValue{accepted}).changed);
        }
    }
    EXPECT_TRUE(editor::setFieldValue(world_, one, type, fieldIndex(type, "x"), FieldValue{0.0005F})
                    .changed);
}

// srs.fr.3.38: only the Inspector's text is in degrees; the stored value stays in radians.
TEST(FieldEditingUnits, Rotation_IsShownAndTypedInDegrees) {
    using engine::Unit;
    const auto stored = static_cast<float>(editor::storedNumber(Unit::Radians, 90.0));
    EXPECT_FLOAT_EQ(stored, 1.57079633F);
    EXPECT_EQ(editor::shownNumber(Unit::Radians, stored), 90.0);
    EXPECT_EQ(editor::shownNumber(Unit::Radians,
                                  static_cast<float>(editor::storedNumber(Unit::Radians, -12.5))),
              -12.5);
    EXPECT_EQ(editor::shownUnit(Unit::Radians), "deg");
    EXPECT_EQ(editor::shownNumber(Unit::Meters, 1.23456789), 1.23456789);
    EXPECT_EQ(editor::storedNumber(Unit::Meters, 2.5), 2.5);
    EXPECT_EQ(editor::shownUnit(Unit::Meters), "m");
}

TEST(FieldEditingColor, HexText_RoundTripsAndReadsSixDigitsAsOpaque) {
    EXPECT_EQ(editor::colorHex(0xFF8000C0U), "#FF8000C0");
    EXPECT_EQ(editor::parseColorHex("#FF8000C0"), 0xFF8000C0U);
    EXPECT_EQ(editor::parseColorHex("ff8000"), 0xFF8000FFU);
    EXPECT_EQ(editor::parseColorHex("#12345"), std::nullopt);
    EXPECT_EQ(editor::parseColorHex("#GG0000"), std::nullopt);
}

// srs.fr.22.26 to 22.28: the field kinds, the catalog of project images and drops.
TEST_F(FieldEditingTest, AssetFields_KnowTheirKindAndTheTintIsAColour) {
    const engine::ComponentTypeInfo& sprite = typeOf(typeIdOf<engine::SpriteComponent>());
    EXPECT_EQ(sprite.fields[fieldIndex(sprite.id, "sprite")].assetKind, engine::AssetKind::Sprite);
    EXPECT_TRUE(sprite.fields[fieldIndex(sprite.id, "tint")].rgbaColor);
    const engine::ComponentTypeInfo& unlockable = typeOf(typeIdOf<engine::UnlockableComponent>());
    const engine::FieldInfo& item = unlockable.fields[fieldIndex(unlockable.id, "requiredItem")];
    EXPECT_TRUE(editor::acceptsAsset(item, engine::AssetKind::Item));
    EXPECT_FALSE(editor::acceptsAsset(item, engine::AssetKind::Sprite));
}

TEST(FieldEditingAssets, ProjectCatalog_ListsImagesAsSpritesByProjectPath) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "aegis-field-editing-catalog";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "Assets" / "Sprites");
    std::ofstream(root / "Assets" / "Sprites" / "Key.PNG") << "x";
    std::ofstream(root / "Assets" / "Level.scene") << "{}";

    const editor::ProjectAssetCatalog catalog(root);
    const std::vector<editor::AssetChoice> sprites = catalog.assetsOf(engine::AssetKind::Sprite);
    ASSERT_EQ(sprites.size(), 1U);
    EXPECT_EQ(sprites[0].name, "Assets/Sprites/Key.PNG");
    EXPECT_EQ(sprites[0].id, engine::assetIdFromName("Assets/Sprites/Key.PNG"));
    EXPECT_TRUE(catalog.assetsOf(engine::AssetKind::Item).empty());
    EXPECT_EQ(editor::assetLabel(&catalog, sprites[0].id), "Key.PNG");
    EXPECT_EQ(editor::assetLabel(&catalog, engine::noAsset), "None");
    std::filesystem::remove_all(root);
}
