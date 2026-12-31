#pragma once

// The AI Assistant's view of what is selected, read from the live World (DEC-484.1). Until the
// Semantic Graph (US-10.1, 10.3) exists, this is the graph source the Editor gives the assistant:
// entity() answers with the entity's name, scene, tag, layer, parent, children and each component's
// field values and description (srs.fr.33.34), so a Selection chip carries what is selected;
// componentType() describes a registered type and the systems that declare to use it
// (srs.fr.33.52). It has no relations, nodes or component type facts; those come with the Semantic
// Graph.

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "aegis/assistant/grounded/evidence_sources.hpp"
#include "editor/project_paths.hpp"
#include "engine/core/entity_id.hpp"

namespace engine {
class World;
struct ComponentTypeInfo;
} // namespace engine

namespace editor {

// A system that declares to read or write a component type of an entity.
struct SystemUse {
    std::string system;
    // The entity's component types it uses.
    std::vector<std::string> components;
    // The entity has every type the system writes, so the system can run on it.
    bool canRunOnEntity = false;

    bool operator==(const SystemUse&) const = default;
};

// The component types of some entities and the systems that use them.
struct EntityTypes {
    std::vector<std::string> components;
    std::vector<SystemUse> systems;
};

class IEntityTypeSource {
public:
    virtual ~IEntityTypeSource() = default;
    [[nodiscard]] virtual EntityTypes
    typesOf(const std::vector<engine::EntityId>& entities) const = 0;
};

class SelectionGraph final : public aegis::assistant::SemanticGraphQuery, public IEntityTypeSource {
public:
    // The World to read; until then, and after detach(), it knows no entity. The World must
    // outlive the attachment. Read on the Editor's main thread only (context assembly).
    void attach(const engine::World& world) { world_ = &world; }
    void detach() { world_ = nullptr; }
    // The project's tag and layer names; without them the default names are used. The labels must
    // outlive this object.
    void setLabels(const TagsAndLayers& labels) { labels_ = &labels; }

    [[nodiscard]] EntityTypes typesOf(const std::vector<engine::EntityId>& entities) const override;

    [[nodiscard]] std::optional<aegis::assistant::EntityFacts>
    entity(engine::EntityId id) const override;
    [[nodiscard]] aegis::assistant::GraphSlice
    neighbourhood(std::span<const engine::EntityId>, unsigned int, std::size_t) const override {
        return {};
    }
    [[nodiscard]] aegis::assistant::GraphSlice nodes(std::span<const std::string>) const override {
        return {};
    }
    [[nodiscard]] std::optional<aegis::assistant::ComponentTypeFacts>
    componentType(std::string_view typeName) const override;

private:
    const engine::World* world_ = nullptr;
    const TagsAndLayers* labels_ = nullptr;
};

// One component as a line of `name field=value ...`, as SelectionGraph writes it.
[[nodiscard]] std::string componentLine(const engine::World& world,
                                        const engine::ComponentTypeInfo& type,
                                        const void* component);

} // namespace editor
