#include "engine/telemetry/recorder.hpp"

#include <cstring>

#include "engine/core/run_error.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"
#include "engine/ecs/world_transform.hpp"

namespace engine::telemetry {

namespace {

double millisecondsBetween(std::chrono::steady_clock::time_point start,
                           std::chrono::steady_clock::time_point end) {
    return std::chrono::duration<double, std::milli>(end - start).count();
}

} // namespace

TelemetryRecorder::TelemetryRecorder(World& world, EcsSimulation& simulation,
                                     const TelemetrySettings& settings)
    : world_(world)
    , simulation_(simulation)
    , recording_(settings, world.types()) {
    if (settings.sampleEveryTicks == 0) {
        throw RunError("telemetry: \"Sample every N ticks\" must be at least 1");
    }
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
    detach();
    if (sampleWaiting_) {
        recording_.samples_.push_back(sample_);
        sampleWaiting_ = false;
    }
}

void TelemetryRecorder::detach() {
    if (!listening_) {
        return;
    }
    listening_ = false;
    world_.events().removeObserver(*this);
    simulation_.setTickObserver(nullptr);
}

void TelemetryRecorder::onPublished(const EventInfo& info, const void* payload) {
    const EventTypeInfo& type = *world_.types().findEvent(info.type);
    EventRecord event;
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

void TelemetryRecorder::onDispatched(const EventInfo& info, Tick tick) {
    // Sequence numbers count up by one, so the event's place follows from the first one's.
    std::vector<EventRecord>& events = recording_.events_;
    if (events.empty() || info.seq < events.front().seq) {
        return; // published before the recording started
    }
    const auto at =
        static_cast<std::uint64_t>(info.seq) - static_cast<std::uint64_t>(events.front().seq);
    events[static_cast<std::size_t>(at)].dispatchedTick = tick;
}

void TelemetryRecorder::onPhaseStarted(TickPhase phase, const TickContext& /*context*/) {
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
    if (phase != TickPhase::TelemetryRecording) {
        return;
    }
    // srs.fr.8.28: the phase's systems, dispatch and playback are done, so this is the state after
    // the tick.
    takeSample(context.tick);
    const TelemetrySettings& settings = recording_.settings_;
    const bool sampled = context.tick % settings.sampleEveryTicks == 0;
    if (sampled) {
        recording_.samples_.push_back(sample_);
    }
    sampleWaiting_ = !sampled;

    // srs.fr.8.7: measured last, so the sampling above counts as recording cost.
    const Clock::time_point end = Clock::now();
    const double tickMilliseconds = millisecondsBetween(tickStart_, end);
    TelemetryTotals& totals = recording_.totals_;
    ++totals.ticks;
    totals.tickMilliseconds += tickMilliseconds;
    totals.telemetryMilliseconds += millisecondsBetween(telemetryStart_, end);
    if (settings.tickTime) {
        (sampled ? recording_.samples_.back() : sample_).tickMilliseconds = tickMilliseconds;
    }
}

void TelemetryRecorder::takeSample(Tick tick) {
    const TelemetrySettings& settings = recording_.settings_;
    sample_.tick = tick;
    sample_.transforms.clear();
    sample_.velocities.clear();
    sample_.systemTimes.clear();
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
