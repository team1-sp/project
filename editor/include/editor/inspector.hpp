#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "editor/project_paths.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/entity.hpp"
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
    // srs.fr.22.11: Position and Velocity have no checkbox. `enabled` is the entities' common
    // enabled flag, or nothing when they differ.
    bool hasCheckbox = false;
    std::optional<bool> enabled;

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
    // srs.fr.3.43: a shown entity's world shape is approximated (warning badge).
    bool approximated = false;
    // srs.fr.18.15: what the Hierarchy's error badge says, when one entity is shown.
    std::vector<std::string> problems;
    // The components all of them have, in the first entity's component order (srs.fr.22.16). The
    // built-in Name, EntityInfo and Hierarchy components are left out: the header shows them.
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
// The labels of the types that each meet one requirement of a component (srs.fr.3.34), "Box
// Collider or Circle Collider"; empty when none of them is registered.
[[nodiscard]] std::string requirementLabel(const engine::World& world,
                                           const std::vector<engine::TypeId>& anyOf);

// --- Component foldouts (US-22.2, srs.fr.22.10 to 22.21) ---
// Each edit applies to every entity of `ids` that exists and has the component (srs.fr.22.9), and
// returns true when it changed at least one entity.

// Position and Velocity keep pending-write marks; an Inspector change in Play mode reaches the
// body through them, like a gameplay write (srs.fr.3.22).
void markWrittenIfTracked(engine::World& world, engine::Entity e, engine::TypeId type);

// srs.fr.22.11: the component enabled flag; queries, and so every system, skip a disabled
// component. Refused for Position and Velocity, which have no flag.
bool setComponentsEnabled(engine::World& world, const std::vector<engine::EntityId>& ids,
                          engine::TypeId type, bool enabled);
// srs.fr.22.14: every field back to the type's default value.
bool resetComponents(engine::World& world, const std::vector<engine::EntityId>& ids,
                     engine::TypeId type);

// srs.fr.22.15: the other components of the entities that would lose a component they need
// (srs.fr.3.34) if `type` were removed, and then the ones those need, each type once, in the
// first entity's order. Empty when nothing needs it.
[[nodiscard]] std::vector<engine::TypeId>
componentsNeeding(const engine::World& world, const std::vector<engine::EntityId>& ids,
                  engine::TypeId type);
// Removes the components of `types` from each entity; systems stop matching it (srs.fr.2.16).
bool removeComponents(engine::World& world, const std::vector<engine::EntityId>& ids,
                      const std::vector<engine::TypeId>& types);

// srs.fr.22.16: moves the component one place up (-1) or down (+1) in each entity's order.
// canMoveComponent says whether the header's foldout has a place to move to.
[[nodiscard]] bool canMoveComponent(const EntityHeader& header, engine::TypeId type, int step);
bool moveComponent(engine::World& world, const std::vector<engine::EntityId>& ids,
                   engine::TypeId type, int step);

// srs.fr.22.17 to 22.19: the clipboard holds a component as engine::componentText().
// The text of the component of `id`; empty when the entity or the component is gone.
[[nodiscard]] std::string copyComponentText(const engine::World& world, engine::EntityId id,
                                            engine::TypeId type);
// Paste Component Values is enabled when the clipboard holds a component of `type`.
[[nodiscard]] bool canPasteComponentValues(const engine::World& world, engine::TypeId type,
                                           std::string_view clipboard);
bool pasteComponentValues(engine::World& world, const std::vector<engine::EntityId>& ids,
                          engine::TypeId type, std::string_view clipboard);
// Paste as New Component is enabled when the clipboard holds a component of a registered type
// that none of the entities has.
[[nodiscard]] bool canPasteAsNewComponent(const engine::World& world,
                                          const std::vector<engine::EntityId>& ids,
                                          std::string_view clipboard);
bool pasteAsNewComponent(engine::World& world, const std::vector<engine::EntityId>& ids,
                         std::string_view clipboard);

// What the (i) popover shows (srs.fr.22.12): the semantic description of a component type.
struct ComponentInfo {
    struct Field {
        std::string name;
        std::string unit; // "m", "kg", ...; empty for a field without a unit
        std::string description;
    };
    std::string label; // "Box Collider"
    std::string description;
    std::vector<Field> fields;
    std::vector<std::string> needs;     // "Position", "Box Collider or Circle Collider"
    std::vector<std::string> readBy;    // system names
    std::vector<std::string> writtenBy; // system names
};
[[nodiscard]] ComponentInfo componentInfo(const engine::World& world, engine::TypeId type);

// srs.fr.22.20: the question Ask AI about Component sends with the entity as context.
[[nodiscard]] std::string componentQuestion(std::string_view typeName);

// srs.fr.22.21: the component's section of docs/components.md in the project repository
// (DEC-99.1). A type the engine does not describe there opens the page's custom component part.
[[nodiscard]] std::string componentDocumentationUrl(std::string_view typeName);

} // namespace editor
