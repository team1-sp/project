# PB-010.2 (companion) — Event Bus Design

Built in US-2.8 (DEC-50.1); §11 lists what is built. SRS numbers follow the final SRS A (2026-11-14).

## 1. What the SRS fixes

| Rule | SRS |
| --- | --- |
| Systems publish typed events and subscribe to the types they handle | 2.45 |
| Each event gets a sequence number (publication order) and its publication tick, is queued, and is dispatched **at the end of the tick phase in which it was published** | 2.46 |
| Delivery: events in sequence order; each event to its subscribers in **system run order**; several callbacks of one system in subscription order | 2.46 |
| Every event type has a semantic description that declares its payload fields | 2.47, 2.82 |
| Handlers finish before the next phase starts, so later phases see their changes | 2.75 |
| An event published by a handler during a dispatch waits for the **next** dispatch point and keeps its publication tick; after the last phase that is the end of the first phase of the next tick | 2.76 |
| A subscriber receives only events published after it subscribed | 2.77 |
| At most **10,000 dispatched events per tick** (deferred events count first); after the limit every event reaching a dispatch point that tick is dropped with reason "limit"; one error per tick names the type with most drops | 2.78 |
| Telemetry records each event once at publication, then its final status | 2.79 |
| States: published → queued → dispatched \| dropped; removed from the queue before delivery | 2.81 |
| At run end, queued events are dropped with reason "run ended" and written to telemetry before the file closes | 2.99 |
| A disabled system or group receives nothing; an event whose subscribers are all disabled is still "dispatched" | 2.113 |
| Subscribing or unsubscribing during a dispatch takes effect after that dispatch point | 2.114 |
| Events are delivered even if an entity they name is gone; entities whose destruction was requested in this phase are still found by this phase's handlers | 2.115, 2.116 |

## 2. Design choices

| # | Choice | Why |
| --- | --- | --- |
| E-1 | Subscribers are **systems only**. A handler is a member function of the subscribing system and runs with an **`EventContext`** wrapping that system's `SystemContext` (same access rules, same phase `CommandBuffer`, but only `const` component references so field writes go through `set()`) | 2.46 and 2.113 speak of systems; keeps the access check (D-11) complete and enforces srs.fr.8.19 at compile time |
| E-2 | Engine modules that are not systems may **publish** but not subscribe; telemetry watches through an **observer**, not a subscription. `Collision` is published by the `PhysicsSyncOut` system (DEC-041) | Telemetry must see every event, including dropped ones (2.79) |
| E-3 | `publish<E>` and `subscribe<E>` must be declared in `describe()` (`publishes<…>`, `subscribes<…>`); violations stop the run like other access violations | Extends D-11; gives the Semantic Graph `publishes`/`handles` edges |
| E-4 | Event payloads use the component reflection and the same managed/unmanaged rule (D-14). Entity fields are `EntityId` (D-2) | One reflection system; 2.82 needs list payloads |
| E-5 | Storage: one typed buffer per event type plus one ordered queue of `{seq, type index, slot}` | No per-event heap allocation after warm-up for unmanaged events (coding rule 7) |

E-1…E-5 were not asked separately; they follow from the SRS and from D-2, D-11 and D-14. Review them in PB-010.3.

## 3. Event types

```cpp
struct CollisionEvent {                       // published by the PhysicsSyncOut system (DEC-041)
    static constexpr std::string_view typeName = "Collision";
    EntityId a = noEntity;                    // the lower EntityId
    EntityId b = noEntity;
    CollisionPhase phase = CollisionPhase::Begin; // registered enum: Begin, End
    bool sensor = false;                      // a sensor overlap, not a contact
    std::uint32_t colliderPairs = 0;          // bit set of collider pairs (DEC-55.1)
};                                            // as built in US-3.3: engine/ecs/physics_components.hpp

struct ItemCollectedEvent {
    static constexpr std::string_view typeName = "ItemCollected";
    EntityId collector = noEntity;            // the Player
    EntityId item = noEntity;                 // the Collectible entity
    AssetId itemId{};                         // srs.fr.2.83
};

struct UnlockFailedEvent {                    // managed: holds a copy of the Inventory (Phase 1: FixedArray<AssetId, 8>)
    static constexpr std::string_view typeName = "UnlockFailed";
    EntityId player = noEntity;
    EntityId unlockable = noEntity;
    AssetId requiredItem{};
    std::vector<AssetId> inventory;           // captured from the state the decision used (2.82)
};

void registerGameplayEvents(TypeRegistry& types) {
    types.event<UnlockFailedEvent>()
        .describe("A player tried to unlock an Unlockable without holding its required item.")
        .field("player", &UnlockFailedEvent::player, Unit::None, "Entity that tried")
        .field("unlockable", &UnlockFailedEvent::unlockable, Unit::None, "Entity that stayed locked")
        .field("requiredItem", &UnlockFailedEvent::requiredItem, Unit::None, "Item it needs")
        .field("inventory", &UnlockFailedEvent::inventory, Unit::None, "Player's items at the attempt");
}
```

The struct is the **payload**; the bus adds the envelope:

```cpp
using Tick = std::uint64_t;                   // engine/core; tick numbers start at 0
enum class EventSeq : std::uint64_t {};       // per run, starts at 1, publication order

struct EventInfo {
    EventSeq seq;
    Tick publishedTick;                       // 2.46, 2.47
    TickPhase publishedPhase;
    TypeId type;
    PublisherId publisher;                    // system name, e.g. "PhysicsSyncOut", or engine module
};

enum class EventStatus : std::uint8_t { Queued, Dispatched, Dropped };
enum class DropReason : std::uint8_t { None, Limit, RunEnded };
```

## 4. Publishing and subscribing

```cpp
class CollectSystem final : public ISystem {
public:
    void describe(SystemDescription& d) const override {
        d.name("Collect")
            .purpose("Adds a touched Collectible's item to the player's Inventory and disables it (srs.fr.6.2).")
            .phase(TickPhase::GameplayRules)
            .reads<CollectibleComponent, PlayerInputComponent>()
            .writes<InventoryComponent>()
            .togglesEnabled()
            .subscribes<CollisionEvent>()
            .publishes<ItemCollectedEvent>();
    }

    void setup(SystemContext& ctx) override {
        ctx.subscribe<CollisionEvent>(&CollectSystem::onCollision);
    }

    void update(SystemContext&) override {}   // all work happens in the handler

private:
    void onCollision(const EventInfo& info, const CollisionEvent& hit, EventContext& ctx) {
        // Runs at the dispatch point of the phase that published the event (PhysicsSyncOut).
        // Disabling takes effect at once; structural changes apply at the end of that phase.
        // ...if one side is the player and the other an enabled Collectible:
        // EventContext allows only const component references, so field writes go through
        // ctx.set(e, &Component::field, value) and telemetry records every write (srs.fr.8.19).
        ctx.publish(ItemCollectedEvent{/* ... */});  // waits for the next dispatch point (2.76)
    }
};
```

- `ctx.publish(event)` returns the `EventSeq`, stamps the current tick and phase, and notifies the observers immediately (2.79).
- `ctx.subscribe<E>(&S::handler)` binds to the calling system's instance; `S` must be that system's class. It returns a `SubscriptionId`; `ctx.unsubscribe(id)` removes it. Both may be called at any time; during a dispatch they take effect after it (2.114). Ending a subscription that has ended already, or another system's, stops the run (`RunError`).
- A handler runs at the dispatch point of the phase **where the event was published**, not in the subscriber's own phase. Its timing is added to the subscriber's per-tick time (srs.fr.2.17). Its writes happen in that phase too, so the schema exports each subscription with the phases it actually runs in (`runsIn`, main document §12, D-22). For `CollectSystem` above that is `PhysicsSyncOut`, not `GameplayRules`.
- Engine modules that are not systems publish directly on the bus: `world.events().publish(PublisherId::engine(name), event)`. They declare what they publish and in which phase once, at registration: `types.enginePublisher(name, phase).publishes<E>()`. Phase 1 has none: `Collision` comes from the `PhysicsSyncOut` system. An undeclared engine publish stops the run like a system's (E-3), and the declaration feeds `runsIn`.

## 5. Bus API

```cpp
class EventBus {
public:
    static constexpr std::size_t maxDispatchedPerTick = 10'000;   // srs.fr.2.79

    template <EventType E> EventSeq publish(PublisherId from, E event);
    template <EventType E> SubscriptionId subscribe(SystemId system, Handler<E> handler);
    void unsubscribe(SubscriptionId id);

    void dispatch(Receivers& receivers, Tick tick); // end of every phase, before command playback;
                                        // the first one of a tick resets the limit counters
    std::optional<LimitDrops> takeLimitDrops(); // the scheduler logs the tick's one "limit" error
    void endRun();                      // drops everything still queued (2.99)

    void addObserver(IEventObserver& observer);
};

class IEventObserver {                  // telemetry; engine-internal
public:
    virtual ~IEventObserver() = default;
    virtual void onPublished(const EventInfo& info, const void* payload) = 0;
    virtual void onDispatched(const EventInfo& info, Tick tick) = 0;       // final status
    virtual void onDropped(const EventInfo& info, DropReason reason) = 0;  // final status
};
```

`Handler<E>` is `std::function<void(const EventInfo&, const E&, EventContext&)>`; `SystemContext::subscribe` builds it from the member-function pointer.

## 6. Dispatch algorithm

State: `queue_` (events waiting for the next dispatch point, ascending seq), `deferred_` (published by handlers during the current dispatch), `dispatchedThisTick_`, `limitReached_`, `dropsByType_`.

```
dispatch(phase):                          // after the phase's systems, before command playback
    batch = take(queue_)                  // only events published before this point
    freeze subscriber lists               // changes during the loop wait (2.114)
    for ev in batch, ascending seq:
        if limitReached_ or dispatchedThisTick_ == maxDispatchedPerTick:
            limitReached_ = true
            finalize(ev, Dropped, Limit); dropsByType_[ev.type] += 1
            continue                      // not delivered, not carried over (2.78)
        dispatchedThisTick_ += 1          // ev is already out of the queue (2.81)
        for sub in subscribers(ev.type):  // system run order, then subscription order (2.46)
            if sub's system or group is disabled: continue           // 2.113
            if sub.subscribedAfterSeq >= ev.seq: continue            // 2.77
            sub.handler(ev.info, payload(ev), contextOf(sub.system))
        finalize(ev, Dispatched, currentTick)                         // even with no receiver
    queue_ = take(deferred_)              // handler-published events: next dispatch point (2.76)
    apply pending subscribe/unsubscribe
```

- `subscribedAfterSeq` is the last sequence number published when the subscription was made.
- Events published by **systems** during `update()` go straight to `queue_` and are dispatched at the end of the same phase. Events published by **handlers** go to `deferred_`.
- The queue survives the end of a tick: events deferred during the last phase's dispatch reach the first dispatch point of the next tick, carry their old publication tick, and have the lowest sequence numbers, so they count toward the next tick's limit first (2.76, 2.78).
- `finalize` calls `IEventObserver::onDispatched` (just before the delivery) or `onDropped`.
- After the dispatch of the last phase the scheduler logs one error when the limit dropped events in the tick. It names the event type with the most dropped events; of several with as many, the one registered first.

## 7. Place in the tick

```
phase N:  systems update()  →  events.dispatch(N)  →  commands.playback()  →  phase N+1
                                 handlers run here      destroys and adds apply here
```

- Handlers of phase N still find entities whose destruction was requested in phase N, because destruction happens at playback, after dispatch (2.115, 2.116). Requests made by handlers in `PhysicsSyncOut` also apply at the end of that phase, so every CollisionEvent of the step is delivered first (2.117).
- An event that names an entity destroyed at an **earlier** phase boundary is still delivered with its `EntityId`; `ctx.find(id)` returns nothing for it (2.115).
- `PhysicsSyncOut` publishes no CollisionEvent for a body whose entity was destroyed before collision collection (2.115, srs.fr.3.58). That rule belongs to the adapter design.

## 8. Run end

`World::endRun()` calls `EventBus::endRun()`: every event in `queue_` and `deferred_` is finalized as **Dropped / RunEnded**, the observers are notified, and only then may telemetry close the file (2.99). This happens for every end reason: max ticks, objective reached, failure, stopped, error, window closed.

## 9. Telemetry records (2.79)

The telemetry observer writes one record at publication and one when the status is final. Entity IDs are found through the reflection (`EntityRef` fields), so the `entities` list needs no extra code per event type.

```json
{"type":"event","seq":118,"tick":412,"phase":"PhysicsSyncOut","name":"Collision","publisher":"PhysicsSyncOut","entities":[4294967301,4294967310],"payload":{"a":4294967301,"b":4294967310,"kind":"Begin"}}
{"type":"eventStatus","seq":118,"status":"dispatched","tick":412}
{"type":"eventStatus","seq":131,"status":"dropped","reason":"limit"}
```

The record shapes follow the `[PROPOSED]` format in `telemetry-and-events.md` and are settled with the telemetry PB item. The schema record (main document §12) lists each event type with its fields, and each system's `publishes` and `subscribes`. The Semantic Graph gets `System —publishes→ Event` and `System —handles→ Event` edges from it.

## 10. Implementation notes

- **Typed buffers** (E-5): `std::vector<E>` per event type, reused between ticks; an entry is released when its event is finalized. The global queue holds `{seq, typeIndex, slot}` in seq order, so dispatch is a linear walk. US-2.8 reaches the same goal more simply while payloads are unmanaged: each queue keeps one reused byte buffer, `publish` copies the payload in, and the handler wrapper copies it out (DEC-50.1).
- **Subscriber lists** per event type are kept sorted by (system run index, subscription order) and re-sorted when the scheduler's order changes.
- The bus is single-threaded, like the rest of the simulation.

## 11. Build phases

Following the main document §17 (about 20 % of the project is built this semester), **Phase 1** builds typed publish and subscribe with declarations (E-1, E-3), sequence numbers and publication tick, dispatch at the end of the publishing phase in system run order, handler-published events waiting for the next dispatch point (2.76), engine publishers, and the telemetry observer's publication record. **Later:** the 10,000-per-tick limit and its drop records (2.78), final-status records (2.79, 2.81), run-end drops (2.99), subscribe and unsubscribe during a dispatch (2.114), disabled-subscriber rules (2.113, these need system enable/disable) and managed payloads.

**Built in US-2.8 (DEC-50.1):** typed publish and subscribe with declarations, sequence numbers, publication tick and phase, dispatch at the end of the publishing phase in system run order, handler-published events at the next dispatch point (also across the tick boundary), only later events for a new subscriber (2.77), the disabled-subscriber rule (2.113), subscriptions made during a dispatch taking effect after it, handler times in the system timings, and `runsIn` in the schema. Engine publishers and the telemetry observer come with the first engine publisher and the telemetry story; the other **Later** items stay later.

**Built in US-8.1 (DEC-287.1):** `IEventObserver` with `onPublished(info, payload)` and `onDispatched(info, tick)`, called for an event just before its delivery, also when nobody subscribes. `EventBus::addObserver` and `removeObserver`.

**Built in US-2.15:** the limit of 10,000 dispatched events per tick (§6), `IEventObserver::onDropped` with `DropReason::Limit`, the one error per tick, and the final status of an event in the telemetry recording. Run-end drops are US-2.21.

**Built in US-2.25:** `SubscriptionId` and `ctx.unsubscribe(id)`. A subscription ended during a dispatch still receives the rest of that dispatch, also when the running handler ends its own.

## 12. Test checklist

Sequence numbers increase in publication order · dispatch at the end of the publishing phase · handler-published event waits for the next dispatch point and keeps its tick, also across the tick boundary · delivery in system run order and subscription order · subscriber gets only later events · disabled system or group receives nothing and the event is still "dispatched" · subscribe/unsubscribe during dispatch applies afterwards · limit: 10,000th dispatched, 10,001st dropped "limit", later events that tick dropped, deferred events counted first next tick, one error per tick · run end drops queued and deferred with "run ended" before telemetry closes · handler finds an entity whose destruction was requested in the same phase · undeclared publish or subscribe stops the run.
