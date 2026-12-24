#include "planning_grid.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace engine::playtest::detail {
namespace {

using bridge::ObservedBodyType;
using bridge::ObservedBounds;
using bridge::ObservedCollider;
using bridge::ObservedEntity;

// Boxes that overlap by less only touch: positions are 32-bit floats, and rounding must not close
// a gap exactly as wide as the player.
constexpr double touchingMeters = 1e-4;

void enclose(std::optional<ObservedBounds>& box, const ObservedBounds& other) {
    if (!box) {
        box = other;
        return;
    }
    box->min = {std::min(box->min.x, other.min.x), std::min(box->min.y, other.min.y)};
    box->max = {std::max(box->max.x, other.max.x), std::max(box->max.y, other.max.y)};
}

double sideOf(const ObservedBounds& footprint) {
    return std::max(double{footprint.max.x} - footprint.min.x,
                    double{footprint.max.y} - footprint.min.y);
}

// The cells an extent needs. One that is a rounding error over a whole number gets no extra cell.
double cellsAlong(double extent, double side) {
    return std::max(1.0, std::ceil((extent - touchingMeters) / side));
}

// Whether a collider of the entity stands in the player's way (srs.fr.9.14).
bool blocks(const ObservedEntity& entity, const ObservedCollider& collider) {
    const bool locked =
        entity.unlockable && entity.unlockable->enabled && !entity.unlockable->unlocked;
    return entity.enabled && collider.enabled && !collider.sensor &&
           (collider.bodyType != ObservedBodyType::Dynamic || locked);
}

std::size_t cellAlong(double offset, double side, std::size_t count) {
    return std::min(static_cast<std::size_t>(offset / side), count - 1);
}

} // namespace

std::optional<ObservedBounds> footprintOf(const ObservedEntity& player) {
    std::optional<ObservedBounds> box;
    for (const ObservedCollider& collider : player.colliders) {
        if (collider.enabled) {
            enclose(box, collider.bounds);
        }
    }
    if (box && player.positionMeters) {
        const Vec2 at = *player.positionMeters;
        box->min = {box->min.x - at.x, box->min.y - at.y};
        box->max = {box->max.x - at.x, box->max.y - at.y};
    }
    return box;
}

std::optional<ObservedBounds> planningAreaOf(const bridge::Observation& observation,
                                             EntityId player, const ObservedBounds& footprint) {
    std::optional<ObservedBounds> area;
    for (const ObservedBounds& bounds : observation.mapBounds) {
        enclose(area, bounds);
    }
    if (area) {
        return area;
    }
    for (const ObservedEntity& entity : observation.entities) {
        if (entity.id == player || !entity.enabled) {
            continue;
        }
        for (const ObservedCollider& collider : entity.colliders) {
            if (collider.enabled) {
                enclose(area, collider.bounds);
            }
        }
    }
    if (area) {
        const float width = footprint.max.x - footprint.min.x;
        const float height = footprint.max.y - footprint.min.y;
        area->min = {area->min.x - width, area->min.y - height};
        area->max = {area->max.x + width, area->max.y + height};
    }
    return area;
}

double PlanningGrid::cellsNeeded(const ObservedBounds& area, const ObservedBounds& footprint) {
    const double side = sideOf(footprint);
    return cellsAlong(double{area.max.x} - area.min.x, side) *
           cellsAlong(double{area.max.y} - area.min.y, side);
}

PlanningGrid::PlanningGrid(const ObservedBounds& area, const ObservedBounds& footprint)
    : area_(area)
    , footprint_(footprint)
    , side_(sideOf(footprint))
    , columns_(static_cast<std::size_t>(cellsAlong(double{area.max.x} - area.min.x, side_)))
    , rows_(static_cast<std::size_t>(cellsAlong(double{area.max.y} - area.min.y, side_))) {
}

std::optional<std::size_t> PlanningGrid::cellAt(Vec2 position) const {
    if (!(position.x >= area_.min.x && position.x <= area_.max.x && position.y >= area_.min.y &&
          position.y <= area_.max.y)) {
        return std::nullopt;
    }
    return cellAlong(double{position.y} - area_.min.y, side_, rows_) * columns_ +
           cellAlong(double{position.x} - area_.min.x, side_, columns_);
}

double PlanningGrid::centreX(std::size_t column) const {
    return area_.min.x + (static_cast<double>(column) + 0.5) * side_;
}

double PlanningGrid::centreY(std::size_t row) const {
    return area_.min.y + (static_cast<double>(row) + 0.5) * side_;
}

Vec2 PlanningGrid::centreOf(std::size_t cell) const {
    return {static_cast<float>(centreX(cell % columns_)),
            static_cast<float>(centreY(cell / columns_))};
}

bool PlanningGrid::overlapsX(std::size_t column, const ObservedBounds& box) const {
    const double x = centreX(column);
    return x + footprint_.max.x > box.min.x + touchingMeters &&
           x + footprint_.min.x < box.max.x - touchingMeters;
}

bool PlanningGrid::overlapsY(std::size_t row, const ObservedBounds& box) const {
    const double y = centreY(row);
    return y + footprint_.max.y > box.min.y + touchingMeters &&
           y + footprint_.min.y < box.max.y - touchingMeters;
}

std::vector<std::size_t> PlanningGrid::cellsWithin(Vec2 position, float rangeMeters) const {
    std::vector<std::size_t> cells;
    const auto within = [&](double x, double y) {
        return std::hypot(x - position.x, y - position.y) <= rangeMeters;
    };
    for (std::size_t row = 0; row < rows_; ++row) {
        if (!within(position.x, centreY(row))) {
            continue;
        }
        for (std::size_t column = 0; column < columns_; ++column) {
            if (within(centreX(column), centreY(row))) {
                cells.push_back(row * columns_ + column);
            }
        }
    }
    return cells;
}

bool PlanningGrid::isBlocked(std::size_t cell, const bridge::Observation& observation,
                             EntityId player, EntityId passable) const {
    return std::ranges::any_of(observation.entities, [&](const ObservedEntity& entity) {
        return entity.id != player && entity.id != passable &&
               std::ranges::any_of(entity.colliders, [&](const ObservedCollider& collider) {
                   return blocks(entity, collider) && overlapsX(cell % columns_, collider.bounds) &&
                          overlapsY(cell / columns_, collider.bounds);
               });
    });
}

std::vector<std::size_t> PlanningGrid::path(std::size_t from, std::span<const std::size_t> goals,
                                            const bridge::Observation& observation, EntityId player,
                                            EntityId passable) const {
    constexpr std::size_t unseen = std::numeric_limits<std::size_t>::max();
    constexpr std::size_t blocked = unseen - 1;
    // The cell each cell was reached from. The search starts at the goals, so following these
    // from the player's cell gives the path in order.
    std::vector<std::size_t> next(columns_ * rows_, unseen);
    for (const ObservedEntity& entity : observation.entities) {
        if (entity.id == player || entity.id == passable) {
            continue;
        }
        for (const ObservedCollider& collider : entity.colliders) {
            if (!blocks(entity, collider)) {
                continue;
            }
            for (std::size_t row = 0; row < rows_; ++row) {
                if (!overlapsY(row, collider.bounds)) {
                    continue;
                }
                for (std::size_t column = 0; column < columns_; ++column) {
                    if (overlapsX(column, collider.bounds)) {
                        next[row * columns_ + column] = blocked;
                    }
                }
            }
        }
    }
    if (next[from] == blocked) {
        return {};
    }
    std::vector<std::size_t> queue;
    for (const std::size_t goal : goals) {
        if (next[goal] == unseen) {
            next[goal] = goal; // the end of a path
            queue.push_back(goal);
        }
    }
    for (std::size_t i = 0; i < queue.size() && next[from] == unseen; ++i) {
        const std::size_t cell = queue[i];
        const std::size_t column = cell % columns_;
        const std::size_t row = cell / columns_;
        // Always in this order, so ties are broken the same way (srs.fr.9.49).
        const std::array<std::optional<std::size_t>, 4> neighbours{
            row + 1 < rows_ ? std::optional(cell + columns_) : std::nullopt,
            row > 0 ? std::optional(cell - columns_) : std::nullopt,
            column > 0 ? std::optional(cell - 1) : std::nullopt,
            column + 1 < columns_ ? std::optional(cell + 1) : std::nullopt};
        for (const std::optional<std::size_t>& neighbour : neighbours) {
            if (neighbour && next[*neighbour] == unseen) {
                next[*neighbour] = cell;
                queue.push_back(*neighbour);
            }
        }
    }
    std::vector<std::size_t> cells;
    if (next[from] == unseen) {
        return cells;
    }
    cells.push_back(from);
    while (next[cells.back()] != cells.back()) {
        cells.push_back(next[cells.back()]);
    }
    return cells;
}

} // namespace engine::playtest::detail
