#include "editor/scene_state.hpp"

#include <algorithm>
#include <cstring>
#include <optional>
#include <utility>

#include "editor/scene_workspace.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace editor {

SceneState captureScene(const engine::World& world, const SceneWorkspace& scenes) {
    SceneState state;
    const engine::TypeRegistry& types = world.types();
    std::vector<engine::Entity> pending;
    std::vector<engine::Entity> entities = scenes.sceneEntities();
    // Roots in root order, like the scene file (scene-file-format.md §5, DEC-89.1); each subtree
    // depth first in sibling order. Restoring creates them in this order, which keeps it.
    std::stable_sort(entities.begin(), entities.end(),
                     [&world](engine::Entity a, engine::Entity b) {
                         return world.rootOrder(a) < world.rootOrder(b);
                     });
    for (auto it = entities.rbegin(); it != entities.rend(); ++it) {
        const engine::EntityId parent = world.get<engine::HierarchyComponent>(*it).parent;
        const std::optional<engine::Entity> parentEntity =
            parent == engine::noEntity ? std::nullopt : world.find(parent);
        if (!parentEntity ||
            world.get<engine::EntityInfoComponent>(*parentEntity).sourceScene != scenes.sceneId()) {
            pending.push_back(*it);
        }
    }
    while (!pending.empty()) {
        const engine::Entity e = pending.back();
        pending.pop_back();
        EntityState entity;
        entity.id = world.idOf(e);
        entity.name = world.get<engine::NameComponent>(e);
        entity.info = world.get<engine::EntityInfoComponent>(e);
        entity.enabled = world.isEnabled(e);
        entity.parent = world.get<engine::HierarchyComponent>(e).parent;
        for (const engine::TypeId typeId : world.componentOrder(e)) {
            const engine::ComponentTypeInfo& type = *types.find(typeId);
            const void* raw = world.component(e, type.id);
            EntityState::Component component;
            component.type = type.id;
            component.bytes.resize(type.size);
            std::memcpy(component.bytes.data(), raw, type.size);
            component.enabled = world.isComponentEnabled(e, type.id);
            entity.components.push_back(std::move(component));
        }
        const auto missing = world.missingComponents(e);
        entity.missing.assign(missing.begin(), missing.end());
        state.push_back(std::move(entity));

        std::vector<engine::Entity> children;
        for (engine::EntityId child = world.get<engine::HierarchyComponent>(e).firstChild;
             child != engine::noEntity;
             child = world.get<engine::HierarchyComponent>(*world.find(child)).nextSibling) {
            children.push_back(*world.find(child));
        }
        pending.insert(pending.end(), children.rbegin(), children.rend());
    }
    return state;
}

void restoreScene(engine::World& world, const SceneWorkspace& scenes, const SceneState& state) {
    for (const engine::Entity e : scenes.sceneEntities()) {
        if (world.isAlive(e)) {
            world.destroyEntity(e);
        }
    }
    const engine::TypeRegistry& types = world.types();
    for (const EntityState& entity : state) {
        const engine::Entity e = world.createEntity(entity.id);
        world.get<engine::NameComponent>(e) = entity.name;
        engine::EntityInfoComponent info = entity.info;
        // The scene may have a new asset ID since: its first save names it.
        info.sourceScene = scenes.sceneId();
        world.get<engine::EntityInfoComponent>(e) = info;
        std::vector<engine::TypeId> order;
        for (const EntityState::Component& component : entity.components) {
            const engine::ComponentTypeInfo* type = types.find(component.type);
            if (type == nullptr) {
                continue;
            }
            void* to = world.addComponent(e, component.type);
            std::memcpy(to, component.bytes.data(), type->size);
            if (!component.enabled) {
                world.setComponentEnabled(e, component.type, false);
            }
            order.push_back(component.type);
        }
        world.setComponentOrder(e, order);
        for (const engine::MissingComponent& missing : entity.missing) {
            world.addMissingComponent(e, missing);
        }
        if (!entity.enabled) {
            world.setEnabled(e, false);
        }
        if (entity.parent != engine::noEntity) {
            if (const std::optional<engine::Entity> parent = world.find(entity.parent)) {
                world.setParent(e, *parent);
            }
        }
    }
}

} // namespace editor
