#include "engine/telemetry/recorder.hpp"

#include <algorithm>
#include <cstring>
#include <string>
#include <utility>

#include "engine/core/run_error.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"
#include "engine/ecs/world_transform.hpp"
#include "engine/telemetry/recording_writer.hpp"

namespace engine::telemetry {

namespace {

double millisecondsBetween(std::chrono::steady_clock::time_point start,
                           std::chrono::steady_clock::time_point end) {
    return std::chrono::duration<double, std::milli>(end - start).count();
}

} // namespace

TelemetryRecorder::TelemetryRecorder(World& world, EcsSimulation& simulation,
                                     const TelemetrySettings& settings, IRecordingWriter* writer)
    : world_(world)
    , simulation_(simulation)
    , recording_(settings, world.types())
    , writer_(writer) {
    if (settings.sampleEveryTicks == 0) {
        throw RunError("telemetry: \"Sample every N ticks\" must be at least 1");
    }
    // srs.fr.8.18, 8.26: the entities the run starts with, in ascending EntityId.
    const ComponentPool<NameComponent>& entities = world_.pool<NameComponent>();
    const NameId loading = recording_.nameId("Scene loading");
    for (std::size_t pos = 0; pos < entities.size(); ++pos) {
        recordCreation(NewEntity{entities.entityAt(pos), entities.idAt(pos), loading, false});
    }
    world_.addObserver(*this);
    world_.addFieldWriteObserver(*this);
    world_.events().addObserver(*this);
    simulation_.setTickObserver(this);
}

TelemetryRecorder::~TelemetryRecorder() {
    detach();
}

void TelemetryRecorder::finish() {
    if (!listening_) {
        return;
    }
    recordCreations();
    detach();
    if (sampleWaiting_) {
        recording_.samples_.push_back(sample_);
        sampleWaiting_ = false;
    }
    RecordingSummary summary;
    summary.totals = recording_.totals_;
    if (writer_ != nullptr) {
        const Clock::time_point start = Clock::now();
        writer_->writeRecords(recording_);
        summary.finalWriteMilliseconds = millisecondsBetween(start, Clock::now());
        writer_->writeSummary(summary);
    }
    recording_.summary_ = summary;
}

void TelemetryRecorder::detach() {
    if (!listening_) {
        return;
    }
    listening_ = false;
    world_.removeObserver(*this);
    world_.removeFieldWriteObserver(*this);
    world_.events().removeObserver(*this);
    simulation_.setTickObserver(nullptr);
}

void TelemetryRecorder::onEntityCreated(Entity e, EntityId id) {
    const Requester& by = world_.requester();
    newEntities_.push_back(NewEntity{e, id, recording_.nameId(by.name), by.isSystem});
}

void TelemetryRecorder::onEntityDestroyed(Entity e, EntityId id) {
    const auto created =
        std::find_if(newEntities_.begin(), newEntities_.end(),
                     [e](const NewEntity& candidate) { return candidate.entity == e; });
    if (created != newEntities_.end()) {
        recordCreation(*created);
        newEntities_.erase(created);
    }
    recordChange(LifecycleChange::Destroyed, id, world_.isEnabled(e));
}

void TelemetryRecorder::onEntityEnabledChanged(Entity e, bool enabled) {
    const bool isNew =
        std::any_of(newEntities_.begin(), newEntities_.end(),
                    [e](const NewEntity& candidate) { return candidate.entity == e; });
    if (isNew) {
        return; // part of its creation, like the components it still gets
    }
    recordChange(enabled ? LifecycleChange::Enabled : LifecycleChange::Disabled, world_.idOf(e),
                 enabled);
}

void TelemetryRecorder::recordChange(LifecycleChange change, EntityId id, bool enabled) {
    LifecycleRecord record;
    record.sequence = recording_.nextSequence();
    record.tick = tick_;
    record.change = change;
    record.entity = id;
    record.enabled = enabled;
    record.requestedBy = recording_.nameId(world_.requester().name);
    record.requestedBySystem = world_.requester().isSystem;
    recording_.lifecycle_.push_back(std::move(record));
}

void TelemetryRecorder::recordCreation(const NewEntity& created) {
    LifecycleRecord record;
    record.sequence = recording_.nextSequence();
    record.tick = tick_;
    record.change = LifecycleChange::Created;
    record.entity = created.id;
    record.enabled = world_.isEnabled(created.entity);
    record.requestedBy = created.requestedBy;
    record.requestedBySystem = created.requestedBySystem;
    CreationDetails details;
    details.name = std::string(world_.get<NameComponent>(created.entity).name.view());
    details.sourceScene = world_.get<EntityInfoComponent>(created.entity).sourceScene;
    details.createdAtRuntime = created.id >= firstRuntimeEntityId;
    if (world_.has<PositionComponent>(created.entity)) {
        const WorldTransform transform = worldTransformOf(world_, created.entity);
        details.place = WorldPlace{transform.position, transform.rotationRadians};
    }
    record.creation = std::move(details);
    recording_.lifecycle_.push_back(std::move(record));
}

void TelemetryRecorder::recordCreations() {
    for (const NewEntity& created : newEntities_) {
        recordCreation(created);
    }
    newEntities_.clear();
}

void TelemetryRecorder::onFieldWritten(const FieldWrite& write) {
    FieldWriteRecord record;
    record.sequence = recording_.nextSequence();
    record.tick = tick_.value_or(0);
    record.event = write.handler.event.seq;
    record.eventTypeIndex = world_.types().findEvent(write.handler.event.type)->index;
    record.system = recording_.nameId(write.handler.system);
    record.subscription = write.handler.subscription;
    record.writeIndex = writesInDispatch_++;
    record.entity = write.entity;
    record.component = recording_.nameId(write.component.name);
    record.field = recording_.nameId(write.field.name);
    record.oldValue = write.oldValue;
    record.newValue = write.newValue;
    recording_.fieldWrites_.push_back(std::move(record));
}

void TelemetryRecorder::onPublished(const EventInfo& info, const void* payload) {
    const EventTypeInfo& type = *world_.types().findEvent(info.type);
    EventRecord event;
    event.sequence = recording_.nextSequence();
    event.seq = info.seq;
    event.tick = info.publishedTick;
    event.phase = info.publishedPhase;
    event.typeIndex = type.index;
    event.publisher = recording_.nameId(info.publisher);
    event.payloadAt = recording_.payloads_.size();
    recording_.payloads_.resize(event.payloadAt + type.size);
    std::memcpy(recording_.payloads_.data() + event.payloadAt, payload, type.size);
    recording_.events_.push_back(event);
}

EventRecord* TelemetryRecorder::recordOf(const EventInfo& info) {
    // Sequence numbers count up by one, so the event's place follows from the first one's.
    std::vector<EventRecord>& events = recording_.events_;
    if (events.empty() || info.seq < events.front().seq) {
        return nullptr;
    }
    const auto at =
        static_cast<std::uint64_t>(info.seq) - static_cast<std::uint64_t>(events.front().seq);
    return &events[static_cast<std::size_t>(at)];
}

void TelemetryRecorder::onDispatched(const EventInfo& info, Tick tick) {
    if (EventRecord* record = recordOf(info)) {
        record->dispatchedTick = tick;
    }
}

void TelemetryRecorder::onDropped(const EventInfo& info, DropReason reason) {
    if (EventRecord* record = recordOf(info)) {
        record->dropReason = reason;
    }
}

void TelemetryRecorder::onPhaseStarted(TickPhase phase, const TickContext& context) {
    tick_ = context.tick;
    recordCreations();
    writesInDispatch_ = 0; // each phase has one dispatch
    if (phase == tickPhases.front()) {
        tickStart_ = Clock::now();
        physicsMilliseconds_ = 0.0;
    } else if (phase == TickPhase::TelemetryRecording) {
        telemetryStart_ = Clock::now();
    }
}

void TelemetryRecorder::onPhysicsStepped(double milliseconds) {
    physicsMilliseconds_ = milliseconds;
}

void TelemetryRecorder::onPhaseEnded(TickPhase phase, const TickContext& context) {
    recordCreations(); // the phase's command playback is over
    if (phase != TickPhase::TelemetryRecording) {
        return;
    }
    // srs.fr.8.28: the phase's systems, dispatch and playback are done, so this is the state after
    // the tick.
    takeSample(context.tick);
    sample_.sequence = recording_.nextSequence(); // srs.fr.8.27: after the tick's other records
    const TelemetrySettings& settings = recording_.settings_;
    const bool sampled = context.tick % settings.sampleEveryTicks == 0;
    if (sampled) {
        recording_.samples_.push_back(sample_);
    }
    sampleWaiting_ = !sampled;

    if (writer_ != nullptr) {
        writer_->writeRecords(recording_);
    }

    // srs.fr.8.25: measured last, so the sampling and the writing above count as recording cost.
    const Clock::time_point end = Clock::now();
    const double tickMilliseconds = millisecondsBetween(tickStart_, end);
    const double telemetryMilliseconds = millisecondsBetween(telemetryStart_, end);
    TelemetryTotals& totals = recording_.totals_;
    ++totals.ticks;
    totals.tickMilliseconds += tickMilliseconds;
    totals.telemetryMilliseconds += telemetryMilliseconds;
    TickSample& sample = sampled ? recording_.samples_.back() : sample_;
    sample.telemetryMilliseconds = telemetryMilliseconds;
    if (settings.tickTime) {
        sample.tickMilliseconds = tickMilliseconds;
    }
    tick_ = context.tick + 1; // what changes from here on is not in this tick's state
}

void TelemetryRecorder::takeSample(Tick tick) {
    const TelemetrySettings& settings = recording_.settings_;
    sample_.tick = tick;
    sample_.transforms.clear();
    sample_.velocities.clear();
    sample_.systemTimes.clear();
    sample_.tickMilliseconds.reset(); // measured after the write
    sample_.telemetryMilliseconds = 0.0;
    if (settings.position) {
        const ComponentPool<PositionComponent>& positions = world_.pool<PositionComponent>();
        for (std::size_t pos = 0; pos < positions.size(); ++pos) {
            const WorldTransform transform = worldTransformOf(world_, positions.entityAt(pos));
            sample_.transforms.push_back(TransformSample{positions.idAt(pos), transform.position,
                                                         transform.rotationRadians});
        }
    }
    if (settings.velocity) {
        const ComponentPool<VelocityComponent>& velocities = world_.pool<VelocityComponent>();
        for (std::size_t pos = 0; pos < velocities.size(); ++pos) {
            const VelocityComponent& velocity = velocities.componentAt(pos);
            sample_.velocities.push_back(VelocitySample{
                velocities.idAt(pos), Vec2{velocity.xMetersPerSecond, velocity.yMetersPerSecond}});
        }
    }
    if (settings.physicsTime) {
        sample_.physicsMilliseconds = physicsMilliseconds_;
    }
    if (settings.systemTimes) {
        const SystemScheduler& systems = world_.systems();
        for (const SystemTiming& timing : systems.lastTickTimings()) {
            sample_.systemTimes.push_back(SystemTimeSample{
                recording_.nameId(systems.declaration(timing.system).name), timing.milliseconds});
        }
    }
}

} // namespace engine::telemetry
