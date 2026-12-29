#include "engine/ecs/event_bus.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace engine {

namespace {

template <typename S>
bool deliveryLess(const S& a, const S& b) {
    return a.rank != b.rank ? a.rank < b.rank : a.order < b.order;
}

} // namespace

void EventBus::Queue::clear() {
    events.clear();
    bytes.clear();
}

EventBus::EventBus(const TypeRegistry& types)
    : subscribers_(types.events().size()) {
}

void EventBus::reset(const TypeRegistry& types) {
    EventBus fresh(types);
    fresh.observers_ = std::move(observers_);
    *this = std::move(fresh);
}

EventSeq EventBus::publish(const EventTypeInfo& type, const void* payload, Tick tick,
                           TickPhase phase, std::string_view publisher) {
    const EventSeq seq{++lastSeq_};
    Queue& target = dispatching_ ? deferred_ : queue_;
    const auto at = static_cast<std::uint32_t>(target.bytes.size());
    target.bytes.resize(target.bytes.size() + type.size);
    std::memcpy(target.bytes.data() + at, payload, type.size);
    const EventInfo info{seq, tick, phase, type.id, publisher};
    target.events.push_back(Queued{info, type.index, at});
    for (IEventObserver* observer : observers_) {
        observer->onPublished(info, payload);
    }
    return seq;
}

void EventBus::subscribe(const EventTypeInfo& type, SystemId system, std::uint32_t rank,
                         EventHandler handler) {
    if (countBySystem_.size() <= system) {
        countBySystem_.resize(static_cast<std::size_t>(system) + 1, 0);
    }
    Subscription subscription{system,
                              rank,
                              ++subscriptionCount_,
                              countBySystem_[system]++,
                              EventSeq{lastSeq_},
                              std::move(handler)};
    if (dispatching_) {
        // The subscribers of a dispatch point are fixed while it runs.
        pending_.push_back(PendingSubscription{type.index, std::move(subscription)});
        return;
    }
    add(type.index, std::move(subscription));
}

void EventBus::dispatch(Receivers& receivers, Tick tick) {
    if (queue_.events.empty()) {
        return;
    }
    // Take the queue first: every event leaves it before it is delivered (srs.fr.2.82), and the
    // events handlers publish now collect in deferred_ for the next dispatch point.
    std::swap(batch_, queue_);
    dispatching_ = true;
    // finishDispatch() allocates, so it is not run from a destructor (it could throw during
    // unwinding); a handler's exception still leaves the bus ready for the next dispatch.
    try {
        for (const Queued& event : batch_.events) {
            const void* payload = batch_.bytes.data() + event.bytesAt;
            for (IEventObserver* observer : observers_) {
                observer->onDispatched(event.info, tick);
            }
            for (const Subscription& subscription : subscribers_[event.typeIndex]) {
                if (subscription.after >= event.info.seq ||
                    !receivers.receives(subscription.system)) {
                    continue; // published before it subscribed (2.77), or disabled (2.113)
                }
                receivers.deliver(subscription.system, subscription.indexInSystem,
                                  subscription.handler, event.info, payload);
            }
        }
    } catch (...) {
        finishDispatch();
        throw;
    }
    finishDispatch();
}

void EventBus::finishDispatch() {
    dispatching_ = false;
    batch_.clear();
    std::swap(queue_, deferred_); // queue_ was empty: it was taken as the batch
    deferred_.clear();
    for (PendingSubscription& pending : pending_) {
        add(pending.typeIndex, std::move(pending.subscription));
    }
    pending_.clear();
}

void EventBus::reorder(std::span<const std::uint32_t> rankOf) {
    for (std::vector<Subscription>& subscriptions : subscribers_) {
        for (Subscription& subscription : subscriptions) {
            subscription.rank = rankOf[subscription.system];
        }
        std::sort(subscriptions.begin(), subscriptions.end(), deliveryLess<Subscription>);
    }
}

void EventBus::beginRun() {
    lastSeq_ = 0;
    queue_.clear();
    deferred_.clear();
    for (std::vector<Subscription>& subscriptions : subscribers_) {
        for (Subscription& subscription : subscriptions) {
            subscription.after = EventSeq{0};
        }
    }
}

void EventBus::add(std::uint32_t typeIndex, Subscription subscription) {
    std::vector<Subscription>& subscriptions = subscribers_[typeIndex];
    const auto at = std::upper_bound(subscriptions.begin(), subscriptions.end(), subscription,
                                     deliveryLess<Subscription>);
    subscriptions.insert(at, std::move(subscription));
}

} // namespace engine
