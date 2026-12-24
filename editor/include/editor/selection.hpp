#pragma once

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/tick.hpp"

namespace editor {

struct EntitySelection {
    engine::EntityId entity;

    bool operator==(const EntitySelection&) const = default;
};

struct EventSelection {
    std::uint64_t runNumber = 0;
    engine::Tick tick = 0;
    std::uint64_t eventIndex = 0;

    bool operator==(const EventSelection&) const = default;
};

struct FindingSelection {
    std::string findingId;

    bool operator==(const FindingSelection&) const = default;
};

using EditorSelection =
    std::variant<std::monostate, EntitySelection, EventSelection, FindingSelection>;

class ISelectionSource {
public:
    virtual ~ISelectionSource() = default;
    [[nodiscard]] virtual EditorSelection currentSelection() const = 0;
    // Every selected entity; none while an event or a finding is selected.
    [[nodiscard]] virtual std::vector<engine::EntityId> currentEntities() const {
        const EditorSelection selection = currentSelection();
        const auto* entity = std::get_if<EntitySelection>(&selection);
        return entity != nullptr ? std::vector{entity->entity} : std::vector<engine::EntityId>{};
    }
};

} // namespace editor
