#pragma once

// The AI Assistant's view of what is selected, read from the live World (DEC-484.1). Until the
// Semantic Graph (US-10.1, 10.3) exists, this is the graph source the Editor gives the assistant:
// entity() answers with the entity's name, scene and each component's field values, so a
// Selection chip carries what is selected. It has no relations, nodes or component type facts;
// those come with the Semantic Graph.

#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "aegis/assistant/grounded/evidence_sources.hpp"
#include "engine/core/entity_id.hpp"

namespace engine {
class World;
struct ComponentTypeInfo;
} // namespace engine

namespace editor {

class SelectionGraph final : public aegis::assistant::SemanticGraphQuery {
public:
    // The World to read; until then, and after detach(), it knows no entity. The World must
    // outlive the attachment. Read on the Editor's main thread only (context assembly).
    void attach(const engine::World& world) { world_ = &world; }
    void detach() { world_ = nullptr; }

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
    componentType(std::string_view) const override {
        return std::nullopt;
    }

private:
    const engine::World* world_ = nullptr;
};

// One component as a line of `name field=value ...`, as SelectionGraph writes it.
[[nodiscard]] std::string componentLine(const engine::World& world,
                                        const engine::ComponentTypeInfo& type,
                                        const void* component);

} // namespace editor
