// One trial of the strategy comparison: a strategy plays one scene until it triggers a bug or its
// tick budget is used up. Learning agents keep what they learned between the runs of a trial.
//
// strategy_trials SCENE RULES_LIBRARY STRATEGY SEED BUDGET_TICKS MAX_TICKS_PER_RUN [--score N]
// Strategies: random, objective (the product's PlaytestAgent), rulebreak, rl-goal, rl-novelty.
// Prints one line of comma-separated values:
//   strategy,seed,ticks,runs,bug,bug_tick,objective_tick,runs_with_objective,cells,seconds
//   *_tick: ticks since the trial began, -1 when it never happened.
// --score N --then SCENE2: instead of looking for bugs, train rl-goal on SCENE for the budget,
//   then on SCENE2, and print the greedy result after every N training ticks.
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/bridge/in_process_agent_bridge.hpp"
#include "engine/core/logging.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/event_bus.hpp"
#include "engine/ecs/input_systems.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"
#include "engine/headless/headless_run.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"
#include "engine/physics_sync/physics_runtime.hpp"
#include "engine/playtest/agent_observation.hpp"
#include "engine/playtest/bridged_agent.hpp"
#include "engine/playtest/playtest_agent.hpp"
#include "engine/scene/scene_file.hpp"
#include "engine/scripting/script_library.hpp"
#include "planning_grid.hpp"

namespace {

using engine::EntityId;
using engine::InputAction;
using engine::Vec2;
using engine::bridge::ActionTransition;
using engine::bridge::Observation;
using engine::bridge::ObservedEntity;
using engine::playtest::detail::PlanningGrid;

class QuietLog final : public engine::ILogSink {
public:
    void write(engine::LogEntry entry) override {
        if (entry.severity == engine::LogSeverity::Error) {
            std::fprintf(stderr, "error: %s\n", entry.message.c_str());
        }
    }
};

const ObservedEntity* playerOf(const Observation& seen) {
    for (const ObservedEntity& e : seen.entities) {
        if (e.enabled && e.playerInput && e.positionMeters) {
            return &e;
        }
    }
    return nullptr;
}
const ObservedEntity* entityOf(const Observation& seen, EntityId id) {
    for (const ObservedEntity& e : seen.entities) {
        if (e.id == id) {
            return &e;
        }
    }
    return nullptr;
}
bool holds(const ObservedEntity& player, std::uint64_t item) {
    return player.inventory &&
           std::ranges::find(player.inventory->itemIds, item) != player.inventory->itemIds.end();
}
bool isLocked(const ObservedEntity& e) {
    return e.enabled && e.unlockable && !e.unlockable->unlocked;
}

// ---- Strategies --------------------------------------------------------------------------------

class Strategy {
public:
    virtual ~Strategy() = default;
    virtual void begin(std::uint32_t seed) = 0;
    virtual std::vector<ActionTransition> decide(const Observation& seen) = 0;
    virtual void end(bool /*objective*/) {}
};

// The product's agent, unchanged.
class Shipped final : public Strategy {
public:
    explicit Shipped(engine::playtest::AgentStrategy strategy) : strategy_(strategy) {}
    void begin(std::uint32_t seed) override {
        agent_ = std::make_unique<engine::playtest::PlaytestAgent>(strategy_, seed);
    }
    std::vector<ActionTransition> decide(const Observation& seen) override {
        return agent_->decide(seen);
    }

private:
    engine::playtest::AgentStrategy strategy_;
    std::unique_ptr<engine::playtest::PlaytestAgent> agent_;
};

// Keeps the wanted set of actions down.
class Keys {
public:
    std::vector<ActionTransition> want(const std::set<InputAction>& wanted) {
        std::vector<ActionTransition> out;
        for (const InputAction a : down_) {
            if (!wanted.contains(a)) {
                out.push_back({engine::inputActionName(a), false});
            }
        }
        for (const InputAction a : wanted) {
            if (!down_.contains(a)) {
                out.push_back({engine::inputActionName(a), true});
            }
        }
        down_ = wanted;
        return out;
    }

private:
    std::set<InputAction> down_;
};

// The proposed rule-breaking strategy, on the product's planning grid. In this order: Interact at
// a locked door without its key; slide along every map edge it can reach while pushing outward;
// then go on as the objective-seeking agent does (Objective, door with key, key), with the newly
// reachable edges before the Objective, because the Objective ends the run.
class RuleBreaker final : public Strategy {
public:
    void begin(std::uint32_t seed) override {
        random_.seed(seed);
        wanderUntil_ = 0;
        stillSince_ = 0;
        keys_ = {};
        grid_.reset();
        swept_.clear();
        tried_.clear();
        goal_.reset();
        path_.clear();
    }

    std::vector<ActionTransition> decide(const Observation& seen) override {
        const ObservedEntity* player = playerOf(seen);
        if (player == nullptr) {
            return keys_.want({});
        }
        if (!grid_) {
            const auto footprint = *engine::playtest::detail::footprintOf(*player);
            area_ = *engine::playtest::detail::planningAreaOf(seen, player->id, footprint);
            grid_ = std::make_unique<PlanningGrid>(area_, footprint);
        }
        const Vec2 at = *player->positionMeters;
        const auto cell = grid_->cellAt(at);
        if (!cell) {
            return keys_.want({}); // out of bounds: found
        }
        // Caught on the corner of a wall, or nothing left to do: walk at random for a while, as the
        // product's agent does when it finds no path.
        if (std::abs(at.x - still_.x) + std::abs(at.y - still_.y) > 0.05F || sliding_) {
            still_ = at;
            stillSince_ = seen.sequence;
        }
        if (seen.sequence >= wanderUntil_ && seen.sequence > stillSince_ + 30) {
            wanderUntil_ = seen.sequence + 60;
            stillSince_ = wanderUntil_;
            goal_.reset();
            interacting_ = false;
        }
        if (seen.sequence < wanderUntil_) {
            if (seen.sequence % 15 == 0) {
                static constexpr std::array moves{InputAction::MoveUp, InputAction::MoveDown,
                                                  InputAction::MoveLeft, InputAction::MoveRight};
                wander_ = moves[std::uniform_int_distribution<std::size_t>(0, 3)(random_)];
            }
            return keys_.want({wander_});
        }
        // A goal that takes too long is given up.
        if (goal_ && seen.sequence > goalSince_ + 900) {
            giveUp(*cell);
        }
        if (goal_ && goal_->kind == Kind::Edge && sliding_) {
            return slide(seen, *player, at, *cell);
        }
        if (!goal_ || !stillWanted(seen, *player) || !follow(*cell) ||
            seen.sequence >= planAgainAt_) {
            choose(seen, *player, *cell);
        }
        if (!goal_) {
            return keys_.want({});
        }
        if (pathAt_ + 1 == path_.size()) {
            const Vec2 centre = grid_->centreOf(path_.back());
            if (goal_->kind == Kind::Edge) {
                sliding_ = true;
                stuck_ = 0;
                last_ = at;
                return slide(seen, *player, at, *cell);
            }
            if (goal_->kind == Kind::Door) {
                const ObservedEntity& door = *entityOf(seen, goal_->entity);
                if (!interacting_ && std::hypot(door.positionMeters->x - at.x,
                                                door.positionMeters->y - at.y) >
                                         door.unlockable->interactionRangeMeters) {
                    return keys_.want(toward(at, centre)); // in the cell, not yet in range
                }
                if (interacting_) { // down in the last tick: up now, and the door is tried
                    interacting_ = false;
                    tried_.insert({goal_->entity, holds(*player, itemOf(seen, goal_->entity))});
                    goal_.reset();
                    return keys_.want({});
                }
                interacting_ = true;
                return keys_.want({InputAction::Interact});
            }
            return keys_.want(toward(at, centre));
        }
        const Vec2 next = grid_->centreOf(path_[pathAt_ + 1]);
        const Vec2 here = grid_->centreOf(path_[pathAt_]);
        constexpr float close = 0.045F;
        if (next.y == here.y && std::abs(next.y - at.y) > close) {
            return keys_.want({next.y > at.y ? InputAction::MoveUp : InputAction::MoveDown});
        }
        if (next.x == here.x && std::abs(next.x - at.x) > close) {
            return keys_.want({next.x > at.x ? InputAction::MoveRight : InputAction::MoveLeft});
        }
        return keys_.want(toward(at, next));
    }

private:
    enum class Kind { Door, Edge, Touch };
    struct Goal {
        Kind kind;
        EntityId entity;
        int side; // of an Edge: 0 left, 1 right, 2 bottom, 3 top
    };

    static std::set<InputAction> toward(Vec2 at, Vec2 to) {
        const float x = to.x - at.x;
        const float y = to.y - at.y;
        if (std::abs(x) >= std::abs(y)) {
            return {x > 0 ? InputAction::MoveRight : InputAction::MoveLeft};
        }
        return {y > 0 ? InputAction::MoveUp : InputAction::MoveDown};
    }
    static std::uint64_t itemOf(const Observation& seen, EntityId door) {
        return entityOf(seen, door)->unlockable->requiredItemId;
    }

    // Whether the cell lies on that side of the map.
    bool onEdge(std::size_t cell, int side) const {
        const Vec2 c = grid_->centreOf(cell);
        switch (side) {
        case 0:
            return c.x - 1.0F < area_.min.x;
        case 1:
            return c.x + 1.0F > area_.max.x;
        case 2:
            return c.y - 1.0F < area_.min.y;
        default:
            return c.y + 1.0F > area_.max.y;
        }
    }

    bool stillWanted(const Observation& seen, const ObservedEntity& player) const {
        if (goal_->kind == Kind::Edge) {
            return !swept_.contains({path_.back(), goal_->side});
        }
        const ObservedEntity* e = entityOf(seen, goal_->entity);
        if (goal_->kind == Kind::Door) {
            return isLocked(*e) &&
                   !tried_.contains({e->id, holds(player, e->unlockable->requiredItemId)});
        }
        return e->enabled;
    }

    bool follow(std::size_t cell) {
        if (cell != path_[pathAt_]) {
            if (pathAt_ + 1 == path_.size() || cell != path_[pathAt_ + 1]) {
                return false;
            }
            ++pathAt_;
        }
        return true;
    }

    void giveUp(std::size_t cell) {
        if (goal_->kind == Kind::Edge) {
            swept_.insert({sliding_ ? cell : path_.back(), goal_->side});
        } else {
            tried_.insert({goal_->entity, true});
            tried_.insert({goal_->entity, false});
        }
        goal_.reset();
        sliding_ = false;
    }

    bool take(const Observation& seen, const ObservedEntity& player, std::size_t from,
              const std::vector<std::size_t>& cells, Goal goal, EntityId passable) {
        std::vector<std::size_t> found = grid_->path(from, cells, seen, player.id, passable);
        if (found.empty()) {
            return false;
        }
        if (!goal_ || goal_->kind != goal.kind || goal_->entity != goal.entity ||
            path_.back() != found.back()) {
            goalSince_ = seen.sequence;
        }
        goal_ = goal;
        path_ = std::move(found);
        pathAt_ = 0;
        planAgainAt_ = seen.sequence + 60;
        return true;
    }

    bool takeDoor(const Observation& seen, const ObservedEntity& player, std::size_t from,
                  bool withKey) {
        for (const ObservedEntity& e : seen.entities) {
            if (isLocked(e) && holds(player, e.unlockable->requiredItemId) == withKey &&
                !tried_.contains({e.id, withKey}) &&
                take(seen, player, from,
                     grid_->cellsWithin(*e.positionMeters, e.unlockable->interactionRangeMeters),
                     {Kind::Door, e.id, 0}, engine::noEntity)) {
                return true;
            }
        }
        return false;
    }

    bool takeEdge(const Observation& seen, const ObservedEntity& player, std::size_t from) {
        std::array<std::vector<std::size_t>, 4> open;
        std::vector<std::size_t> any;
        const std::vector<std::size_t> all = grid_->cellsWithin(
            *player.positionMeters, 1.0e6F);
        for (const std::size_t cell : all) {
            for (int side = 0; side < 4; ++side) {
                if (onEdge(cell, side) && !swept_.contains({cell, side})) {
                    open[static_cast<std::size_t>(side)].push_back(cell);
                    any.push_back(cell);
                }
            }
        }
        if (any.empty() || !take(seen, player, from, any, {Kind::Edge, engine::noEntity, 0},
                                 engine::noEntity)) {
            return false;
        }
        for (int side = 0; side < 4; ++side) {
            if (onEdge(path_.back(), side) && !swept_.contains({path_.back(), side})) {
                goal_->side = side;
                break;
            }
        }
        return true;
    }

    bool takeTouch(const Observation& seen, const ObservedEntity& player, std::size_t from,
                   bool objective) {
        for (const ObservedEntity& e : seen.entities) {
            const bool wanted =
                objective ? e.objective.has_value()
                          : e.collectible && !holds(player, e.collectible->itemId);
            if (e.enabled && wanted && !tried_.contains({e.id, true}) &&
                take(seen, player, from, {*grid_->cellAt(*e.positionMeters)},
                     {Kind::Touch, e.id, 0}, e.id)) {
                return true;
            }
        }
        return false;
    }

    void choose(const Observation& seen, const ObservedEntity& player, std::size_t from) {
        const std::optional<Goal> before = goal_;
        // Keeps clear of keys and the Objective: touching them would end the chance or the run.
        Observation careful = seen;
        for (ObservedEntity& e : careful.entities) {
            if (e.collectible || e.objective) {
                for (auto& collider : e.colliders) {
                    collider.sensor = false;
                }
            }
        }
        interacting_ = false;
        sliding_ = false;
        if (!(takeDoor(careful, player, from, false) || takeEdge(careful, player, from) ||
              takeTouch(seen, player, from, true) || takeDoor(seen, player, from, true) ||
              takeTouch(seen, player, from, false))) {
            goal_.reset();
        }
    }

    // Holds outward and along the edge until the stretch of unswept cells ends.
    std::vector<ActionTransition> slide(const Observation& seen, const ObservedEntity& player,
                                        Vec2 at, std::size_t cell) {
        const int side = goal_->side;
        const bool vertical = side < 2; // the edge runs up and down
        static constexpr std::array outward{InputAction::MoveLeft, InputAction::MoveRight,
                                            InputAction::MoveDown, InputAction::MoveUp};
        const auto neighbour = [&](int step) {
            const Vec2 c = grid_->centreOf(cell);
            const auto s = static_cast<float>(step);
            return grid_->cellAt(vertical ? Vec2{c.x, c.y + s} : Vec2{c.x + s, c.y});
        };
        const auto open = [&](int step) {
            const auto n = neighbour(step);
            return n && !swept_.contains({*n, side}) &&
                   !grid_->isBlocked(*n, seen, player.id, engine::noEntity);
        };
        if (!onEdge(cell, side)) { // drifted off the edge
            swept_.insert({cell, side});
            goal_.reset();
            sliding_ = false;
            return keys_.want({});
        }
        if (!swept_.contains({cell, side})) {
            swept_.insert({cell, side});
            // Go on in the direction it came from, else where there is something to sweep.
            if (!open(direction_)) {
                direction_ = open(-direction_) ? -direction_ : direction_;
            }
            goalSince_ = seen.sequence;
        }
        const float moved = std::abs(vertical ? at.y - last_.y : at.x - last_.x);
        last_ = at;
        stuck_ = moved < 0.01F ? stuck_ + 1 : 0;
        const auto ahead = neighbour(direction_);
        const Vec2 centre = grid_->centreOf(cell);
        const float past = (vertical ? at.y - centre.y : at.x - centre.x) *
                           static_cast<float>(direction_);
        const bool last = !ahead || swept_.contains({*ahead, side});
        if (stuck_ > 12 || (last && past > -0.01F)) {
            if (++outwardTicks_ > 12) { // a last push at the end of the stretch
                outwardTicks_ = 0;
                goal_.reset();
                sliding_ = false;
                return keys_.want({});
            }
            return keys_.want({outward[static_cast<std::size_t>(side)]});
        }
        const InputAction along =
            vertical ? (direction_ > 0 ? InputAction::MoveUp : InputAction::MoveDown)
                     : (direction_ > 0 ? InputAction::MoveRight : InputAction::MoveLeft);
        return keys_.want({outward[static_cast<std::size_t>(side)], along});
    }

    std::mt19937 random_;
    std::uint64_t wanderUntil_ = 0;
    std::uint64_t stillSince_ = 0;
    Vec2 still_{};
    InputAction wander_ = InputAction::MoveUp;
    Keys keys_;
    engine::bridge::ObservedBounds area_;
    std::unique_ptr<PlanningGrid> grid_;
    std::set<std::pair<std::size_t, int>> swept_;
    std::set<std::pair<EntityId, bool>> tried_; // a door, and whether it held the key then
    std::optional<Goal> goal_;
    std::vector<std::size_t> path_;
    std::size_t pathAt_ = 0;
    std::uint64_t goalSince_ = 0;
    std::uint64_t planAgainAt_ = 0;
    bool interacting_ = false;
    bool sliding_ = false;
    int direction_ = 1;
    int stuck_ = 0;
    int outwardTicks_ = 0;
    Vec2 last_{};
};

// Tabular Q-learning. The state is the player's 0.5 m cell, whether it holds a key and whether the
// door is open; an action is one of the four moves or Interact, held for 6 ticks (0.5 m).
class QLearner final : public Strategy {
public:
    enum class Reward { Goal, Novelty };
    QLearner(Reward reward, std::uint32_t seed, double decayTicks)
        : reward_(reward), decayTicks_(decayTicks), random_(seed) {}

    void begin(std::uint32_t /*seed*/) override {
        keys_ = {};
        state_.reset();
    }
    void setGreedy(bool greedy) { greedy_ = greedy; }
    void restartExploration() { ticks_ = 0; }

    std::vector<ActionTransition> decide(const Observation& seen) override {
        if (!greedy_) {
            ++ticks_;
        }
        for (const auto& event : seen.events) {
            if (event.type == "ItemCollected" || event.type == "Unlocked") {
                milestone_ += 0.2;
            }
        }
        if (seen.sequence % actionTicks != 0) {
            return {};
        }
        const std::uint64_t now = stateOf(seen);
        if (state_ && !greedy_) {
            learn(now, false);
        }
        milestone_ = 0.0;
        state_ = now;
        action_ = pick(now);
        static constexpr std::array inputs{InputAction::MoveUp, InputAction::MoveDown,
                                           InputAction::MoveLeft, InputAction::MoveRight,
                                           InputAction::Interact};
        // Interact acts on a new press, so it is released in between.
        std::vector<ActionTransition> out = keys_.want({});
        const std::vector<ActionTransition> press = keys_.want({inputs[action_]});
        out.insert(out.end(), press.begin(), press.end());
        return out;
    }
    void end(bool objective) override {
        if (state_ && !greedy_ && objective) {
            milestone_ += 1.0;
            learn(0, true);
        }
        milestone_ = 0.0;
    }

private:
    static constexpr std::uint64_t actionTicks = 6;
    static constexpr double alpha = 0.2;

    static std::uint64_t stateOf(const Observation& seen) {
        const ObservedEntity& player = *playerOf(seen);
        bool open = true;
        for (const ObservedEntity& e : seen.entities) {
            open = open && !isLocked(e);
        }
        const auto x = static_cast<std::int64_t>(std::floor(player.positionMeters->x * 2.0F)) + 1000;
        const auto y = static_cast<std::int64_t>(std::floor(player.positionMeters->y * 2.0F)) + 1000;
        return static_cast<std::uint64_t>(x) << 20U | static_cast<std::uint64_t>(y) << 4U |
               (player.inventory && !player.inventory->itemIds.empty() ? 2U : 0U) |
               (open ? 1U : 0U);
    }

    // For novelty an action it never tried counts as the best there is, or it would keep to the
    // few places it knows.
    std::array<double, 5>& values(std::uint64_t state) {
        const double untried = reward_ == Reward::Novelty ? 1.0 / (1.0 - 0.95) : 0.0;
        return q_.try_emplace(state, std::array{untried, untried, untried, untried, untried})
            .first->second;
    }

    void learn(std::uint64_t next, bool terminal) {
        double reward = milestone_ - 0.001;
        double gamma = 0.99;
        if (reward_ == Reward::Novelty) {
            reward = 1.0 / std::sqrt(static_cast<double>(++visits_[next]));
            gamma = 0.95;
        }
        const double future = terminal ? 0.0 : *std::ranges::max_element(values(next));
        double& q = values(*state_)[action_];
        q += alpha * (reward + gamma * future - q);
    }

    std::size_t pick(std::uint64_t state) {
        double epsilon = 0.1;
        if (reward_ == Reward::Goal) {
            epsilon = std::max(0.1, 1.0 - 0.9 * static_cast<double>(ticks_) / decayTicks_);
        }
        if (!greedy_ && std::uniform_real_distribution<>(0.0, 1.0)(random_) < epsilon) {
            return std::uniform_int_distribution<std::size_t>(0, 4)(random_);
        }
        const std::array<double, 5>& q = values(state);
        const double best = *std::ranges::max_element(q);
        std::array<std::size_t, 5> ties{};
        std::size_t count = 0;
        for (std::size_t a = 0; a < q.size(); ++a) {
            if (q[a] == best) {
                ties[count++] = a;
            }
        }
        return ties[std::uniform_int_distribution<std::size_t>(0, count - 1)(random_)];
    }

    Reward reward_;
    double decayTicks_;
    std::mt19937 random_;
    Keys keys_;
    std::unordered_map<std::uint64_t, std::array<double, 5>> q_;
    std::unordered_map<std::uint64_t, std::uint64_t> visits_;
    std::optional<std::uint64_t> state_;
    std::size_t action_ = 0;
    double milestone_ = 0.0;
    std::uint64_t ticks_ = 0;
    bool greedy_ = false;
};

// ---- Playing -----------------------------------------------------------------------------------

struct RunResult {
    std::uint64_t ticks = 0;
    bool objective = false;
    std::string bug; // empty: none
};

// Judges the game's events, apart from the strategies.
class Oracle final : private engine::IEventObserver {
public:
    explicit Oracle(engine::World& world) : world_(world) { world_.events().addObserver(*this); }
    ~Oracle() override { world_.events().removeObserver(*this); }
    std::string bug;
    std::function<void()> onBug;

private:
    void onPublished(const engine::EventInfo& info, const void* payload) override {
        const auto event = engine::playtest::observeEvent(world_.types(), info, payload);
        const auto field = [&](const char* name) {
            return std::ranges::find(event.fields, name, &engine::bridge::ObservedField::name)
                ->value;
        };
        if (event.type == "Unlocked") {
            unlocked_ = true;
            const auto items = std::get<std::vector<std::uint64_t>>(field("inventory"));
            if (std::ranges::find(items, std::get<std::uint64_t>(field("requiredItem"))) ==
                items.end()) {
                found("unlock-without-item");
            }
        } else if (event.type == "ObjectiveReached" && !unlocked_) {
            found("door-bypassed");
        }
    }
    void onDispatched(const engine::EventInfo&, engine::Tick) override {}
    void onDropped(const engine::EventInfo&, engine::DropReason) override {}
    void found(const char* name) {
        if (bug.empty()) {
            bug = name;
            onBug();
        }
    }
    engine::World& world_;
    bool unlocked_ = false;
};

class Lab {
public:
    Lab(const engine::scripting::GameTypes& types, engine::ILogSink& log)
        : types_(types), log_(log) {}

    RunResult play(const std::string& scene, Strategy& strategy, std::uint32_t seed,
                   std::uint64_t maxTicks, std::set<std::pair<int, int>>* cells) {
        engine::physics_sync::PhysicsRuntime physics(
            [this]() -> std::unique_ptr<engine::physics::IPhysicsAdapter> {
                return std::make_unique<engine::physics_box2d::Box2DPhysicsAdapter>(
                    engine::physics_box2d::Box2DPhysicsConfig{}, &log_);
            },
            &log_);
        engine::World world(types_.types());
        engine::EcsSimulation simulation(world);
        world.setLogSink(&log_);
        world.beginRun(seed);
        engine::addInputSystems(world.systems());
        types_.addSystems(world.systems());
        const engine::SceneLoadResult loaded =
            engine::loadSceneFile(world, scene, engine::assetIdFromName(scene));
        if (loaded.problem) {
            std::fprintf(stderr, "%s: %s\n", scene.c_str(), loaded.problem->c_str());
            std::exit(1);
        }
        const std::vector<engine::MapBounds> bounds{*loaded.mapBounds};
        const auto map = engine::playtest::findMapBounds(world, bounds);
        physics.connect(world, simulation);
        physics.start();
        world.systems().add<engine::playtest::AgentObservationSystem>();

        RunResult result;
        strategy.begin(seed);
        {
            engine::bridge::InProcessAgentBridge bridge([&](const Observation& seen) {
                if (cells != nullptr) {
                    const Vec2 at = *playerOf(seen)->positionMeters;
                    cells->insert({static_cast<int>(std::floor(at.x)),
                                   static_cast<int>(std::floor(at.y))});
                }
                return strategy.decide(seen);
            });
            engine::playtest::BridgedAgentConfig agentConfig;
            agentConfig.mapBounds = map.rectangles;
            engine::playtest::BridgedAgent agent(world, bridge, agentConfig);
            Oracle oracle(world);
            engine::headless::HeadlessRun run(world, simulation);
            oracle.onBug = [&] { run.requestStop(); };
            engine::headless::RunLog log(&log_);
            engine::headless::HeadlessRunConfig config;
            config.settings.scene = scene;
            config.settings.input = engine::headless::RunInput::Agent;
            config.settings.seed = seed;
            config.settings.maxTicks = maxTicks;
            config.settings.stopOnObjective = true;
            config.settings.stopOnFailure = true;
            config.log = &log;
            config.inputSource = &agent.inputSource();
            config.bugChecks.emplace();
            config.bugChecks->mapBounds = bounds;
            const auto ran = run.run(config);
            if (ran.problem || ran.report.outcome == engine::RunOutcome::Error) {
                std::fprintf(stderr, "%s: the run failed\n", scene.c_str());
                std::exit(1);
            }
            result.ticks = ran.report.ticksExecuted;
            result.objective = !ran.report.reachedObjectives.empty();
            result.bug = oracle.bug;
            if (result.bug.empty() && !ran.report.bugs.empty()) {
                result.bug = ran.report.bugs.front().bugClass ==
                                     engine::headless::BugClass::OutOfBounds
                                 ? "out-of-bounds"
                                 : "missing-collider";
            }
        }
        strategy.end(result.objective);
        physics.stop();
        return result;
    }

private:
    const engine::scripting::GameTypes& types_;
    engine::ILogSink& log_;
};

} // namespace

int main(int argc, char** argv) {
    if (argc < 7) {
        std::fprintf(stderr, "see the top of strategy_trials.cpp\n");
        return 2;
    }
    const std::string scene = argv[1];
    const std::string name = argv[3];
    const auto seed = static_cast<std::uint32_t>(std::stoul(argv[4]));
    const std::uint64_t budget = std::stoull(argv[5]);
    const std::uint64_t perRun = std::stoull(argv[6]);
    QuietLog log;
    const auto scripts = engine::scripting::GameTypes::load(argv[2]);
    if (!scripts.types) {
        std::fprintf(stderr, "cannot load %s: %s\n", argv[2], scripts.problem.c_str());
        return 1;
    }
    Lab lab(*scripts.types, log);
    using enum engine::playtest::AgentStrategy;
    std::unique_ptr<Strategy> strategy;
    if (name == "random") {
        strategy = std::make_unique<Shipped>(RandomExploration);
    } else if (name == "objective") {
        strategy = std::make_unique<Shipped>(ObjectiveSeeking);
    } else if (name == "rulebreak") {
        strategy = std::make_unique<RuleBreaker>();
    } else if (name == "rl-goal" || name == "rl-novelty") {
        strategy = std::make_unique<QLearner>(name == "rl-goal" ? QLearner::Reward::Goal
                                                                : QLearner::Reward::Novelty,
                                              seed, static_cast<double>(budget) / 2.0);
    } else {
        return 2;
    }

    if (argc == 11) { // --score N --then SCENE2
        auto& learner = dynamic_cast<QLearner&>(*strategy);
        const std::uint64_t every = std::stoull(argv[8]);
        std::uint32_t k = 0;
        for (const std::string& map : {scene, std::string(argv[10])}) {
            learner.restartExploration();
            std::uint64_t used = 0;
            std::uint64_t nextScore = 0;
            while (true) {
                if (used >= nextScore) {
                    learner.setGreedy(true);
                    const RunResult r = lab.play(map, learner, seed, perRun, nullptr);
                    learner.setGreedy(false);
                    std::printf("%s,%u,%s,%llu,%d,%llu\n", name.c_str(), seed, map.c_str(),
                                static_cast<unsigned long long>(used), r.objective ? 1 : 0,
                                static_cast<unsigned long long>(r.ticks));
                    nextScore += every;
                }
                if (used >= budget) {
                    break;
                }
                used += lab.play(map, learner, seed + k++, std::min(perRun, budget - used), nullptr)
                            .ticks;
            }
        }
        return 0;
    }

    std::set<std::pair<int, int>> cells;
    std::uint64_t used = 0;
    std::uint32_t runs = 0;
    std::uint32_t reached = 0;
    std::int64_t objectiveTick = -1;
    std::int64_t bugTick = -1;
    std::string bug;
    const auto start = std::chrono::steady_clock::now();
    while (used < budget && bug.empty()) {
        // Different trials get different seeds: 1000 runs each.
        const RunResult r = lab.play(scene, *strategy, seed * 1000 + runs,
                                     std::min(perRun, budget - used), &cells);
        ++runs;
        used += r.ticks;
        bug = r.bug;
        if (!bug.empty()) {
            bugTick = static_cast<std::int64_t>(used);
        }
        if (r.objective) {
            ++reached;
            if (objectiveTick < 0) {
                objectiveTick = static_cast<std::int64_t>(used);
            }
        }
    }
    const double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::printf("%s,%u,%llu,%u,%s,%lld,%lld,%u,%zu,%.2f\n", name.c_str(), seed,
                static_cast<unsigned long long>(used), runs, bug.empty() ? "none" : bug.c_str(),
                static_cast<long long>(bugTick), static_cast<long long>(objectiveTick), reached,
                cells.size(), seconds);
    return 0;
}
