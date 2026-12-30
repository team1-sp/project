#include "engine/telemetry/recording.hpp"

#include <algorithm>
#include <variant>

namespace engine::telemetry {

TelemetryRecording::TelemetryRecording(const TelemetrySettings& settings, const TypeRegistry& types)
    : settings_(settings)
    , eventTypes_(types.events().begin(), types.events().end()) {
}

std::string boundaryText(TickBoundary boundary) {
    return boundary ? std::to_string(*boundary) : "Start";
}

RecordSequence sequenceOf(const RecordRef& record) {
    return std::visit([](const auto* kind) { return kind->sequence; }, record);
}

std::vector<RecordRef> TelemetryRecording::recordsOf(TickBoundary boundary) const {
    std::vector<RecordRef> result;
    // Every list is in tick order, the initial state first.
    const auto collect = [&result, boundary](const auto& records) {
        const auto before = [](const auto& record, TickBoundary wanted) {
            return TickBoundary{record.tick} < wanted;
        };
        for (auto at = std::lower_bound(records.begin(), records.end(), boundary, before);
             at != records.end() && TickBoundary{at->tick} == boundary; ++at) {
            result.emplace_back(&*at);
        }
    };
    collect(lifecycle_);
    collect(events_);
    collect(fieldWrites_);
    collect(samples_);
    std::sort(result.begin(), result.end(),
              [](const RecordRef& a, const RecordRef& b) { return sequenceOf(a) < sequenceOf(b); });
    return result;
}

const TickSample* TelemetryRecording::sampleOf(Tick tick) const {
    const auto at = std::lower_bound(
        samples_.begin(), samples_.end(), tick,
        [](const TickSample& sample, Tick wanted) { return sample.tick < wanted; });
    return at != samples_.end() && at->tick == tick ? &*at : nullptr;
}

std::vector<RecordedField> TelemetryRecording::payload(const EventRecord& event) const {
    std::vector<RecordedField> fields;
    for (const FieldInfo& field : eventType(event).fields) {
        fields.push_back(
            RecordedField{field.name, readField(field, payloads_.data() + event.payloadAt)});
    }
    return fields;
}

std::vector<EntityId> TelemetryRecording::entities(const EventRecord& event) const {
    std::vector<EntityId> result;
    for (const RecordedField& field : payload(event)) {
        const EntityId* id = std::get_if<EntityId>(&field.value);
        if (id != nullptr && *id != noEntity) {
            result.push_back(*id);
        }
    }
    return result;
}

NameId TelemetryRecording::nameId(std::string_view name) {
    // A run has a few dozen names, so a linear search is enough.
    const auto at = std::find(names_.begin(), names_.end(), name);
    const auto index = static_cast<std::uint32_t>(at - names_.begin());
    if (at == names_.end()) {
        names_.emplace_back(name);
    }
    return NameId{index};
}

} // namespace engine::telemetry
