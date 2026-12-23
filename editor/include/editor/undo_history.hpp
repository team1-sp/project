#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "editor/scene_state.hpp"
#include "engine/scene/editor_ids.hpp"
#include "engine/scene/label_removal.hpp"

namespace engine {
class World;
}

namespace editor {

class SceneWorkspace;

// The Editor's one undo history for the editing session (US-16.1, srs.fr.16.1 to 16.5,
// DEC-82.1). Each user action is one step: the scene's state before and after it. Undo and redo
// put the scene back into one of them, keeping every entity's ID (srs.fr.2.106), and mark it as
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
    // the new entity IDs (srs.fr.16.21). Connect it to SceneWorkspace::onSceneReplaced().
    void sceneReplaced(const std::vector<engine::EntityIdChange>& remap);
    // A tag or layer was deleted from the project (srs.fr.2.58): every step follows, so undoing
    // an older step gives no entity a tag that is gone.
    void labelRemoved(const engine::LabelRemoval& removal);
    void clear();

    [[nodiscard]] std::size_t undoCount() const { return undo_.size(); }
    [[nodiscard]] std::size_t redoCount() const { return redo_.size(); }

private:
    struct Step {
        std::string name;
        SceneState before;
        SceneState after;
    };

    engine::World& world_;
    SceneWorkspace& scenes_;
    std::vector<Step> undo_;
    std::vector<Step> redo_;
};

} // namespace editor
