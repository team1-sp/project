#include "engine/scene/label_removal.hpp"

#include <variant>

#include "engine/ecs/component_pool.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace engine {

TagId tagAfter(const LabelRemoval& removal, TagId tag) {
    if (!removal.tag || tag < *removal.tag) {
        return tag;
    }
    return tag == *removal.tag ? untaggedTag : TagId{static_cast<std::uint32_t>(tag) - 1};
}

std::uint8_t layerAfter(const LabelRemoval& removal, std::uint8_t layer) {
    return removal.layer && layer == *removal.layer ? std::uint8_t{0} : layer;
}

bool removeLabel(const LabelRemoval& removal, EntityInfoComponent& info) {
    const TagId tag = tagAfter(removal, info.tag);
    const std::uint8_t layer = layerAfter(removal, info.layer);
    const bool changed = tag != info.tag || layer != info.layer;
    info.tag = tag;
    info.layer = layer;
    return changed;
}

bool removeLabel(const LabelRemoval& removal, const ComponentTypeInfo& type, void* component) {
    bool changed = false;
    for (const FieldInfo& field : type.fields) {
        if (field.type != FieldType::Tag) {
            continue;
        }
        const TagId before = std::get<TagId>(readField(field, component));
        const TagId after = tagAfter(removal, before);
        if (after != before) {
            (void)writeField(field, component, FieldValue{after});
            changed = true;
        }
    }
    return changed;
}

bool removeLabel(const LabelRemoval& removal, World& world) {
    bool changed = false;
    const ComponentPool<EntityInfoComponent>& infos = world.pool<EntityInfoComponent>();
    for (std::size_t pos = 0; pos < infos.size(); ++pos) {
        const Entity e = infos.entityAt(pos);
        changed = removeLabel(removal, world.get<EntityInfoComponent>(e)) || changed;
        for (const TypeId type : world.componentOrder(e)) {
            changed = removeLabel(removal, *world.types().find(type), world.component(e, type)) ||
                      changed;
        }
    }
    return changed;
}

} // namespace engine
