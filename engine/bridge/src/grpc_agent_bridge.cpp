#include "engine/bridge/grpc_agent_bridge.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "agent_bridge.grpc.pb.h"
#include "grpc/health/v1/health.grpc.pb.h"
#include <grpcpp/grpcpp.h>

namespace engine::bridge {
namespace {

namespace protocol = ::aegis::bridge::v1;

[[nodiscard]] std::chrono::system_clock::time_point
deadlineAfter(std::chrono::milliseconds timeout) {
    return std::chrono::system_clock::now() + timeout;
}

[[nodiscard]] const char* statusName(grpc::StatusCode code) {
    switch (code) {
    case grpc::StatusCode::CANCELLED:
        return "CANCELLED";
    case grpc::StatusCode::UNKNOWN:
        return "UNKNOWN";
    case grpc::StatusCode::INVALID_ARGUMENT:
        return "INVALID_ARGUMENT";
    case grpc::StatusCode::DEADLINE_EXCEEDED:
        return "DEADLINE_EXCEEDED";
    case grpc::StatusCode::NOT_FOUND:
        return "NOT_FOUND";
    case grpc::StatusCode::ALREADY_EXISTS:
        return "ALREADY_EXISTS";
    case grpc::StatusCode::PERMISSION_DENIED:
        return "PERMISSION_DENIED";
    case grpc::StatusCode::RESOURCE_EXHAUSTED:
        return "RESOURCE_EXHAUSTED";
    case grpc::StatusCode::FAILED_PRECONDITION:
        return "FAILED_PRECONDITION";
    case grpc::StatusCode::ABORTED:
        return "ABORTED";
    case grpc::StatusCode::OUT_OF_RANGE:
        return "OUT_OF_RANGE";
    case grpc::StatusCode::UNIMPLEMENTED:
        return "UNIMPLEMENTED";
    case grpc::StatusCode::INTERNAL:
        return "INTERNAL";
    case grpc::StatusCode::UNAVAILABLE:
        return "UNAVAILABLE";
    case grpc::StatusCode::DATA_LOSS:
        return "DATA_LOSS";
    case grpc::StatusCode::UNAUTHENTICATED:
        return "UNAUTHENTICATED";
    case grpc::StatusCode::OK:
        return "OK";
    case grpc::StatusCode::DO_NOT_USE:
        return "UNKNOWN";
    }
    return "UNKNOWN";
}

[[nodiscard]] ServiceFailure mapFailure(const grpc::Status& status) {
    if (status.ok()) {
        return {};
    }
    if (status.error_code() == grpc::StatusCode::UNAVAILABLE) {
        return {ServiceFailureKind::Unavailable, {}, status.error_message()};
    }
    if (status.error_code() == grpc::StatusCode::DEADLINE_EXCEEDED) {
        return {ServiceFailureKind::DeadlineExceeded, {}, status.error_message()};
    }
    return {ServiceFailureKind::RemoteStatus, statusName(status.error_code()),
            status.error_message()};
}

void write(protocol::Vector& message, Vec2 value) {
    message.set_x(value.x);
    message.set_y(value.y);
}

[[nodiscard]] protocol::ColliderKind toProtocol(ObservedColliderKind kind) {
    switch (kind) {
    case ObservedColliderKind::Box:
        return protocol::COLLIDER_KIND_BOX;
    case ObservedColliderKind::Circle:
        return protocol::COLLIDER_KIND_CIRCLE;
    case ObservedColliderKind::Polygon:
        return protocol::COLLIDER_KIND_POLYGON;
    }
    return protocol::COLLIDER_KIND_UNSPECIFIED;
}

[[nodiscard]] protocol::BodyType toProtocol(ObservedBodyType type) {
    switch (type) {
    case ObservedBodyType::Static:
        return protocol::BODY_TYPE_STATIC;
    case ObservedBodyType::Kinematic:
        return protocol::BODY_TYPE_KINEMATIC;
    case ObservedBodyType::Dynamic:
        return protocol::BODY_TYPE_DYNAMIC;
    }
    return protocol::BODY_TYPE_UNSPECIFIED;
}

void write(protocol::ObservedEntity& message, const ObservedEntity& entity) {
    message.set_id(static_cast<std::uint64_t>(entity.id));
    message.set_enabled(entity.enabled);
    message.set_tag(entity.tag);
    if (entity.positionMeters) {
        write(*message.mutable_position(), *entity.positionMeters);
    }
    for (const ObservedCollider& collider : entity.colliders) {
        protocol::ObservedCollider& out = *message.add_colliders();
        out.set_kind(toProtocol(collider.kind));
        write(*out.mutable_min(), collider.bounds.min);
        write(*out.mutable_max(), collider.bounds.max);
        out.set_sensor(collider.sensor);
        out.set_enabled(collider.enabled);
        out.set_body_type(toProtocol(collider.bodyType));
    }
    if (entity.playerInput) {
        message.mutable_player_input()->set_enabled(entity.playerInput->enabled);
        message.mutable_player_input()->set_speed(entity.playerInput->speedMetersPerSecond);
    }
    if (entity.inventory) {
        message.mutable_inventory()->set_enabled(entity.inventory->enabled);
        for (const std::uint64_t item : entity.inventory->itemIds) {
            message.mutable_inventory()->add_item_ids(item);
        }
    }
    if (entity.collectible) {
        message.mutable_collectible()->set_enabled(entity.collectible->enabled);
        message.mutable_collectible()->set_item_id(entity.collectible->itemId);
    }
    if (entity.unlockable) {
        protocol::ObservedUnlockable& out = *message.mutable_unlockable();
        out.set_enabled(entity.unlockable->enabled);
        out.set_required_item_id(entity.unlockable->requiredItemId);
        out.set_interaction_range(entity.unlockable->interactionRangeMeters);
        out.set_unlocked(entity.unlockable->unlocked);
    }
    if (entity.objective) {
        message.mutable_objective()->set_enabled(entity.objective->enabled);
    }
}

void write(protocol::ObservedEvent& message, const ObservedEvent& event) {
    message.set_sequence(event.sequence);
    message.set_type(event.type);
    for (const ObservedField& field : event.fields) {
        protocol::ObservedField& out = *message.add_fields();
        out.set_name(field.name);
        std::visit(
            [&out](const auto& value) {
                using V = std::remove_cvref_t<decltype(value)>;
                if constexpr (std::is_same_v<V, bool>) {
                    out.set_flag(value);
                } else if constexpr (std::is_same_v<V, std::int64_t>) {
                    out.set_integer(value);
                } else if constexpr (std::is_same_v<V, std::uint64_t>) {
                    out.set_id(value);
                } else if constexpr (std::is_same_v<V, double>) {
                    out.set_number(value);
                } else if constexpr (std::is_same_v<V, Vec2>) {
                    write(*out.mutable_vector(), value);
                } else if constexpr (std::is_same_v<V, std::vector<std::uint64_t>>) {
                    protocol::IdList& ids = *out.mutable_ids(); // set even when it is empty
                    for (const std::uint64_t id : value) {
                        ids.add_ids(id);
                    }
                } else {
                    out.set_text(value);
                }
            },
            field.value);
    }
}

class GrpcAssistantResponseStream final : public AssistantResponseStream {
public:
    GrpcAssistantResponseStream(std::shared_ptr<protocol::AgentBridge::Stub> stub,
                                const AssistantRequest& request, std::chrono::milliseconds timeout)
        : stub_(std::move(stub)) {
        request_.set_request_id(request.requestId);
        request_.set_model_id(request.modelId);
        request_.set_question(request.question);
        request_.set_semantic_graph_structure(request.semanticGraphStructure);
        for (const std::string& category : request.dataCategories) {
            request_.add_data_categories(category);
        }
        context_.set_deadline(deadlineAfter(timeout));
    }

    [[nodiscard]] AssistantStreamResult consume(const ChunkConsumer& consumer) override {
        if (cancelled_.load()) {
            return {AssistantStreamOutcome::Cancelled, {}};
        }

        std::unique_ptr<grpc::ClientReader<protocol::AssistantChunk>> reader =
            stub_->Answer(&context_, request_);
        protocol::AssistantChunk protocolChunk;
        while (reader->Read(&protocolChunk)) {
            AssistantChunk chunk;
            chunk.text = protocolChunk.text();
            for (const protocol::Citation& citation : protocolChunk.citations()) {
                chunk.citations.push_back({citation.kind(), citation.payload()});
            }
            for (const std::string& category : protocolChunk.data_categories()) {
                chunk.dataCategories.push_back(category);
            }
            if (!consumer(chunk)) {
                cancel();
                break;
            }
        }

        const grpc::Status status = reader->Finish();
        if (cancelled_.load() || status.error_code() == grpc::StatusCode::CANCELLED) {
            return {AssistantStreamOutcome::Cancelled, {}};
        }
        if (!status.ok()) {
            return {AssistantStreamOutcome::Failed, status.error_message(),
                    mapFailure(status).kind};
        }
        return {AssistantStreamOutcome::Completed, {}};
    }

    void cancel() noexcept override {
        if (!cancelled_.exchange(true)) {
            context_.TryCancel();
        }
    }

private:
    std::shared_ptr<protocol::AgentBridge::Stub> stub_;
    protocol::AssistantRequest request_;
    grpc::ClientContext context_;
    std::atomic_bool cancelled_ = false;
};

class GrpcAgentBridge final : public AgentBridge {
public:
    explicit GrpcAgentBridge(std::string serviceAddress)
        : channel_(
              grpc::CreateChannel(std::move(serviceAddress), grpc::InsecureChannelCredentials()))
        , stub_(protocol::AgentBridge::NewStub(channel_))
        , healthStub_(::grpc::health::v1::Health::NewStub(channel_)) {}

    [[nodiscard]] HealthCheckResult checkHealth(std::chrono::milliseconds timeout) override {
        ::grpc::health::v1::HealthCheckRequest request;
        request.set_service("aegis.bridge.v1.AgentBridge");
        ::grpc::health::v1::HealthCheckResponse response;
        grpc::ClientContext context;
        context.set_deadline(deadlineAfter(timeout));
        const grpc::Status status = healthStub_->Check(&context, request, &response);
        if (!status.ok()) {
            return {HealthServingStatus::Unknown, mapFailure(status)};
        }
        if (response.status() == ::grpc::health::v1::HealthCheckResponse::SERVING) {
            return {HealthServingStatus::Serving, {}};
        }
        return {HealthServingStatus::NotServing, {}};
    }

    [[nodiscard]] ModelListResult listModels(std::chrono::milliseconds timeout) override {
        protocol::ListModelsRequest request;
        protocol::ListModelsResponse response;
        grpc::ClientContext context;
        context.set_deadline(deadlineAfter(timeout));
        const grpc::Status status = stub_->ListModels(&context, request, &response);
        if (!status.ok()) {
            return {{}, mapFailure(status)};
        }
        ModelListResult result;
        result.models.reserve(static_cast<std::size_t>(response.models_size()));
        for (const protocol::Model& model : response.models()) {
            result.models.push_back({model.identifier(), model.display_name()});
        }
        return result;
    }

    [[nodiscard]] ExchangeResult exchange(const Observation& observation,
                                          std::chrono::milliseconds timeout,
                                          ExchangeCancellation& cancellation) override {
        protocol::Observation request;
        request.set_game_instance_id(observation.gameInstanceId);
        request.set_sequence(observation.sequence);
        for (const ObservedEntity& entity : observation.entities) {
            write(*request.add_entities(), entity);
        }
        for (const ObservedEvent& event : observation.events) {
            write(*request.add_events(), event);
        }
        for (const std::string& action : observation.inputActions) {
            request.add_input_actions(action);
        }
        for (const ObservedBounds& bounds : observation.mapBounds) {
            protocol::Bounds& out = *request.add_map_bounds();
            write(*out.mutable_min(), bounds.min);
            write(*out.mutable_max(), bounds.max);
        }

        protocol::Action response;
        grpc::ClientContext context;
        context.set_deadline(deadlineAfter(timeout));
        // TryCancel() before the call starts makes it fail as soon as it does.
        const ExchangeCancellation::Pending pending(cancellation,
                                                    [&context] { context.TryCancel(); });
        const grpc::Status status = stub_->Exchange(&context, request, &response);
        if (!status.ok()) {
            // Never empty: an empty error would read as a success.
            return {{},
                    std::string(statusName(status.error_code())) + ": " + status.error_message(),
                    status.error_code() == grpc::StatusCode::CANCELLED &&
                        cancellation.isCancelled()};
        }
        Action action{response.game_instance_id(), response.sequence(), {}};
        for (const protocol::ActionTransition& transition : response.transitions()) {
            action.transitions.push_back({transition.action(), transition.down()});
        }
        return {std::move(action), {}};
    }

    [[nodiscard]] std::unique_ptr<AssistantResponseStream>
    startAssistantResponse(const AssistantRequest& request,
                           std::chrono::milliseconds timeout) override {
        return std::make_unique<GrpcAssistantResponseStream>(stub_, request, timeout);
    }

private:
    std::shared_ptr<grpc::Channel> channel_;
    std::shared_ptr<protocol::AgentBridge::Stub> stub_;
    std::unique_ptr<::grpc::health::v1::Health::Stub> healthStub_;
};

} // namespace

std::unique_ptr<AgentBridge> makeGrpcAgentBridge(std::string serviceAddress) {
    return std::make_unique<GrpcAgentBridge>(std::move(serviceAddress));
}

} // namespace engine::bridge
