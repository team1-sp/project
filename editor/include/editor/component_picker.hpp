#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/type_id.hpp"

namespace engine {
class TypeRegistry;
class World;
} // namespace engine

namespace editor {

// --- Adding components (US-22.5, srs.fr.22.47 to 22.55) ---

// One component the Component menu (D-05) and the Add Component picker (F-03) offer.
struct ComponentChoice {
    std::string typeName; // the registered type's name, "BoxCollider"
    std::string label;    // as the menu and the picker show it, "Box Collider"
    std::string category; // "Physics"
    // Nothing for a component whose story is not built yet (Audio Source, Inventory): it is
    // listed, and stays disabled (srs.fr.14.5).
    std::optional<engine::TypeId> type;
    std::string description; // the type's semantic description (srs.fr.22.50); empty if none
};

struct ComponentCategory {
    std::string name;
    std::vector<ComponentChoice> components;
};

// The name of the picker's category for the project's own component types (US-2.7).
inline constexpr std::string_view customCategory = "Custom";

// The Component menu's layout (D-05), window-free and without a registry, so the menu bar can be
// built before a project opens: each category with its components' registered names and labels.
struct ComponentMenuItem {
    std::string_view typeName;
    std::string_view label;
};
struct ComponentMenuCategory {
    std::string_view name;
    std::vector<ComponentMenuItem> items;
};
[[nodiscard]] const std::vector<ComponentMenuCategory>& componentMenuLayout();

// The Component menu's categories and components, in the order of srs.fr.22.53: Core (Position,
// Velocity), Rendering (Sprite, Camera), Audio (Audio Source), Physics (RigidBody, Box Collider,
// Circle Collider, Polygon Collider), Input (Player Input) and Gameplay (Inventory, Collectible,
// Unlockable, Objective). Types come from `types`. Tag and layer are entity properties, not
// components.
[[nodiscard]] std::vector<ComponentCategory>
componentMenuCategories(const engine::TypeRegistry& types);

// What the picker lists: the menu's categories, then Custom with the other registered types a
// user can add (project-script components, DEC-101.1), when there are any. Built-in and
// runtime-only types (InputState) are left out.
[[nodiscard]] std::vector<ComponentCategory> componentCatalog(const engine::TypeRegistry& types);

// srs.fr.22.52, 22.54: the choice can be added when it is built and at least one entity of `ids`
// that exists does not have it yet.
[[nodiscard]] bool canAddComponent(const engine::World& world,
                                   const std::vector<engine::EntityId>& ids,
                                   const ComponentChoice& choice);

// What addComponentToEntities() did, entity by entity.
struct AddComponentResult {
    std::vector<engine::EntityId> added;
    std::vector<engine::EntityId> skipped; // already had it
};

// Adds the type's default component to each entity of `ids` that exists and lacks it, and places
// it last in the entity's component order, so its foldout is at the bottom (srs.fr.22.51).
// The components it needs and the entity lacks are added just above it (srs.fr.3.35).
// Entities that already have it are skipped (srs.fr.22.54); IDs the World does not have are left
// out of both lists.
AddComponentResult addComponentToEntities(engine::World& world,
                                          const std::vector<engine::EntityId>& ids,
                                          engine::TypeId type);

// srs.fr.22.54: the Console warning for an entity that already had the component:
// "Player already has a Box Collider; it was not added again."
[[nodiscard]] std::string skippedComponentWarning(const engine::World& world, engine::EntityId id,
                                                  std::string_view label);

// The Add Component picker's state (F-03): its search text, the open category and the highlighted
// row. The picker draws rows(); the Inspector and the Component menu act on what it returns.
class ComponentPickerModel {
public:
    struct Row {
        bool isCategory = false;
        std::string label;         // the category or the component
        ComponentChoice component; // for a component row
        // A component the entities already have, or whose story is not built, is shown disabled
        // (srs.fr.22.52); a category is always enabled.
        bool enabled = true;
    };

    // Opens the picker on the category list with an empty search, for the entities `ids`.
    void open(std::vector<engine::EntityId> ids);
    void close() { open_ = false; }
    [[nodiscard]] bool isOpen() const { return open_; }
    [[nodiscard]] const std::vector<engine::EntityId>& entities() const { return ids_; }

    // srs.fr.22.48: a search lists, from every category, the components whose names contain the
    // text, ignoring case; an empty search shows the categories or the open category again.
    void setSearch(std::string search);
    [[nodiscard]] const std::string& search() const { return search_; }

    // srs.fr.22.49: a category's components, and the Back arrow to the category list.
    void openCategory(std::string category);
    void back();
    [[nodiscard]] const std::optional<std::string>& category() const { return category_; }
    [[nodiscard]] bool canGoBack() const { return search_.empty() && category_.has_value(); }

    // The rows shown now, from `catalog` (componentCatalog()).
    [[nodiscard]] std::vector<Row> rows(const engine::World& world,
                                        const std::vector<ComponentCategory>& catalog) const;

    // srs.fr.22.50: the row whose description the right pane shows; the mouse and the arrow keys
    // move it. Clamped to the rows shown.
    [[nodiscard]] int highlighted(std::size_t rowCount) const;
    void highlight(int row) { highlighted_ = row; }
    void moveHighlight(int step, std::size_t rowCount);

    // What clicking a row or pressing Enter on it asks for.
    struct Choice {
        std::optional<std::string> category;      // a category was opened
        std::optional<ComponentChoice> component; // a component is to be added
    };
    // srs.fr.22.49, 22.51: a category row opens the category; an enabled component row is
    // returned for adding and closes the picker; a disabled one does nothing.
    Choice choose(const Row& row);

private:
    bool open_ = false;
    std::vector<engine::EntityId> ids_;
    std::string search_;
    std::optional<std::string> category_;
    int highlighted_ = 0;
};

// The text the picker's right pane shows for a row (srs.fr.22.50): a component's semantic
// description, with why it is disabled; a category's component names.
[[nodiscard]] std::string pickerDescription(const ComponentPickerModel::Row& row,
                                            const std::vector<ComponentCategory>& catalog);

} // namespace editor
