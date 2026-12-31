// What a tick's times cover and where they are kept (US-8.7; srs.fr.8.25, 8.28).
#include <chrono>
#include <cstddef>
#include <optional>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/run_error.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/telemetry/recording_writer.hpp"
#include "telemetry_test_helpers.hpp"

namespace {

using ecs_test::named;
using ecs_test::testSystem;
using engine::SystemContext;
using engine::Tick;
using engine::TickPhase;
using engine::telemetry::RecordingSummary;
using engine::telemetry::TelemetryRecording;
using engine::telemetry::TelemetrySettings;
using engine::telemetry::TelemetryTotals;
using engine::telemetry::TickSample;
using telemetry_test::RecordedRun;

constexpr double slowMilliseconds = 5.0;

void sleepSlowly() {
    std::this_thread::sleep_for(std::chrono::duration<double, std::milli>(slowMilliseconds));
}

// Stands in for the file writer of US-8.2 on a slow disk.
class SlowWriter final : public engine::telemetry::IRecordingWriter {
public:
    void writeRecords(const TelemetryRecording& recording) override {
        ticksAtWrite.push_back(recording.totals().ticks);
        samplesAtWrite.push_back(recording.samples().size());
        for (const TickSample& sample : recording.samples()) {
            const bool ending = sample.tick == recording.totals().ticks;
            EXPECT_EQ(sample.tickMilliseconds.has_value(), !ending) << sample.tick;
            EXPECT_EQ(sample.telemetryMilliseconds > 0.0, !ending) << sample.tick;
        }
        sleepSlowly();
    }
    void writeSummary(const RecordingSummary& summary) override { summaries.push_back(summary); }

    std::vector<Tick> ticksAtWrite;
    std::vector<std::size_t> samplesAtWrite;
    std::vector<RecordingSummary> summaries;
};

void startWith(RecordedRun& run, SlowWriter& writer, const TelemetrySettings& settings = {}) {
    run.recorder.emplace(run.world, run.simulation, settings, &writer);
}

} // namespace

TEST(TickTiming, WritingATicksRecords_CountsInItsTickAndTelemetryTime) {
    RecordedRun run;
    SlowWriter writer;
    startWith(run, writer);

    run.runTicks(2);

    ASSERT_EQ(run.recording().samples().size(), 2U);
    for (const TickSample& sample : run.recording().samples()) {
        EXPECT_GE(sample.telemetryMilliseconds, slowMilliseconds);
        EXPECT_GE(sample.tickMilliseconds.value_or(0.0), sample.telemetryMilliseconds);
    }
    EXPECT_GE(run.recording().totals().telemetryMilliseconds, 2 * slowMilliseconds);
    EXPECT_GE(run.recording().totals().tickMilliseconds, 2 * slowMilliseconds);
}

// srs.fr.8.28: the sample is taken in step 4, the write is step 5, the times are step 6.
TEST(TickTiming, Write_ComesAfterTheSampleAndBeforeTheTickIsTotalled) {
    RecordedRun run;
    SlowWriter writer;
    startWith(run, writer);

    run.runTicks(2);

    EXPECT_EQ(writer.ticksAtWrite, (std::vector<Tick>{0, 1}));
    EXPECT_EQ(writer.samplesAtWrite, (std::vector<std::size_t>{1, 2}));
}

TEST(TickTiming, SystemsOfTheTelemetryPhase_CountInTelemetryTime) {
    RecordedRun run;
    run.world.systems().add(testSystem(named("SlowTelemetry", TickPhase::TelemetryRecording),
                                       [](SystemContext&) { sleepSlowly(); }));
    run.start();

    run.runTicks(1);

    EXPECT_GE(run.recording().samples()[0].telemetryMilliseconds, slowMilliseconds);
}

TEST(TickTiming, OtherPhases_CountInTickTimeOnly) {
    RecordedRun run;
    run.world.systems().add(testSystem(named("SlowRules", TickPhase::GameplayRules),
                                       [](SystemContext&) { sleepSlowly(); }));
    run.start();

    run.runTicks(3);

    const TelemetryTotals& totals = run.recording().totals();
    EXPECT_GE(totals.tickMilliseconds - totals.telemetryMilliseconds, 3 * slowMilliseconds);
}

TEST(TickTiming, EveryFieldUnticked_StillMeasuresAndStoresTelemetryTime) {
    RecordedRun run;
    TelemetrySettings none;
    none.position = none.velocity = none.tickTime = none.physicsTime = false;
    run.start(none);

    run.runTicks(1);

    const TickSample& sample = run.recording().samples()[0];
    EXPECT_EQ(sample.tickMilliseconds, std::nullopt);
    EXPECT_GT(sample.telemetryMilliseconds, 0.0);
    EXPECT_GT(run.recording().totals().tickMilliseconds, 0.0);
    EXPECT_GT(run.recording().totals().telemetryMilliseconds, 0.0);
}

TEST(TickTiming, SampledTicksTimes_AddUpToTheTotals) {
    RecordedRun run;
    run.start();

    run.runTicks(5);

    double tick = 0.0;
    double telemetry = 0.0;
    for (const TickSample& sample : run.recording().samples()) {
        tick += sample.tickMilliseconds.value_or(0.0);
        telemetry += sample.telemetryMilliseconds;
    }
    EXPECT_DOUBLE_EQ(tick, run.recording().totals().tickMilliseconds);
    EXPECT_DOUBLE_EQ(telemetry, run.recording().totals().telemetryMilliseconds);
}

// The writer checks which samples have their times: an ending tick's never shows an older tick's.
TEST(TickTiming, SampleOfTheEndingTick_HasNoTimesUntilItsWriteIsOver) {
    RecordedRun run;
    SlowWriter writer;
    TelemetrySettings settings;
    settings.sampleEveryTicks = 2;
    startWith(run, writer, settings);

    run.runTicks(4);
    run.recorder->finish();

    EXPECT_EQ(writer.samplesAtWrite, (std::vector<std::size_t>{1, 1, 2, 2, 3}));
}

// srs.fr.8.6: the last tick gets a sample at the end of the run, with its own times.
TEST(TickTiming, LastTickSampledAtTheEnd_HasItsTelemetryTime) {
    RecordedRun run;
    SlowWriter writer;
    TelemetrySettings settings;
    settings.sampleEveryTicks = 10;
    startWith(run, writer, settings);
    run.runTicks(3);

    run.recorder->finish();

    ASSERT_EQ(run.recording().samples().size(), 2U);
    EXPECT_EQ(run.recording().samples()[1].tick, 2U);
    EXPECT_GE(run.recording().samples()[1].telemetryMilliseconds, slowMilliseconds);
}

TEST(TickTiming, Summary_HoldsTheTotalsAndTheFinalWriteApart) {
    RecordedRun run;
    SlowWriter writer;
    TelemetrySettings settings;
    settings.sampleEveryTicks = 10;
    startWith(run, writer, settings);
    run.runTicks(3);
    const TelemetryTotals before = run.recording().totals();
    EXPECT_FALSE(run.recording().summary().has_value()); // the run still goes on

    run.recorder->finish();
    run.recorder->finish(); // does nothing

    const std::optional<RecordingSummary>& summary = run.recording().summary();
    ASSERT_TRUE(summary.has_value());
    EXPECT_GE(summary->finalWriteMilliseconds, slowMilliseconds);
    EXPECT_EQ(summary->totals.ticks, 3U);
    EXPECT_EQ(summary->totals.tickMilliseconds, before.tickMilliseconds);
    EXPECT_EQ(summary->totals.telemetryMilliseconds, before.telemetryMilliseconds);
    // The final write has the last tick's sample, and the summary is written after it, once.
    EXPECT_EQ(writer.samplesAtWrite.back(), 2U);
    ASSERT_EQ(writer.summaries.size(), 1U);
    EXPECT_EQ(writer.summaries[0].finalWriteMilliseconds, summary->finalWriteMilliseconds);
}

TEST(TickTiming, NoTickCompleted_StillHasASummary) {
    RecordedRun run;
    run.start();

    run.recorder->finish();

    ASSERT_TRUE(run.recording().summary().has_value());
    EXPECT_EQ(run.recording().summary()->totals.ticks, 0U);
    EXPECT_EQ(run.recording().summary()->finalWriteMilliseconds, 0.0); // nothing writes it
}

// A tick that a RunError ends did not complete: its time is in no total.
TEST(TickTiming, FailedTick_IsNotMeasured) {
    RecordedRun run;
    run.world.systems().add(
        testSystem(named("Failing", TickPhase::GameplayRules), [](SystemContext& ctx) {
            if (ctx.tick() == 1) {
                sleepSlowly();
                throw engine::RunError("stop here");
            }
        }));
    SlowWriter writer;
    startWith(run, writer);
    run.runTicks(1);
    const double completed = run.recording().totals().tickMilliseconds;

    EXPECT_THROW(run.runTicks(1), engine::RunError);
    run.recorder->finish();

    EXPECT_EQ(run.recording().summary()->totals.ticks, 1U);
    EXPECT_EQ(run.recording().summary()->totals.tickMilliseconds, completed);
}
