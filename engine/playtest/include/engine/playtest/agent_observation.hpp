#pragma once

#include <span>
#include <vector>

#include "engine/bridge/playtest_exchange.hpp"
#include "engine/core/input_map.hpp"
#include "engine/core/map_bounds.hpp"
#include "engine/ecs/system.hpp"

namespace engine {
struct EventInfo;
class TypeRegistry;
class World;
} // namespace engine

namespace engine::playtest {

// What the Playtest Agent sees of each entity (srs.fr.9.41), in ascending EntityId. Only reads the
// World, whose registry must have the standard component types. Call it between ticks.
[[nodiscard]] std::vector<bridge::ObservedEntity> observeEntities(const World& world);

// What the agent is shown of the state (srs.fr.9.41): the entities, the actions the Input Map has
// and the map bounds. The exchange adds its tick, its game and the events.
[[nodiscard]] bridge::Observation observeState(const World& world, const InputMap& inputMap,
                                               std::vector<bridge::ObservedBounds> mapBounds);

// A published event as the agent sees it; `payload` is the raw memory of a value of its type.
[[nodiscard]] bridge::ObservedEvent observeEvent(const TypeRegistry& types, const EventInfo& info,
                                                 const void* payload);

// The map bounds of a run: the map is what at least one rectangle covers (srs.fr.9.19).
struct RunMapBounds {
    std::vector<bridge::ObservedBounds> rectangles; // empty: the run has none (srs.fr.9.21)
    bool inferred = false;                          // for the report
    bool uselessObstacles = false; // none, though there are entities tagged Obstacle

    friend bool operator==(const RunMapBounds&, const RunMapBounds&) = default;
};

// `scenes` holds the Map Bounds of the loaded scenes that have them. When none has, the bounds are
// the smallest rectangle around the enabled colliders of the enabled entities tagged Obstacle. Call
// it after the scenes load and before debug flags are applied.
[[nodiscard]] RunMapBounds findMapBounds(const World& world, std::span<const MapBounds> scenes);

// Declares, as a system, the component types observeEntities() reads, so that the schema and the
// Semantic Graph show what the agent can see (srs.fr.9.51, design/ecs-api-design.md §16). It does
// nothing itself: a system runs before its phase's dispatch and playback, and the observation is
// of the state after them (srs.fr.8.28).
class AgentObservationSystem final : public ISystem {
public:
    void describe(SystemDescription& d) const override;
    void update(SystemContext& /*ctx*/) override {}
};

} // namespace engine::playtest
