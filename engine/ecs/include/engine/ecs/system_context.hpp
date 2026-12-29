#pragma once

#include <cstddef>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "engine/core/entity_id.hpp"
#include "engine/core/input_actions.hpp"
#include "engine/core/run_error.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/command_buffer.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/event_bus.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/gameplay_random.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_access.hpp"
#include "engine/ecs/world.hpp"

namespace engine {

class EventContext;

// A system's view of its World (design/ecs-api-design.md §10). Every call is checked against
// the system's declaration in every build (srs.fr.2.16, 2.127): a `const T` needs T in reads or
// writes, a plain `T` needs it in writes, and entity creation, destruction, enabled-flag changes
// and random draws need their flags. Systems cannot reach the World any other way, so the check
// cannot be bypassed. One context per system per World; the scheduler sets the tick.
class SystemContext {
public:
    SystemContext(World& world, const SystemAccess& access, CommandBuffer& commands)
        : world_(world)
        , access_(access)
        , commands_(commands) {}

    // Queries (srs.fr.2.18): as World::each(), after the access check of every type.
    // A non-const T of a type that tracks writes marks a pending write for each entity visited
    // (D-27), so a system declares `const T` unless it writes.
    template <typename... Ts, typename Fn>
    void each(Fn&& fn) {
        eachFiltered<Ts...>(EntityFilter{}, std::forward<Fn>(fn));
    }

    // Queries by tag and layer (srs.fr.2.57):
    // ctx.query<const PositionComponent>().withTag(tag).withLayer(2).each(fn), or .count().
    // Filtering reads EntityInfoComponent, so the system declares it in reads or writes.
    template <typename... Ts>
    [[nodiscard]] Query<SystemContext, Ts...> query() {
        return Query<SystemContext, Ts...>(*this);
    }
    template <typename... Ts, typename Fn>
    void eachFiltered(const EntityFilter& filter, Fn&& fn) {
        (check<Ts>("each"), ...);
        if (!filter.isEmpty()) {
            check<const EntityInfoComponent>("query filter");
        }
        if constexpr ((... || !std::is_const_v<Ts>)) {
            world_.eachFiltered<Ts...>(filter, [this, &fn](Entity e, Ts&... components) {
                (markIfWrite<Ts>(e), ...);
                if constexpr (std::is_invocable_v<Fn&, Entity, Ts&...>) {
                    fn(e, components...);
                } else {
                    fn(components...);
                }
            });
        } else {
            world_.eachFiltered<Ts...>(filter, std::forward<Fn>(fn));
        }
    }

    template <typename T>
    [[nodiscard]] T& single() {
        check<T>("single");
        if constexpr (std::is_const_v<T>) {
            return std::as_const(world_).single<std::remove_const_t<T>>();
        } else {
            return world_.single<T>();
        }
    }

    template <typename T>
    [[nodiscard]] T& get(Entity e) {
        check<T>("get");
        if constexpr (std::is_const_v<T>) {
            return std::as_const(world_).get<std::remove_const_t<T>>(e);
        } else {
            T& component = world_.get<T>(e);
            markIfWrite<T>(e);
            return component;
        }
    }

    template <typename T>
    [[nodiscard]] T* tryGet(Entity e) {
        check<T>("tryGet");
        if constexpr (std::is_const_v<T>) {
            return std::as_const(world_).tryGet<std::remove_const_t<T>>(e);
        } else {
            T* component = world_.tryGet<T>(e);
            if (component != nullptr) {
                markIfWrite<T>(e);
            }
            return component;
        }
    }

    // Writes one field: ctx.set(door, &UnlockableComponent::isUnlocked, true). The same as
    // assigning through get<T>(), and in an event handler telemetry also records the write with its
    // cause and its old and new values (srs.fr.8.19). Event handlers receive an EventContext, which
    // exposes only const component references, so field writes in handlers go through set(). Needs
    // T in writes().
    template <ComponentType T, typename M>
    void set(Entity e, M T::* member, const std::type_identity_t<M>& value) {
        check<T>("set");
        T& component = world_.get<T>(e);
        markIfWrite<T>(e);
        if (world_.handler_ == nullptr || world_.fieldWriteObservers_.empty()) {
            component.*member = value;
            return;
        }
        const ComponentTypeInfo& info = world_.infoOf<T>("set");
        const FieldInfo& field = fieldAt(
            info,
            static_cast<std::size_t>(reinterpret_cast<const std::byte*>(&(component.*member)) -
                                     reinterpret_cast<const std::byte*>(&component)));
        FieldValue oldValue = readField(field, &component);
        component.*member = value;
        reportWrite(e, info, field, std::move(oldValue), readField(field, &component));
    }

    // D-27, engine systems only: sets the component without a pending-write mark (PhysicsSyncOut
    // writing a body back, srs.fr.3.12, 3.13). Needs T in writesUntracked().
    template <typename T>
    void writeUntracked(Entity e, const T& value) {
        access_.checkWriteUntracked(world_.infoOf<T>("writeUntracked"), "writeUntracked");
        world_.get<T>(e) = value;
    }
    // Pending-write marks (D-27). Reading a mark needs T declared in any form; clearing it is
    // for PhysicsSyncIn, after it applied the write (srs.fr.3.11).
    template <typename T>
    [[nodiscard]] bool hasPendingWrite(Entity e) const {
        check<const T>("hasPendingWrite");
        return world_.hasPendingWrite<T>(e);
    }
    template <typename T>
    void clearPendingWrite(Entity e) {
        check<const T>("clearPendingWrite");
        world_.clearPendingWrite<T>(e);
    }

    template <typename T>
    [[nodiscard]] bool has(Entity e) const {
        check<const T>("has");
        return world_.has<std::remove_const_t<T>>(e);
    }

    template <typename T>
    void setComponentEnabled(Entity e, bool enabled) {
        check<T>("setComponentEnabled");
        world_.setComponentEnabled<T>(e, enabled);
    }

    template <typename T>
    [[nodiscard]] bool isComponentEnabled(Entity e) const {
        check<const T>("isComponentEnabled");
        return world_.isComponentEnabled<std::remove_const_t<T>>(e);
    }

    // Entity identity and state need no declaration.
    [[nodiscard]] bool isAlive(Entity e) const { return world_.isAlive(e); }
    [[nodiscard]] std::optional<Entity> find(EntityId id) const { return world_.find(id); }
    [[nodiscard]] EntityId idOf(Entity e) const { return world_.idOf(e); }
    [[nodiscard]] bool isEnabled(Entity e) const { return world_.isEnabled(e); }

    // Needs togglesEnabled(). Takes effect for queries from the next query (srs.fr.2.117).
    void setEnabled(Entity e, bool enabled) {
        access_.checkFlag(access_.togglesEnabled, "togglesEnabled()", "setEnabled");
        world_.setEnabled(e, enabled);
    }

    // Structural changes, applied at the end of the phase (§9); each command is checked.
    [[nodiscard]] CommandBuffer& commands() { return commands_; }

    // --- Events (srs.fr.2.46 to 2.47, design/ecs-event-bus-design.md §4) ---

    // Queues an event of a registered type with the next sequence number and the running tick
    // and phase (srs.fr.2.47). Published from update(), it is dispatched at the end of this
    // phase; published from a handler, at the next dispatch point (srs.fr.2.77). Needs E in
    // publishes() (E-3).
    template <EcsType E>
    EventSeq publish(const E& event) {
        const EventTypeInfo& info = world_.eventInfoOf<E>("publish");
        access_.checkPublish(info, "publish");
        return world_.events_.publish(info, &event, tick_, phase_, access_.name);
    }

    // Subscribes a member function of this system to E (E-1): it runs at the dispatch point of
    // the phase where each event was published, with an EventContext wrapping this context, for
    // the events published from now on (srs.fr.2.78) while the system runs (srs.fr.2.114). Usually
    // called in setup(). Needs E in subscribes() (E-3); S must be the system's own class.
    template <EcsType E, typename S>
    SubscriptionId subscribe(void (S::*handler)(const EventInfo&, const E&, EventContext&)) {
        static_assert(std::is_base_of_v<ISystem, S>, "handlers are member functions of a system");
        const EventTypeInfo& info = world_.eventInfoOf<E>("subscribe");
        access_.checkSubscribe(info, "subscribe");
        S* receiver = dynamic_cast<S*>(system_);
        if (receiver == nullptr) {
            throw RunError("system " + access_.name + ": subscribe to the event " + info.name +
                           " needs a member function of the system's own class");
        }
        return addSubscription(info, [receiver, handler](const EventInfo& envelope,
                                                         const void* payload, EventContext& ctx) {
            E event{};
            std::memcpy(static_cast<void*>(&event), payload, sizeof(E));
            (receiver->*handler)(envelope, event, ctx);
        });
    }

    // Ends a subscription this system made. During a dispatch, also in the handler that ends, it
    // takes effect after that dispatch (srs.fr.2.115). A subscription that ended already, or that
    // is another system's, throws RunError.
    void unsubscribe(SubscriptionId subscription);

    // The running tick (srs.fr.1.5) and the fixed step (R-5). Systems never read real time.
    [[nodiscard]] Tick tick() const { return tick_; }
    // The running tick phase: the system's own in update(), the publishing one in a handler.
    [[nodiscard]] TickPhase phase() const { return phase_; }
    // The tick's input action state (srs.fr.1.14), for the engine's InputApplication system,
    // which copies it into the InputState component. Gameplay systems read InputState instead
    // (srs.fr.6.5): a gameplay system's call, or a call outside a tick, throws RunError.
    [[nodiscard]] const InputActionState& tickInput() const {
        if (gameplay_) {
            throw RunError("system " + access_.name +
                           ": a gameplay system reads input only from the InputState component");
        }
        if (input_ == nullptr) {
            throw RunError("system " + access_.name + ": tickInput() outside a tick");
        }
        return *input_;
    }
    [[nodiscard]] static double fixedDeltaSeconds() { return engine::fixedDeltaSeconds; }

    // The gameplay random number generator (srs.fr.7.5). Needs usesRandom().
    [[nodiscard]] GameplayRandom& random() {
        access_.checkFlag(access_.usesRandom, "usesRandom()", "random");
        return world_.random_;
    }

    [[nodiscard]] std::string_view systemName() const { return access_.name; }

private:
    friend class SystemScheduler;

    // The field at a byte offset of the component; every member of a registered type is one.
    [[nodiscard]] static const FieldInfo& fieldAt(const ComponentTypeInfo& type,
                                                  std::size_t offset);
    // Tells the World's field-write observers about a write of the running handler.
    void reportWrite(Entity e, const ComponentTypeInfo& type, const FieldInfo& field,
                     FieldValue oldValue, FieldValue newValue) const;

    // Adds the subscription with the system's place in the run order.
    SubscriptionId addSubscription(const EventTypeInfo& info, EventHandler handler);

    template <typename T>
    void markIfWrite(Entity e) {
        if constexpr (!std::is_const_v<T>) {
            world_.markWritten<T>(e);
        }
    }

    template <typename T>
    void check(std::string_view operation) const {
        const ComponentTypeInfo& info = world_.infoOf<std::remove_const_t<T>>(operation);
        if constexpr (std::is_const_v<T>) {
            access_.checkRead(info, operation);
        } else {
            access_.checkWrite(info, operation);
        }
    }

    World& world_;
    const SystemAccess& access_;
    CommandBuffer& commands_;
    ISystem* system_ = nullptr; // set by the scheduler
    SystemId systemId_ = 0;
    bool gameplay_ = false;
    const InputActionState* input_ = nullptr; // the running tick's
    Tick tick_ = 0;
    TickPhase phase_ = TickPhase::InputApplication;
};

// An event handler's view of its system's World (design/ecs-event-bus-design.md E-1,
// design/ecs-api-design.md §10). It enforces the same access declarations and shares the phase's
// CommandBuffer, but exposes only const component references so handlers write component fields
// through set() and telemetry records every write (srs.fr.8.19). Implicitly constructible from
// SystemContext& so shared read/set helpers work in both update() and event handlers; never
// convertible back to SystemContext&.
class EventContext {
public:
    // NOLINTNEXTLINE(google-explicit-constructor) -- one-way view from SystemContext&
    EventContext(SystemContext& ctx) noexcept
        : ctx_(ctx) {}

    template <typename... Ts, typename Fn>
        requires(... && std::is_const_v<Ts>)
    void each(Fn&& fn) {
        ctx_.each<Ts...>(std::forward<Fn>(fn));
    }

    template <typename... Ts>
        requires(... && std::is_const_v<Ts>)
    [[nodiscard]] Query<EventContext, Ts...> query() {
        return Query<EventContext, Ts...>(*this);
    }

    template <typename... Ts, typename Fn>
        requires(... && std::is_const_v<Ts>)
    void eachFiltered(const EntityFilter& filter, Fn&& fn) {
        ctx_.eachFiltered<Ts...>(filter, std::forward<Fn>(fn));
    }

    template <typename T>
        requires std::is_const_v<T>
    [[nodiscard]] T& single() {
        return ctx_.single<T>();
    }

    template <typename T>
        requires std::is_const_v<T>
    [[nodiscard]] T& get(Entity e) {
        return ctx_.get<T>(e);
    }

    template <typename T>
        requires std::is_const_v<T>
    [[nodiscard]] T* tryGet(Entity e) {
        return ctx_.tryGet<T>(e);
    }

    template <ComponentType T, typename M>
    void set(Entity e, M T::* member, const std::type_identity_t<M>& value) {
        ctx_.set(e, member, value);
    }

    template <typename T>
    [[nodiscard]] bool has(Entity e) const {
        return ctx_.has<T>(e);
    }

    template <typename T>
    void setComponentEnabled(Entity e, bool enabled) {
        ctx_.setComponentEnabled<T>(e, enabled);
    }

    template <typename T>
    [[nodiscard]] bool isComponentEnabled(Entity e) const {
        return ctx_.isComponentEnabled<T>(e);
    }

    [[nodiscard]] bool isAlive(Entity e) const { return ctx_.isAlive(e); }
    [[nodiscard]] std::optional<Entity> find(EntityId id) const { return ctx_.find(id); }
    [[nodiscard]] EntityId idOf(Entity e) const { return ctx_.idOf(e); }
    [[nodiscard]] bool isEnabled(Entity e) const { return ctx_.isEnabled(e); }

    void setEnabled(Entity e, bool enabled) { ctx_.setEnabled(e, enabled); }

    [[nodiscard]] CommandBuffer& commands() { return ctx_.commands(); }

    template <EcsType E>
    EventSeq publish(const E& event) {
        return ctx_.publish(event);
    }

    template <EcsType E, typename S>
    SubscriptionId subscribe(void (S::*handler)(const EventInfo&, const E&, EventContext&)) {
        return ctx_.subscribe(handler);
    }

    void unsubscribe(SubscriptionId subscription) { ctx_.unsubscribe(subscription); }

    [[nodiscard]] Tick tick() const { return ctx_.tick(); }
    [[nodiscard]] TickPhase phase() const { return ctx_.phase(); }
    [[nodiscard]] static double fixedDeltaSeconds() { return SystemContext::fixedDeltaSeconds(); }

    [[nodiscard]] GameplayRandom& random() { return ctx_.random(); }

    [[nodiscard]] std::string_view systemName() const { return ctx_.systemName(); }

private:
    SystemContext& ctx_;
};

} // namespace engine
