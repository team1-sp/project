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
    : subscribers_(types.events().size())
    , droppedByType_(types.events().size(), 0) {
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

SubscriptionId EventBus::subscribe(const EventTypeInfo& type, SystemId system, std::uint32_t rank,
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
    const SubscriptionId id{subscription.order};
    if (dispatching_) {
        // The subscribers of a dispatch point are fixed while it runs.
        pending_.push_back(PendingSubscription{type.index, std::move(subscription)});
        return id;
    }
    add(type.index, std::move(subscription));
    return id;
}

bool EventBus::unsubscribe(SystemId system, SubscriptionId id) {
    const auto order = static_cast<std::uint64_t>(id);
    const auto isIt = [system, order](const Subscription& subscription) {
        return subscription.order == order && subscription.system == system;
    };
    const bool active = std::any_of(subscribers_.begin(), subscribers_.end(),
                                    [&isIt](const std::vector<Subscription>& type) {
                                        return std::any_of(type.begin(), type.end(), isIt);
                                    });
    const bool waiting =
        std::any_of(pending_.begin(), pending_.end(), [&isIt](const PendingSubscription& pending) {
            return isIt(pending.subscription);
        });
    if ((!active && !waiting) || std::find(ended_.begin(), ended_.end(), order) != ended_.end()) {
        return false;
    }
    if (dispatching_) {
        // The running handler may be the one that ends, so it must stay alive until the dispatch
        // is over; the subscribers of the dispatch point are fixed anyway.
        ended_.push_back(order);
    } else {
        removeSubscription(order);
    }
    return true;
}

void EventBus::dispatch(Receivers& receivers, Tick tick) {
    if (queue_.events.empty()) {
        return;
    }
    // Take the queue first: every event leaves it before it is delivered (srs.fr.2.82), and the
    // events handlers publish now collect in deferred_ for the next dispatch point.
    std::swap(batch_, queue_);
    dispatching_ = true;
    if (limitTick_ != tick) {
        startLimit(tick);
    }
    // finishDispatch() allocates, so it is not run from a destructor (it could throw during
    // unwinding); a handler's exception still leaves the bus ready for the next dispatch.
    try {
        for (const Queued& event : batch_.events) {
            if (dispatchedInTick_ == maxDispatchedPerTick) {
                ++droppedInTick_;
                ++droppedByType_[event.typeIndex];
                for (IEventObserver* observer : observers_) {
                    observer->onDropped(event.info, DropReason::Limit);
                }
                continue;
            }
            ++dispatchedInTick_;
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
    for (const std::uint64_t order : ended_) {
        removeSubscription(order);
    }
    ended_.clear();
}

void EventBus::startLimit(Tick tick) {
    limitTick_ = tick;
    dispatchedInTick_ = 0;
    droppedInTick_ = 0;
    std::fill(droppedByType_.begin(), droppedByType_.end(), 0);
}

std::optional<EventBus::LimitDrops> EventBus::takeLimitDrops() {
    if (droppedInTick_ == 0) {
        return std::nullopt;
    }
    const auto most = std::max_element(droppedByType_.begin(), droppedByType_.end());
    const LimitDrops drops{*limitTick_, droppedInTick_,
                           static_cast<std::uint32_t>(most - droppedByType_.begin()), *most};
    droppedInTick_ = 0;
    std::fill(droppedByType_.begin(), droppedByType_.end(), 0);
    return drops;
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
    startLimit(0);
    limitTick_.reset();
    for (std::vector<Subscription>& subscriptions : subscribers_) {
        for (Subscription& subscription : subscriptions) {
            subscription.after = EventSeq{0};
        }
    }
}

void EventBus::removeSubscription(std::uint64_t order) {
    for (std::vector<Subscription>& subscriptions : subscribers_) {
        std::erase_if(subscriptions, [order](const Subscription& subscription) {
            return subscription.order == order;
        });
    }
}

void EventBus::add(std::uint32_t typeIndex, Subscription subscription) {
    std::vector<Subscription>& subscriptions = subscribers_[typeIndex];
    const auto at = std::upper_bound(subscriptions.begin(), subscriptions.end(), subscription,
                                     deliveryLess<Subscription>);
    subscriptions.insert(at, std::move(subscription));
}

} // namespace engine
