#include "engine/playtest/bridged_agent.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "engine/core/input_actions.hpp"
#include "engine/core/run_error.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/world.hpp"
#include "engine/playtest/agent_observation.hpp"

namespace engine::playtest {
namespace {

std::vector<std::string> actionNames(const InputMap& map) {
    std::vector<std::string> names;
    for (std::size_t i = 0; i < inputActionCount; ++i) {
        const auto action = static_cast<InputAction>(i);
        if (map.hasAction(action)) {
            names.emplace_back(inputActionName(action));
        }
    }
    return names;
}

std::optional<InputAction> actionNamed(const InputMap& map, std::string_view name) {
    for (std::size_t i = 0; i < inputActionCount; ++i) {
        const auto action = static_cast<InputAction>(i);
        if (map.hasAction(action) && name == inputActionName(action)) {
            return action;
        }
    }
    return std::nullopt;
}

[[noreturn]] void fail(Tick tick, const std::string& problem) {
    throw RunError("Playtest Agent: no input for tick " + std::to_string(tick) + ": " + problem);
}

} // namespace

BridgedAgent::BridgedAgent(World& world, bridge::AgentBridge& bridge, BridgedAgentConfig config)
    : world_(world)
    , bridge_(bridge)
    , config_(std::move(config))
    , inputSource_([this](Tick tick,
                          std::vector<InputTransition>& transitions) { decide(tick, transitions); },
                   [this] { cancellation_.cancel(); }) {
    world_.events().addObserver(*this);
}

BridgedAgent::~BridgedAgent() {
    world_.events().removeObserver(*this);
}

void BridgedAgent::onPublished(const EventInfo& info, const void* payload) {
    events_.push_back(observeEvent(world_.types(), info, payload));
}

void BridgedAgent::decide(Tick tick, std::vector<InputTransition>& transitions) {
    // The game loop asks before the tick's first phase, so the World is still as the last tick's
    // finalization left it (srs.fr.8.28).
    const bridge::Observation observation{config_.gameInstanceId,        tick,
                                          observeEntities(world_),       std::exchange(events_, {}),
                                          actionNames(config_.inputMap), config_.mapBounds};
    const bridge::ExchangeResult result =
        bridge_.exchange(observation, config_.timeout, cancellation_);
    if (result.cancelled) {
        return; // the run was stopped, so the game loop does not run the tick (srs.fr.9.52)
    }
    if (!result.succeeded()) {
        fail(tick, result.error);
    }
    const bridge::Action& answer = result.action;
    if (answer.gameInstanceId != config_.gameInstanceId || answer.sequence != tick) {
        fail(tick, "the answer is for tick " + std::to_string(answer.sequence) + " of game " +
                       std::to_string(answer.gameInstanceId));
    }
    std::vector<InputTransition> input;
    input.reserve(answer.transitions.size());
    for (const bridge::ActionTransition& transition : answer.transitions) {
        const std::optional<InputAction> action = actionNamed(config_.inputMap, transition.action);
        if (!action) {
            fail(tick, "the Input Map has no action \"" + transition.action + "\"");
        }
        input.push_back(InputTransition{*action, transition.down});
    }
    transitions.insert(transitions.end(), input.begin(), input.end());
}

} // namespace engine::playtest
