#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "editor/project_paths.hpp"
#include "engine/ecs/tag_id.hpp"
#include "engine/scene/label_removal.hpp"

namespace editor {

class PlayMode;
class SceneWorkspace;
class UndoHistory;

// What deleting a tag or layer did. With an `error` nothing was changed.
struct LabelDeletion {
    std::string error;
    std::size_t scenesChanged = 0; // scene files written
    // Things to look at by hand, such as components of types that are not registered.
    std::vector<std::string> warnings;
    [[nodiscard]] bool succeeded() const { return error.empty(); }
};

// Deletes tags and layers of the open project (US-2.10, srs.fr.2.58), without a window; the Tags
// and Layers tab (US-36.7) calls it. Entities hold their tag as an index, so a deleted tag changes
// every place that keeps one: aegis.project, every scene file of the project, the loaded scene
// with its unsaved changes, and the undo history. Everything must outlive it.
class ProjectLabels {
public:
    ProjectLabels(const ProjectPaths& paths, ProjectMetadata& metadata, SceneWorkspace& scenes,
                  UndoHistory& undo, const PlayMode& play)
        : paths_(paths)
        , metadata_(metadata)
        , scenes_(scenes)
        , undo_(undo)
        , play_(play) {}

    // Entities and Tag fields that used `tag` become Untagged, and the tags behind it move down by
    // one. Refused for Untagged and Obstacle (srs.fr.2.81), for a tag that is not in the list,
    // during Play mode (Stop would bring the old tags back), and when a scene file cannot be read
    // or written, because its entities would silently get another tag.
    LabelDeletion deleteTag(engine::TagId tag);
    // Entities on `layer` move to Default; the slot loses its name and collides with every layer
    // again, as a new one does. Refused for Default and a slot without a name, and as deleteTag().
    LabelDeletion deleteLayer(std::uint8_t layer);

private:
    LabelDeletion apply(const engine::LabelRemoval& removal, const TagsAndLayers& labels);

    const ProjectPaths& paths_;
    ProjectMetadata& metadata_;
    SceneWorkspace& scenes_;
    UndoHistory& undo_;
    const PlayMode& play_;
};

} // namespace editor
