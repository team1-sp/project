// The Sprite, Unlockable and Camera components (US-4.1, US-4.2; srs.fr.22.36, 22.44, 22.46).
#include <cstdint>
#include <string_view>
#include <variant>

#include <gtest/gtest.h>

#include "engine/ecs/core_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"

namespace {

using engine::ComponentTypeInfo;
using engine::FieldInfo;
using engine::FieldType;
using engine::TypeRegistry;

const TypeRegistry& renderTypes() {
    static const TypeRegistry registry = [] {
        TypeRegistry r;
        engine::registerCoreComponents(r);
        engine::registerRenderComponents(r);
        r.finalize(); // refuses missing descriptions and unregistered members
        return r;
    }();
    return registry;
}

const FieldInfo& field(const ComponentTypeInfo& type, std::string_view name) {
    for (const FieldInfo& info : type.fields) {
        if (info.name == name) {
            return info;
        }
    }
    ADD_FAILURE() << "no field " << name;
    return type.fields.front();
}

} // namespace

// srs.fr.22.36: sprite asset, tint, order in layer, flips and the Locked/Unlocked state sprites.
TEST(RenderComponents, Sprite_Registered_HasSrsFieldsAndAnEnabledFlag) {
    const ComponentTypeInfo* sprite = renderTypes().find("Sprite");
    ASSERT_NE(sprite, nullptr);

    EXPECT_FALSE(sprite->alwaysEnabled); // srs.fr.4.1 draws only an enabled Sprite
    EXPECT_EQ(field(*sprite, "sprite").type, FieldType::AssetRef);
    EXPECT_EQ(field(*sprite, "tint").type, FieldType::UInt32);
    EXPECT_EQ(std::get<std::uint32_t>(field(*sprite, "tint").defaultValue), engine::whiteTint);
    EXPECT_EQ(field(*sprite, "orderInLayer").type, FieldType::Int32);
    EXPECT_EQ(field(*sprite, "flipX").type, FieldType::Bool);
    EXPECT_EQ(field(*sprite, "flipY").type, FieldType::Bool);
    EXPECT_EQ(field(*sprite, "lockedStateSprite").type, FieldType::AssetRef);
    EXPECT_EQ(field(*sprite, "unlockedStateSprite").type, FieldType::AssetRef);
}

// srs.fr.22.44: required item, interaction range, is unlocked, locked and unlocked sprite.
TEST(RenderComponents, Unlockable_Registered_HasSrsFieldsAndStartsLocked) {
    const ComponentTypeInfo* unlockable = renderTypes().find("Unlockable");
    ASSERT_NE(unlockable, nullptr);

    EXPECT_FALSE(unlockable->alwaysEnabled);
    EXPECT_EQ(field(*unlockable, "requiredItem").type, FieldType::AssetRef);
    EXPECT_EQ(field(*unlockable, "interactionRange").unit, engine::Unit::Meters);
    EXPECT_EQ(field(*unlockable, "isUnlocked").type, FieldType::Bool);
    EXPECT_FALSE(std::get<bool>(field(*unlockable, "isUnlocked").defaultValue));
    EXPECT_EQ(field(*unlockable, "lockedSprite").type, FieldType::AssetRef);
    EXPECT_EQ(field(*unlockable, "unlockedSprite").type, FieldType::AssetRef);
}

// srs.fr.22.46: zoom, follow target and bounds (empty by default); zoom 1 shows the scene as is.
TEST(RenderComponents, Camera_Registered_HasSrsFieldsWithNoFollowAndNoBounds) {
    const ComponentTypeInfo* camera = renderTypes().find("Camera");
    ASSERT_NE(camera, nullptr);

    EXPECT_FALSE(camera->alwaysEnabled); // srs.fr.4.12 picks only an enabled Camera
    EXPECT_EQ(field(*camera, "zoom").type, FieldType::Float);
    EXPECT_FLOAT_EQ(std::get<float>(field(*camera, "zoom").defaultValue), 1.0f);
    EXPECT_EQ(field(*camera, "followTarget").type, FieldType::EntityRef);
    EXPECT_EQ(field(*camera, "hasBounds").type, FieldType::Bool);
    EXPECT_FALSE(std::get<bool>(field(*camera, "hasBounds").defaultValue));
    EXPECT_EQ(field(*camera, "boundsMin").type, FieldType::Vec2);
    EXPECT_EQ(field(*camera, "boundsMax").unit, engine::Unit::Meters);
}
