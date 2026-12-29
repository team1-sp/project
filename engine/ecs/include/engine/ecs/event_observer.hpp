#pragma once

#include "engine/core/tick.hpp"
#include "engine/ecs/event.hpp"

namespace engine {

// Engine-internal code that must hear about every event without being a subscriber: telemetry
// (srs.fr.2.80, event bus design §9). It must not publish, subscribe or change the World from
// these calls.
class IEventObserver {
public:
    virtual ~IEventObserver() = default;

    // An event was published. `payload` is the raw memory of a value of its type and is valid only
    // during the call; so is `info.publisher`, which the observer copies when it keeps it.
    virtual void onPublished(const EventInfo& info, const void* payload) = 0;
    // The event left the queue and is delivered to its subscribers now, in tick `tick`. An event
    // that no running system handles is dispatched too (srs.fr.2.82).
    virtual void onDispatched(const EventInfo& info, Tick tick) = 0;
    // The event left the queue and no subscriber will ever receive it (srs.fr.2.80). Every event
    // gets at most one onDispatched() or onDropped().
    virtual void onDropped(const EventInfo& info, DropReason reason) = 0;
};

} // namespace engine
