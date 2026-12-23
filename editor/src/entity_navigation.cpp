#include "editor/entity_navigation.hpp"

#include <algorithm>
#include <utility>

namespace editor {

void EntityNavigation::navigateTo(engine::EntityId entity) {
    selectEntities({entity});
}

void EntityNavigation::selectEntities(std::vector<engine::EntityId> entities) {
    entities_ = std::move(entities);
    selection_ =
        entities_.empty() ? EditorSelection{} : EditorSelection{EntitySelection{entities_.back()}};
}

void EntityNavigation::toggleEntity(engine::EntityId entity) {
    std::vector<engine::EntityId> entities = entities_;
    if (const auto it = std::find(entities.begin(), entities.end(), entity); it != entities.end()) {
        entities.erase(it);
    } else {
        entities.push_back(entity);
    }
    selectEntities(std::move(entities));
}

void EntityNavigation::selectEvent(EventSelection event) {
    entities_.clear();
    selection_ = std::move(event);
}

void EntityNavigation::selectFinding(FindingSelection finding) {
    entities_.clear();
    selection_ = std::move(finding);
}

void EntityNavigation::clear() {
    entities_.clear();
    selection_ = std::monostate{};
}

std::optional<engine::EntityId> EntityNavigation::selectedEntity() const {
    const auto* entity = std::get_if<EntitySelection>(&selection_);
    return entity != nullptr ? std::optional<engine::EntityId>{entity->entity} : std::nullopt;
}

bool EntityNavigation::isSelected(engine::EntityId entity) const {
    return std::find(entities_.begin(), entities_.end(), entity) != entities_.end();
}

EditorSelection EntityNavigation::currentSelection() const {
    return selection_;
}

} // namespace editor
