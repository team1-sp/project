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

namespace engine::rendering {
struct SceneOrder;
}

namespace editor {

class EntityNavigation;

// What the warning badge in the Hierarchy and the Inspector says (srs.fr.3.43).
inline constexpr const char* approximatedShapeText =
    "World shape is approximated: the parent is scaled differently in X and Y and this entity is "
    "turned";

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
    // srs.fr.3.43: the row has a warning badge, because the entity's world shape is approximated.
    bool approximated = false;
    // srs.fr.18.14: the row has an error badge whose tooltip names these.
    std::vector<std::string> problems;
    std::vector<TextRange> highlights;

    friend bool operator==(const HierarchyRow&, const HierarchyRow&) = default;
};

// What the Hierarchy panel shows this frame.
struct HierarchyView {
    std::string sceneName; // the root of the tree (srs.fr.18.1)
    std::vector<HierarchyRow> rows;
    // The scene has no entity at all: the panel shows its empty state (srs.fr.14.32).
    bool sceneIsEmpty = false;
    // True while a search hides rows; the fold arrows do nothing then.
    bool searching = false;
    // What to type next when the search is only `t:` or `id:`; empty otherwise.
    std::string hint;
};

// The Hierarchy panel's tree and search without a window (US-18.1, srs.fr.18.1 to 18.7). It keeps
// the search text and which rows are folded; the World is passed in each frame, so the tree always
// shows the scene as it is. Rows follow Hierarchy order: roots in root order (DEC-89.1), each
// followed by its children in sibling order (scene-file-format.md).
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

    // srs.fr.14.20: Lock of the panel tab menu. Unlocked, the panel shows the row of each new
    // selection; locked, it keeps showing the rows it shows. The marks on the selected rows always
    // follow the selection.
    [[nodiscard]] bool isLocked() const { return locked_; }
    void setLocked(bool locked) { locked_ = locked; }
    // Call it every frame with the primary selected entity, or noEntity. When that is a new one and
    // the panel is not locked, it expands the entity's ancestors and returns the entity, whose row
    // the panel then scrolls to; otherwise it returns noEntity.
    engine::EntityId followSelection(const engine::World& world, engine::EntityId primary);

    // srs.fr.18.8 to 18.10: a click on `id`'s row in `view`. A plain click selects only that
    // entity; Ctrl+click adds it to the selection or removes it; Shift+click selects every row of
    // `view` from the last clicked row to this one, or acts as a plain click when the last
    // clicked row is not in `view`.
    void click(const HierarchyView& view, engine::EntityId id, RowClick modifiers,
               EntityNavigation& selection);

    // srs.fr.16.14: selects every entity with a row in `view`.
    static void selectAll(const HierarchyView& view, EntityNavigation& selection);

    // srs.fr.18.38, 18.37: Collapse All and Expand All of the empty-area menu (E-02).
    void collapseAll(const engine::World& world);
    void expandAll() { collapsed_.clear(); }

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
    bool locked_ = false;
    engine::EntityId followed_ = engine::noEntity; // the selection the panel showed last
    engine::EntityId renaming_ = engine::noEntity;
};

// Gives `id` the name `name`, as the row's name editing does. False, changing nothing, when the
// entity does not exist, the name is empty, longer than 64 bytes (the Name component's limit) or
// already the entity's name.
bool renameEntity(engine::World& world, engine::EntityId id, std::string_view name);

// Where a dragged row is dropped relative to a row (srs.fr.18.18, 18.19): just above it or just
// below it among its siblings (the blue line), or onto it as its last child (the highlight).
enum class DropPlace { Above, Onto, Below };

// The place a drop at `fraction` of the row's height (0 at its top, 1 at its bottom) means: the
// top quarter is Above, the bottom quarter Below and the middle Onto.
[[nodiscard]] DropPlace dropPlaceAt(float fraction);

// A drop's row and place.
struct DropTarget {
    engine::EntityId row = engine::noEntity;
    DropPlace place = DropPlace::Onto;

    friend bool operator==(const DropTarget&, const DropTarget&) = default;
};

// The drop that `place` on the shown `row` means: just below an expanded row with children the
// line sits above its first child, so the drop goes there; otherwise the row and place as they
// are. `searching`: the rows are a search result, where no row shows its children.
[[nodiscard]] DropTarget resolveDrop(const engine::World& world, const HierarchyRow& row,
                                     DropPlace place, bool searching);

// Why `dragged` cannot be dropped at `place` of the row `target`, or nothing when it can. A drop
// onto itself or one of its descendants is refused (srs.fr.18.20), and so is a drop above or
// below a row that lies inside the dragged subtree, as that would make it its own ancestor.
[[nodiscard]] std::optional<std::string> dropProblem(const engine::World& world,
                                                     engine::EntityId dragged,
                                                     engine::EntityId target, DropPlace place);

// srs.fr.3.45: whether `dragged` can keep its world scale under its new parent; `target` is
// noEntity for a drop at the root. A drop that cannot is refused with the toast scaleDropProblem.
inline constexpr const char* scaleDropProblem = "Can't reparent: local scale would be below 0.001";
[[nodiscard]] bool dropKeepsScale(const engine::World& world, engine::EntityId dragged,
                                  engine::EntityId target, DropPlace place);

// Moves `dragged` as the drop asks; false, changing nothing, when dropProblem() finds a problem or
// dropKeepsScale() is false.
// Above or below a row places it there among that row's siblings, or among the roots for a root
// (DEC-89.1).
bool dropEntity(engine::World& world, engine::EntityId dragged, engine::EntityId target,
                DropPlace place);

// Makes `dragged` a root, as a drop on the empty area under the rows does; false when it already
// is one, does not exist or cannot keep its scale.
bool dropAtRoot(engine::World& world, engine::EntityId dragged);

// srs.fr.18.16: the entity the active camera follows, whose row shows the camera icon; noEntity
// when there is no active camera or it follows nothing.
[[nodiscard]] engine::EntityId cameraTarget(const engine::World& world,
                                            const engine::rendering::SceneOrder& sceneOrder);

// The parts of `name` that contain `text`, ignoring ASCII letter case; nothing for empty text.
[[nodiscard]] std::vector<TextRange> findMatches(std::string_view name, std::string_view text);

} // namespace editor
