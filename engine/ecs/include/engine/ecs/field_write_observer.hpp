#pragma once

#include <cstdint>
#include <string_view>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/type_registry.hpp"

namespace engine {

// The event handler that runs now.
struct HandlerRun {
    const EventInfo& event;  // the event it handles
    std::string_view system; // the handling system's name
    std::uint32_t subscription =
        0; // which of the system's subscriptions, from 0, in the order made
};

// One write of a component field through SystemContext::set() while an event handler ran.
struct FieldWrite {
    const HandlerRun& handler;
    EntityId entity = noEntity;
    const ComponentTypeInfo& component;
    const FieldInfo& field;
    FieldValue oldValue;
    FieldValue newValue; // may equal the old one: every write is reported
};

// Engine-internal code that must hear about every field an event handler changes: telemetry
// (srs.fr.8.19). It must not change the World from this call. Writes outside handlers are not
// reported, and without an observer nothing is looked up or copied.
class IFieldWriteObserver {
public:
    virtual ~IFieldWriteObserver() = default;

    // Called right after the write. The references are valid only during the call.
    virtual void onFieldWritten(const FieldWrite& write) = 0;
};

} // namespace engine
