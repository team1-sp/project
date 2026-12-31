#include "editor/component_picker.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "editor/inspector.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace editor {

namespace {

// Registered types the user does not add: the engine keeps them on its own runtime entities.
constexpr std::array<std::string_view, 1> runtimeOnly{"InputState"};

bool inMenu(std::string_view typeName) {
    const std::vector<ComponentMenuCategory>& layout = componentMenuLayout();
    return std::any_of(layout.begin(), layout.end(), [typeName](const auto& category) {
        return std::any_of(category.items.begin(), category.items.end(),
                           [typeName](const auto& item) { return item.typeName == typeName; });
    });
}

std::string lowered(std::string_view text) {
    std::string result(text);
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

bool contains(std::string_view text, const std::string& loweredPart) {
    return lowered(text).find(loweredPart) != std::string::npos;
}

ComponentChoice choiceOf(const engine::TypeRegistry& types, std::string_view typeName,
                         std::string_view label, std::string_view category) {
    ComponentChoice choice{
        std::string(typeName), std::string(label), std::string(category), std::nullopt, {}};
    if (const engine::ComponentTypeInfo* info = types.find(typeName);
        info != nullptr && !info->builtIn) {
        choice.type = info->id;
        choice.description = info->description;
    }
    return choice;
}

} // namespace

const std::vector<ComponentMenuCategory>& componentMenuLayout() {
    // srs.fr.22.53, with the names the components are registered under. AudioSource and
    // Inventory come with their own stories and are not registered yet.
    static const std::vector<ComponentMenuCategory> layout{
        {"Core", {{"Position", "Position"}, {"Velocity", "Velocity"}}},
        {"Rendering", {{"Sprite", "Sprite"}, {"Camera", "Camera"}}},
        {"Audio", {{"AudioSource", "Audio Source"}}},
        {"Physics",
         {{"RigidBody", "RigidBody"},
          {"BoxCollider", "Box Collider"},
          {"CircleCollider", "Circle Collider"},
          {"PolygonCollider", "Polygon Collider"}}},
        {"Input", {{"PlayerInput", "Player Input"}}},
        {"Gameplay",
         {{"Inventory", "Inventory"},
          {"Collectible", "Collectible"},
          {"Unlockable", "Unlockable"},
          {"Objective", "Objective"}}},
    };
    return layout;
}

std::vector<ComponentCategory> componentMenuCategories(const engine::TypeRegistry& types) {
    std::vector<ComponentCategory> categories;
    for (const ComponentMenuCategory& category : componentMenuLayout()) {
        ComponentCategory entry{std::string(category.name), {}};
        for (const ComponentMenuItem& item : category.items) {
            entry.components.push_back(choiceOf(types, item.typeName, item.label, category.name));
        }
        categories.push_back(std::move(entry));
    }
    return categories;
}

std::vector<ComponentCategory> componentCatalog(const engine::TypeRegistry& types) {
    std::vector<ComponentCategory> catalog = componentMenuCategories(types);
    ComponentCategory custom{std::string(customCategory), {}};
    for (const engine::ComponentTypeInfo& info : types.components()) {
        if (info.builtIn || inMenu(info.name) ||
            std::find(runtimeOnly.begin(), runtimeOnly.end(), info.name) != runtimeOnly.end()) {
            continue;
        }
        custom.components.push_back(
            choiceOf(types, info.name, componentLabel(info.name), customCategory));
    }
    if (!custom.components.empty()) {
        catalog.push_back(std::move(custom));
    }
    return catalog;
}

bool canAddComponent(const engine::World& world, const std::vector<engine::EntityId>& ids,
                     const ComponentChoice& choice) {
    if (!choice.type) {
        return false;
    }
    return std::any_of(ids.begin(), ids.end(), [&world, &choice](engine::EntityId id) {
        const std::optional<engine::Entity> e = world.find(id);
        return e && world.component(*e, *choice.type) == nullptr;
    });
}

AddComponentResult addComponentToEntities(engine::World& world,
                                          const std::vector<engine::EntityId>& ids,
                                          engine::TypeId type) {
    AddComponentResult result;
    const engine::ComponentTypeInfo* info = world.types().find(type);
    if (info == nullptr || info->builtIn) {
        return result;
    }
    for (const engine::EntityId id : ids) {
        const std::optional<engine::Entity> e = world.find(id);
        if (!e) {
            continue;
        }
        if (world.component(*e, type) != nullptr) {
            result.skipped.push_back(id);
            continue;
        }
        std::vector<engine::TypeId> order = world.componentOrder(*e);
        // What it needs comes before it (srs.fr.3.35), so its own foldout is the last one.
        for (const engine::TypeId needed : world.addRequiredComponents(*e, type)) {
            order.push_back(needed);
        }
        (void)world.addComponent(*e, type);
        markWrittenIfTracked(world, *e, type);
        order.push_back(type);
        world.setComponentOrder(*e, order);
        result.added.push_back(id);
    }
    return result;
}

std::string skippedComponentWarning(const engine::World& world, engine::EntityId id,
                                    std::string_view label) {
    std::string name = "Entity " + std::to_string(static_cast<std::uint64_t>(id));
    if (const std::optional<engine::Entity> e = world.find(id)) {
        name = std::string(world.get<engine::NameComponent>(*e).name.view());
    }
    const char first =
        label.empty() ? 'x'
                      : static_cast<char>(std::tolower(static_cast<unsigned char>(label.front())));
    const bool vowel = first == 'a' || first == 'e' || first == 'i' || first == 'o' || first == 'u';
    return name + " already has " + (vowel ? "an " : "a ") + std::string(label) +
           "; it was not added again.";
}

// --- ComponentPickerModel ---

void ComponentPickerModel::open(std::vector<engine::EntityId> ids) {
    open_ = true;
    ids_ = std::move(ids);
    search_.clear();
    category_.reset();
    highlighted_ = 0;
}

void ComponentPickerModel::setSearch(std::string search) {
    if (search != search_) {
        highlighted_ = 0;
    }
    search_ = std::move(search);
}

void ComponentPickerModel::openCategory(std::string category) {
    category_ = std::move(category);
    search_.clear();
    highlighted_ = 0;
}

void ComponentPickerModel::back() {
    category_.reset();
    highlighted_ = 0;
}

std::vector<ComponentPickerModel::Row>
ComponentPickerModel::rows(const engine::World& world,
                           const std::vector<ComponentCategory>& catalog) const {
    std::vector<Row> rows;
    const auto componentRow = [this, &world](const ComponentChoice& choice) {
        return Row{false, choice.label, choice, canAddComponent(world, ids_, choice)};
    };
    if (!search_.empty()) {
        const std::string part = lowered(search_);
        for (const ComponentCategory& category : catalog) {
            for (const ComponentChoice& choice : category.components) {
                if (contains(choice.label, part) || contains(choice.typeName, part)) {
                    rows.push_back(componentRow(choice));
                }
            }
        }
        return rows;
    }
    for (const ComponentCategory& category : catalog) {
        if (!category_) {
            rows.push_back(Row{true, category.name, {}, true});
        } else if (category.name == *category_) {
            for (const ComponentChoice& choice : category.components) {
                rows.push_back(componentRow(choice));
            }
        }
    }
    return rows;
}

int ComponentPickerModel::highlighted(std::size_t rowCount) const {
    if (rowCount == 0) {
        return -1;
    }
    return std::clamp(highlighted_, 0, static_cast<int>(rowCount) - 1);
}

void ComponentPickerModel::moveHighlight(int step, std::size_t rowCount) {
    if (rowCount == 0) {
        highlighted_ = 0;
        return;
    }
    highlighted_ = std::clamp(highlighted(rowCount) + step, 0, static_cast<int>(rowCount) - 1);
}

ComponentPickerModel::Choice ComponentPickerModel::choose(const Row& row) {
    Choice choice;
    if (row.isCategory) {
        openCategory(row.label);
        choice.category = row.label;
    } else if (row.enabled) {
        choice.component = row.component;
        close();
    }
    return choice;
}

std::string pickerDescription(const ComponentPickerModel::Row& row,
                              const std::vector<ComponentCategory>& catalog) {
    if (row.isCategory) {
        std::string names;
        for (const ComponentCategory& category : catalog) {
            if (category.name != row.label) {
                continue;
            }
            for (const ComponentChoice& choice : category.components) {
                names += (names.empty() ? "" : ", ") + choice.label;
            }
        }
        return row.label + " components: " + names + ".";
    }
    if (!row.component.type) {
        return row.component.label + " is not available yet: it comes with a later story.";
    }
    std::string text = row.component.description;
    if (!row.enabled) {
        text += (text.empty() ? "" : "\n\n") +
                std::string("The selected entities already have this component.");
    }
    return text;
}

} // namespace editor
