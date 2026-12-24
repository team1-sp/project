#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "engine/bridge/agent_bridge.hpp"

namespace engine::bridge {

// The AgentBridge of an agent that runs in the Engine process (srs.fr.9.51): a function answers
// each observation. It has no AI service, so the assistant's calls report one as unavailable.
class InProcessAgentBridge final : public AgentBridge {
public:
    // Must depend on the observation and the agent's own state only, never on real time (R-6). It
    // cannot be interrupted: neither the timeout nor a cancellation ends it.
    using Decide = std::function<std::vector<ActionTransition>(const Observation&)>;

    explicit InProcessAgentBridge(Decide decide)
        : decide_(std::move(decide)) {}

    [[nodiscard]] ExchangeResult exchange(const Observation& observation,
                                          std::chrono::milliseconds /*timeout*/,
                                          ExchangeCancellation& /*cancellation*/) override {
        return {{observation.gameInstanceId, observation.sequence, decide_(observation)}, {}};
    }
    [[nodiscard]] HealthCheckResult checkHealth(std::chrono::milliseconds /*timeout*/) override {
        return {HealthServingStatus::Unknown, noService()};
    }
    [[nodiscard]] ModelListResult listModels(std::chrono::milliseconds /*timeout*/) override {
        return {{}, noService()};
    }
    [[nodiscard]] std::unique_ptr<AssistantResponseStream>
    startAssistantResponse(const AssistantRequest& /*request*/,
                           std::chrono::milliseconds /*timeout*/) override {
        return std::make_unique<NoAnswer>();
    }

private:
    class NoAnswer final : public AssistantResponseStream {
    public:
        [[nodiscard]] AssistantStreamResult consume(const ChunkConsumer& /*consumer*/) override {
            return {AssistantStreamOutcome::Failed, noService().message,
                    ServiceFailureKind::Unavailable};
        }
        void cancel() noexcept override {}
    };

    [[nodiscard]] static ServiceFailure noService() {
        return {ServiceFailureKind::Unavailable, {}, "An in-process agent has no AI service."};
    }

    Decide decide_;
};

} // namespace engine::bridge
