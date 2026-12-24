#include <chrono>
#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "engine/bridge/agent_bridge.hpp"

namespace {

class EchoBridge final : public engine::bridge::AgentBridge {
public:
    [[nodiscard]] engine::bridge::ExchangeResult
    exchange(const engine::bridge::Observation& observation, std::chrono::milliseconds /*timeout*/,
             engine::bridge::ExchangeCancellation& /*cancellation*/) override {
        return {{observation.gameInstanceId, observation.sequence, {{"Interact", true}}}, {}};
    }

    [[nodiscard]] engine::bridge::HealthCheckResult
    checkHealth(std::chrono::milliseconds /*timeout*/) override {
        return {engine::bridge::HealthServingStatus::Serving, {}};
    }

    [[nodiscard]] engine::bridge::ModelListResult
    listModels(std::chrono::milliseconds /*timeout*/) override {
        return {{{"echo", "Echo"}}, {}};
    }

    [[nodiscard]] std::unique_ptr<engine::bridge::AssistantResponseStream>
    startAssistantResponse(const engine::bridge::AssistantRequest&,
                           std::chrono::milliseconds) override {
        return {};
    }
};

} // namespace

TEST(AgentBridge, Exchange_PreservesRequestAssociation) {
    engine::bridge::Observation observation;
    observation.gameInstanceId = 42;
    observation.sequence = 99;
    EchoBridge bridge;

    engine::bridge::ExchangeCancellation cancellation;
    const engine::bridge::ExchangeResult result =
        bridge.exchange(observation, std::chrono::milliseconds{100}, cancellation);

    ASSERT_TRUE(result.succeeded());
    EXPECT_EQ(result.action.gameInstanceId, observation.gameInstanceId);
    EXPECT_EQ(result.action.sequence, observation.sequence);
    EXPECT_EQ(result.action.transitions,
              (std::vector<engine::bridge::ActionTransition>{{"Interact", true}}));
}

// US-9.19: a Stop must reach a pending call, and one asked just before the call starts too.
TEST(ExchangeCancellationTest, Cancel_CallsThePendingCallOnce) {
    engine::bridge::ExchangeCancellation cancellation;
    int calls = 0;
    const engine::bridge::ExchangeCancellation::Pending pending(cancellation, [&] { ++calls; });
    EXPECT_FALSE(cancellation.isCancelled());

    cancellation.cancel();
    cancellation.cancel();

    EXPECT_TRUE(cancellation.isCancelled());
    EXPECT_EQ(calls, 1);
}

TEST(ExchangeCancellationTest, CallStartedAfterCancel_IsCancelledAtOnce) {
    engine::bridge::ExchangeCancellation cancellation;
    cancellation.cancel();
    int calls = 0;
    const engine::bridge::ExchangeCancellation::Pending pending(cancellation, [&] { ++calls; });
    EXPECT_EQ(calls, 1);
}

TEST(ExchangeCancellationTest, FinishedCall_IsNotCancelled) {
    engine::bridge::ExchangeCancellation cancellation;
    int calls = 0;
    {
        const engine::bridge::ExchangeCancellation::Pending pending(cancellation, [&] { ++calls; });
    }
    cancellation.cancel();
    EXPECT_EQ(calls, 0);
}
