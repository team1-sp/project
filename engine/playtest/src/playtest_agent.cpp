#include "engine/playtest/playtest_agent.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string_view>
#include <variant>

#include "engine/core/run_error.hpp"
#include "engine/core/tick.hpp"
#include "planning_grid.hpp"

namespace engine::playtest {
namespace {

using bridge::ActionTransition;
using bridge::Observation;
using bridge::ObservedEntity;

constexpr std::array movements{InputAction::MoveUp, InputAction::MoveDown, InputAction::MoveLeft,
                               InputAction::MoveRight};

constexpr std::uint32_t shortestHoldTicks = 10; // srs.fr.9.12
constexpr std::uint32_t longestHoldTicks = 60;
constexpr std::uint64_t interactAgainTicks = 10; // srs.fr.9.33
constexpr std::uint64_t planAgainTicks = 60;     // srs.fr.9.24
constexpr std::uint64_t exploreTicks = 120;      // srs.fr.9.16
constexpr std::uint64_t progressTicks = 120;
constexpr std::uint64_t excludeTicks = 600;

bool hasAction(const Observation& observation, InputAction action) {
    return std::ranges::find(observation.inputActions, inputActionName(action)) !=
           observation.inputActions.end();
}

// srs.fr.9.22. The entities come in ascending ID.
const ObservedEntity* playerOf(const Observation& observation) {
    const auto found = std::ranges::find_if(observation.entities, [](const ObservedEntity& entity) {
        return entity.enabled && entity.playerInput && entity.playerInput->enabled &&
               entity.positionMeters;
    });
    return found == observation.entities.end() ? nullptr : &*found;
}

// srs.fr.9.45.
bool isActiveObjective(const ObservedEntity& entity) {
    return entity.enabled && entity.objective && entity.objective->enabled;
}

const ObservedEntity* entityOf(const Observation& observation, EntityId id) {
    const auto found = std::ranges::find(observation.entities, id, &ObservedEntity::id);
    return found == observation.entities.end() ? nullptr : &*found;
}

// The Unlockable that Interact would act on now (srs.fr.12.6).
const ObservedEntity* gameplayTargetOf(const Observation& observation,
                                       const ObservedEntity& player) {
    const ObservedEntity* nearest = nullptr;
    float nearestMeters = std::numeric_limits<float>::infinity();
    for (const ObservedEntity& entity : observation.entities) {
        if (!entity.enabled || !entity.positionMeters || !entity.unlockable ||
            !entity.unlockable->enabled || entity.unlockable->unlocked) {
            continue;
        }
        const float meters = std::hypot(entity.positionMeters->x - player.positionMeters->x,
                                        entity.positionMeters->y - player.positionMeters->y);
        if (meters <= entity.unlockable->interactionRangeMeters && meters < nearestMeters) {
            nearest = &entity;
            nearestMeters = meters;
        }
    }
    return nearest;
}

InputAction horizontal(float distance) {
    return distance > 0.0F ? InputAction::MoveRight : InputAction::MoveLeft;
}

InputAction vertical(float distance) {
    return distance > 0.0F ? InputAction::MoveUp : InputAction::MoveDown;
}

const bridge::ObservedValue* fieldOf(const bridge::ObservedEvent& event, std::string_view name) {
    const auto found = std::ranges::find(event.fields, name, &bridge::ObservedField::name);
    return found == event.fields.end() ? nullptr : &found->value;
}

std::optional<EntityId> entityField(const bridge::ObservedEvent& event, std::string_view name) {
    const bridge::ObservedValue* value = fieldOf(event, name);
    const auto* id = value == nullptr ? nullptr : std::get_if<std::uint64_t>(value);
    return id == nullptr ? std::nullopt : std::optional(EntityId{*id});
}

} // namespace

std::optional<std::string> agentStartProblem(AgentStrategy strategy,
                                             const Observation& observation) {
    const ObservedEntity* player = playerOf(observation);
    if (player == nullptr) {
        return "No player: add an enabled Player Input to an enabled entity";
    }
    const auto has = [&](InputAction action) { return hasAction(observation, action); };
    if (std::ranges::none_of(movements, has)) {
        return "The Input Map has no movement actions";
    }
    if (strategy == AgentStrategy::RandomExploration) {
        return std::nullopt;
    }
    if (!std::ranges::all_of(movements, has) || !has(InputAction::Interact)) {
        return "Objective-seeking needs Move Up, Move Down, Move Left, Move Right and Interact";
    }
    const std::optional<bridge::ObservedBounds> footprint = detail::footprintOf(*player);
    if (!footprint) {
        return "The player has no collider";
    }
    if (footprint->min.x >= footprint->max.x || footprint->min.y >= footprint->max.y) {
        return "The player's colliders have zero size";
    }
    const std::optional<bridge::ObservedBounds> area =
        detail::planningAreaOf(observation, player->id, *footprint);
    if (!area) {
        return "Objective-seeking needs map bounds or colliders other than the player's";
    }
    if (!(detail::PlanningGrid::cellsNeeded(*area, *footprint) <=
          detail::PlanningGrid::mostCells)) {
        return "The map is too large for a player of this size: objective-seeking plans on at most "
               "1000000 cells";
    }
    return std::nullopt;
}

PlaytestAgent::PlaytestAgent(AgentStrategy strategy, std::uint32_t runSeed)
    : strategy_(strategy)
    , random_((std::uint64_t{1} << 32U) + runSeed) {
}

PlaytestAgent::~PlaytestAgent() = default;

std::vector<ActionTransition> PlaytestAgent::decide(const Observation& observation) {
    const ObservedEntity* player = playerOf(observation);
    if (observation.sequence == 0) {
        if (const std::optional<std::string> problem = agentStartProblem(strategy_, observation)) {
            throw RunError(*problem);
        }
        if (strategy_ == AgentStrategy::ObjectiveSeeking) {
            const bridge::ObservedBounds footprint = *detail::footprintOf(*player);
            grid_ = std::make_unique<detail::PlanningGrid>(
                *detail::planningAreaOf(observation, player->id, footprint), footprint);
        }
    }
    if (player != nullptr) {
        noteReachedObjectives(observation, *player);
    }

    std::vector<ActionTransition> out;
    renewHold_ = false;
    const std::optional<EntityId> before = target_;
    const std::optional<Move> toward =
        strategy_ == AgentStrategy::ObjectiveSeeking ? seek(observation, player) : std::nullopt;
    const Move move = toward ? *toward : explore(observation);
    renewHold_ = renewHold_ || target_ != before; // srs.fr.9.34
    if (interactDown_) {
        out.push_back({inputActionName(InputAction::Interact), false});
        interactDown_ = false;
    } else if (!toward && player != nullptr) {
        interact(observation, *player, out);
    }
    if (move != held_ || renewHold_) {
        if (held_) {
            out.push_back({inputActionName(*held_), false});
        }
        if (move) {
            out.push_back({inputActionName(*move), true});
        }
        held_ = move;
    }
    return out;
}

// srs.fr.9.12.
PlaytestAgent::Move PlaytestAgent::explore(const Observation& observation) {
    if (observation.sequence < holdEnds_) {
        return held_;
    }
    std::vector<Move> choices{std::nullopt};
    for (const InputAction action : movements) {
        if (hasAction(observation, action)) {
            choices.emplace_back(action);
        }
    }
    const Move move = choices[random_.nextBelow(static_cast<std::uint32_t>(choices.size()))];
    holdEnds_ = observation.sequence + shortestHoldTicks +
                random_.nextBelow(longestHoldTicks - shortestHoldTicks + 1);
    renewHold_ = true;
    return move;
}

// srs.fr.9.33: down in one tick, up in the next.
void PlaytestAgent::interact(const Observation& observation, const ObservedEntity& player,
                             std::vector<ActionTransition>& out) {
    if (!hasAction(observation, InputAction::Interact)) {
        return;
    }
    const ObservedEntity* target = gameplayTargetOf(observation, player);
    if (target == nullptr) {
        return;
    }
    const auto last = interactedAt_.find(target->id);
    if (last != interactedAt_.end() && observation.sequence < last->second + interactAgainTicks) {
        return;
    }
    interactedAt_[target->id] = observation.sequence;
    interactDown_ = true;
    out.push_back({inputActionName(InputAction::Interact), true});
}

// srs.fr.12.5: a Begin collision between the player and an active Objective. The ObjectiveReached
// event replaces this once the gameplay rules publish it (US-12.2).
void PlaytestAgent::noteReachedObjectives(const Observation& observation,
                                          const ObservedEntity& player) {
    for (const bridge::ObservedEvent& event : observation.events) {
        const bridge::ObservedValue* phase = fieldOf(event, "phase");
        if (event.type != "Collision" || phase == nullptr ||
            *phase != bridge::ObservedValue{std::string("Begin")}) {
            continue;
        }
        const std::optional<EntityId> a = entityField(event, "a");
        const std::optional<EntityId> b = entityField(event, "b");
        if (!a || !b || (*a != player.id && *b != player.id)) {
            continue;
        }
        const EntityId other = *a == player.id ? *b : *a;
        const ObservedEntity* entity = entityOf(observation, other);
        if (entity != nullptr && isActiveObjective(*entity) &&
            std::ranges::find(reached_, other) == reached_.end()) {
            reached_.push_back(other);
        }
    }
}

std::optional<PlaytestAgent::Move> PlaytestAgent::seek(const Observation& observation,
                                                       const ObservedEntity* player) {
    const std::uint64_t tick = observation.sequence;
    if (tick < exploreUntil_) {
        return std::nullopt;
    }
    if (player != nullptr) {
        const bool holds = target_ && pathStillHolds(observation, *player);
        if (holds) {
            dropStalledTarget(tick);
        }
        if (!holds || !target_ || tick >= planAgainAt_) {
            plan(observation, *player);
        }
    } else {
        target_.reset();
    }
    if (!target_) {
        exploreUntil_ = tick + exploreTicks;
        holdEnds_ = tick; // choose a first random move now
        return std::nullopt;
    }

    const Vec2 at = *player->positionMeters;
    if (pathAt_ + 1 == path_.size()) { // srs.fr.9.50
        const Vec2 goal = *entityOf(observation, *target_)->positionMeters;
        const float x = goal.x - at.x;
        const float y = goal.y - at.y;
        if (x == 0.0F && y == 0.0F) {
            return Move{};
        }
        return Move{std::abs(x) >= std::abs(y) ? horizontal(x) : vertical(y)};
    }
    // srs.fr.9.49: toward the centre of the next cell. The player first gets in line with it, or it
    // would catch on the corner of a wall beside the path. Half a tick's way is as close as it
    // gets.
    const Vec2 next = grid_->centreOf(path_[pathAt_ + 1]);
    const Vec2 here = grid_->centreOf(path_[pathAt_]);
    const float x = next.x - at.x;
    const float y = next.y - at.y;
    const float close =
        player->playerInput->speedMetersPerSecond * static_cast<float>(fixedDeltaSeconds) * 0.51F;
    if (next.y == here.y) {
        return Move{std::abs(y) > close ? vertical(y) : horizontal(x)};
    }
    return Move{std::abs(x) > close ? horizontal(x) : vertical(y)};
}

// Follows the player along the path; false when the path is of no use any more.
bool PlaytestAgent::pathStillHolds(const Observation& observation, const ObservedEntity& player) {
    const ObservedEntity* target = entityOf(observation, *target_);
    if (target == nullptr || !isActiveObjective(*target) || !target->positionMeters ||
        std::ranges::find(reached_, *target_) != reached_.end() ||
        grid_->cellAt(*target->positionMeters) != path_.back()) {
        return false;
    }
    const std::optional<std::size_t> cell = grid_->cellAt(*player.positionMeters);
    if (cell != path_[pathAt_]) {
        if (pathAt_ + 1 == path_.size() || cell != path_[pathAt_ + 1]) {
            return false;
        }
        ++pathAt_;
    }
    return pathAt_ + 1 == path_.size() ||
           !grid_->isBlocked(path_[pathAt_ + 1], observation, player.id, *target_);
}

// srs.fr.9.16.
void PlaytestAgent::dropStalledTarget(std::uint64_t tick) {
    const std::size_t steps = path_.size() - 1 - pathAt_;
    if (steps < shortest_) {
        shortest_ = steps;
        progressAt_ = tick;
    } else if (tick >= progressAt_ + progressTicks) {
        excludedUntil_[*target_] = tick + excludeTicks;
        target_.reset();
    }
}

// srs.fr.9.15: the Objective with the shortest path, then the lowest ID.
void PlaytestAgent::plan(const Observation& observation, const ObservedEntity& player) {
    const std::uint64_t tick = observation.sequence;
    const std::optional<EntityId> before = target_;
    target_.reset();
    path_.clear();
    pathAt_ = 0;
    planAgainAt_ = tick + planAgainTicks;
    const std::optional<std::size_t> from = grid_->cellAt(*player.positionMeters);
    if (!from) {
        return;
    }
    for (const ObservedEntity& entity : observation.entities) {
        const auto excluded = excludedUntil_.find(entity.id);
        if (!isActiveObjective(entity) || !entity.positionMeters ||
            std::ranges::find(reached_, entity.id) != reached_.end() ||
            (excluded != excludedUntil_.end() && tick < excluded->second)) {
            continue;
        }
        const std::optional<std::size_t> to = grid_->cellAt(*entity.positionMeters);
        if (!to) {
            continue;
        }
        std::vector<std::size_t> found = grid_->path(*from, *to, observation, player.id, entity.id);
        if (!found.empty() && (!target_ || found.size() < path_.size())) {
            target_ = entity.id;
            path_ = std::move(found);
        }
    }
    if (target_ && target_ != before) {
        shortest_ = path_.size() - 1;
        progressAt_ = tick;
    }
}

} // namespace engine::playtest
