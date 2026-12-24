#include "engine/playtest/playtest_agent.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string_view>
#include <utility>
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
constexpr std::size_t unlockableGroup = 1; // in targetGroups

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

// Roles count only while the entity and the component are enabled (srs.fr.9.45).
bool isActiveObjective(const ObservedEntity& entity) {
    return entity.enabled && entity.objective && entity.objective->enabled;
}
bool isLockedUnlockable(const ObservedEntity& entity) {
    return entity.enabled && entity.unlockable && entity.unlockable->enabled &&
           !entity.unlockable->unlocked;
}
bool isActiveCollectible(const ObservedEntity& entity) {
    return entity.enabled && entity.collectible && entity.collectible->enabled;
}

bool holds(const ObservedEntity& player, std::uint64_t item) {
    return player.inventory && player.inventory->enabled &&
           std::ranges::find(player.inventory->itemIds, item) != player.inventory->itemIds.end();
}

const ObservedEntity* entityOf(const Observation& observation, EntityId id) {
    const auto found = std::ranges::find(observation.entities, id, &ObservedEntity::id);
    return found == observation.entities.end() ? nullptr : &*found;
}

// The Unlockable that Interact would act on with the player at `at` (srs.fr.12.6).
const ObservedEntity* gameplayTargetAt(const Observation& observation, Vec2 at) {
    const ObservedEntity* nearest = nullptr;
    float nearestMeters = std::numeric_limits<float>::infinity();
    for (const ObservedEntity& entity : observation.entities) {
        if (!isLockedUnlockable(entity) || !entity.positionMeters) {
            continue;
        }
        const float meters =
            std::hypot(entity.positionMeters->x - at.x, entity.positionMeters->y - at.y);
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

// What srs.fr.9.15 ranks before what: the first group with a path to one of its members wins.
constexpr std::array targetGroups{
    // (1) An Objective that is not reached yet.
    +[](const Observation&, const ObservedEntity&, const ObservedEntity& entity) {
        return isActiveObjective(entity);
    },
    // (2) A locked Unlockable whose required item the player holds.
    +[](const Observation&, const ObservedEntity& player, const ObservedEntity& entity) {
        return isLockedUnlockable(entity) && holds(player, entity.unlockable->requiredItemId);
    },
    // (3) A Collectible that a locked Unlockable needs and the player does not hold.
    +[](const Observation& observation, const ObservedEntity& player,
        const ObservedEntity& entity) {
        return isActiveCollectible(entity) && !holds(player, entity.collectible->itemId) &&
               std::ranges::any_of(observation.entities, [&](const ObservedEntity& other) {
                   return isLockedUnlockable(other) &&
                          other.unlockable->requiredItemId == entity.collectible->itemId;
               });
    }};

// The entity whose colliders do not block the way to it: the target, unless it is a locked
// Unlockable (srs.fr.9.37).
EntityId passable(const ObservedEntity& target) {
    return isLockedUnlockable(target) ? noEntity : target.id;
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

const char* agentStrategyName(AgentStrategy strategy) {
    return strategy == AgentStrategy::RandomExploration ? "Random exploration"
                                                        : "Objective-seeking";
}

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
            notes_.emplace_back(
                "The agent plans with bounding boxes and a fixed player footprint."); // srs.fr.9.48
            if (observation.mapBounds.empty()) {                                      // srs.fr.9.26
                notes_.emplace_back("No map bounds: the agent's planning area is inferred from the "
                                    "colliders other than the player's.");
            }
        }
    }
    readEvents(observation);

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
    } else if (player != nullptr) {
        // Following a path, the agent interacts only with its target (srs.fr.9.33).
        const ObservedEntity* unlockable = gameplayTargetAt(observation, *player->positionMeters);
        if (unlockable != nullptr &&
            (!toward || (targetGroup_ == unlockableGroup && unlockable->id == target_))) {
            interact(observation, *unlockable, out);
        }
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
void PlaytestAgent::interact(const Observation& observation, const ObservedEntity& target,
                             std::vector<ActionTransition>& out) {
    if (!hasAction(observation, InputAction::Interact)) {
        return;
    }
    const auto last = interactedAt_.find(target.id);
    if (last != interactedAt_.end() && observation.sequence < last->second + interactAgainTicks) {
        return;
    }
    interactedAt_[target.id] = observation.sequence;
    interactDown_ = true;
    out.push_back({inputActionName(InputAction::Interact), true});
}

// The game's own events (srs.fr.12.2 to 12.5) tell what the agent achieved.
void PlaytestAgent::readEvents(const Observation& observation) {
    for (const bridge::ObservedEvent& event : observation.events) {
        if (event.type == "ObjectiveReached") {
            const std::optional<EntityId> objective = entityField(event, "objective");
            if (objective && std::ranges::find(reached_, *objective) == reached_.end()) {
                reached_.push_back(*objective);
            }
        } else if (event.type == "UnlockFailed") { // srs.fr.9.16
            if (target_ && entityField(event, "unlockable") == target_) {
                excludedUntil_[*target_] = observation.sequence + excludeTicks;
            }
        } else if (event.type != "ItemCollected" && event.type != "Unlocked") {
            continue;
        }
        // srs.fr.9.24: choose again, also when it was exploring for want of a path.
        planAgainAt_ = observation.sequence;
        exploreUntil_ = observation.sequence;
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
    if (const ObservedEntity* unlockable = gameplayTargetAt(observation, at);
        targetGroup_ == unlockableGroup && unlockable != nullptr && unlockable->id == target_) {
        return Move{}; // reached: stand still and interact
    }
    if (pathAt_ + 1 == path_.size()) { // srs.fr.9.50
        // An Unlockable is reached when Interact would act on it (srs.fr.9.38), and until then the
        // player goes to the approach cell, never into the Unlockable.
        const Vec2 goal = targetGroup_ == unlockableGroup
                              ? grid_->centreOf(path_.back())
                              : *entityOf(observation, *target_)->positionMeters;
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

// Whether the entity is a target of the group now (srs.fr.9.15, 9.16).
bool PlaytestAgent::isTarget(const Observation& observation, const ObservedEntity& player,
                             const ObservedEntity& entity, std::size_t group) const {
    const auto excluded = excludedUntil_.find(entity.id);
    return entity.positionMeters && targetGroups[group](observation, player, entity) &&
           std::ranges::find(reached_, entity.id) == reached_.end() &&
           (excluded == excludedUntil_.end() || observation.sequence >= excluded->second);
}

// Where a path to the target may end: its own cell, or the approach cells of an Unlockable
// (srs.fr.9.35, 9.36).
std::vector<std::size_t> PlaytestAgent::goalsOf(const Observation& observation,
                                                const ObservedEntity& target) const {
    const std::optional<std::size_t> own = grid_->cellAt(*target.positionMeters);
    if (targetGroup_ != unlockableGroup) {
        return own ? std::vector{*own} : std::vector<std::size_t>{};
    }
    std::vector<std::size_t> cells =
        grid_->cellsWithin(*target.positionMeters, target.unlockable->interactionRangeMeters);
    std::erase_if(cells, [&](std::size_t cell) {
        const ObservedEntity* there = gameplayTargetAt(observation, grid_->centreOf(cell));
        return there == nullptr || there->id != target.id;
    });
    return cells;
}

// Follows the player along the path; false when the path is of no use any more.
bool PlaytestAgent::pathStillHolds(const Observation& observation, const ObservedEntity& player) {
    const ObservedEntity* target = entityOf(observation, *target_);
    if (target == nullptr || !isTarget(observation, player, *target, targetGroup_)) {
        return false;
    }
    if (targetGroup_ == unlockableGroup) {
        const ObservedEntity* there = gameplayTargetAt(observation, grid_->centreOf(path_.back()));
        if (there == nullptr || there->id != target_) {
            return false;
        }
    } else if (grid_->cellAt(*target->positionMeters) != path_.back()) {
        return false;
    }
    const std::optional<std::size_t> cell = grid_->cellAt(*player.positionMeters);
    if (cell != path_[pathAt_]) {
        if (pathAt_ + 1 == path_.size() || cell != path_[pathAt_ + 1]) {
            return false;
        }
        ++pathAt_;
    }
    // srs.fr.9.49: the rest of the path is still free.
    return std::none_of(path_.begin() + static_cast<std::ptrdiff_t>(pathAt_) + 1, path_.end(),
                        [&](std::size_t next) {
                            return grid_->isBlocked(next, observation, player.id,
                                                    passable(*target));
                        });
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

// srs.fr.9.15: the first group with a path to a target; in it the shortest path, then the lowest
// ID.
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
    for (targetGroup_ = 0; targetGroup_ < targetGroups.size(); ++targetGroup_) {
        for (const ObservedEntity& entity : observation.entities) {
            if (!isTarget(observation, player, entity, targetGroup_)) {
                continue;
            }
            std::vector<std::size_t> found = grid_->path(*from, goalsOf(observation, entity),
                                                         observation, player.id, passable(entity));
            if (!found.empty() && (!target_ || found.size() < path_.size())) {
                target_ = entity.id;
                path_ = std::move(found);
            }
        }
        if (target_) {
            break;
        }
    }
    if (target_ && target_ != before) {
        shortest_ = path_.size() - 1;
        progressAt_ = tick;
    }
}

} // namespace engine::playtest
