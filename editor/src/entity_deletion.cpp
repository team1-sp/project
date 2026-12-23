#include "editor/entity_deletion.hpp"

#include <algorithm>
#include <optional>
#include <variant>

#include "editor/field_editing.hpp"
#include "editor/inspector.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace editor {

namespace {

// Whether `e` or one of its ancestors is in `ids`.
bool isDeletedWith(const engine::World& world, engine::Entity e,
                   const std::vector<engine::EntityId>& ids) {
    for (std::optional<engine::Entity> at = e; at;
         at = world.find(world.get<engine::HierarchyComponent>(*at).parent)) {
        if (std::find(ids.begin(), ids.end(), world.idOf(*at)) != ids.end()) {
            return true;
        }
    }
    return false;
}

std::string nameOf(const engine::World& world, engine::Entity e) {
    return std::string(world.get<engine::NameComponent>(e).name.view());
}

} // namespace

std::vector<EntityReference> referencesTo(const engine::World& world,
                                          const std::vector<engine::Entity>& sceneEntities,
                                          const std::vector<engine::EntityId>& ids) {
    std::vector<EntityReference> references;
    for (const engine::Entity e : sceneEntities) {
        if (isDeletedWith(world, e, ids)) {
            continue;
        }
        for (const engine::TypeId type : world.componentOrder(e)) {
            const engine::ComponentTypeInfo& info = *world.types().find(type);
            for (const engine::FieldInfo& field : info.fields) {
                if (field.type != engine::FieldType::EntityRef) {
                    continue;
                }
                const auto to =
                    std::get<engine::EntityId>(engine::readField(field, world.component(e, type)));
                const std::optional<engine::Entity> target = world.find(to);
                if (target && isDeletedWith(world, *target, ids)) {
                    references.push_back({world.idOf(e), to,
                                          nameOf(world, e) + ": " + componentLabel(info.name) +
                                              ", " + fieldLabel(field.name) + ": " +
                                              nameOf(world, *target)});
                }
            }
        }
    }
    return references;
}

void deleteEntities(engine::World& world, const std::vector<engine::EntityId>& ids) {
    for (const engine::EntityId id : ids) {
        // A child can be gone already, with its parent.
        if (const std::optional<engine::Entity> e = world.find(id)) {
            world.destroyEntity(*e);
        }
    }
}

std::string deletionSubject(const engine::World& world, const std::vector<engine::EntityId>& ids) {
    if (ids.size() != 1) {
        return std::to_string(ids.size()) + " entities";
    }
    const std::optional<engine::Entity> e = world.find(ids.front());
    return e ? nameOf(world, *e) : "entity";
}

} // namespace editor
