#pragma once

#include <chrono>

#include "engine/core/simulation.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/event_observer.hpp"
#include "engine/ecs/tick_observer.hpp"
#include "engine/telemetry/recording.hpp"
#include "engine/telemetry/settings.hpp"

namespace engine {
class EcsSimulation;
class World;
} // namespace engine

namespace engine::telemetry {

// Records one run (srs.fr.8.1 to 8.7, docs/design/telemetry-and-events.md). It is not a system: it
// observes the event bus and the tick phases, only reads the World, and never changes what the
// simulation computes (R-6). A run without a recorder records and measures nothing.
//
// Make it after World::beginRun() and after the scenes are loaded, before tick 0. It listens until
// finish() or its destruction, whichever comes first; the World and the simulation must live that
// long, and World::reset() must not be called meanwhile.
class TelemetryRecorder final : public IEventObserver, public ITickObserver {
public:
    // Throws RunError when `settings` sample every 0 ticks.
    TelemetryRecorder(World& world, EcsSimulation& simulation, const TelemetrySettings& settings);
    ~TelemetryRecorder() override;
    TelemetryRecorder(const TelemetryRecorder&) = delete;
    TelemetryRecorder& operator=(const TelemetryRecorder&) = delete;
    TelemetryRecorder(TelemetryRecorder&&) = delete;
    TelemetryRecorder& operator=(TelemetryRecorder&&) = delete;

    // The run ended, also by a RunError: adds the sample of the last completed tick when that tick
    // was not a sampled one (srs.fr.8.6) and stops listening. Later calls do nothing.
    void finish();

    // Readable between ticks while the run goes on, and after finish().
    [[nodiscard]] const TelemetryRecording& recording() const { return recording_; }

    // IEventObserver
    void onPublished(const EventInfo& info, const void* payload) override;
    void onDispatched(const EventInfo& info, Tick tick) override;
    // ITickObserver
    void onPhaseStarted(TickPhase phase, const TickContext& context) override;
    void onPhaseEnded(TickPhase phase, const TickContext& context) override;
    void onPhysicsStepped(double milliseconds) override;

private:
    using Clock = std::chrono::steady_clock;

    void detach();
    // Reads the ticked state fields of the World into sample_.
    void takeSample(Tick tick);

    World& world_;
    EcsSimulation& simulation_;
    TelemetryRecording recording_;
    bool listening_ = true;
    Clock::time_point tickStart_;
    Clock::time_point telemetryStart_;
    double physicsMilliseconds_ = 0.0;
    // The state after the last completed tick, in buffers that are reused. It is taken after every
    // tick, because any tick can turn out to be the last one of the run, and by the time the run
    // ends a failed tick or an edit during a pause may have changed the World.
    TickSample sample_;
    bool sampleWaiting_ = false; // sample_ holds a completed tick that is not in the recording
};

} // namespace engine::telemetry
