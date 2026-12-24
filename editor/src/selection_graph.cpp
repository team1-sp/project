#include "editor/selection_graph.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>
#include <variant>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/field.hpp"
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
            } else if constexpr (std::is_same_v<V, std::vector<engine::AssetId>>) {
                std::string list;
                for (const engine::AssetId id : v) {
                    list += (list.empty() ? "" : ", ") + hex(static_cast<std::uint64_t>(id));
                }
                return "[" + list + "]";
            } else {
                return std::to_string(v);
            }
        },
        value);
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
            facts.components.push_back(std::move(line));
        });
    return facts;
}

} // namespace editor
