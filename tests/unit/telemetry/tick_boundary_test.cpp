// What "the state at a tick" means in a recording (US-8.8; srs.fr.8.26, 8.27).
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/run_error.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/system_context.hpp"
#include "telemetry_test_helpers.hpp"

namespace {

using ecs_test::editorId;
using ecs_test::HealthComponent;
using ecs_test::named;
using ecs_test::PingEvent;
using ecs_test::testSystem;
using engine::Entity;
using engine::EventInfo;
using engine::PositionComponent;
using engine::SystemContext;
using engine::SystemDescription;
using engine::Tick;
using engine::TickPhase;
using engine::Vec2;
using engine::telemetry::EventRecord;
using engine::telemetry::FieldWriteRecord;
using engine::telemetry::LifecycleRecord;
using engine::telemetry::RecordRef;
using engine::telemetry::runStart;
using engine::telemetry::TickSample;
using telemetry_test::RecordedRun;

// Works in the last phase of the tick, so that nothing it does could be missed by an early sample:
// it moves entity 1, publishes an event whose handler writes a field, disables entity 2, and has
// entity 3 destroyed in tick 1.
class LastPhase final : public engine::ISystem {
public:
    void describe(SystemDescription& d) const override {
        d.name("LastPhase").purpose("Changes the World last.").phase(TickPhase::TelemetryRecording);
        d.writes<PositionComponent, HealthComponent>();
        d.publishes<PingEvent>().subscribes<PingEvent>();
        d.destroysEntities().togglesEnabled();
    }
    void setup(SystemContext& ctx) override { ctx.subscribe(&LastPhase::onPing); }
    void update(SystemContext& ctx) override {
        ctx.get<PositionComponent>(*ctx.find(editorId(1))).xMeters += 1.0f;
        ctx.publish(PingEvent{editorId(1), 0});
        if (ctx.tick() == 1) {
            ctx.commands().destroy(*ctx.find(editorId(3)));
        }
    }
    void onPing(const EventInfo& /*info*/, const PingEvent& ping, engine::EventContext& ctx) {
        const Entity e = *ctx.find(ping.target);
        ctx.set(e, &HealthComponent::points, 5);
        ctx.set(e, &PositionComponent::yMeters, ctx.get<const PositionComponent>(e).yMeters + 1.0f);
        if (ctx.tick() == 1) {
            ctx.setEnabled(*ctx.find(editorId(2)), false);
        }
    }
};

void addEntities(RecordedRun& run) {
    for (const std::uint64_t id : {1u, 2u, 3u}) {
        const Entity e = run.world.createEntity(editorId(id));
        run.world.add(e, PositionComponent{});
        run.world.add(e, HealthComponent{});
    }
}

// The kinds of the records, one letter each: Lifecycle, Event, field Write, Sample.
std::string kinds(const std::vector<RecordRef>& records) {
    std::string result;
    for (const RecordRef& record : records) {
        result += "LEWS"[record.index()];
    }
    return result;
}

} // namespace

TEST(TickBoundary, Text_IsStartOrTheTickNumber) {
    EXPECT_EQ(engine::telemetry::boundaryText(runStart), "Start");
    EXPECT_EQ(engine::telemetry::boundaryText(0), "0");
    EXPECT_EQ(engine::telemetry::boundaryText(412), "412");
}

// srs.fr.8.26: the sample of tick N is the state after everything tick N did, the last dispatch
// and the last playback included.
TEST(TickBoundary, Sample_IsTheStateAfterTheWholeTick) {
    RecordedRun run;
    addEntities(run);
    run.world.systems().add<LastPhase>();
    run.start();

    run.runTicks(2);

    const TickSample& first = *run.recording().sampleOf(0);
    EXPECT_EQ(first.transforms.size(), 3u);
    EXPECT_EQ(first.transforms[0].positionMeters, (Vec2{1, 1}));
    const TickSample& second = *run.recording().sampleOf(1);
    EXPECT_EQ(second.transforms.size(), 2u); // entity 3 was destroyed at the end of tick 1
    EXPECT_EQ(second.transforms[0].positionMeters, (Vec2{2, 2}));
}

// srs.fr.8.27: one order for all records of a tick, the sample after all of them.
TEST(TickBoundary, RecordsOfATick_AreInOneOrderWithTheSampleLast) {
    RecordedRun run;
    addEntities(run);
    run.world.systems().add<LastPhase>();
    run.start();

    run.runTicks(3);

    const std::vector<RecordRef> records = run.recording().recordsOf(1);
    // The event, the handler's two writes, the disable in the handler, the destruction, the sample.
    EXPECT_EQ(kinds(records), "EWWLLS");
    for (std::size_t i = 1; i < records.size(); ++i) {
        EXPECT_LT(sequenceOf(records[i - 1]), sequenceOf(records[i]));
    }
    EXPECT_LT(sequenceOf(records.back()), sequenceOf(run.recording().recordsOf(2).front()));
}

// srs.fr.8.26, 8.27: the initial state is "Start", before tick 0, numbered like any tick.
TEST(TickBoundary, InitialState_IsBeforeTickZeroAndNumberedTheSameWay) {
    RecordedRun run;
    addEntities(run);
    run.world.systems().add<LastPhase>();
    run.start();
    EXPECT_EQ(run.recording().lastCompletedTick(), runStart);

    run.runTicks(1);

    const std::vector<RecordRef> start = run.recording().recordsOf(runStart);
    EXPECT_EQ(kinds(start), "LLL");
    EXPECT_EQ(static_cast<std::uint64_t>(sequenceOf(start.front())), 1u);
    EXPECT_LT(sequenceOf(start.back()), sequenceOf(run.recording().recordsOf(0).front()));
    EXPECT_EQ(std::get<const LifecycleRecord*>(start[0])->creation->place->positionMeters,
              (Vec2{0, 0})); // not moved by tick 0 yet
    EXPECT_EQ(run.recording().lastCompletedTick(), std::optional<Tick>{0});
}

// srs.fr.8.6, 8.27: the last sample is still the last record of its own tick when it is added
// after changes made later.
TEST(TickBoundary, SampleAddedAtTheEnd_KeepsItsPlaceInTheOrder) {
    RecordedRun run;
    addEntities(run);
    engine::telemetry::TelemetrySettings settings;
    settings.sampleEveryTicks = 10;
    run.start(settings);
    run.runTicks(2);

    run.world.setEnabled(*run.world.find(editorId(2)), false); // after tick 1
    run.recorder->finish();

    EXPECT_EQ(kinds(run.recording().recordsOf(1)), "S");
    const std::vector<RecordRef> later = run.recording().recordsOf(2);
    ASSERT_EQ(kinds(later), "L");
    EXPECT_LT(sequenceOf(run.recording().recordsOf(1).back()), sequenceOf(later[0]));
    EXPECT_EQ(run.recording().lastCompletedTick(), std::optional<Tick>{1});
}

// srs.fr.8.26: an event belongs to the tick it was published in, also when the next tick
// dispatches it; what its handler does belongs to the tick it runs in.
TEST(TickBoundary, EventDispatchedInTheNextTick_StaysInTheTickOfItsPublication) {
    class Relay final : public engine::ISystem {
    public:
        void describe(SystemDescription& d) const override {
            d.name("Relay").purpose("Passes a Ping on.").phase(TickPhase::TelemetryRecording);
            d.writes<HealthComponent>().publishes<PingEvent>().subscribes<PingEvent>();
        }
        void setup(SystemContext& ctx) override { ctx.subscribe(&Relay::onPing); }
        void update(SystemContext& ctx) override {
            if (ctx.tick() == 0) {
                ctx.publish(PingEvent{editorId(1), 1});
            }
        }
        void onPing(const EventInfo& /*info*/, const PingEvent& ping, engine::EventContext& ctx) {
            if (ping.value == 1) {
                ctx.publish(PingEvent{editorId(1), 2});
            } else {
                ctx.set(*ctx.find(ping.target), &HealthComponent::points, 1);
            }
        }
    };
    RecordedRun run;
    addEntities(run);
    run.world.systems().add<Relay>();
    run.start();

    run.runTicks(2);

    EXPECT_EQ(kinds(run.recording().recordsOf(0)), "EES");
    const std::vector<RecordRef> next = run.recording().recordsOf(1);
    ASSERT_EQ(kinds(next), "WS");
    EXPECT_EQ(std::get<const FieldWriteRecord*>(next[0])->event, engine::EventSeq{2});
}

// srs.fr.8.18, 8.26, 1.19: a run that fails in tick 0 has its initial state and what tick 0 did
// until then, but no completed tick and no sample.
TEST(TickBoundary, RunThatFailsInTickZero_HasOnlyItsStart) {
    RecordedRun run;
    addEntities(run);
    run.world.systems().add(testSystem(
        [](SystemDescription& d) {
            named("Failing", TickPhase::GameplayRules)(d);
            d.publishes<PingEvent>();
        },
        [](SystemContext& ctx) {
            ctx.publish(PingEvent{});
            throw engine::RunError("stop here");
        }));
    run.start();

    EXPECT_THROW(run.runTicks(1), engine::RunError);
    run.recorder->finish();

    EXPECT_EQ(run.recording().lastCompletedTick(), runStart);
    EXPECT_EQ(kinds(run.recording().recordsOf(runStart)), "LLL");
    EXPECT_EQ(kinds(run.recording().recordsOf(0)), "E");
    EXPECT_TRUE(run.recording().samples().empty());
}
