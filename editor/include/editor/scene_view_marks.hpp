#pragma once

#include <set>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/scene/editor_ids.hpp"

namespace editor {

// The entities the Hierarchy's eye icon hides in the Scene view (srs.fr.18.12) and its lock icon
// keeps from being selected there (srs.fr.18.13). Only the Editor knows them: they are in no scene
// file and no undo step, and the Game view and runs ignore them. Each mark is for one entity; its
// children keep their own.
class SceneViewMarks {
public:
    [[nodiscard]] bool isHidden(engine::EntityId id) const { return hidden_.contains(id); }
    [[nodiscard]] bool isLocked(engine::EntityId id) const { return locked_.contains(id); }
    void toggleHidden(engine::EntityId id);
    void toggleLocked(engine::EntityId id);

    // Whether the Scene view may select `id` (PickableFilter): what isn't shown can't be clicked.
    [[nodiscard]] bool isPickable(engine::EntityId id) const {
        return !isHidden(id) && !isLocked(id);
    }

    // SceneWorkspace replaced the loaded entities, those in `remap` with new IDs, whose marks go
    // along. Other marks stay: entity IDs are not used again in a project (srs.fr.2.63), so they
    // are right again when their scene is opened again in this session.
    void sceneReplaced(const std::vector<engine::EntityIdChange>& remap);

private:
    std::set<engine::EntityId> hidden_;
    std::set<engine::EntityId> locked_;
};

} // namespace editor
