#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/telemetry/settings.hpp"

namespace engine::telemetry {

// A name of the recording's own name list, such as a system's; TelemetryRecording::name() gives
// the text. Records hold these instead of strings, so making one allocates no text.
enum class NameId : std::uint32_t {};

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
    Tick tick = 0;
    std::vector<TransformSample> transforms;
    std::vector<VelocitySample> velocities;
    std::optional<double> tickMilliseconds;
    std::optional<double> physicsMilliseconds;
    std::vector<SystemTimeSample> systemTimes; // the systems that ran in this tick
};

// The states of an event that this recording can show (srs.fr.2.80, 2.82). "Dropped" comes with
// the event limit and the end-of-run drop (US-8.9).
enum class EventStatus : std::uint8_t { Pending, Dispatched };

// One published event, recorded at publication (srs.fr.8.2, 2.80).
struct EventRecord {
    EventSeq seq{};
    Tick tick = 0;                              // publication tick
    TickPhase phase = TickPhase::GameplayRules; // publication phase
    std::uint32_t typeIndex = 0;                // see TelemetryRecording::eventType()
    NameId publisher{};                         // the publishing system
    std::size_t payloadAt = 0;                  // see TelemetryRecording::payload()
    std::optional<Tick> dispatchedTick;         // nothing until it is dispatched

    [[nodiscard]] EventStatus status() const {
        return dispatchedTick ? EventStatus::Dispatched : EventStatus::Pending;
    }
};

struct RecordedField {
    std::string_view name; // valid as long as the recording
    FieldValue value;
};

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

// Everything recorded about one run, in memory. It keeps its own copy of names and event types, so
// it can be read after its World and type registry are gone. A TelemetryRecorder fills it; readers
// may look at it between ticks while the run goes on. Files are US-8.2 and US-8.3.
class TelemetryRecording {
public:
    TelemetryRecording(const TelemetrySettings& settings, const TypeRegistry& types);

    // The settings the recording was made with.
    [[nodiscard]] const TelemetrySettings& settings() const { return settings_; }
    [[nodiscard]] const TelemetryTotals& totals() const { return totals_; }

    // The samples in tick order.
    [[nodiscard]] std::span<const TickSample> samples() const { return samples_; }
    // The sample of tick `tick`, or null when that tick was not sampled.
    [[nodiscard]] const TickSample* sampleOf(Tick tick) const;

    // Every event in publication order.
    [[nodiscard]] std::span<const EventRecord> events() const { return events_; }
    [[nodiscard]] const EventTypeInfo& eventType(const EventRecord& event) const {
        return eventTypes_[event.typeIndex];
    }
    // The payload's fields in registration order.
    [[nodiscard]] std::vector<RecordedField> payload(const EventRecord& event) const;
    // The entities the payload names, in field order, without empty references.
    [[nodiscard]] std::vector<EntityId> entities(const EventRecord& event) const;

    [[nodiscard]] std::string_view name(NameId id) const {
        return names_[static_cast<std::size_t>(id)];
    }

private:
    friend class TelemetryRecorder;

    [[nodiscard]] NameId nameId(std::string_view name);

    TelemetrySettings settings_;
    TelemetryTotals totals_;
    std::vector<TickSample> samples_;
    std::vector<EventRecord> events_;
    std::vector<std::byte> payloads_; // the raw payloads of all events
    std::vector<EventTypeInfo> eventTypes_;
    std::vector<std::string> names_;
};

} // namespace engine::telemetry
