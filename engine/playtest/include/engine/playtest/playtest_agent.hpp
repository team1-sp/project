#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/bridge/playtest_exchange.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/core/input_actions.hpp"
#include "engine/ecs/gameplay_random.hpp"

namespace engine::playtest {

// How the Playtest Agent plays (srs.fr.9.2).
enum class AgentStrategy : std::uint8_t {
    RandomExploration, // srs.fr.9.12
    ObjectiveSeeking,  // srs.fr.9.13 to 9.17
};

// "Random exploration", "Objective-seeking": the name in reports.
[[nodiscard]] const char* agentStrategyName(AgentStrategy strategy);

// Why the agent cannot play from this state, or nothing (srs.fr.9.30, 9.31): no player, no movement
// actions or, for objective-seeking, no player collider or nothing to plan in.
[[nodiscard]] std::optional<std::string> agentStartProblem(AgentStrategy strategy,
                                                           const bridge::Observation& observation);

namespace detail {
class PlanningGrid;
} // namespace detail

// The Automated Playtest Agent of one run (srs.fr.9.1): answers each observation, the state after
// the last tick, with the input transitions of the next one. It decides only from what it was shown
// and its own generator (srs.fr.7.22, 9.13), so the same run and seed give the same input. It is an
// agent of an InProcessAgentBridge.
class PlaytestAgent {
public:
    // The agent's generator is seeded with 2^32 + `runSeed`, which no gameplay generator can have.
    PlaytestAgent(AgentStrategy strategy, std::uint32_t runSeed);
    ~PlaytestAgent();
    PlaytestAgent(const PlaytestAgent&) = delete;
    PlaytestAgent& operator=(const PlaytestAgent&) = delete;
    PlaytestAgent(PlaytestAgent&&) = delete;
    PlaytestAgent& operator=(PlaytestAgent&&) = delete;

    // Throws RunError at tick 0 with the text of agentStartProblem() (srs.fr.9.31).
    [[nodiscard]] std::vector<bridge::ActionTransition>
    decide(const bridge::Observation& observation);

    // The Objectives of the ObjectiveReached events so far, in that order (srs.fr.9.38).
    [[nodiscard]] const std::vector<EntityId>& reachedObjectives() const { return reached_; }
    // What the run's report states about the agent's planning (srs.fr.9.26, 9.48), once it has
    // decided the first tick.
    [[nodiscard]] const std::vector<std::string>& notes() const { return notes_; }

private:
    using Move = std::optional<InputAction>; // nothing: stand still

    [[nodiscard]] Move explore(const bridge::Observation& observation);
    // The move toward the target, or nothing when the agent has to explore instead.
    [[nodiscard]] std::optional<Move> seek(const bridge::Observation& observation,
                                           const bridge::ObservedEntity* player);
    void plan(const bridge::Observation& observation, const bridge::ObservedEntity& player);
    [[nodiscard]] bool pathStillHolds(const bridge::Observation& observation,
                                      const bridge::ObservedEntity& player);
    void dropStalledTarget(std::uint64_t tick);
    [[nodiscard]] bool isTarget(const bridge::Observation& observation,
                                const bridge::ObservedEntity& player,
                                const bridge::ObservedEntity& entity, std::size_t group) const;
    [[nodiscard]] std::vector<std::size_t> goalsOf(const bridge::Observation& observation,
                                                   const bridge::ObservedEntity& target) const;
    void readEvents(const bridge::Observation& observation);
    void interact(const bridge::Observation& observation, const bridge::ObservedEntity& target,
                  std::vector<bridge::ActionTransition>& out);

    AgentStrategy strategy_;
    GameplayRandom random_;

    // Input it holds (srs.fr.9.32 to 9.34).
    Move held_;
    bool renewHold_ = false; // a new hold or target: release the action even if it is chosen again
    bool interactDown_ = false;
    std::map<EntityId, std::uint64_t> interactedAt_;

    // Random exploration.
    std::uint64_t holdEnds_ = 0;
    std::uint64_t exploreUntil_ = 0; // objective-seeking found no path (srs.fr.9.16)

    // Objective-seeking.
    std::unique_ptr<detail::PlanningGrid> grid_;
    std::optional<EntityId> target_;
    std::size_t targetGroup_ = 0;   // which rule of srs.fr.9.15 chose it, from 0
    std::vector<std::size_t> path_; // cells from the player's to the target's
    std::size_t pathAt_ = 0;        // the player's place in path_
    std::uint64_t planAgainAt_ = 0; // srs.fr.9.24
    std::size_t shortest_ = 0;      // the least steps to the target so far, and when it was reached
    std::uint64_t progressAt_ = 0;
    std::map<EntityId, std::uint64_t> excludedUntil_;
    std::vector<EntityId> reached_;
    std::vector<std::string> notes_;
};

} // namespace engine::playtest
