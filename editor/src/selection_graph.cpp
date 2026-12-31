#include "editor/selection_graph.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

#include "editor/inspector.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/schema.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace editor {

namespace {

std::string number(double value) {
    char text[32];
    std::snprintf(text, sizeof(text), "%g", value);
    return text;
}

std::string hex(std::uint64_t value) {
    char text[24];
    std::snprintf(text, sizeof(text), "0x%016llx", static_cast<unsigned long long>(value));
    return text;
}

// A field's value as the scene files show it: enum values by name, vectors as (x, y).
std::string valueText(const engine::TypeRegistry& types, const engine::FieldInfo& field,
                      const engine::FieldValue& value) {
    if (field.type == engine::FieldType::Enum) {
        const std::int64_t raw = std::get<std::int64_t>(value);
        if (const engine::EnumInfo* info = types.findEnum(field.enumType)) {
            for (const engine::EnumValueInfo& candidate : info->values) {
                if (candidate.value == raw) {
                    return candidate.name;
                }
            }
        }
        return std::to_string(raw);
    }
    return std::visit(
        [](const auto& v) -> std::string {
            using V = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<V, bool>) {
                return v ? "true" : "false";
            } else if constexpr (std::is_same_v<V, float> || std::is_same_v<V, double>) {
                return number(static_cast<double>(v));
            } else if constexpr (std::is_same_v<V, engine::Vec2>) {
                return "(" + number(v.x) + ", " + number(v.y) + ")";
            } else if constexpr (std::is_same_v<V, engine::EntityId>) {
                const auto id = static_cast<std::uint64_t>(v);
                return id == 0 ? std::string("none") : std::to_string(id);
            } else if constexpr (std::is_same_v<V, engine::AssetId>) {
                const auto id = static_cast<std::uint64_t>(v);
                return id == 0 ? std::string("none") : hex(id);
            } else if constexpr (std::is_same_v<V, engine::TagId>) {
                return std::to_string(static_cast<std::uint32_t>(v));
            } else if constexpr (std::is_same_v<V, std::string>) {
                return "\"" + v + "\"";
            } else {
                return std::to_string(v);
            }
        },
        value);
}

aegis::assistant::EntityDetails detailsOf(const engine::World& world, engine::Entity entity,
                                          const TagsAndLayers& labels) {
    const auto& info = world.get<engine::EntityInfoComponent>(entity);
    aegis::assistant::EntityDetails details;
    details.tag = tagLabel(labels, info.tag);
    details.layer = layerLabel(labels, info.layer);
    const auto& hierarchy = world.get<engine::HierarchyComponent>(entity);
    details.parent = hierarchy.parent;
    engine::EntityId child = hierarchy.firstChild;
    while (child != engine::noEntity) {
        const std::optional<engine::Entity> found = world.find(child);
        if (!found) {
            break;
        }
        details.children.push_back(child);
        child = world.get<engine::HierarchyComponent>(*found).nextSibling;
    }
    return details;
}

} // namespace

std::string componentLine(const engine::World& world, const engine::ComponentTypeInfo& type,
                          const void* component) {
    std::string line = type.name;
    for (const engine::FieldInfo& field : type.fields) {
        line += ' ' + field.name + '=' +
                valueText(world.types(), field, engine::readField(field, component));
    }
    return line;
}

std::optional<aegis::assistant::EntityFacts> SelectionGraph::entity(engine::EntityId id) const {
    if (world_ == nullptr) {
        return std::nullopt;
    }
    const std::optional<engine::Entity> found = world_->find(id);
    if (!found) {
        return std::nullopt;
    }
    aegis::assistant::EntityFacts facts;
    facts.id = id;
    facts.name = std::string(world_->get<engine::NameComponent>(*found).name.view());
    facts.sourceScene = hex(
        static_cast<std::uint64_t>(world_->get<engine::EntityInfoComponent>(*found).sourceScene));
    facts.createdAtRuntime = id >= engine::firstRuntimeEntityId;
    world_->forEachComponent(
        *found, [&](const engine::ComponentTypeInfo& type, const void* component) {
            if (type.builtIn) {
                return; // name, tag, layer, hierarchy: already above or not about behaviour
            }
            std::string line = componentLine(*world_, type, component);
            if (!type.alwaysEnabled && !world_->isComponentEnabled(*found, type.id)) {
                line += " (disabled)";
            }
            facts.components.push_back({std::move(line), type.description});
        });
    facts.details = detailsOf(*world_, *found, labels_ != nullptr ? *labels_ : TagsAndLayers{});
    return facts;
}

std::optional<aegis::assistant::ComponentTypeFacts>
SelectionGraph::componentType(std::string_view typeName) const {
    const engine::ComponentTypeInfo* type =
        world_ != nullptr ? world_->types().find(typeName) : nullptr;
    if (type == nullptr) {
        return std::nullopt;
    }
    aegis::assistant::ComponentTypeFacts facts;
    facts.name = type->name;
    facts.semanticDescription = type->description;
    for (const engine::FieldInfo& field : type->fields) {
        std::string line = field.name + ' ';
        line += field.type == engine::FieldType::Enum ? field.enumType
                                                      : engine::fieldTypeName(field.type);
        if (field.unit != engine::Unit::None) {
            line += std::string(" ") + engine::unitName(field.unit);
        }
        facts.fields.push_back(line + " \"" + field.description + '"');
    }
    const engine::Schema schema = engine::buildSchema(*world_);
    const auto usersOf = [&](const std::map<std::string, std::vector<std::string>>& users) {
        const auto found = users.find(type->name);
        return found == users.end() ? std::vector<std::string>{} : found->second;
    };
    facts.readingSystems = usersOf(schema.readBy);
    facts.writingSystems = usersOf(schema.writtenBy);
    return facts;
}

EntityTypes SelectionGraph::typesOf(const std::vector<engine::EntityId>& entities) const {
    EntityTypes types;
    if (world_ == nullptr) {
        return types;
    }
    const engine::Schema schema = engine::buildSchema(*world_);
    std::set<std::string> components;
    std::map<std::string, SystemUse> systems;
    for (const engine::EntityId id : entities) {
        const std::optional<engine::Entity> entity = world_->find(id);
        if (!entity) {
            continue;
        }
        std::set<std::string> own;
        world_->forEachComponent(*entity, [&](const engine::ComponentTypeInfo& type, const void*) {
            if (!type.builtIn) {
                own.insert(type.name);
            }
        });
        // The systems that write a type the entity does not have.
        std::set<std::string> elsewhere;
        for (const auto& [component, writers] : schema.writtenBy) {
            if (!own.contains(component)) {
                elsewhere.insert(writers.begin(), writers.end());
            }
        }
        for (const std::string& component : own) {
            for (const auto* users : {&schema.readBy, &schema.writtenBy}) {
                const auto found = users->find(component);
                if (found == users->end()) {
                    continue;
                }
                for (const std::string& system : found->second) {
                    SystemUse& use = systems[system];
                    use.system = system;
                    if (std::find(use.components.begin(), use.components.end(), component) ==
                        use.components.end()) {
                        use.components.push_back(component);
                    }
                    // A system that writes nothing only observes, so it does not count here.
                    const auto isWriter = [&system](const auto& entry) {
                        return std::find(entry.second.begin(), entry.second.end(), system) !=
                               entry.second.end();
                    };
                    use.canRunOnEntity =
                        use.canRunOnEntity ||
                        (!elsewhere.contains(system) &&
                         std::any_of(schema.writtenBy.begin(), schema.writtenBy.end(), isWriter));
                }
            }
        }
        components.insert(own.begin(), own.end());
    }
    types.components.assign(components.begin(), components.end());
    for (auto& [name, use] : systems) {
        types.systems.push_back(std::move(use));
    }
    return types;
}

} // namespace editor
