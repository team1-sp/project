#pragma once

// Deleting entities and what the Delete Confirmation dialog (F-02) says first (US-35.2,
// srs.fr.35.5 to 35.7, 16.10, 16.11), without a window.

#include <string>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/entity.hpp"

namespace engine {
class World;
}

namespace editor {

// A component field of an entity that stays, which refers to an entity that goes.
struct EntityReference {
    engine::EntityId from = engine::noEntity;
    engine::EntityId to = engine::noEntity;
    std::string text; // "Main Camera: Camera, Follow target: Patroller"

    friend bool operator==(const EntityReference&, const EntityReference&) = default;
};

// srs.fr.35.5: the references from `sceneEntities` to the entities `ids` and their descendants,
// which are deleted with them (srs.fr.2.4), in the order of `sceneEntities` and of the Inspector.
// References between the entities to be deleted are left out: nothing that stays breaks.
[[nodiscard]] std::vector<EntityReference>
referencesTo(const engine::World& world, const std::vector<engine::Entity>& sceneEntities,
             const std::vector<engine::EntityId>& ids);

// Deletes the entities `ids` with their descendants. References to them become empty
// (srs.fr.2.45). IDs that no entity has are skipped.
void deleteEntities(engine::World& world, const std::vector<engine::EntityId>& ids);

// "Wall" for one entity, "3 entities" for more.
[[nodiscard]] std::string deletionSubject(const engine::World& world,
                                          const std::vector<engine::EntityId>& ids);

} // namespace editor
