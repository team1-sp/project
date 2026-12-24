// The gRPC AgentBridge against a server in this process (US-9.18, US-9.19; srs.fr.9.51, 9.52,
// srs.nfr.4.11). Built only with AEGIS_WITH_GRPC_BRIDGE.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>

#include <gtest/gtest.h>

#include "agent_bridge.grpc.pb.h"
#include "engine/bridge/grpc_agent_bridge.hpp"
#include <grpcpp/grpcpp.h>

namespace {

namespace protocol = ::aegis::bridge::v1;
using namespace std::chrono_literals;

class AgentService final : public protocol::AgentBridge::Service {
public:
    grpc::Status Exchange(grpc::ServerContext* /*context*/, const protocol::Observation* request,
                          protocol::Action* response) override {
        received = *request;
        started.store(true);
        std::this_thread::sleep_for(delay);
        response->set_game_instance_id(request->game_instance_id());
        response->set_sequence(request->sequence());
        for (const bool down : {true, false}) {
            protocol::ActionTransition& transition = *response->add_transitions();
            transition.set_action("Interact");
            transition.set_down(down);
        }
        return answer;
    }

    protocol::Observation received;
    std::atomic<bool> started = false; // an exchange has reached the agent
    std::chrono::milliseconds delay{0};
    grpc::Status answer = grpc::Status::OK;
};

struct GrpcAgentBridgeTest : testing::Test {
    AgentService service;
    std::unique_ptr<grpc::Server> server;
    std::unique_ptr<engine::bridge::AgentBridge> bridge;
    engine::bridge::ExchangeCancellation cancellation;

    void SetUp() override {
        int port = 0;
        grpc::ServerBuilder builder;
        builder.AddListeningPort("127.0.0.1:0", grpc::InsecureServerCredentials(), &port);
        builder.RegisterService(&service);
        server = builder.BuildAndStart();
        ASSERT_NE(server, nullptr);
        bridge = engine::bridge::makeGrpcAgentBridge("127.0.0.1:" + std::to_string(port));
    }
};

} // namespace

TEST_F(GrpcAgentBridgeTest, Exchange_CarriesTheWholeObservationAndTheAnswer) {
    engine::bridge::ObservedEntity door;
    door.id = engine::EntityId{(1ULL << 32U) + 5U};
    door.tag = 1;
    door.positionMeters = engine::Vec2{1.0F, -2.0F};
    door.colliders.push_back({engine::bridge::ObservedColliderKind::Circle,
                              {{0.5F, -2.5F}, {1.5F, -1.5F}},
                              true,
                              true,
                              engine::bridge::ObservedBodyType::Kinematic});
    door.playerInput = engine::bridge::ObservedPlayerInput{true, 5.0F};
    door.collectible = engine::bridge::ObservedCollectible{true, 9};
    door.unlockable = engine::bridge::ObservedUnlockable{true, ~0ULL, 1.5F, true};
    door.objective = engine::bridge::ObservedObjective{false};
    door.inventory = engine::bridge::ObservedInventory{true, {9, ~0ULL}};
    engine::bridge::Observation observation;
    observation.gameInstanceId = 4;
    observation.sequence = 17;
    observation.entities = {door, {}};
    observation.events = {{3,
                           "Collision",
                           {{"flag", true},
                            {"integer", std::int64_t{-2}},
                            {"id", std::uint64_t{7}},
                            {"number", 0.5},
                            {"vector", engine::Vec2{1.0F, 2.0F}},
                            {"text", std::string("End")},
                            {"ids", std::vector<std::uint64_t>{4, 6}}}}};
    observation.inputActions = {"Interact"};
    observation.mapBounds = {{{0.0F, -1.0F}, {4.0F, 3.0F}}, {{8.0F, 0.0F}, {9.0F, 1.0F}}};

    const engine::bridge::ExchangeResult result = bridge->exchange(observation, 2s, cancellation);

    ASSERT_TRUE(result.succeeded()) << result.error;
    EXPECT_EQ(result.action,
              (engine::bridge::Action{4, 17, {{"Interact", true}, {"Interact", false}}}));
    ASSERT_EQ(service.received.entities_size(), 2);
    const protocol::ObservedEntity& seen = service.received.entities(0);
    EXPECT_EQ(seen.id(), (1ULL << 32U) + 5U);
    EXPECT_TRUE(seen.enabled());
    EXPECT_EQ(seen.tag(), 1U);
    EXPECT_EQ(seen.position().y(), -2.0F);
    ASSERT_EQ(seen.colliders_size(), 1);
    EXPECT_EQ(seen.colliders(0).kind(), protocol::COLLIDER_KIND_CIRCLE);
    EXPECT_EQ(seen.colliders(0).min().x(), 0.5F);
    EXPECT_EQ(seen.colliders(0).max().y(), -1.5F);
    EXPECT_TRUE(seen.colliders(0).sensor() && seen.colliders(0).enabled());
    EXPECT_EQ(seen.colliders(0).body_type(), protocol::BODY_TYPE_KINEMATIC);
    EXPECT_EQ(seen.player_input().speed(), 5.0F);
    EXPECT_EQ(seen.collectible().item_id(), 9U);
    EXPECT_EQ(seen.unlockable().required_item_id(), ~0ULL);
    EXPECT_EQ(seen.unlockable().interaction_range(), 1.5F);
    EXPECT_TRUE(seen.unlockable().unlocked());
    EXPECT_TRUE(seen.has_objective());
    EXPECT_FALSE(seen.objective().enabled());
    EXPECT_TRUE(seen.inventory().enabled());
    ASSERT_EQ(seen.inventory().item_ids_size(), 2);
    EXPECT_EQ(seen.inventory().item_ids(0), 9U);
    EXPECT_EQ(seen.inventory().item_ids(1), ~0ULL);
    const protocol::ObservedEntity& plain = service.received.entities(1);
    EXPECT_FALSE(plain.has_position() || plain.has_player_input() || plain.has_collectible() ||
                 plain.has_unlockable() || plain.has_objective() || plain.has_inventory());
    ASSERT_EQ(service.received.events_size(), 1);
    const protocol::ObservedEvent& event = service.received.events(0);
    EXPECT_EQ(event.type(), "Collision");
    ASSERT_EQ(event.fields_size(), 7);
    EXPECT_TRUE(event.fields(0).flag());
    EXPECT_EQ(event.fields(1).integer(), -2);
    EXPECT_EQ(event.fields(2).id(), 7U);
    EXPECT_EQ(event.fields(3).number(), 0.5);
    EXPECT_EQ(event.fields(4).vector().y(), 2.0F);
    EXPECT_EQ(event.fields(5).text(), "End");
    ASSERT_EQ(event.fields(6).ids().ids_size(), 2);
    EXPECT_EQ(event.fields(6).ids().ids(1), 6U);
    ASSERT_EQ(service.received.input_actions_size(), 1);
    ASSERT_EQ(service.received.map_bounds_size(), 2);
    EXPECT_EQ(service.received.map_bounds(0).min().y(), -1.0F);
    EXPECT_EQ(service.received.map_bounds(1).max().x(), 9.0F);
}

TEST_F(GrpcAgentBridgeTest, SlowAgent_FailsAtTheDeadline) {
    service.delay = 300ms;
    const engine::bridge::ExchangeResult result = bridge->exchange({}, 50ms, cancellation);
    EXPECT_FALSE(result.succeeded());
    EXPECT_NE(result.error.find("DEADLINE_EXCEEDED"), std::string::npos) << result.error;
}

TEST_F(GrpcAgentBridgeTest, FailureWithoutAMessage_IsStillAFailure) {
    service.answer = grpc::Status(grpc::StatusCode::INTERNAL, "");
    const engine::bridge::ExchangeResult result = bridge->exchange({}, 2s, cancellation);
    EXPECT_FALSE(result.succeeded());
    EXPECT_NE(result.error.find("INTERNAL"), std::string::npos) << result.error;
}

TEST_F(GrpcAgentBridgeTest, Cancel_EndsAPendingExchangeLongBeforeItsDeadline) {
    service.delay = 500ms;
    std::thread stopper([&] {
        while (!service.started.load()) {
            std::this_thread::sleep_for(1ms);
        }
        cancellation.cancel();
    });
    const auto start = std::chrono::steady_clock::now();
    const engine::bridge::ExchangeResult result = bridge->exchange({}, 60s, cancellation);
    const auto waited = std::chrono::steady_clock::now() - start;
    stopper.join();

    EXPECT_FALSE(result.succeeded());
    EXPECT_TRUE(result.cancelled);
    EXPECT_LT(waited, 500ms);
}

TEST_F(GrpcAgentBridgeTest, ExchangeAfterCancel_DoesNotReachTheAgent) {
    cancellation.cancel();
    const engine::bridge::ExchangeResult result = bridge->exchange({}, 2s, cancellation);
    EXPECT_FALSE(result.succeeded());
    EXPECT_TRUE(result.cancelled);
    EXPECT_FALSE(service.started.load());
}

// Only the Engine's own cancellation is a Stop: an agent that cancels the call has failed.
TEST_F(GrpcAgentBridgeTest, CallCancelledByTheAgent_IsAFailure) {
    service.answer = grpc::Status(grpc::StatusCode::CANCELLED, "agent gave up");
    const engine::bridge::ExchangeResult result = bridge->exchange({}, 2s, cancellation);
    EXPECT_FALSE(result.succeeded());
    EXPECT_FALSE(result.cancelled);
}

// srs.fr.9.52: an agent whose process has ended fails the exchange at once, not at the deadline.
TEST_F(GrpcAgentBridgeTest, AgentGone_FailsAsUnavailable) {
    ASSERT_TRUE(bridge->exchange({}, 2s, cancellation).succeeded());
    server->Shutdown();
    server.reset();
    const engine::bridge::ExchangeResult result = bridge->exchange({}, 60s, cancellation);
    EXPECT_FALSE(result.succeeded());
    EXPECT_FALSE(result.cancelled);
    EXPECT_NE(result.error.find("UNAVAILABLE"), std::string::npos) << result.error;
}
