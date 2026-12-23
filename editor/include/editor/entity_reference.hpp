#pragma once

// The entity reference field of the Inspector (C-05d) and the Pick Entity dialog (F-16)
// (US-36.5, srs.fr.36.36 to 36.40), without a window.

#include <string>
#include <string_view>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/entity.hpp"

namespace engine {
class World;
}

namespace editor {

// srs.fr.36.36: "Player #3", "None" for an empty reference, "Missing (was ID 3)" when no entity
// has the ID.
[[nodiscard]] std::string entityReferenceText(const engine::World& world, engine::EntityId id);

// Why a reference field of the entities `ids` cannot be set to `target`, or empty when it can: a
// field of a scene entity refers only to entities of its scene (srs.fr.2.66, 36.37). An empty
// reference is always allowed.
[[nodiscard]] std::string referenceProblem(const engine::World& world,
                                           const std::vector<engine::EntityId>& ids,
                                           engine::EntityId target);

struct EntityChoice {
    engine::EntityId id = engine::noEntity;
    std::string text; // entityReferenceText()

    friend bool operator==(const EntityChoice&, const EntityChoice&) = default;
};

// srs.fr.36.38: the entities among `sceneEntities` that a reference field of `ids` can point to
// and whose name or ID contains `search`, ignoring letter case, in the order of `sceneEntities`.
[[nodiscard]] std::vector<EntityChoice>
entityChoices(const engine::World& world, const std::vector<engine::Entity>& sceneEntities,
              const std::vector<engine::EntityId>& ids, std::string_view search);

} // namespace editor
