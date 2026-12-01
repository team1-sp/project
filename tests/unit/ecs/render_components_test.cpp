// The Sprite and Unlockable components (US-4.1; srs.fr.22.36, 22.44).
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
