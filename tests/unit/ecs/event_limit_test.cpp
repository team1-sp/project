// The event limit (US-2.15; srs.fr.2.79, design/ecs-event-bus-design.md §6).
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "ecs_test_helpers.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/core/logging.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/event_bus.hpp"
#include "engine/ecs/event_observer.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"

namespace {

using ecs_test::PingEvent;
using ecs_test::PongEvent;
using ecs_test::RecordingLogSink;
using ecs_test::runTick;
using engine::DropReason;
using engine::EventInfo;
using engine::SystemContext;
using engine::SystemDescription;
using engine::Tick;
using engine::TickPhase;
using engine::World;

constexpr std::size_t limit = engine::EventBus::maxDispatchedPerTick;

// Publishes `pings` Ping and then `pongs` Pong events in each tick up to `lastTick`.
class Flood final : public engine::ISystem {
public:
    Flood(std::string name, TickPhase phase, std::size_t pings, std::size_t pongs, Tick lastTick)
        : name_(std::move(name))
        , phase_(phase)
        , pings_(pings)
        , pongs_(pongs)
        , lastTick_(lastTick) {}

    void describe(SystemDescription& d) const override {
        d.name(name_).purpose("Publishes many events.").phase(phase_);
        d.publishes<PingEvent, PongEvent>();
    }
    void update(SystemContext& ctx) override {
        if (ctx.tick() > lastTick_) {
            return;
        }
        for (std::size_t i = 0; i < pings_; ++i) {
            ctx.publish(PingEvent{engine::noEntity, static_cast<std::int32_t>(i)});
        }
        for (std::size_t i = 0; i < pongs_; ++i) {
            ctx.publish(PongEvent{static_cast<std::int32_t>(i)});
        }
    }

private:
    std::string name_;
    TickPhase phase_;
    std::size_t pings_;
    std::size_t pongs_;
    Tick lastTick_;
};

void addFlood(World& world, const std::string& name, TickPhase phase, std::size_t pings,
              std::size_t pongs, Tick lastTick = 0) {
    world.systems().add(
        [=] { return std::make_unique<Flood>(name, phase, pings, pongs, lastTick); });
}

// Counts what it receives, and answers a Ping with `answerValue` once with a Pong when `answers`.
struct Counts {
    std::vector<std::int32_t> pings;
    std::vector<std::int32_t> pongs;
};

class Counter final : public engine::ISystem {
public:
    Counter(Counts& counts, bool answers)
        : counts_(counts)
        , answers_(answers) {}

    void describe(SystemDescription& d) const override {
        d.name("Counter").purpose("Counts events.").phase(TickPhase::GameplayRules);
        d.subscribes<PingEvent, PongEvent>().publishes<PongEvent>();
    }
    void setup(SystemContext& ctx) override {
        ctx.subscribe(&Counter::onPing);
        ctx.subscribe(&Counter::onPong);
    }
    void update(SystemContext& /*ctx*/) override {}

    void onPing(const EventInfo& /*info*/, const PingEvent& ping, engine::EventContext& ctx) {
        counts_.pings.push_back(ping.value);
        if (answers_) {
            answers_ = false;
            ctx.publish(PongEvent{-1});
        }
    }
    void onPong(const EventInfo& /*info*/, const PongEvent& pong, engine::EventContext& /*ctx*/) {
        counts_.pongs.push_back(pong.value);
    }

private:
    Counts& counts_;
    bool answers_;
};

void addCounter(World& world, Counts& counts, bool answers = false) {
    world.systems().add([&counts, answers] { return std::make_unique<Counter>(counts, answers); });
}

class StatusObserver final : public engine::IEventObserver {
public:
    void onPublished(const EventInfo& /*info*/, const void* /*payload*/) override { ++published; }
    void onDispatched(const EventInfo& info, Tick /*tick*/) override {
        dispatched.push_back(static_cast<std::uint64_t>(info.seq));
    }
    void onDropped(const EventInfo& info, DropReason reason) override {
        EXPECT_EQ(reason, DropReason::Limit);
        dropped.push_back(static_cast<std::uint64_t>(info.seq));
    }

    std::size_t published = 0;
    std::vector<std::uint64_t> dispatched;
    std::vector<std::uint64_t> dropped;
};

} // namespace

// The 10 000th event of a tick is delivered and the 10 001st is dropped, also when it is published
// in a later phase, after the limit was reached. Publishing itself is not limited.
TEST(EventLimit, EventsOverTheLimit_AreDroppedForTheRestOfTheTick) {
    World world{ecs_test::types()};
    RecordingLogSink log;
    world.setLogSink(&log);
    StatusObserver observer;
    world.events().addObserver(observer);
    Counts counts;
    addFlood(world, "First", TickPhase::InputApplication, limit + 1, 0);
    addFlood(world, "Later", TickPhase::GameplayRules, 0, 1);
    addCounter(world, counts);
    world.beginRun();

    runTick(world, 0);

    ASSERT_EQ(counts.pings.size(), limit);
    EXPECT_EQ(counts.pings.back(), static_cast<std::int32_t>(limit) - 1);
    EXPECT_TRUE(counts.pongs.empty());
    EXPECT_EQ(observer.published, limit + 2);
    EXPECT_EQ(observer.dispatched.size(), limit);
    EXPECT_EQ(observer.dropped, (std::vector<std::uint64_t>{limit + 1, limit + 2}));
    EXPECT_EQ(world.events().queuedCount(), 0u);
}

// A dropped event is not carried to the next tick, which starts with the whole limit again.
TEST(EventLimit, NextTick_StartsWithTheWholeLimitAndWithoutTheDroppedEvents) {
    World world{ecs_test::types()};
    RecordingLogSink log;
    world.setLogSink(&log);
    Counts counts;
    addFlood(world, "Flood", TickPhase::GameplayInput, limit + 5, 0, 1);
    addCounter(world, counts);
    world.beginRun();

    runTick(world, 0);
    counts.pings.clear();
    runTick(world, 1);

    ASSERT_EQ(counts.pings.size(), limit);
    EXPECT_EQ(counts.pings.front(), 0);
}

// An event deferred from the last dispatch of a tick counts first towards the next tick's limit.
TEST(EventLimit, DeferredEvent_CountsFirstInTheNextTick) {
    World world{ecs_test::types()};
    RecordingLogSink log;
    world.setLogSink(&log);
    StatusObserver observer;
    Counts counts;
    addFlood(world, "LastPhase", TickPhase::TelemetryRecording, 1, 0, 0);
    addCounter(world, counts, true);
    world.beginRun();
    runTick(world, 0);
    ASSERT_EQ(world.events().queuedCount(), 1u); // the Pong published by the Ping's handler
    counts.pings.clear();
    addFlood(world, "FirstPhase", TickPhase::InputApplication, limit, 0, 1);
    world.events().addObserver(observer);

    runTick(world, 1);

    EXPECT_EQ(counts.pongs, (std::vector<std::int32_t>{-1}));
    EXPECT_EQ(counts.pings.size(), limit - 1);
    EXPECT_EQ(observer.dropped.size(), 1u);
}

// One error per tick, naming the event type with the most dropped events.
TEST(EventLimit, DroppedEvents_LogOneErrorPerTick) {
    World world{ecs_test::types()};
    RecordingLogSink log;
    world.setLogSink(&log);
    addFlood(world, "First", TickPhase::InputApplication, limit + 1, 0, 1);
    addFlood(world, "Later", TickPhase::GameplayRules, 1, 3, 1);
    world.beginRun();

    runTick(world, 0);
    runTick(world, 1);
    runTick(world, 2);

    ASSERT_EQ(log.entries.size(), 2u);
    for (std::size_t i = 0; i < log.entries.size(); ++i) {
        EXPECT_EQ(log.entries[i].severity, engine::LogSeverity::Error);
        EXPECT_EQ(log.entries[i].tick, std::optional<Tick>{i});
        EXPECT_EQ(log.entries[i].message,
                  "Event limit reached: 10000 events were dispatched in one tick and 5 more were "
                  "dropped, most of them Pong (3)");
    }
}

TEST(EventLimit, ExactlyTheLimit_DropsAndLogsNothing) {
    World world{ecs_test::types()};
    RecordingLogSink log;
    world.setLogSink(&log);
    Counts counts;
    addFlood(world, "Flood", TickPhase::GameplayInput, limit, 0);
    addCounter(world, counts);
    world.beginRun();

    runTick(world, 0);

    EXPECT_EQ(counts.pings.size(), limit);
    EXPECT_TRUE(log.entries.empty());
}

// The count belongs to a run: a new run that starts with the same tick has the whole limit.
TEST(EventLimit, NewRun_StartsWithTheWholeLimit) {
    World world{ecs_test::types()};
    Counts counts;
    addFlood(world, "Flood", TickPhase::GameplayInput, limit, 0);
    addCounter(world, counts);
    world.beginRun();
    runTick(world, 0);
    counts.pings.clear();
    world.beginRun();

    runTick(world, 0);

    EXPECT_EQ(counts.pings.size(), limit);
}
