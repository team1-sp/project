#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/tag_id.hpp"

namespace engine {

class TypeRegistry;
class World;
struct ComponentTypeInfo;

// A tag or a layer that is deleted from the project (srs.fr.2.58). Entities hold their tag as an
// index into the project's tag list, so what used the tag gets Untagged and every tag behind it
// moves down by one. Layers are 32 fixed slots: what used the layer gets Default and no other
// layer moves.
struct LabelRemoval {
    std::optional<TagId> tag;
    std::optional<std::uint8_t> layer;
};

// The tag and layer that replace `tag` and `layer`.
[[nodiscard]] TagId tagAfter(const LabelRemoval& removal, TagId tag);
[[nodiscard]] std::uint8_t layerAfter(const LabelRemoval& removal, std::uint8_t layer);

// Applies the removal to an entity's own tag and layer, and to the Tag fields of a component of
// type `type`. True when something changed.
bool removeLabel(const LabelRemoval& removal, EntityInfoComponent& info);
bool removeLabel(const LabelRemoval& removal, const ComponentTypeInfo& type, void* component);
// The same for every entity of the World, disabled ones too, and all its components.
bool removeLabel(const LabelRemoval& removal, World& world);

// The text of a .scene file after the removal.
struct SceneLabelRemoval {
    std::string text; // unchanged when `changed` is false
    bool changed = false;
    std::optional<std::string> problem; // why the text cannot be changed: not a scene file
    // Component types of the scene that `types` lacks: whether they hold a tag is not known, so
    // their data stays as it is (srs.fr.2.22). Each once.
    std::vector<std::string> unknownTypes;
};
[[nodiscard]] SceneLabelRemoval
removeLabelFromScene(std::string_view text, const TypeRegistry& types, const LabelRemoval& removal);

} // namespace engine
