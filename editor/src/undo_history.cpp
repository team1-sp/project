#include "editor/undo_history.hpp"

#include <cstring>
#include <map>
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
    Step step{name, captureScene(world_, scenes_), {}};
    change();
    step.after = captureScene(world_, scenes_);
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
    restoreScene(world_, scenes_, step.before);
    redo_.push_back(std::move(step));
    scenes_.markChanged();
}

void UndoHistory::redo() {
    if (redo_.empty() || !scenes_.hasScene()) {
        return;
    }
    Step step = std::move(redo_.back());
    redo_.pop_back();
    restoreScene(world_, scenes_, step.after);
    undo_.push_back(std::move(step));
    scenes_.markChanged();
}

void UndoHistory::sceneReplaced(const std::vector<engine::EntityIdChange>& remap) {
    if (remap.empty()) {
        clear();
        return;
    }
    // srs.fr.16.21: every step follows the entities to their new IDs.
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

void UndoHistory::labelRemoved(const engine::LabelRemoval& removal) {
    const engine::TypeRegistry& types = world_.types();
    const auto change = [&](SceneState& state) {
        for (EntityState& entity : state) {
            (void)engine::removeLabel(removal, entity.info);
            for (EntityState::Component& component : entity.components) {
                if (const engine::ComponentTypeInfo* info = types.find(component.type)) {
                    (void)engine::removeLabel(removal, *info, component.bytes.data());
                }
            }
        }
    };
    for (std::vector<Step>* stack : {&undo_, &redo_}) {
        for (Step& step : *stack) {
            change(step.before);
            change(step.after);
        }
    }
}

void UndoHistory::clear() {
    undo_.clear();
    redo_.clear();
}

} // namespace editor
