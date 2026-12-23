#pragma once

#include <cstddef>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/type_id.hpp"

namespace engine {

class World;

// Engine-internal code that must hear about entity changes it does not make itself: the owner of
// something outside the World, such as the Physics Adapter's bodies, or a recorder such as
// telemetry (design/ecs-api-design.md §9). Observers take the role of Unity's cleanup components:
// they are told before an entity disappears. They must not change the World from these calls,
// except from onAncestorMoved(). World::requester() says who asked for the change.
class IWorldObserver {
public:
    virtual ~IWorldObserver() = default;

    // Called for every new entity, once it has its built-in components: at command playback for one
    // a CommandBuffer made. Its other components, its name and its parent follow after this call,
    // so an observer that needs them reads the entity later. An entity that never appears (created
    // and destroyed in the same buffer) is not reported.
    virtual void onEntityCreated(Entity /*e*/, EntityId /*id*/) {}

    // Called for every destroyed entity, descendants included, before any of their components
    // are removed, so an observer can still read them. Its physics body is destroyed
    // in the next synchronization-in (srs.fr.2.117, 3.58).
    virtual void onEntityDestroyed(Entity /*e*/, EntityId /*id*/) {}

    // Called when an entity's enabled flag changes (srs.fr.2.117: at once). Not called for
    // an entity whose creation has not been played back yet: it appears with its flag.
    virtual void onEntityEnabledChanged(Entity /*e*/, bool /*enabled*/) {}

    // Called after a component is added to or removed from a live entity, directly or at command
    // playback. Not called for the built-in components of a new entity, nor for the components a
    // destroyed entity loses (onEntityDestroyed covers those).
    virtual void onComponentAdded(Entity /*e*/, TypeId /*type*/) {}
    virtual void onComponentRemoved(Entity /*e*/, TypeId /*type*/) {}

    // Called after the Engine set a field that referred to a destroyed entity to empty
    // (srs.fr.2.45): the entity that holds the field, its component type, the field's offset in the
    // component, and the destroyed entity's ID.
    virtual void onReferenceCleared(Entity /*holder*/, TypeId /*type*/, std::size_t /*offset*/,
                                    EntityId /*was*/) {}

    // Called after the Position of an entity with children was written, once the system, event
    // handler, playback or edit that wrote it is over (World::settleMoves()): the world transforms
    // of its descendants changed with it (srs.fr.3.50). The physics synchronization writes the
    // Position of the dynamic bodies among them here, so that they stay where they are
    // (srs.fr.3.51). Nothing may be created, destroyed, added or removed.
    virtual void onAncestorMoved(World& /*world*/, Entity /*ancestor*/) {}
};

} // namespace engine
