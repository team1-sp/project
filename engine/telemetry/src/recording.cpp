#include "engine/telemetry/recording.hpp"

#include <algorithm>
#include <variant>

namespace engine::telemetry {

TelemetryRecording::TelemetryRecording(const TelemetrySettings& settings, const TypeRegistry& types)
    : settings_(settings)
    , eventTypes_(types.events().begin(), types.events().end()) {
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
