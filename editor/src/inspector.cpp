#include "editor/inspector.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstring>
#include <utility>

#include "editor/entity_problems.hpp"
#include "editor/field_editing.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/schema.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/ecs/world_transform.hpp"
#include "engine/scene/scene_file.hpp"

namespace editor {

namespace {

// Keeps `value` while every entity agrees on it; a different one makes it "—" for good.
template <typename T>
void merge(std::optional<T>& shared, bool& first, const T& value) {
    if (first) {
        shared = value;
    } else if (shared && *shared != value) {
        shared.reset();
    }
}

std::vector<SharedComponent> componentsOf(const engine::World& world, engine::Entity e) {
    std::vector<SharedComponent> components;
    for (const engine::TypeId type : world.componentOrder(e)) {
        const engine::ComponentTypeInfo& info = *world.types().find(type);
        SharedComponent component{info.id, info.name, !info.alwaysEnabled, std::nullopt};
        if (component.hasCheckbox) {
            component.enabled = world.isComponentEnabled(e, type);
        }
        components.push_back(std::move(component));
    }
    return components;
}

// Calls `change` for each entity of `ids` the World has; true when one of the calls was.
template <typename Change>
bool forEachExisting(engine::World& world, const std::vector<engine::EntityId>& ids,
                     Change change) {
    bool changed = false;
    for (const engine::EntityId id : ids) {
        if (const std::optional<engine::Entity> e = world.find(id)) {
            changed = change(*e) || changed;
        }
    }
    return changed;
}

bool isUpper(char c) {
    return c >= 'A' && c <= 'Z';
}

bool isLowerOrDigit(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}

} // namespace

std::optional<EntityHeader> buildEntityHeader(const engine::World& world,
                                              const std::vector<engine::EntityId>& ids) {
    EntityHeader header;
    bool first = true;
    for (const engine::EntityId id : ids) {
        const std::optional<engine::Entity> e = world.find(id);
        if (!e) {
            continue;
        }
        const auto& info = world.get<engine::EntityInfoComponent>(*e);
        merge(header.enabled, first, world.isEnabled(*e));
        merge(header.name, first, std::string(world.get<engine::NameComponent>(*e).name.view()));
        merge(header.id, first, id);
        merge(header.tag, first, info.tag);
        merge(header.layer, first, info.layer);
        header.approximated = header.approximated || engine::isShapeApproximated(world, *e);
        std::vector<SharedComponent> components = componentsOf(world, *e);
        if (first) {
            header.components = std::move(components);
        } else {
            std::erase_if(header.components, [&components](SharedComponent& shared) {
                const auto found = std::find_if(
                    components.begin(), components.end(),
                    [&shared](const SharedComponent& other) { return other.type == shared.type; });
                if (found == components.end()) {
                    return true;
                }
                if (shared.enabled != found->enabled) {
                    shared.enabled.reset(); // srs.fr.22.9: "—"
                }
                return false;
            });
        }
        header.ids.push_back(id);
        first = false;
    }
    if (header.ids.empty()) {
        return std::nullopt;
    }
    if (header.ids.size() == 1) {
        header.problems = entityProblems(world, *world.find(header.ids.front()));
    }
    return header;
}

std::vector<engine::EntityId>
InspectorModel::shownEntities(const engine::World& world,
                              const std::vector<engine::EntityId>& selection) {
    if (locked_) {
        const bool anyLeft = std::any_of(locked_->begin(), locked_->end(),
                                         [&world](auto id) { return world.find(id).has_value(); });
        if (anyLeft) {
            return *locked_;
        }
        locked_.reset();
    }
    return selection;
}

void InspectorModel::toggleLock(const std::vector<engine::EntityId>& shown) {
    if (locked_ || shown.empty()) {
        locked_.reset();
    } else {
        locked_ = shown;
    }
}

bool setEntitiesEnabled(engine::World& world, const std::vector<engine::EntityId>& ids,
                        bool enabled) {
    return forEachExisting(world, ids, [&world, enabled](engine::Entity e) {
        if (world.isEnabled(e) == enabled) {
            return false;
        }
        world.setEnabled(e, enabled);
        return true;
    });
}

bool renameEntities(engine::World& world, const std::vector<engine::EntityId>& ids,
                    std::string_view name) {
    // The Name component holds 64 bytes; assign() refuses a longer name.
    if (name.empty()) {
        return false;
    }
    return forEachExisting(world, ids, [&world, name](engine::Entity e) {
        auto& component = world.get<engine::NameComponent>(e);
        return component.name.view() != name && component.name.assign(name);
    });
}

bool setEntitiesTag(engine::World& world, const std::vector<engine::EntityId>& ids,
                    engine::TagId tag) {
    return forEachExisting(world, ids, [&world, tag](engine::Entity e) {
        auto& info = world.get<engine::EntityInfoComponent>(e);
        if (info.tag == tag) {
            return false;
        }
        info.tag = tag;
        return true;
    });
}

bool setEntitiesLayer(engine::World& world, const std::vector<engine::EntityId>& ids,
                      std::uint8_t layer) {
    if (layer >= TagsAndLayers::layerCount) {
        return false;
    }
    return forEachExisting(world, ids, [&world, layer](engine::Entity e) {
        auto& info = world.get<engine::EntityInfoComponent>(e);
        if (info.layer == layer) {
            return false;
        }
        info.layer = layer;
        return true;
    });
}

std::string headerStepName(std::string_view action, const engine::World& world,
                           const std::vector<engine::EntityId>& ids) {
    std::vector<engine::Entity> existing;
    for (const engine::EntityId id : ids) {
        if (const std::optional<engine::Entity> e = world.find(id)) {
            existing.push_back(*e);
        }
    }
    std::string name(action);
    if (existing.size() == 1) {
        name += ' ';
        name += world.get<engine::NameComponent>(existing.front()).name.view();
    } else {
        name += ' ' + std::to_string(existing.size()) + " Entities";
    }
    return name;
}

std::string tagLabel(const TagsAndLayers& labels, engine::TagId tag) {
    const auto index = static_cast<std::size_t>(tag);
    if (index < labels.tags.size()) {
        return labels.tags[index];
    }
    return "Tag " + std::to_string(index);
}

std::string layerLabel(const TagsAndLayers& labels, std::uint8_t layer) {
    if (layer < labels.layers.size() && !labels.layers.at(layer).empty()) {
        return labels.layers.at(layer);
    }
    return "Layer " + std::to_string(layer);
}

std::string componentLabel(std::string_view typeName) {
    std::string label;
    for (std::size_t i = 0; i < typeName.size(); ++i) {
        if (i > 0 && isUpper(typeName[i]) && isLowerOrDigit(typeName[i - 1])) {
            label.push_back(' ');
        }
        label.push_back(typeName[i]);
    }
    return label;
}

// --- Component foldouts (US-22.2) ---

void markWrittenIfTracked(engine::World& world, engine::Entity e, engine::TypeId type) {
    if (type == engine::typeIdOf<engine::PositionComponent>()) {
        world.markWritten<engine::PositionComponent>(e);
        world.settleMoves();
    } else if (type == engine::typeIdOf<engine::VelocityComponent>()) {
        world.markWritten<engine::VelocityComponent>(e);
    }
}

namespace {

// Replaces the component's bytes with `bytes` when they differ.
bool overwrite(engine::World& world, engine::Entity e, const engine::ComponentTypeInfo& info,
               const std::vector<std::byte>& bytes) {
    void* raw = world.component(e, info.id);
    if (raw == nullptr || bytes.size() != info.size ||
        std::memcmp(raw, bytes.data(), info.size) == 0) {
        return false;
    }
    std::memcpy(raw, bytes.data(), info.size);
    markWrittenIfTracked(world, e, info.id);
    return true;
}

bool present(const engine::World& world, engine::Entity e, engine::TypeId type,
             const std::vector<engine::TypeId>& removed) {
    const engine::ComponentTypeInfo* info = world.types().find(type);
    return info != nullptr && world.component(e, type) != nullptr &&
           std::find(removed.begin(), removed.end(), type) == removed.end();
}

} // namespace

std::string requirementLabel(const engine::World& world, const std::vector<engine::TypeId>& anyOf) {
    std::string label;
    for (const engine::TypeId type : anyOf) {
        if (const engine::ComponentTypeInfo* info = world.types().find(type)) {
            label += (label.empty() ? "" : " or ") + componentLabel(info->name);
        }
    }
    return label;
}

bool setComponentsEnabled(engine::World& world, const std::vector<engine::EntityId>& ids,
                          engine::TypeId type, bool enabled) {
    const engine::ComponentTypeInfo* info = world.types().find(type);
    if (info == nullptr || info->alwaysEnabled || info->builtIn) {
        return false;
    }
    return forEachExisting(world, ids, [&world, type, enabled](engine::Entity e) {
        if (world.component(e, type) == nullptr || world.isComponentEnabled(e, type) == enabled) {
            return false;
        }
        world.setComponentEnabled(e, type, enabled);
        return true;
    });
}

bool resetComponents(engine::World& world, const std::vector<engine::EntityId>& ids,
                     engine::TypeId type) {
    const engine::ComponentTypeInfo* info = world.types().find(type);
    if (info == nullptr || info->builtIn) {
        return false;
    }
    return forEachExisting(world, ids, [&world, info](engine::Entity e) {
        return overwrite(world, e, *info, info->defaultValue);
    });
}

std::vector<engine::TypeId> componentsNeeding(const engine::World& world,
                                              const std::vector<engine::EntityId>& ids,
                                              engine::TypeId type) {
    std::vector<engine::TypeId> needing;
    for (const engine::EntityId id : ids) {
        const std::optional<engine::Entity> e = world.find(id);
        if (!e || world.component(*e, type) == nullptr) {
            continue;
        }
        const std::vector<engine::TypeId> order = world.componentOrder(*e);
        std::vector<engine::TypeId> removed{type};
        // A component needs a removed one when one of its requirements was met and no longer
        // is; removing it may leave another without what it needs, so repeat until none.
        for (bool more = true; more;) {
            more = false;
            for (const engine::TypeId other : order) {
                if (std::find(removed.begin(), removed.end(), other) != removed.end()) {
                    continue;
                }
                for (const std::vector<engine::TypeId>& anyOf :
                     world.types().find(other)->requiredComponents) {
                    const auto met = [&](const std::vector<engine::TypeId>& gone) {
                        return std::any_of(anyOf.begin(), anyOf.end(), [&](engine::TypeId t) {
                            return present(world, *e, t, gone);
                        });
                    };
                    if (met({}) && !met(removed)) {
                        removed.push_back(other);
                        more = true;
                        break;
                    }
                }
            }
        }
        for (const engine::TypeId other : order) {
            const bool gone =
                other != type && std::find(removed.begin(), removed.end(), other) != removed.end();
            if (gone && std::find(needing.begin(), needing.end(), other) == needing.end()) {
                needing.push_back(other);
            }
        }
    }
    return needing;
}

bool removeComponents(engine::World& world, const std::vector<engine::EntityId>& ids,
                      const std::vector<engine::TypeId>& types) {
    return forEachExisting(world, ids, [&world, &types](engine::Entity e) {
        bool changed = false;
        for (const engine::TypeId type : types) {
            const engine::ComponentTypeInfo* info = world.types().find(type);
            if (info != nullptr && !info->builtIn && world.component(e, type) != nullptr) {
                world.removeComponent(e, type);
                changed = true;
            }
        }
        return changed;
    });
}

bool canMoveComponent(const EntityHeader& header, engine::TypeId type, int step) {
    const auto found =
        std::find_if(header.components.begin(), header.components.end(),
                     [type](const SharedComponent& component) { return component.type == type; });
    if (found == header.components.end()) {
        return false;
    }
    const auto index = found - header.components.begin();
    const auto target = index + step;
    return target >= 0 && target < static_cast<std::ptrdiff_t>(header.components.size());
}

bool moveComponent(engine::World& world, const std::vector<engine::EntityId>& ids,
                   engine::TypeId type, int step) {
    return forEachExisting(world, ids, [&world, type, step](engine::Entity e) {
        std::vector<engine::TypeId> order = world.componentOrder(e);
        const auto found = std::find(order.begin(), order.end(), type);
        if (found == order.end()) {
            return false;
        }
        const auto index = found - order.begin();
        const auto target = index + step;
        if (target < 0 || target >= static_cast<std::ptrdiff_t>(order.size())) {
            return false;
        }
        std::swap(order[static_cast<std::size_t>(index)], order[static_cast<std::size_t>(target)]);
        world.setComponentOrder(e, order);
        return true;
    });
}

std::string copyComponentText(const engine::World& world, engine::EntityId id,
                              engine::TypeId type) {
    const std::optional<engine::Entity> e = world.find(id);
    const engine::ComponentTypeInfo* info = world.types().find(type);
    if (!e || info == nullptr || info->builtIn || world.component(*e, type) == nullptr) {
        return {};
    }
    return engine::componentText(world.types(), *info, world.component(*e, type));
}

bool canPasteComponentValues(const engine::World& world, engine::TypeId type,
                             std::string_view clipboard) {
    const engine::ComponentTypeInfo* info = world.types().find(type);
    const std::optional<std::string> copied = engine::componentTextType(clipboard);
    return info != nullptr && copied && *copied == info->name;
}

bool pasteComponentValues(engine::World& world, const std::vector<engine::EntityId>& ids,
                          engine::TypeId type, std::string_view clipboard) {
    if (!canPasteComponentValues(world, type, clipboard)) {
        return false;
    }
    const engine::ComponentTypeInfo& info = *world.types().find(type);
    return forEachExisting(world, ids, [&](engine::Entity e) {
        const void* raw = world.component(e, type);
        if (raw == nullptr) {
            return false;
        }
        std::vector<std::byte> bytes(info.size);
        std::memcpy(bytes.data(), raw, info.size);
        (void)engine::readComponentText(world.types(), info, clipboard, bytes.data());
        return overwrite(world, e, info, bytes);
    });
}

namespace {

const engine::ComponentTypeInfo* clipboardType(const engine::World& world,
                                               std::string_view clipboard) {
    const std::optional<std::string> name = engine::componentTextType(clipboard);
    const engine::ComponentTypeInfo* info = name ? world.types().find(*name) : nullptr;
    return info != nullptr && !info->builtIn ? info : nullptr;
}

} // namespace

bool canPasteAsNewComponent(const engine::World& world, const std::vector<engine::EntityId>& ids,
                            std::string_view clipboard) {
    const engine::ComponentTypeInfo* info = clipboardType(world, clipboard);
    if (info == nullptr) {
        return false;
    }
    bool anyEntity = false;
    for (const engine::EntityId id : ids) {
        if (const std::optional<engine::Entity> e = world.find(id)) {
            if (world.component(*e, info->id) != nullptr) {
                return false;
            }
            anyEntity = true;
        }
    }
    return anyEntity;
}

bool pasteAsNewComponent(engine::World& world, const std::vector<engine::EntityId>& ids,
                         std::string_view clipboard) {
    if (!canPasteAsNewComponent(world, ids, clipboard)) {
        return false;
    }
    const engine::ComponentTypeInfo& info = *clipboardType(world, clipboard);
    return forEachExisting(world, ids, [&](engine::Entity e) {
        void* raw = world.addComponent(e, info.id);
        (void)engine::readComponentText(world.types(), info, clipboard, raw);
        markWrittenIfTracked(world, e, info.id);
        return true;
    });
}

ComponentInfo componentInfo(const engine::World& world, engine::TypeId type) {
    ComponentInfo result;
    const engine::ComponentTypeInfo* info = world.types().find(type);
    if (info == nullptr) {
        return result;
    }
    result.label = componentLabel(info->name);
    result.description = info->description;
    for (const engine::FieldInfo& field : info->fields) {
        result.fields.push_back({field.name, shownUnit(field.unit), field.description});
    }
    for (const std::vector<engine::TypeId>& anyOf : info->requiredComponents) {
        if (std::string label = requirementLabel(world, anyOf); !label.empty()) {
            result.needs.push_back(std::move(label));
        }
    }
    const engine::Schema schema = engine::buildSchema(world);
    if (const auto found = schema.readBy.find(info->name); found != schema.readBy.end()) {
        result.readBy = found->second;
    }
    if (const auto found = schema.writtenBy.find(info->name); found != schema.writtenBy.end()) {
        result.writtenBy = found->second;
    }
    return result;
}

std::string componentQuestion(std::string_view typeName) {
    return "Explain what the " + componentLabel(typeName) + " component does in this entity.";
}

std::string componentDocumentationUrl(std::string_view typeName) {
    // The engine's own components, each a section of docs/components.md §3.
    static constexpr std::array<std::string_view, 14> described{
        "Position",        "Velocity",    "RigidBody",  "BoxCollider", "CircleCollider",
        "PolygonCollider", "Sprite",      "Camera",     "PlayerInput", "InputState",
        "Inventory",       "Collectible", "Unlockable", "Objective"};
    std::string anchor = "custom-components";
    if (std::find(described.begin(), described.end(), typeName) != described.end()) {
        anchor.clear();
        for (const char c : componentLabel(typeName)) {
            anchor +=
                c == ' ' ? '-' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    return "https://github.com/team1-sp/project/blob/main/docs/components.md#" + anchor;
}

} // namespace editor
