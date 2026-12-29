#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/event_observer.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/type_registry.hpp"

namespace engine {

class EventContext;

// A subscription's callback: the envelope, the payload as the raw memory of its event type, and
// the subscribing system's event context (read-only component references plus set()).
// SystemContext::subscribe() builds it from a member function.
using EventHandler = std::function<void(const EventInfo&, const void* payload, EventContext&)>;

// The event bus of one World (design/ecs-event-bus-design.md, srs.fr.2.46 to 2.47).
//
// Systems publish typed events through their SystemContext; each event gets the next sequence
// number and its publication tick, and waits in a queue. The scheduler dispatches the queue at
// the end of every tick phase, after the phase's systems and before its command playback
// (srs.fr.2.47, 2.75): events in sequence order, each to its subscribers in system run order and,
// within one system, in the order it subscribed. Subscribers are systems (E-1); a disabled system,
// or one in a disabled group, receives nothing (srs.fr.2.114). A subscriber receives only events
// published after it subscribed (srs.fr.2.78). An event published by a handler during a dispatch
// waits for the next dispatch point and keeps its publication tick; after the last phase of a tick
// that is the end of the first phase of the next tick (srs.fr.2.77). A subscription made during a
// dispatch takes effect after it, and so does one taken back: the subscribers of a dispatch point
// are fixed while it runs (srs.fr.2.115). Each event leaves the queue before it is delivered, so no
// event is delivered twice. Payloads are copied into a byte buffer that is reused, so publishing
// allocates nothing once warm (E-5).
//
// A tick dispatches at most maxDispatchedPerTick events, those deferred from the tick before
// counted first; every further event that reaches a dispatch point in that tick is dropped: no
// subscriber receives it, then or later (srs.fr.2.79). Publishing is never limited.
//
// Later (event bus design §11): run-end drops (srs.fr.2.100) and managed payloads.
class EventBus {
public:
    static constexpr std::size_t maxDispatchedPerTick = 10'000; // srs.fr.2.79

    // What the limit dropped in one tick.
    struct LimitDrops {
        Tick tick = 0;
        std::size_t dropped = 0; // all events the limit dropped
        // The event type with the most dropped events, the one registered first when several have
        // as many, by its place in TypeRegistry::events(); and how many of it were dropped.
        std::uint32_t mostDroppedType = 0;
        std::size_t mostDroppedCount = 0;
    };

    // What a dispatch needs from the scheduler: who receives events now, and the call of one
    // handler with its system's context. `subscription` counts the system's own subscriptions from
    // 0, in the order it made them.
    class Receivers {
    public:
        virtual ~Receivers() = default;
        [[nodiscard]] virtual bool receives(SystemId system) const = 0;
        virtual void deliver(SystemId system, std::uint32_t subscription,
                             const EventHandler& handler, const EventInfo& info,
                             const void* payload) = 0;
    };

    // One subscriber list per event type of `types`.
    explicit EventBus(const TypeRegistry& types);
    // A new bus for the events of another registry, without events or subscriptions; the observers
    // stay (World::reset).
    void reset(const TypeRegistry& types);

    // Queues an event of a registered type; `payload` is the raw memory of a value of it.
    // Returns its sequence number. During a dispatch the event waits for the next dispatch point.
    EventSeq publish(const EventTypeInfo& type, const void* payload, Tick tick, TickPhase phase,
                     std::string_view publisher);
    // Adds a subscription of `system`, whose position in the run order is `rank`.
    SubscriptionId subscribe(const EventTypeInfo& type, SystemId system, std::uint32_t rank,
                             EventHandler handler);
    // Ends a subscription of `system`: it receives no event dispatched after this call, or, during
    // a dispatch, after that dispatch. False when `system` has no such subscription, because it
    // ended already or belongs to another system.
    [[nodiscard]] bool unsubscribe(SystemId system, SubscriptionId id);
    // Delivers the events queued before this call, or drops them once tick `tick` has reached the
    // limit; called at the end of every phase of tick `tick`.
    void dispatch(Receivers& receivers, Tick tick);
    // What the limit has dropped since the last call, or nothing. The scheduler asks at the end of
    // each tick, so that a tick logs one error (srs.fr.2.79).
    [[nodiscard]] std::optional<LimitDrops> takeLimitDrops();
    // The run order changed: `rankOf[system]` is each system's new position.
    void reorder(std::span<const std::uint32_t> rankOf);
    // A new run: sequence numbers start at 1 again, queued events of the earlier run are
    // discarded, and every subscription receives the new run's events.
    void beginRun();

    // Observers are told about every event, in the order they were added (srs.fr.2.80). They are
    // not owned; one that goes before the bus removes itself first.
    void addObserver(IEventObserver& observer) { observers_.push_back(&observer); }
    void removeObserver(IEventObserver& observer) { std::erase(observers_, &observer); }

    // The events waiting for the next dispatch point.
    [[nodiscard]] std::size_t queuedCount() const { return queue_.events.size(); }
    // The sequence number of the last published event; 0 before the first.
    [[nodiscard]] EventSeq lastSeq() const { return EventSeq{lastSeq_}; }

private:
    struct Queued {
        EventInfo info;
        std::uint32_t typeIndex = 0;
        std::uint32_t bytesAt = 0; // where the payload starts in the queue's bytes
    };

    struct Queue {
        std::vector<Queued> events;
        std::vector<std::byte> bytes;
        void clear();
    };

    struct Subscription {
        SystemId system = 0;
        std::uint32_t rank = 0;  // the system's position in the run order
        std::uint64_t order = 0; // when it subscribed, across all systems; its SubscriptionId
        std::uint32_t indexInSystem = 0; // its place among the system's subscriptions
        EventSeq after{};                // the last event published before it subscribed
        EventHandler handler;
    };

    struct PendingSubscription {
        std::uint32_t typeIndex = 0;
        Subscription subscription;
    };

    void add(std::uint32_t typeIndex, Subscription subscription);
    void removeSubscription(std::uint64_t order);
    void finishDispatch();
    void startLimit(Tick tick);

    std::uint64_t lastSeq_ = 0;
    std::uint64_t subscriptionCount_ = 0;
    std::vector<std::uint32_t> countBySystem_; // subscriptions made by each system
    Queue queue_;                              // waiting for the next dispatch point
    Queue deferred_; // published by handlers during the running dispatch (srs.fr.2.77)
    Queue batch_;    // the events the running dispatch delivers
    std::vector<std::vector<Subscription>> subscribers_; // by event type index, in delivery order
    std::vector<PendingSubscription> pending_;           // made during the running dispatch
    std::vector<std::uint64_t> ended_; // the orders of those ended during the running dispatch
    std::vector<IEventObserver*> observers_;
    bool dispatching_ = false;
    // srs.fr.2.79, for the tick of the last dispatch that had events.
    std::optional<Tick> limitTick_;
    std::size_t dispatchedInTick_ = 0;
    std::size_t droppedInTick_ = 0;
    std::vector<std::size_t> droppedByType_; // by event type index
};

} // namespace engine
