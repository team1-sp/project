#pragma once

#include <optional>
#include <vector>

#include "editor/console_model.hpp"
#include "editor/selection.hpp"

namespace editor {

// Shared selection seam for Console links, the Hierarchy (US-18.2) and the Scene view and
// Inspector stories later. It holds one or several entities, or an event, or a finding. The
// primary entity is the one clicked last; panels that show one entity (the AI Assistant's
// context, the Inspector until it edits several) use it.
class EntityNavigation final : public IEntityNavigator, public ISelectionSource {
public:
    // Selects `entity` alone (a Console link, a plain click in the Hierarchy).
    void navigateTo(engine::EntityId entity) override;
    // Selects exactly `entities`, in order; the last one is the primary. Empty clears.
    void selectEntities(std::vector<engine::EntityId> entities);
    // srs.fr.18.9: adds `entity` (as the primary) or removes it if it is already selected.
    void toggleEntity(engine::EntityId entity);
    void selectEvent(EventSelection event);
    void selectFinding(FindingSelection finding);
    void clear();
    // The primary entity, or nothing when no entity is selected.
    [[nodiscard]] std::optional<engine::EntityId> selectedEntity() const;
    // Every selected entity, in the order they were selected.
    [[nodiscard]] const std::vector<engine::EntityId>& selectedEntities() const {
        return entities_;
    }
    [[nodiscard]] bool isSelected(engine::EntityId entity) const;
    [[nodiscard]] EditorSelection currentSelection() const override;
    [[nodiscard]] std::vector<engine::EntityId> currentEntities() const override {
        return entities_;
    }

private:
    EditorSelection selection_;
    std::vector<engine::EntityId> entities_;
};

} // namespace editor
