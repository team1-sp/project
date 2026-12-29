#pragma once

#include <cstdint>
#include <string_view>

#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/type_id.hpp"

namespace engine {

// The sequence number of a published event: per run, from 1, in publication order
// (srs.fr.2.47). 0 means "no event yet".
enum class EventSeq : std::uint64_t {};

// One subscription of a system, unique for the lifetime of its World's event bus; given out by
// SystemContext::subscribe() and taken back by unsubscribe() (srs.fr.2.115).
enum class SubscriptionId : std::uint64_t {};

// Why the event bus dropped an event instead of delivering it (srs.fr.2.80).
enum class DropReason : std::uint8_t {
    Limit, // the tick had already dispatched EventBus::maxDispatchedPerTick events (srs.fr.2.79)
};

// "limit", as records and messages name the reason.
[[nodiscard]] constexpr std::string_view dropReasonName(DropReason reason) {
    switch (reason) {
    case DropReason::Limit:
        return "limit";
    }
    return "unknown";
}

// The envelope the event bus adds to every published event (event bus design §3). The payload is
// the event struct itself, registered with TypeRegistry::event<E>() (srs.fr.2.48, 2.82).
struct EventInfo {
    EventSeq seq{};
    Tick publishedTick = 0; // the tick it was published in (srs.fr.2.47, 2.47); kept when deferred
    TickPhase publishedPhase = TickPhase::InputApplication;
    TypeId type;                // the event type
    std::string_view publisher; // the publishing system's name
};

} // namespace engine
