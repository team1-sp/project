#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/bridge/exchange_cancellation.hpp"
#include "engine/bridge/playtest_exchange.hpp"

namespace engine::bridge {

struct ExchangeResult {
    Action action;
    std::string error;
    // The exchange failed because the run's ExchangeCancellation ended it, not by itself.
    bool cancelled = false;

    [[nodiscard]] bool succeeded() const noexcept { return error.empty(); }
};

enum class ServiceFailureKind { None, Unavailable, DeadlineExceeded, RemoteStatus };

// Transport-neutral service failure. `status` is the protocol status name for RemoteStatus and
// `message` is safe presentation text supplied by the service/transport.
struct ServiceFailure {
    ServiceFailureKind kind = ServiceFailureKind::None;
    std::string status;
    std::string message;

    [[nodiscard]] bool failed() const noexcept { return kind != ServiceFailureKind::None; }
};

enum class HealthServingStatus { Unknown, Serving, NotServing };

struct HealthCheckResult {
    HealthServingStatus status = HealthServingStatus::Unknown;
    ServiceFailure failure;

    [[nodiscard]] bool isServing() const noexcept {
        return status == HealthServingStatus::Serving && !failure.failed();
    }
};

struct AvailableModel {
    std::string identifier;
    std::string displayName;
};

struct ModelListResult {
    std::vector<AvailableModel> models;
    ServiceFailure failure;

    [[nodiscard]] bool succeeded() const noexcept { return !failure.failed(); }
};

// An opaque citation returned by the AI service. The assistant stores the kind and payload
// verbatim so later stories can add structured citation kinds without changing this seam.
struct AssistantCitation {
    std::string kind;
    std::string payload;
};

// Data sent to the configured model. Categories are stable names such as "question" and
// "semantic-graph"; keeping them as strings makes the consent/storage record forward-compatible.
struct AssistantRequest {
    std::string requestId;
    std::string modelId;
    std::string question;
    std::string semanticGraphStructure;
    std::vector<std::string> dataCategories;
};

struct AssistantChunk {
    std::string text;
    std::vector<AssistantCitation> citations;
    std::vector<std::string> dataCategories;
};

enum class AssistantStreamOutcome { Completed, Cancelled, Failed };

struct AssistantStreamResult {
    AssistantStreamOutcome outcome = AssistantStreamOutcome::Failed;
    std::string error;
    // Why a Failed answer failed; Unavailable and DeadlineExceeded mean the service is offline.
    ServiceFailureKind failure = ServiceFailureKind::None;
};

// One server-streaming Answer RPC. cancel() is safe before, during and after consume(), and may be
// called more than once. A gRPC implementation maps it to ClientContext::TryCancel().
class AssistantResponseStream {
public:
    using ChunkConsumer = std::function<bool(const AssistantChunk&)>;

    virtual ~AssistantResponseStream() = default;

    AssistantResponseStream(const AssistantResponseStream&) = delete;
    AssistantResponseStream& operator=(const AssistantResponseStream&) = delete;
    AssistantResponseStream(AssistantResponseStream&&) = delete;
    AssistantResponseStream& operator=(AssistantResponseStream&&) = delete;

    [[nodiscard]] virtual AssistantStreamResult consume(const ChunkConsumer& consumer) = 0;
    virtual void cancel() noexcept = 0;

protected:
    AssistantResponseStream() = default;
};

// Transport-neutral seam for playtest exchange and assistant answers. Implementations own the
// connection, gRPC details and retry policy.
class AgentBridge {
public:
    virtual ~AgentBridge() = default;

    AgentBridge(const AgentBridge&) = delete;
    AgentBridge& operator=(const AgentBridge&) = delete;
    AgentBridge(AgentBridge&&) = delete;
    AgentBridge& operator=(AgentBridge&&) = delete;

    // Waits for the agent's answer, at most `timeout`. cancellation.cancel() on another thread ends
    // the wait at once.
    [[nodiscard]] virtual ExchangeResult exchange(const Observation& observation,
                                                  std::chrono::milliseconds timeout,
                                                  ExchangeCancellation& cancellation) = 0;

    // Runs grpc.health.v1.Health/Check for this bridge's configured address.
    [[nodiscard]] virtual HealthCheckResult checkHealth(std::chrono::milliseconds timeout) = 0;

    // Lists model identifiers and display names from the configured AgentBridge service.
    [[nodiscard]] virtual ModelListResult listModels(std::chrono::milliseconds timeout) = 0;

    // Starts the configured AgentBridge Answer RPC. The bridge owns transport details; callers see
    // only engine-owned values and a cancellable stream.
    [[nodiscard]] virtual std::unique_ptr<AssistantResponseStream>
    startAssistantResponse(const AssistantRequest& request, std::chrono::milliseconds timeout) = 0;

protected:
    AgentBridge() = default;
};

} // namespace engine::bridge
