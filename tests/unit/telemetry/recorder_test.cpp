// The telemetry recorder: samples, events and timing totals (US-8.1; srs.fr.8.1
// to 8.7, 2.79, 2.80).
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/application.hpp"
#include "engine/core/run_error.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/event_bus.hpp"
#include "engine/ecs/system_context.hpp"
#include "telemetry_test_helpers.hpp"

namespace {

using ecs_test::editorId;
using ecs_test::named;
using ecs_test::PingEvent;
using ecs_test::testSystem;
using engine::Entity;
using engine::EntityId;
using engine::EventSeq;
using engine::PositionComponent;
using engine::SystemContext;
using engine::SystemDescription;
using engine::Tick;
using engine::TickPhase;
using engine::Vec2;
using engine::VelocityComponent;
using engine::telemetry::EventStatus;
using engine::telemetry::TelemetryRecording;
using engine::telemetry::TelemetrySettings;
using engine::telemetry::TickSample;
using telemetry_test::RecordedRun;

std::vector<Tick> sampledTicks(const TelemetryRecording& recording) {
    std::vector<Tick> ticks;
    for (const TickSample& sample : recording.samples()) {
        ticks.push_back(sample.tick);
    }
    return ticks;
}

// A system that moves every entity with a Position one metre to the right per tick.
engine::SystemFactory moveRight() {
    return testSystem(
        [](SystemDescription& d) {
            named("MoveRight", TickPhase::GameplayRules)(d);
            d.writes<PositionComponent>();
        },
        [](SystemContext& ctx) {
            ctx.each<PositionComponent>([](PositionComponent& p) { p.xMeters += 1.0f; });
        });
}

// A system that publishes one Ping per tick in `phase`, with the tick as its value.
engine::SystemFactory pingEveryTick(TickPhase phase, EntityId target = engine::noEntity) {
    return testSystem(
        [phase](SystemDescription& d) {
            named("Pinger", phase)(d);
            d.publishes<PingEvent>();
        },
        [target](SystemContext& ctx) {
            ctx.publish(PingEvent{target, static_cast<std::int32_t>(ctx.tick())});
        });
}

} // namespace

// srs.fr.8.1, 8.3, 8.4: with the default settings every tick has the state after it completed and
// both times, but no system times.
TEST(TelemetryRecorder, DefaultSettings_RecordStateAndTimesOfEveryTick) {
    RecordedRun run;
    const Entity mover = run.world.createEntity(editorId(5));
    run.world.add(mover, PositionComponent{1, 2, 0.5f, 1, 1});
    const Entity both = run.world.createEntity(editorId(3));
    run.world.add(both, PositionComponent{});
    run.world.add(both, VelocityComponent{4, -1});
    run.world.systems().add(moveRight());
    run.start();

    run.runTicks(3);

    ASSERT_EQ(sampledTicks(run.recording()), (std::vector<Tick>{0, 1, 2}));
    const TickSample& first = run.recording().samples()[0];
    ASSERT_EQ(first.transforms.size(), 2u);
    EXPECT_EQ(first.transforms[0].entity, editorId(3)); // ascending EntityId
    EXPECT_EQ(first.transforms[1].entity, editorId(5));
    EXPECT_EQ(first.transforms[1].positionMeters, (Vec2{2, 2})); // tick 0 has moved it
    EXPECT_FLOAT_EQ(first.transforms[1].rotationRadians, 0.5f);
    ASSERT_EQ(first.velocities.size(), 1u);
    EXPECT_EQ(first.velocities[0].entity, editorId(3));
    EXPECT_EQ(first.velocities[0].metersPerSecond, (Vec2{4, -1}));
    EXPECT_TRUE(first.tickMilliseconds.has_value());
    EXPECT_TRUE(first.physicsMilliseconds.has_value());
    EXPECT_TRUE(first.systemTimes.empty());
    EXPECT_EQ(run.recording().samples()[2].transforms[1].positionMeters, (Vec2{4, 2}));
}

// srs.fr.8.3, 3.37: a child's position is recorded in world space, and a disabled entity still
// has a Position component.
TEST(TelemetryRecorder, Sample_HoldsWorldTransformsOfChildrenAndDisabledEntities) {
    RecordedRun run;
    const Entity parent = run.world.createEntity(editorId(1));
    run.world.add(parent, PositionComponent{10, 0, 0.25f, 2, 2});
    const Entity child = run.world.createEntity(editorId(2));
    run.world.add(child, PositionComponent{0, 0, 0.5f, 1, 1});
    run.world.setParent(child, parent);
    run.world.setEnabled(child, false);
    run.start();

    run.runTicks(1);

    const TickSample& sample = run.recording().samples()[0];
    ASSERT_EQ(sample.transforms.size(), 2u);
    EXPECT_EQ(sample.transforms[1].positionMeters, (Vec2{10, 0}));
    EXPECT_FLOAT_EQ(sample.transforms[1].rotationRadians, 0.75f);
}

// srs.fr.8.1: only the ticked fields are recorded.
TEST(TelemetryRecorder, UntickedFields_AreLeftOut) {
    RecordedRun run;
    const Entity e = run.world.createEntity(editorId(1));
    run.world.add(e, PositionComponent{});
    run.world.add(e, VelocityComponent{});
    TelemetrySettings settings;
    settings.position = false;
    settings.velocity = false;
    settings.tickTime = false;
    settings.physicsTime = false;
    run.start(settings);

    run.runTicks(1);

    ASSERT_EQ(run.recording().samples().size(), 1u);
    const TickSample& sample = run.recording().samples()[0];
    EXPECT_TRUE(sample.transforms.empty());
    EXPECT_TRUE(sample.velocities.empty());
    EXPECT_EQ(sample.tickMilliseconds, std::nullopt);
    EXPECT_EQ(sample.physicsMilliseconds, std::nullopt);
    EXPECT_TRUE(sample.systemTimes.empty());
    EXPECT_EQ(run.recording().totals().ticks, 1u); // srs.fr.8.7: whatever the sample fields
    EXPECT_GT(run.recording().totals().tickMilliseconds, 0.0);
}

// srs.fr.8.3: the execution time of each system that ran, when ticked.
TEST(TelemetryRecorder, SystemTimes_NameTheSystemsThatRan) {
    RecordedRun run;
    run.world.systems().add(testSystem(named("First", TickPhase::GameplayInput)));
    const engine::SystemId off =
        run.world.systems().add(testSystem(named("Off", TickPhase::GameplayRules)));
    run.world.systems().add(testSystem(named("Second", TickPhase::GameplayRules)));
    run.world.systems().setEnabled(off, false);
    TelemetrySettings settings;
    settings.systemTimes = true;
    run.start(settings);

    run.runTicks(1);

    const TickSample& sample = run.recording().samples()[0];
    ASSERT_EQ(sample.systemTimes.size(), 2u);
    EXPECT_EQ(run.recording().name(sample.systemTimes[0].system), "First");
    EXPECT_EQ(run.recording().name(sample.systemTimes[1].system), "Second");
}

// srs.fr.8.3: the physics step's own time, not that of the phase's other work.
TEST(TelemetryRecorder, PhysicsTime_IsTheTimeOfTheStep) {
    RecordedRun run;
    run.simulation.setPhysicsStep([](const engine::TickContext& context) {
        if (context.tick == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    });
    run.start();

    run.runTicks(2);

    const TickSample& slow = run.recording().samples()[0];
    EXPECT_GE(slow.physicsMilliseconds.value_or(0.0), 5.0);
    EXPECT_GE(slow.tickMilliseconds.value_or(0.0), slow.physicsMilliseconds.value_or(0.0));
    EXPECT_LT(run.recording().samples()[1].physicsMilliseconds.value_or(9.0),
              slow.physicsMilliseconds.value_or(0.0));
}

// srs.fr.8.6: every Nth tick from tick 0, and the last tick of the run.
TEST(TelemetryRecorder, EveryNthTick_AndTheLastTickAreSampled) {
    RecordedRun run;
    const Entity e = run.world.createEntity(editorId(1));
    run.world.add(e, PositionComponent{});
    run.world.systems().add(moveRight());
    TelemetrySettings settings;
    settings.sampleEveryTicks = 3;
    run.start(settings);

    run.runTicks(5);
    EXPECT_EQ(sampledTicks(run.recording()), (std::vector<Tick>{0, 3}));
    run.recorder->finish();

    EXPECT_EQ(sampledTicks(run.recording()), (std::vector<Tick>{0, 3, 4}));
    EXPECT_EQ(run.recording().samples()[2].transforms[0].positionMeters, (Vec2{5, 0}));
    EXPECT_TRUE(run.recording().samples()[2].tickMilliseconds.has_value());
    EXPECT_EQ(run.recording().sampleOf(4), &run.recording().samples()[2]);
    EXPECT_EQ(run.recording().sampleOf(2), nullptr);
}

TEST(TelemetryRecorder, LastTickThatWasSampledAnyway_IsNotSampledTwice) {
    RecordedRun run;
    TelemetrySettings settings;
    settings.sampleEveryTicks = 3;
    run.start(settings);
    run.runTicks(4);

    run.recorder->finish();
    run.recorder->finish();

    EXPECT_EQ(sampledTicks(run.recording()), (std::vector<Tick>{0, 3}));
}

// srs.fr.8.6, 8.26: the last sample is the state when the last tick completed, not what the World
// became afterwards.
TEST(TelemetryRecorder, LastSample_IgnoresChangesAfterTheTick) {
    RecordedRun run;
    const Entity e = run.world.createEntity(editorId(1));
    run.world.add(e, PositionComponent{7, 0});
    TelemetrySettings settings;
    settings.sampleEveryTicks = 10;
    run.start(settings);
    run.runTicks(2);

    run.world.get<PositionComponent>(e).xMeters = 99;
    run.recorder->finish();

    EXPECT_EQ(run.recording().samples().back().tick, 1u);
    EXPECT_EQ(run.recording().samples().back().transforms[0].positionMeters, (Vec2{7, 0}));
}

TEST(TelemetryRecorder, SampleEveryZeroTicks_IsRefused) {
    RecordedRun run;
    TelemetrySettings settings;
    settings.sampleEveryTicks = 0;
    EXPECT_THROW(run.start(settings), engine::RunError);

    run.runTicks(1); // the refused recorder left nothing behind
}

// srs.fr.8.2, 8.5, 8.6, 2.80: every event of every tick, whatever the sample settings.
TEST(TelemetryRecorder, Events_AreRecordedEveryTickWithTheirEnvelopeAndPayload) {
    RecordedRun run;
    run.world.systems().add(pingEveryTick(TickPhase::GameplayRules, editorId(8)));
    TelemetrySettings settings;
    settings.position = false;
    settings.sampleEveryTicks = 100;
    run.start(settings);

    run.runTicks(3);

    const TelemetryRecording& recording = run.recording();
    ASSERT_EQ(recording.events().size(), 3u);
    const engine::telemetry::EventRecord& event = recording.events()[2];
    EXPECT_EQ(event.seq, EventSeq{3});
    EXPECT_EQ(event.tick, 2u);
    EXPECT_EQ(event.phase, TickPhase::GameplayRules);
    EXPECT_EQ(recording.eventType(event).name, "Ping");
    EXPECT_EQ(recording.name(event.publisher), "Pinger");
    EXPECT_EQ(recording.entities(event), (std::vector<EntityId>{editorId(8)}));
    const std::vector<engine::telemetry::RecordedField> payload = recording.payload(event);
    ASSERT_EQ(payload.size(), 2u);
    EXPECT_EQ(payload[1].name, "value");
    EXPECT_EQ(std::get<std::int32_t>(payload[1].value), 2);
}

TEST(TelemetryRecorder, EmptyEntityReference_IsNotAnEntityOfTheEvent) {
    RecordedRun run;
    run.world.systems().add(pingEveryTick(TickPhase::GameplayRules));
    run.start();

    run.runTicks(1);

    EXPECT_TRUE(run.recording().entities(run.recording().events()[0]).empty());
}

// srs.fr.2.80, 2.82: the final status and the tick of dispatch, also with no subscriber.
TEST(TelemetryRecorder, Event_GetsItsDispatchTick) {
    RecordedRun run;
    run.world.systems().add(pingEveryTick(TickPhase::GameplayRules));
    run.start();

    run.runTicks(1);

    const engine::telemetry::EventRecord& event = run.recording().events()[0];
    EXPECT_EQ(event.status(), EventStatus::Dispatched);
    EXPECT_EQ(event.dispatchedTick, std::optional<Tick>{0});
}

// srs.fr.2.114: an event whose subscribers are all disabled is dispatched too.
TEST(TelemetryRecorder, EventWithOnlyDisabledSubscribers_IsDispatched) {
    class Listener final : public engine::ISystem {
    public:
        void describe(SystemDescription& d) const override {
            d.name("Listener").purpose("Never runs.").phase(TickPhase::GameplayRules);
            d.subscribes<PingEvent>();
        }
        void setup(SystemContext& ctx) override { ctx.subscribe(&Listener::onPing); }
        void update(SystemContext& /*ctx*/) override {}
        void onPing(const engine::EventInfo& /*info*/, const PingEvent& /*ping*/,
                    engine::EventContext& /*ctx*/) {
            ADD_FAILURE() << "a disabled system received an event";
        }
    };
    RecordedRun run;
    run.world.systems().add(pingEveryTick(TickPhase::GameplayRules));
    run.world.systems().setEnabled(run.world.systems().add<Listener>(), false);
    run.start();

    run.runTicks(1);

    EXPECT_EQ(run.recording().events()[0].status(), EventStatus::Dispatched);
}

// srs.fr.2.77: an event a handler publishes in the last phase waits for the next tick; until then
// its status is not final.
TEST(TelemetryRecorder, EventOfTheLastDispatch_IsPendingUntilTheNextTick) {
    class Echo final : public engine::ISystem {
    public:
        void describe(SystemDescription& d) const override {
            d.name("Echo").purpose("Answers the first Ping.").phase(TickPhase::TelemetryRecording);
            d.publishes<PingEvent>().subscribes<PingEvent>();
        }
        void setup(SystemContext& ctx) override { ctx.subscribe(&Echo::onPing); }
        void update(SystemContext& ctx) override {
            if (ctx.tick() == 0) {
                ctx.publish(PingEvent{engine::noEntity, 1});
            }
        }
        void onPing(const engine::EventInfo& /*info*/, const PingEvent& ping,
                    engine::EventContext& ctx) {
            if (ping.value == 1) {
                ctx.publish(PingEvent{engine::noEntity, 2});
            }
        }
    };
    RecordedRun run;
    run.world.systems().add<Echo>();
    run.start();

    run.runTicks(1);
    ASSERT_EQ(run.recording().events().size(), 2u);
    EXPECT_EQ(run.recording().events()[1].tick, 0u);
    EXPECT_EQ(run.recording().events()[1].status(), EventStatus::Pending);

    run.runTicks(1);
    EXPECT_EQ(run.recording().events()[1].tick, 0u);
    EXPECT_EQ(run.recording().events()[1].dispatchedTick, std::optional<Tick>{1});
}

// srs.fr.2.79, 2.80: an event over the limit is recorded at publication and ends as dropped.
TEST(TelemetryRecorder, EventOverTheLimit_IsDropped) {
    constexpr std::size_t limit = engine::EventBus::maxDispatchedPerTick;
    RecordedRun run;
    ecs_test::RecordingLogSink log;
    run.world.setLogSink(&log);
    run.world.systems().add(ecs_test::testSystem(
        [](SystemDescription& d) {
            d.name("Flood")
                .purpose("Publishes one event too many.")
                .phase(TickPhase::GameplayRules);
            d.publishes<PingEvent>();
        },
        [](SystemContext& ctx) {
            for (std::size_t i = 0; i <= limit; ++i) {
                ctx.publish(PingEvent{engine::noEntity, 0});
            }
        }));
    run.start();

    run.runTicks(1);

    const std::span<const engine::telemetry::EventRecord> events = run.recording().events();
    ASSERT_EQ(events.size(), limit + 1);
    EXPECT_EQ(events[limit - 1].status(), EventStatus::Dispatched);
    EXPECT_EQ(events[limit - 1].dropReason, std::nullopt);
    EXPECT_EQ(events[limit].status(), EventStatus::Dropped);
    EXPECT_EQ(events[limit].dropReason, std::optional{engine::DropReason::Limit});
    EXPECT_EQ(events[limit].dispatchedTick, std::nullopt);
}

// srs.fr.8.7: both totals cover every tick, and the telemetry phase is part of the tick.
TEST(TelemetryRecorder, Totals_CoverEveryTickWhateverN) {
    RecordedRun run;
    TelemetrySettings settings;
    settings.sampleEveryTicks = 4;
    run.start(settings);
    EXPECT_EQ(run.recording().totals().telemetryShare(), std::nullopt);

    run.runTicks(10);

    const engine::telemetry::TelemetryTotals& totals = run.recording().totals();
    EXPECT_EQ(totals.ticks, 10u);
    EXPECT_GT(totals.telemetryMilliseconds, 0.0);
    EXPECT_GE(totals.tickMilliseconds, totals.telemetryMilliseconds);
    ASSERT_TRUE(totals.telemetryShare().has_value());
    EXPECT_LE(*totals.telemetryShare(), 1.0);
}

TEST(TelemetryRecorder, AfterFinish_NothingMoreIsRecorded) {
    RecordedRun run;
    run.world.systems().add(pingEveryTick(TickPhase::GameplayRules));
    run.start();
    run.runTicks(1);
    run.recorder->finish();

    run.runTicks(2);

    EXPECT_EQ(run.recording().samples().size(), 1u);
    EXPECT_EQ(run.recording().events().size(), 1u);
    EXPECT_EQ(run.recording().totals().ticks, 1u);
}

// R-6: a run computes the same with and without a recorder.
TEST(TelemetryRecorder, Recording_DoesNotChangeTheSimulation) {
    const auto finalPosition = [](bool recorded) {
        RecordedRun run;
        const Entity e = run.world.createEntity(editorId(1));
        run.world.add(e, PositionComponent{});
        run.world.systems().add(testSystem(
            [](SystemDescription& d) {
                named("Wander", TickPhase::GameplayRules)(d);
                d.writes<PositionComponent>().usesRandom();
            },
            [](SystemContext& ctx) {
                const auto step = ctx.random().nextFloat();
                ctx.each<PositionComponent>([step](PositionComponent& p) { p.xMeters += step; });
            }));
        if (recorded) {
            run.start();
        }
        run.runTicks(50);
        return run.world.get<PositionComponent>(e).xMeters;
    };
    EXPECT_EQ(finalPosition(true), finalPosition(false));
}

// srs.fr.1.11, 8.6: a run that fails keeps the ticks that completed; the failed tick has no
// sample and is in no total.
TEST(TelemetryRecorder, RunError_KeepsTheCompletedTicks) {
    RecordedRun run;
    run.world.systems().add(pingEveryTick(TickPhase::GameplayInput));
    run.world.systems().add(
        testSystem(named("Failing", TickPhase::GameplayRules), [](SystemContext& ctx) {
            if (ctx.tick() == 2) {
                throw engine::RunError("stop here");
            }
        }));
    TelemetrySettings settings;
    settings.sampleEveryTicks = 5;
    run.start(settings);
    ecs_test::RecordingLogSink log;
    engine::ApplicationConfig config;
    config.headless = true;
    config.maxTicks = 10;
    config.logSink = &log;
    engine::Application app(run.simulation);
    ASSERT_TRUE(app.init(config));

    EXPECT_NE(app.run(), 0);
    run.recorder->finish();

    EXPECT_EQ(sampledTicks(run.recording()), (std::vector<Tick>{0, 1}));
    EXPECT_EQ(run.recording().totals().ticks, 2u);
    EXPECT_EQ(run.recording().events().size(), 3u); // the failed tick's event was published
}
