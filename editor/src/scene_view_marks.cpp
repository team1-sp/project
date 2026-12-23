#include "editor/scene_view_marks.hpp"

namespace editor {

namespace {

void toggle(std::set<engine::EntityId>& marked, engine::EntityId id) {
    if (marked.erase(id) == 0) {
        marked.insert(id);
    }
}

void remapIds(std::set<engine::EntityId>& marked,
              const std::vector<engine::EntityIdChange>& remap) {
    std::set<engine::EntityId> added;
    for (const engine::EntityIdChange& change : remap) {
        if (marked.contains(change.from)) {
            added.insert(change.to);
        }
    }
    marked.merge(added);
}

} // namespace

void SceneViewMarks::toggleHidden(engine::EntityId id) {
    toggle(hidden_, id);
}

void SceneViewMarks::toggleLocked(engine::EntityId id) {
    toggle(locked_, id);
}

void SceneViewMarks::sceneReplaced(const std::vector<engine::EntityIdChange>& remap) {
    remapIds(hidden_, remap);
    remapIds(locked_, remap);
}

} // namespace editor
