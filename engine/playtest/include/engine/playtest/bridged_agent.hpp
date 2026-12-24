#pragma once

#include <chrono>
#include <cstdint>
#include <vector>

#include "engine/bridge/agent_bridge.hpp"
#include "engine/core/input_map.hpp"
#include "engine/core/input_source.hpp"
#include "engine/core/tick.hpp"
#include "engine/ecs/event_observer.hpp"

namespace engine {
class World;
} // namespace engine

namespace engine::playtest {

// The deadline of one exchange in the AgentBridge contract (srs.nfr.4.11).
inline constexpr std::chrono::milliseconds exchangeDeadline{2'000};

struct BridgedAgentConfig {
    std::uint64_t gameInstanceId = 0;
    InputMap inputMap = InputMap::defaults(); // the run's Input Map (srs.fr.5.22)
    std::chrono::milliseconds timeout = exchangeDeadline;
    std::vector<bridge::ObservedBounds> mapBounds{}; // of the run: findMapBounds()
};

// The Playtest Agent of one run, behind an AgentBridge (srs.fr.9.51): the same for an agent in this
// process and one reached over gRPC. When the game loop asks for a tick's input, before the tick's
// first phase, it sends the state the last tick left and gives the answer to the tick as input, the
// only way the agent can change the run. A run whose input it recorded replays the same.
//
// Make it after World::beginRun() and scene loading, add an AgentObservationSystem to the World,
// and pass inputSource() as ApplicationConfig::inputSource. The World and the bridge must outlive
// it. A failed exchange, an answer to another observation or an action the Input Map lacks throws
// RunError, so the tick does not run and the run ends with the outcome Error. Stop cancels a
// pending exchange, and every later one: a BridgedAgent plays one run (srs.fr.9.52).
class BridgedAgent final : private IEventObserver {
public:
    BridgedAgent(World& world, bridge::AgentBridge& bridge, BridgedAgentConfig config = {});
    ~BridgedAgent() override;
    BridgedAgent(const BridgedAgent&) = delete;
    BridgedAgent& operator=(const BridgedAgent&) = delete;
    BridgedAgent(BridgedAgent&&) = delete;
    BridgedAgent& operator=(BridgedAgent&&) = delete;

    [[nodiscard]] IInputSource& inputSource() { return inputSource_; }

private:
    void decide(Tick tick, std::vector<InputTransition>& transitions);

    void onPublished(const EventInfo& info, const void* payload) override;
    void onDispatched(const EventInfo& /*info*/, Tick /*tick*/) override {}
    void onDropped(const EventInfo& /*info*/, DropReason /*reason*/) override {}

    World& world_;
    bridge::AgentBridge& bridge_;
    BridgedAgentConfig config_;
    bridge::ExchangeCancellation cancellation_;
    AgentInputSource inputSource_;
    std::vector<bridge::ObservedEvent> events_; // published since the last exchange
};

} // namespace engine::playtest
