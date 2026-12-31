#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/event_observer.hpp"
#include "engine/ecs/field_write_observer.hpp"
#include "engine/ecs/tick_observer.hpp"
#include "engine/ecs/world_observer.hpp"
#include "engine/telemetry/recording.hpp"
#include "engine/telemetry/settings.hpp"

namespace engine {
class EcsSimulation;
class World;
} // namespace engine

namespace engine::telemetry {

class IRecordingWriter;

// Records one run (srs.fr.8.1 to 8.7, 8.18, 8.19, docs/design/telemetry-and-events.md). It is not a
// system: it observes the World, the event bus and the tick phases, only reads the World, and never
// changes what the simulation computes (R-6). A run without a recorder records and measures
// nothing.
//
// Make it after World::beginRun(), the loading of the scenes and any debug injection, and before
// tick 0: the entities of that moment are the run's initial state and get creation records. It
// listens until finish() or its destruction, whichever comes first; the World and the simulation
// must live that long, and World::reset() must not be called meanwhile.
class TelemetryRecorder final : public IWorldObserver,
                                public IFieldWriteObserver,
                                public IEventObserver,
                                public ITickObserver {
public:
    // Throws RunError when `settings` sample every 0 ticks. `writer`, when given, writes the
    // records during the run and must live as long as the recorder listens.
    TelemetryRecorder(World& world, EcsSimulation& simulation, const TelemetrySettings& settings,
                      IRecordingWriter* writer = nullptr);
    ~TelemetryRecorder() override;
    TelemetryRecorder(const TelemetryRecorder&) = delete;
    TelemetryRecorder& operator=(const TelemetryRecorder&) = delete;
    TelemetryRecorder(TelemetryRecorder&&) = delete;
    TelemetryRecorder& operator=(TelemetryRecorder&&) = delete;

    // The run ended, also by a RunError: adds the sample of the last completed tick when that tick
    // was not a sampled one (srs.fr.8.6), stops listening, writes what is left and closes the
    // recording with its summary (srs.fr.8.25). Later calls do nothing.
    void finish();

    // Readable between ticks while the run goes on, and after finish().
    [[nodiscard]] const TelemetryRecording& recording() const { return recording_; }

    // IWorldObserver
    void onEntityCreated(Entity e, EntityId id) override;
    void onEntityDestroyed(Entity e, EntityId id) override;
    void onEntityEnabledChanged(Entity e, bool enabled) override;
    // IFieldWriteObserver
    void onFieldWritten(const FieldWrite& write) override;
    // IEventObserver
    void onPublished(const EventInfo& info, const void* payload) override;
    void onDispatched(const EventInfo& info, Tick tick) override;
    void onDropped(const EventInfo& info, DropReason reason) override;
    // ITickObserver
    void onPhaseStarted(TickPhase phase, const TickContext& context) override;
    void onPhaseEnded(TickPhase phase, const TickContext& context) override;
    void onPhysicsStepped(double milliseconds) override;

private:
    using Clock = std::chrono::steady_clock;

    // An entity that exists but may not be complete yet: whoever creates it still adds its
    // components, name and parent. Its creation is recorded as soon as that is over: at the end of
    // the phase, after command playback, or at the start of the next phase for one created outside
    // the phases, but always before its destruction.
    struct NewEntity {
        Entity entity;
        EntityId id = noEntity;
        NameId requestedBy{};
        bool requestedBySystem = false;
    };

    void detach();
    void recordCreation(const NewEntity& created);
    void recordCreations();
    // The record of a published event, or null for one published before the recording started.
    [[nodiscard]] EventRecord* recordOf(const EventInfo& info);
    void recordChange(LifecycleChange change, EntityId id, bool enabled);
    // Reads the ticked state fields of the World into sample_.
    void takeSample(Tick tick);

    World& world_;
    EcsSimulation& simulation_;
    TelemetryRecording recording_;
    IRecordingWriter* writer_;
    bool listening_ = true;
    TickBoundary tick_; // the tick changes belong to now; runStart for the initial state
    std::vector<NewEntity> newEntities_;
    std::uint32_t writesInDispatch_ = 0;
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
