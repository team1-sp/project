#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/telemetry/settings.hpp"

namespace engine::telemetry {

// A name of the recording's own name list, such as a system's; TelemetryRecording::name() gives
// the text. Records hold these instead of strings, so making one allocates no text.
enum class NameId : std::uint32_t {};

// Recorded state is state at a tick boundary (srs.fr.8.26): after tick N completed, or, with no
// tick, the run's initial state after the scenes loaded and debug injection, before tick 0. The
// initial state is called "Start" and is not a tick: it exists also in a run that completed none.
using TickBoundary = std::optional<Tick>;
inline constexpr TickBoundary runStart = std::nullopt;

// "Start" or the tick number, as the Editor and reports name a boundary.
[[nodiscard]] std::string boundaryText(TickBoundary boundary);

// The place of a record in the order the Engine made them (srs.fr.8.27): it increases over the
// whole recording, whatever the kind of record, from 1 for the first record of the initial state.
// A tick's sample comes after every other record of its tick. Numbers can be missing: a tick that
// is not sampled leaves out its sample's number. It is not the event's own number (EventSeq),
// which counts only events.
enum class RecordSequence : std::uint64_t {};

// Where an entity with a Position is, in world space (srs.fr.3.37).
struct TransformSample {
    EntityId entity = noEntity;
    Vec2 positionMeters{};
    float rotationRadians = 0.0f; // counter-clockwise
};

struct VelocitySample {
    EntityId entity = noEntity;
    Vec2 metersPerSecond{};
};

struct SystemTimeSample {
    NameId system{};
    double milliseconds = 0.0; // update() and its event handlers in this tick (srs.fr.2.17)
};

// The sampled state after one completed tick (srs.fr.8.1, 8.3). A sample field that is not ticked
// in the recording's settings is empty here. Entities are in ascending EntityId and include
// disabled ones; systems are in run order.
struct TickSample {
    RecordSequence sequence{};
    Tick tick = 0;
    std::vector<TransformSample> transforms;
    std::vector<VelocitySample> velocities;
    std::optional<double> tickMilliseconds;
    // The tick's TelemetryRecording phase. Not a sample field: always stored (srs.fr.8.25).
    double telemetryMilliseconds = 0.0;
    std::optional<double> physicsMilliseconds;
    std::vector<SystemTimeSample> systemTimes; // the systems that ran in this tick
};

// The states of an event that this recording can show (srs.fr.2.80, 2.82). Dispatched and Dropped
// are final.
enum class EventStatus : std::uint8_t { Pending, Dispatched, Dropped };

// One published event, recorded at publication (srs.fr.8.2, 2.80).
struct EventRecord {
    RecordSequence sequence{};
    EventSeq seq{};
    Tick tick = 0;                              // publication tick
    TickPhase phase = TickPhase::GameplayRules; // publication phase
    std::uint32_t typeIndex = 0;                // see TelemetryRecording::eventType()
    NameId publisher{};                         // the publishing system
    std::size_t payloadAt = 0;                  // see TelemetryRecording::payload()
    std::optional<Tick> dispatchedTick;         // nothing until it is dispatched
    std::optional<DropReason> dropReason;       // nothing unless it was dropped

    [[nodiscard]] EventStatus status() const {
        if (dropReason) {
            return EventStatus::Dropped;
        }
        return dispatchedTick ? EventStatus::Dispatched : EventStatus::Pending;
    }
};

enum class LifecycleChange : std::uint8_t { Created, Destroyed, Enabled, Disabled };

// A position and rotation in world space.
struct WorldPlace {
    Vec2 positionMeters{};
    float rotationRadians = 0.0f; // counter-clockwise
};

// What a creation record says about the new entity (srs.fr.8.18, 8.20).
struct CreationDetails {
    std::string name;
    AssetId sourceScene{};
    bool createdAtRuntime = false;   // it has a runtime ID (srs.fr.2.64), not one from a scene file
    std::optional<WorldPlace> place; // nothing for an entity without a Position
};

// An entity was created, destroyed, enabled or disabled (srs.fr.8.18).
struct LifecycleRecord {
    RecordSequence sequence{};
    // The tick it belongs to, or runStart for the run's initial state. A change made between two
    // ticks, such as by the Editor during a pause, belongs to the later one.
    TickBoundary tick;
    LifecycleChange change = LifecycleChange::Created;
    EntityId entity = noEntity;
    // The entity's enabled flag after the change; the last one it had when it was destroyed.
    bool enabled = true;
    NameId requestedBy{};           // a system, or the part of the Engine when no system asked
    bool requestedBySystem = false; // which of the two
    std::optional<CreationDetails> creation; // Created only
};

// One component field written with SystemContext::set() while an event handler ran (srs.fr.8.19).
struct FieldWriteRecord {
    RecordSequence sequence{};
    Tick tick = 0;    // the tick of the dispatch
    EventSeq event{}; // the event that was handled
    std::uint32_t eventTypeIndex = 0;
    NameId system{};                // the handling system
    std::uint32_t subscription = 0; // the callback's place among the system's subscriptions, from 0
    std::uint32_t writeIndex = 0;   // the write's place among the writes of that dispatch, from 0
    EntityId entity = noEntity;
    NameId component{};
    NameId field{};
    FieldValue oldValue;
    FieldValue newValue;
};

struct RecordedField {
    std::string_view name; // valid as long as the recording
    FieldValue value;
};

// One record of any kind; the pointers are valid until the recording gets its next record.
using RecordRef = std::variant<const LifecycleRecord*, const EventRecord*, const FieldWriteRecord*,
                               const TickSample*>;
[[nodiscard]] RecordSequence sequenceOf(const RecordRef& record);

// Running totals over every completed tick, whatever the sample settings (srs.fr.8.7).
struct TelemetryTotals {
    Tick ticks = 0;
    double tickMilliseconds = 0.0;      // start of InputApplication to end of TelemetryRecording
    double telemetryMilliseconds = 0.0; // the TelemetryRecording phase

    // The recording overhead as a share of the tick time, 0 to 1; nothing when no time was
    // measured, as for a run that completed no tick.
    [[nodiscard]] std::optional<double> telemetryShare() const {
        if (tickMilliseconds <= 0.0) {
            return std::nullopt;
        }
        return telemetryMilliseconds / tickMilliseconds;
    }
};

// What closes a recording (srs.fr.8.25).
struct RecordingSummary {
    TelemetryTotals totals;
    // The write after the last tick. It belongs to no tick, so it is in neither total; 0 when the
    // recording is not written anywhere.
    double finalWriteMilliseconds = 0.0;
};

// Everything recorded about one run, in memory. It keeps its own copy of names and event types, so
// it can be read after its World and type registry are gone. A TelemetryRecorder fills it; readers
// may look at it between ticks while the run goes on. Files are US-8.2 and US-8.3.
class TelemetryRecording {
public:
    TelemetryRecording(const TelemetrySettings& settings, const TypeRegistry& types);

    // The settings the recording was made with.
    [[nodiscard]] const TelemetrySettings& settings() const { return settings_; }
    [[nodiscard]] const TelemetryTotals& totals() const { return totals_; }
    // Nothing until TelemetryRecorder::finish().
    [[nodiscard]] const std::optional<RecordingSummary>& summary() const { return summary_; }

    // The samples in tick order.
    [[nodiscard]] std::span<const TickSample> samples() const { return samples_; }
    // The sample of tick `tick`, or null when that tick was not sampled.
    [[nodiscard]] const TickSample* sampleOf(Tick tick) const;

    // The last tick that completed; nothing before tick 0 completed. Records of a later tick are of
    // a tick that is still running or that a RunError or the end of the run cut short.
    [[nodiscard]] TickBoundary lastCompletedTick() const { return lastTickNumber(totals_.ticks); }
    // Everything recorded in tick `boundary`, or in the initial state for runStart, in the one
    // order of srs.fr.8.27, the sample last. The events are those published while the tick ran.
    [[nodiscard]] std::vector<RecordRef> recordsOf(TickBoundary boundary) const;

    // Every event in publication order.
    [[nodiscard]] std::span<const EventRecord> events() const { return events_; }
    [[nodiscard]] const EventTypeInfo& eventType(const EventRecord& event) const {
        return eventTypes_[event.typeIndex];
    }
    // The type of the event whose handler made the write.
    [[nodiscard]] const EventTypeInfo& eventType(const FieldWriteRecord& write) const {
        return eventTypes_[write.eventTypeIndex];
    }
    // The payload's fields in registration order.
    [[nodiscard]] std::vector<RecordedField> payload(const EventRecord& event) const;
    // The entities the payload names, in field order, without empty references.
    [[nodiscard]] std::vector<EntityId> entities(const EventRecord& event) const;

    // Every creation, destruction and enabled-state change in the order they were recorded, from
    // the creation records of the entities the run started with (srs.fr.8.18).
    [[nodiscard]] std::span<const LifecycleRecord> lifecycle() const { return lifecycle_; }
    // Every field write of an event handler in order (srs.fr.8.19).
    [[nodiscard]] std::span<const FieldWriteRecord> fieldWrites() const { return fieldWrites_; }

    [[nodiscard]] std::string_view name(NameId id) const {
        return names_[static_cast<std::size_t>(id)];
    }

private:
    friend class TelemetryRecorder;

    [[nodiscard]] NameId nameId(std::string_view name);
    [[nodiscard]] RecordSequence nextSequence() { return RecordSequence{++lastSequence_}; }

    TelemetrySettings settings_;
    TelemetryTotals totals_;
    std::optional<RecordingSummary> summary_;
    std::vector<TickSample> samples_;
    std::uint64_t lastSequence_ = 0;
    std::vector<EventRecord> events_;
    std::vector<LifecycleRecord> lifecycle_;
    std::vector<FieldWriteRecord> fieldWrites_;
    std::vector<std::byte> payloads_; // the raw payloads of all events
    std::vector<EventTypeInfo> eventTypes_;
    std::vector<std::string> names_;
};

} // namespace engine::telemetry
