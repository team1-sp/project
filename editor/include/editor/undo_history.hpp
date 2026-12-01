#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/missing_component.hpp"
#include "engine/ecs/type_id.hpp"
#include "engine/scene/editor_ids.hpp"

namespace engine {
class World;
}

namespace editor {

class SceneWorkspace;

// Everything about one entity of the loaded scene that an undo step must bring back: its ID,
// name, enabled flag, tag, layer, parent, components with their bytes and enabled flags, and the
// kept components of unregistered types.
struct EntityState {
    struct Component {
        engine::TypeId type{};
        std::vector<std::byte> bytes;
        bool enabled = true;
    };

    engine::EntityId id = engine::noEntity;
    engine::NameComponent name;
    engine::EntityInfoComponent info;
    bool enabled = true;
    engine::EntityId parent = engine::noEntity;
    std::vector<Component> components;
    std::vector<engine::MissingComponent> missing;
};

// The loaded scene's entities, each parent before its children and children in sibling order,
// so recreating them in this order rebuilds the hierarchy.
using SceneState = std::vector<EntityState>;

// The Editor's one undo history for the editing session (US-16.1, srs.fr.16.1 to 16.5,
// DEC-82.1). Each user action is one step: the scene's state before and after it. Undo and redo
// put the scene back into one of them, keeping every entity's ID (srs.fr.2.105), and mark it as
// changed. The World and the scenes must outlive the history.
class UndoHistory {
public:
    UndoHistory(engine::World& world, SceneWorkspace& scenes);

    // Runs `change`, one user action on the loaded scene, and puts it on the history as `name`
    // ("Move Player"). Clears the redo stack. Does nothing when no scene is loaded.
    void perform(const std::string& name, const std::function<void()>& change);

    [[nodiscard]] bool canUndo() const { return !undo_.empty(); }
    [[nodiscard]] bool canRedo() const { return !redo_.empty(); }
    // The names the Edit menu shows (srs.fr.16.4): "Undo Move Player", or "Undo" when empty.
    [[nodiscard]] std::string undoLabel() const;
    [[nodiscard]] std::string redoLabel() const;

    // Edit > Undo, Ctrl+Z (srs.fr.16.2) and Edit > Redo, Ctrl+Y (srs.fr.16.3).
    void undo();
    void redo();

    // srs.fr.16.5: New Scene, Open Scene and Open Recent clear the history; Save As remaps it to
    // the new entity IDs (srs.fr.16.22). Connect it to SceneWorkspace::onSceneReplaced().
    void sceneReplaced(const std::vector<engine::EntityIdChange>& remap);
    void clear();

    [[nodiscard]] std::size_t undoCount() const { return undo_.size(); }
    [[nodiscard]] std::size_t redoCount() const { return redo_.size(); }

private:
    struct Step {
        std::string name;
        SceneState before;
        SceneState after;
    };

    [[nodiscard]] SceneState capture() const;
    void restore(const SceneState& state);

    engine::World& world_;
    SceneWorkspace& scenes_;
    std::vector<Step> undo_;
    std::vector<Step> redo_;
};

} // namespace editor
