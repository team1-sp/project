#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "editor/project_paths.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/tag_id.hpp"
#include "engine/ecs/type_id.hpp"

namespace engine {
class World;
}

namespace editor {

// A component that every shown entity has, for its foldout below the header (srs.fr.22.1, 22.9).
struct SharedComponent {
    engine::TypeId type{};
    std::string name; // the type's name, such as "BoxCollider"

    friend bool operator==(const SharedComponent&, const SharedComponent&) = default;
};

// What the Inspector's entity header shows (C-05, srs.fr.22.1). Each value is the shown
// entities' common value, or nothing when they differ, which the Inspector shows as "—"
// (srs.fr.22.9).
struct EntityHeader {
    std::vector<engine::EntityId> ids; // the shown entities, each one in the World
    std::optional<bool> enabled;
    std::optional<std::string> name;
    std::optional<engine::EntityId> id;
    std::optional<engine::TagId> tag;
    std::optional<std::uint8_t> layer;
    // The components all of them have, in the types' registration order. The built-in Name,
    // EntityInfo and Hierarchy components are left out: the header shows them.
    std::vector<SharedComponent> components;
};

// The header of `ids`, skipping IDs the World does not have (an entity destroyed by undo);
// nothing when none is left.
[[nodiscard]] std::optional<EntityHeader>
buildEntityHeader(const engine::World& world, const std::vector<engine::EntityId>& ids);

// Which entities the Inspector shows, and its padlock (srs.fr.22.8). Unlocked, it shows the
// selection; locked, it keeps showing the entities it showed when the padlock was clicked,
// whatever the selection becomes.
class InspectorModel {
public:
    // The entities to show for `selection`. A lock whose entities are all gone (deleted, undone,
    // or another scene opened) opens again, and the selection is shown.
    [[nodiscard]] std::vector<engine::EntityId>
    shownEntities(const engine::World& world, const std::vector<engine::EntityId>& selection);

    [[nodiscard]] bool isLocked() const { return locked_.has_value(); }
    // A click on the padlock: locks to `shown`, or opens the lock.
    void toggleLock(const std::vector<engine::EntityId>& shown);
    void unlock() { locked_.reset(); }

private:
    std::optional<std::vector<engine::EntityId>> locked_;
};

// The header's edits, applied to every entity of `ids` that exists (srs.fr.22.9). Each returns
// true when it changed at least one entity.
// srs.fr.22.2: the entity enabled flag; queries, and so every system, skip a disabled entity.
bool setEntitiesEnabled(engine::World& world, const std::vector<engine::EntityId>& ids,
                        bool enabled);
// srs.fr.22.3: refused, changing nothing, for an empty name or one over 64 bytes.
bool renameEntities(engine::World& world, const std::vector<engine::EntityId>& ids,
                    std::string_view name);
// srs.fr.22.5.
bool setEntitiesTag(engine::World& world, const std::vector<engine::EntityId>& ids,
                    engine::TagId tag);
// srs.fr.22.7: refused for a layer outside 0 to 31.
bool setEntitiesLayer(engine::World& world, const std::vector<engine::EntityId>& ids,
                      std::uint8_t layer);

// The undo step of a header edit (srs.fr.16.4): "Rename Ball" for one entity, "Rename 3
// Entities" for several.
[[nodiscard]] std::string headerStepName(std::string_view action, const engine::World& world,
                                         const std::vector<engine::EntityId>& ids);

// The names Tag ▾ and Layer ▾ show. A tag past the end of the list shows as "Tag 7" and an
// unnamed layer as "Layer 5", so that a value the lists do not name is still shown.
[[nodiscard]] std::string tagLabel(const TagsAndLayers& labels, engine::TagId tag);
[[nodiscard]] std::string layerLabel(const TagsAndLayers& labels, std::uint8_t layer);

// A component type's name as a foldout shows it: "BoxCollider" becomes "Box Collider".
[[nodiscard]] std::string componentLabel(std::string_view typeName);

} // namespace editor
