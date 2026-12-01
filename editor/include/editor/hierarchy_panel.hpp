#pragma once

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "engine/core/entity_id.hpp"

namespace engine {
class World;
}

namespace editor {

class EntityNavigation;

// The modifier keys held during a click on a row (srs.fr.18.8 to 18.10).
struct RowClick {
    bool ctrl = false;
    bool shift = false;
};

// A part of a row's name that matches the search text, to highlight (srs.fr.18.3). Byte offsets.
struct TextRange {
    std::size_t start = 0;
    std::size_t length = 0;

    friend bool operator==(const TextRange&, const TextRange&) = default;
};

// One row of the Hierarchy under the scene-name root (srs.fr.18.1).
struct HierarchyRow {
    engine::EntityId id = engine::noEntity;
    std::string name;         // the entity's Name; empty for an unnamed entity
    int depth = 0;            // 0 for a root entity; children are one deeper than their parent
    bool enabled = true;      // a disabled entity's row is muted (srs.fr.18.2)
    bool hasChildren = false; // the row has a fold arrow (srs.fr.18.7)
    bool expanded = true;     // its children are shown below it
    std::vector<TextRange> highlights;

    friend bool operator==(const HierarchyRow&, const HierarchyRow&) = default;
};

// What the Hierarchy panel shows this frame.
struct HierarchyView {
    std::string sceneName; // the root of the tree (srs.fr.18.1)
    std::vector<HierarchyRow> rows;
    // True while a search hides rows; the fold arrows do nothing then.
    bool searching = false;
};

// The Hierarchy panel's tree and search without a window (US-18.1, srs.fr.18.1 to 18.7). It keeps
// the search text and which rows are folded; the World is passed in each frame, so the tree always
// shows the scene as it is. Rows follow Hierarchy order: roots in ascending ID, each followed by
// its children in sibling order (scene-file-format.md).
//
// Search (srs.fr.18.3 to 18.5):
//   text          rows whose name contains it, ignoring letter case, with their parents kept so
//                 they stay in the tree; the matching text is highlighted
//   t:<component> only the entities that have that component, as a flat list; the component name
//                 ignores letter case and spaces ("t:box collider" finds BoxCollider)
//   id:<number>   only the entity with that ID
class HierarchyPanelModel {
public:
    [[nodiscard]] const std::string& search() const { return search_; }
    void setSearch(std::string text) { search_ = std::move(text); }
    // srs.fr.18.6: the ✕ in the search box.
    void clearSearch() { search_.clear(); }

    // srs.fr.18.7: a click on `id`'s fold arrow expands or collapses its children; with
    // `allDescendants` (Alt+click) every descendant gets the same new state.
    void toggleFold(const engine::World& world, engine::EntityId id, bool allDescendants);
    [[nodiscard]] bool isExpanded(engine::EntityId id) const { return !collapsed_.contains(id); }
    // Expands `id`'s ancestors so that its row is shown, such as after it was selected elsewhere.
    void reveal(const engine::World& world, engine::EntityId id);

    // srs.fr.18.8 to 18.10: a click on `id`'s row in `view`. A plain click selects only that
    // entity; Ctrl+click adds it to the selection or removes it; Shift+click selects every row of
    // `view` from the last clicked row to this one, or acts as a plain click when the last
    // clicked row is not in `view`.
    void click(const HierarchyView& view, engine::EntityId id, RowClick modifiers,
               EntityNavigation& selection);

    // srs.fr.21.1: the entity whose name is open for editing in its row; noEntity when none.
    void startRename(engine::EntityId id) { renaming_ = id; }
    [[nodiscard]] engine::EntityId renaming() const { return renaming_; }
    void stopRename() { renaming_ = engine::noEntity; }

    // The rows of every entity in `world` under the root `sceneName`.
    [[nodiscard]] HierarchyView build(const engine::World& world, std::string_view sceneName) const;

private:
    std::string search_;
    // Rows start expanded; only the folded ones are kept.
    std::set<engine::EntityId> collapsed_;
    // The row a Shift+click extends from (srs.fr.18.10).
    engine::EntityId anchor_ = engine::noEntity;
    engine::EntityId renaming_ = engine::noEntity;
};

// Gives `id` the name `name`, as the row's name editing does. False, changing nothing, when the
// entity does not exist, the name is empty, longer than 64 bytes (the Name component's limit) or
// already the entity's name.
bool renameEntity(engine::World& world, engine::EntityId id, std::string_view name);

// The parts of `name` that contain `text`, ignoring ASCII letter case; nothing for empty text.
[[nodiscard]] std::vector<TextRange> findMatches(std::string_view name, std::string_view text);

} // namespace editor
