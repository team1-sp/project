#include "editor/inspector.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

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
    world.forEachComponent(e, [&](const engine::ComponentTypeInfo& info, const void*) {
        if (!info.builtIn) {
            components.push_back({info.id, info.name});
        }
    });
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
        std::vector<SharedComponent> components = componentsOf(world, *e);
        if (first) {
            header.components = std::move(components);
        } else {
            std::erase_if(header.components, [&components](const SharedComponent& shared) {
                return std::find(components.begin(), components.end(), shared) == components.end();
            });
        }
        header.ids.push_back(id);
        first = false;
    }
    if (header.ids.empty()) {
        return std::nullopt;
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

} // namespace editor
