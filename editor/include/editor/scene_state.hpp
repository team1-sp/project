#pragma once

#include <cstddef>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/missing_component.hpp"
#include "engine/ecs/type_id.hpp"

namespace engine {
class World;
}

namespace editor {

class SceneWorkspace;

// Everything about one entity of the loaded scene that an undo step must bring back: its ID,
// name, enabled flag, tag, layer, parent, components with their bytes and enabled flags, and the
// kept components of unregistered types.
struct EntityState {
    struct Component {
        engine::TypeId type{};
        std::vector<std::byte> bytes;
        bool enabled = true;
    };

    engine::EntityId id = engine::noEntity;
    engine::NameComponent name;
    engine::EntityInfoComponent info;
    bool enabled = true;
    engine::EntityId parent = engine::noEntity;
    std::vector<Component> components;
    std::vector<engine::MissingComponent> missing;
};

// The loaded scene's entities, each parent before its children and children in sibling order,
// so recreating them in this order rebuilds the hierarchy.
using SceneState = std::vector<EntityState>;

// The loaded scene's state, for an undo step (US-16.1) or the Play mode snapshot (US-17.2).
[[nodiscard]] SceneState captureScene(const engine::World& world, const SceneWorkspace& scenes);
// Destroys the loaded scene's entities and recreates `state` with the same IDs (srs.fr.2.106),
// in the scene's current asset ID.
void restoreScene(engine::World& world, const SceneWorkspace& scenes, const SceneState& state);

} // namespace editor
