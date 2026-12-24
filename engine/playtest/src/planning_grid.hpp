#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "engine/bridge/playtest_exchange.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"

namespace engine::playtest::detail {

// The player's enabled colliders as one box, relative to its position (srs.fr.9.27); nothing
// without one.
[[nodiscard]] std::optional<bridge::ObservedBounds>
footprintOf(const bridge::ObservedEntity& player);

// Where the agent plans (srs.fr.9.26): the box around the map bounds or, without any, around the
// colliders of the other entities, enlarged by the footprint. Nothing when there is neither.
[[nodiscard]] std::optional<bridge::ObservedBounds>
planningAreaOf(const bridge::Observation& observation, EntityId player,
               const bridge::ObservedBounds& footprint);

// The cells the objective-seeking agent plans on (srs.fr.9.28, 9.29, 9.35). The area and the
// footprint stay as they were when the run started; the colliders are those of each call.
class PlanningGrid {
public:
    // A larger grid is refused, because it would need too much memory and time.
    static constexpr double mostCells = 1'000'000.0;
    [[nodiscard]] static double cellsNeeded(const bridge::ObservedBounds& area,
                                            const bridge::ObservedBounds& footprint);

    PlanningGrid(const bridge::ObservedBounds& area, const bridge::ObservedBounds& footprint);

    // The cell that holds a position; nothing outside the planning area.
    [[nodiscard]] std::optional<std::size_t> cellAt(Vec2 position) const;
    [[nodiscard]] Vec2 centreOf(std::size_t cell) const;
    // The cells whose centre lies within `rangeMeters` of a position, in ascending index.
    [[nodiscard]] std::vector<std::size_t> cellsWithin(Vec2 position, float rangeMeters) const;
    // Whether the player would overlap a blocking collider at the cell's centre. The colliders of
    // `player` and `passable` never block (srs.fr.9.29, 9.37).
    [[nodiscard]] bool isBlocked(std::size_t cell, const bridge::Observation& observation,
                                 EntityId player, EntityId passable) const;
    // The cells of a path with the fewest steps to one of the `goals`, both ends included; empty
    // when there is none. The same input gives the same path.
    [[nodiscard]] std::vector<std::size_t> path(std::size_t from,
                                                std::span<const std::size_t> goals,
                                                const bridge::Observation& observation,
                                                EntityId player, EntityId passable) const;

private:
    [[nodiscard]] double centreX(std::size_t column) const;
    [[nodiscard]] double centreY(std::size_t row) const;
    [[nodiscard]] bool overlapsX(std::size_t column, const bridge::ObservedBounds& box) const;
    [[nodiscard]] bool overlapsY(std::size_t row, const bridge::ObservedBounds& box) const;

    bridge::ObservedBounds area_;
    bridge::ObservedBounds footprint_;
    double side_ = 1.0;
    std::size_t columns_ = 1;
    std::size_t rows_ = 1;
};

} // namespace engine::playtest::detail
