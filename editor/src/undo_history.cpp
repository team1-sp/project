#include "editor/undo_history.hpp"

#include <cstring>
#include <map>
#include <optional>
#include <utility>

#include "editor/scene_workspace.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace editor {

namespace {

engine::EntityId mapped(const std::map<engine::EntityId, engine::EntityId>& map,
                        engine::EntityId id) {
    const auto found = map.find(id);
    return found != map.end() ? found->second : id;
}

} // namespace

UndoHistory::UndoHistory(engine::World& world, SceneWorkspace& scenes)
    : world_(world)
    , scenes_(scenes) {
}

void UndoHistory::perform(const std::string& name, const std::function<void()>& change) {
    if (!scenes_.hasScene()) {
        return;
    }
    Step step{name, capture(), {}};
    change();
    step.after = capture();
    undo_.push_back(std::move(step));
    redo_.clear();
    scenes_.markChanged();
}

std::string UndoHistory::undoLabel() const {
    return undo_.empty() ? std::string("Undo") : "Undo " + undo_.back().name;
}

std::string UndoHistory::redoLabel() const {
    return redo_.empty() ? std::string("Redo") : "Redo " + redo_.back().name;
}

void UndoHistory::undo() {
    if (undo_.empty() || !scenes_.hasScene()) {
        return;
    }
    Step step = std::move(undo_.back());
    undo_.pop_back();
    restore(step.before);
    redo_.push_back(std::move(step));
    scenes_.markChanged();
}

void UndoHistory::redo() {
    if (redo_.empty() || !scenes_.hasScene()) {
        return;
    }
    Step step = std::move(redo_.back());
    redo_.pop_back();
    restore(step.after);
    undo_.push_back(std::move(step));
    scenes_.markChanged();
}

void UndoHistory::sceneReplaced(const std::vector<engine::EntityIdChange>& remap) {
    if (remap.empty()) {
        clear();
        return;
    }
    // srs.fr.16.22: every step follows the entities to their new IDs.
    std::map<engine::EntityId, engine::EntityId> map;
    for (const engine::EntityIdChange& change : remap) {
        map[change.from] = change.to;
    }
    const engine::TypeRegistry& types = world_.types();
    const auto remapState = [&](SceneState& state) {
        for (EntityState& entity : state) {
            entity.id = mapped(map, entity.id);
            entity.parent = mapped(map, entity.parent);
            for (EntityState::Component& component : entity.components) {
                const engine::ComponentTypeInfo* info = types.find(component.type);
                for (const engine::EntityReferenceField& field : types.entityReferences()) {
                    if (info == nullptr || field.typeIndex != info->index ||
                        field.offset + sizeof(engine::EntityId) > component.bytes.size()) {
                        continue;
                    }
                    engine::EntityId target = engine::noEntity;
                    std::memcpy(&target, component.bytes.data() + field.offset, sizeof target);
                    target = mapped(map, target);
                    std::memcpy(component.bytes.data() + field.offset, &target, sizeof target);
                }
            }
        }
    };
    for (std::vector<Step>* stack : {&undo_, &redo_}) {
        for (Step& step : *stack) {
            remapState(step.before);
            remapState(step.after);
        }
    }
}

void UndoHistory::clear() {
    undo_.clear();
    redo_.clear();
}

SceneState UndoHistory::capture() const {
    SceneState state;
    const engine::World& world = world_;
    const engine::TypeRegistry& types = world.types();
    std::vector<engine::Entity> pending;
    const std::vector<engine::Entity> entities = scenes_.sceneEntities();
    // Roots in ascending ID, like the scene file (scene-file-format.md §5); each subtree depth
    // first in sibling order.
    for (auto it = entities.rbegin(); it != entities.rend(); ++it) {
        const engine::EntityId parent = world.get<engine::HierarchyComponent>(*it).parent;
        const std::optional<engine::Entity> parentEntity =
            parent == engine::noEntity ? std::nullopt : world.find(parent);
        if (!parentEntity || world.get<engine::EntityInfoComponent>(*parentEntity).sourceScene !=
                                 scenes_.sceneId()) {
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
        for (const engine::ComponentTypeInfo& type : types.components()) {
            const void* raw = type.builtIn ? nullptr : world.component(e, type.id);
            if (raw == nullptr) {
                continue;
            }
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

void UndoHistory::restore(const SceneState& state) {
    for (const engine::Entity e : scenes_.sceneEntities()) {
        if (world_.isAlive(e)) {
            world_.destroyEntity(e);
        }
    }
    const engine::TypeRegistry& types = world_.types();
    for (const EntityState& entity : state) {
        const engine::Entity e = world_.createEntity(entity.id);
        world_.get<engine::NameComponent>(e) = entity.name;
        engine::EntityInfoComponent info = entity.info;
        // The scene may have a new asset ID since: its first save names it.
        info.sourceScene = scenes_.sceneId();
        world_.get<engine::EntityInfoComponent>(e) = info;
        for (const EntityState::Component& component : entity.components) {
            const engine::ComponentTypeInfo* type = types.find(component.type);
            if (type == nullptr) {
                continue;
            }
            void* to = world_.addComponent(e, component.type);
            std::memcpy(to, component.bytes.data(), type->size);
            if (!component.enabled) {
                world_.setComponentEnabled(e, component.type, false);
            }
        }
        for (const engine::MissingComponent& missing : entity.missing) {
            world_.addMissingComponent(e, missing);
        }
        if (!entity.enabled) {
            world_.setEnabled(e, false);
        }
        if (entity.parent != engine::noEntity) {
            if (const std::optional<engine::Entity> parent = world_.find(entity.parent)) {
                world_.setParent(e, *parent);
            }
        }
    }
}

} // namespace editor
