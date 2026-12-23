#pragma once

#include <concepts>
#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/logging.hpp"
#include "engine/core/run_error.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/component_pool.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/entity_table.hpp"
#include "engine/ecs/event_bus.hpp"
#include "engine/ecs/field_write_observer.hpp"
#include "engine/ecs/gameplay_random.hpp"
#include "engine/ecs/missing_component.hpp"
#include "engine/ecs/query.hpp"
#include "engine/ecs/type_id.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world_observer.hpp"

namespace engine {

class CommandBuffer;
class SystemContext;
class SystemScheduler;

// Who asks for a change of the World: a system, or a part of the Engine when no system does
// (srs.fr.8.18).
struct Requester {
    std::string_view name = "Engine";
    bool isSystem = false;
};

// Everything one simulation holds: its entities and their components (design/ecs-api-design.md
// §3, §5). A process may hold several Worlds that share one finalized TypeRegistry; nothing in a
// World is global or shared (D-23).
//
// The calls below change the World at once. They are for scene loading, the Editor and tests;
// systems record structural changes in a CommandBuffer instead, which applies them at the end of
// the tick phase (§9, srs.fr.2.117). Every failed precondition (a stale handle, an ID in use, an
// unregistered type, a missing or duplicate component, a parent that would make a cycle) throws
// engine::RunError (D-29, srs.fr.1.11), in every build.
class World {
public:
    // `types` must be finalized and must outlive the World. The World makes one pool per type.
    explicit World(const TypeRegistry& types);
    World(const World&) = delete;
    World& operator=(const World&) = delete;
    World(World&&) = delete;
    World& operator=(World&&) = delete;
    ~World();

    [[nodiscard]] const TypeRegistry& types() const { return *types_; }

    // Empties the World and gives it another finalized registry (srs.fr.2.41): the Editor's
    // reload of project-script types after a rebuild. Every entity, component, kept placeholder,
    // system, group, event and subscription goes; the pools of the new registry's types and an
    // empty scheduler take their place, and runtime IDs and the random sequence start again.
    // Observers and the log sink stay. The caller saves what it keeps (the open scene) before
    // and loads it back after, and adds its systems again. Refused during a query. `types` must
    // outlive the World; the old registry may be destroyed once this returns.
    void reset(const TypeRegistry& types);

    // --- Entities (srs.fr.2.1 to 2.5) ---

    // Creates an entity with the next runtime ID (srs.fr.2.64) and its built-in components:
    // an empty name, enabled, tag Untagged, layer Default, no parent.
    Entity createEntity();
    // Creates an entity with a given ID: an Editor-range ID that no loaded entity uses (scene
    // loading, the Editor), or a runtime ID from allocateRuntimeId() that no entity has used.
    Entity createEntity(EntityId id);
    // Destroys the entity and all of its descendants (srs.fr.2.4). Observers hear about each of
    // them, in depth-first order, before any component is removed. Afterwards every component
    // field that refers to one of them holds noEntity (srs.fr.2.45, D-18); command playback does
    // the same.
    void destroyEntity(Entity e);
    [[nodiscard]] bool isAlive(Entity e) const { return entities_.isAlive(e); }
    [[nodiscard]] std::optional<Entity> find(EntityId id) const { return entities_.find(id); }
    [[nodiscard]] EntityId idOf(Entity e) const;
    // Reserves the next runtime ID, for a loader that must know an entity's ID before creating
    // it, such as on an ID collision (srs.fr.2.65). It is never given out again in this run.
    EntityId allocateRuntimeId() { return entities_.allocateRuntimeId(); }
    // Live entities, including ones a CommandBuffer has created but not played back yet.
    [[nodiscard]] std::size_t entityCount() const { return entities_.aliveCount(); }

    // The entity enabled flag (srs.fr.2.5). Changing it is not a structural change: the flag
    // changes at once and observers are told, and queries see the change from the next query
    // on, never in the middle of one (srs.fr.2.117). It affects only this entity, not its
    // descendants (DEC-48.1). Queries skip disabled entities (srs.fr.2.15).
    void setEnabled(Entity e, bool enabled);
    [[nodiscard]] bool isEnabled(Entity e) const;

    // Makes `child` the last child of `parent`, or a root when `parent` is nullEntity (srs.fr.2.5).
    // Refused when `parent` is `child` itself or one of its descendants.
    void setParent(Entity child, Entity parent);
    // Places `child` just before `before` among `parent`'s children, or among the roots when
    // `parent` is nullEntity; last when `before` is nullEntity. It also reorders an entity that is
    // already there (the Hierarchy's drag and drop, srs.fr.18.18). Refused like setParent(), and
    // when `before` is `child` or not another child of `parent` (another root).
    void setParent(Entity child, Entity parent, Entity before);
    // setParent() for an entity that already has its place in the world: its Position is computed
    // again so that its world position, rotation and scale stay the same (srs.fr.3.41, 3.45). The
    // Position gets no pending-write mark. Refused like setParent(), and when the new local scale
    // would be below minScale (canKeepScaleUnder(), srs.fr.3.45). Logs a warning when the entity's
    // world shape starts or stops being approximated (srs.fr.3.43). Loading and copying use
    // setParent(), which keeps the Position relative to the parent. An entity without a Position
    // has nothing to keep.
    void reparent(Entity child, Entity parent, Entity before = nullEntity);

    // The roots have an order of their own, which scene files keep (DEC-89.1): a new entity, or
    // one that becomes a root, comes after every other root. rootOrder() is the sort key of that
    // order; it is meaningful only between roots.
    [[nodiscard]] std::uint64_t rootOrder(Entity e) const;
    // The roots in root order.
    [[nodiscard]] std::vector<Entity> roots() const;

    // --- Components (srs.fr.2.6 to 2.12) ---

    // Adds a component of a registered type (srs.fr.2.6); an entity has at most one of each type
    // (srs.fr.2.10), so adding a second is refused. A new component is enabled. Every entity
    // already has the built-in components.
    template <ComponentType T>
    T& add(Entity e, T value = T{});
    // Removes a component (srs.fr.2.7). The built-in components cannot be removed.
    template <ComponentType T>
    void remove(Entity e);

    template <ComponentType T>
    [[nodiscard]] bool has(Entity e) const {
        checkAlive(e, "World::has");
        return typedPool<T>("World::has").contains(e);
    }

    // Read access (srs.fr.2.8). Null when the entity has no such component.
    template <ComponentType T>
    [[nodiscard]] const T* tryGet(Entity e) const {
        checkAlive(e, "World::tryGet");
        return typedPool<T>("World::tryGet").tryGet(e);
    }

    // Write access (srs.fr.2.9). The Hierarchy component is read-only here: setParent() keeps its
    // links consistent.
    template <ComponentType T>
        requires(!std::same_as<T, HierarchyComponent>)
    [[nodiscard]] T* tryGet(Entity e) {
        return const_cast<T*>(std::as_const(*this).tryGet<T>(e));
    }

    template <ComponentType T>
    [[nodiscard]] const T& get(Entity e) const {
        const T* component = tryGet<T>(e);
        if (component == nullptr) {
            throw RunError("World::get: " + text(e) + " has no " + std::string(T::typeName) +
                           " component");
        }
        return *component;
    }

    template <ComponentType T>
        requires(!std::same_as<T, HierarchyComponent>)
    [[nodiscard]] T& get(Entity e) {
        return const_cast<T&>(std::as_const(*this).get<T>(e));
    }

    // The component enabled flag (srs.fr.2.11). Position, Velocity and the built-in components
    // have none, and setting it on them is refused. Queries skip a disabled component at once.
    template <ComponentType T>
    void setComponentEnabled(Entity e, bool enabled);
    template <ComponentType T>
    [[nodiscard]] bool isComponentEnabled(Entity e) const;

    // Pending-write marks of Position and Velocity (D-27, srs.fr.3.21): a system's non-const
    // access sets one (SystemContext does it); PhysicsSyncIn applies the write and clears it;
    // PhysicsSyncOut skips a marked component (srs.fr.3.48). Direct World::get() calls (spawn
    // code, tests) do not mark; call markWritten() when such a change must reach the body.
    // For a type that does not track writes these do nothing and hasPendingWrite() is false.
    template <ComponentType T>
    void markWritten(Entity e) {
        checkAlive(e, "World::markWritten");
        typedPool<T>("World::markWritten").markWritten(e);
        if constexpr (std::same_as<T, PositionComponent>) {
            noteMoved(e);
        }
    }
    // Tells the observers about every entity with children whose Position was marked written,
    // added or removed since the last call (srs.fr.3.50, IWorldObserver::onAncestorMoved). The
    // scheduler calls it after every system, handler and playback; code that edits a running
    // World between ticks calls it after its edit.
    void settleMoves();
    template <ComponentType T>
    [[nodiscard]] bool hasPendingWrite(Entity e) const {
        checkAlive(e, "World::hasPendingWrite");
        return typedPool<T>("World::hasPendingWrite").hasPendingWrite(e);
    }
    template <ComponentType T>
    void clearPendingWrite(Entity e) {
        checkAlive(e, "World::clearPendingWrite");
        typedPool<T>("World::clearPendingWrite").clearPendingWrite(e);
    }

    // Read-only view of a type's storage, in ascending EntityId, for code that reads every
    // component of a type, such as telemetry and scene saving (§12).
    template <ComponentType T>
    [[nodiscard]] const ComponentPool<T>& pool() const {
        return typedPool<T>("World::pool");
    }
    // The same, by type ID; null for a type that is not registered.
    [[nodiscard]] const IComponentPool* pool(TypeId type) const;
    // Calls `fn` for each component of `e` with the type's description and the component's raw
    // memory: the built-in components in registration order, then the others in the entity's
    // component order (the Inspector, scene saving).
    void
    forEachComponent(Entity e,
                     const std::function<void(const ComponentTypeInfo&, const void*)>& fn) const;

    // The same component calls by type ID, for code that knows types only at run time: scene
    // files and the Inspector. Refused like their typed forms. addComponent() adds T{} and
    // returns its raw memory, for readField() and writeField(); component() is null when the
    // entity has none. The Hierarchy component cannot be changed this way.
    void* addComponent(Entity e, TypeId type);
    // Removes a component like remove<T>(); refused for a built-in or missing component.
    void removeComponent(Entity e, TypeId type);
    [[nodiscard]] const void* component(Entity e, TypeId type) const;
    [[nodiscard]] void* component(Entity e, TypeId type);
    void setComponentEnabled(Entity e, TypeId type, bool enabled);
    [[nodiscard]] bool isComponentEnabled(Entity e, TypeId type) const;

    // srs.fr.3.35: adds what a `type` component needs beside it and `e` lacks, with default
    // values, and what those need in turn; where one of several types will do (a RigidBody's
    // collider), the first. Logs one Info message that names them and returns their types in the
    // order added. Component add commands and the Editor call it; add() and addComponent() don't,
    // so spawn code and scene loading can add an entity's components in any order.
    std::vector<TypeId> addRequiredComponents(Entity e, TypeId type);

    // The order of an entity's components that are not built in, as the Inspector shows them and
    // scene files keep them (srs.fr.22.16, DEC-99.1): registration order of the types until
    // setComponentOrder() gives another; a component added later comes last. Queries and systems
    // ignore it.
    [[nodiscard]] std::vector<TypeId> componentOrder(Entity e) const;
    // Sets that order. Types the entity does not have are ignored, and components left out keep
    // their place after the ones named.
    void setComponentOrder(Entity e, std::span<const TypeId> order);

    // Components of types that are not registered, kept as their serialized data (srs.fr.2.22,
    // 2.101): no system or query sees them, saving writes them back unchanged, and they go
    // with their entity.
    void addMissingComponent(Entity e, MissingComponent component);
    [[nodiscard]] std::span<const MissingComponent> missingComponents(Entity e) const;

    // --- Queries (srs.fr.2.18, design/ecs-api-design.md §7) ---

    // Calls `fn` for every enabled entity that has all of `Ts`, each of them enabled, in ascending
    // EntityId (coding standard rule 6). `fn` takes the components in the order of `Ts`, optionally
    // preceded by the Entity; a `const T` is passed as `const T&`. Disabled entities are skipped,
    // their Position and Velocity too (srs.fr.2.15). No structural change can happen while the
    // query runs: a direct structural World call from inside it is refused. This form checks no
    // system declaration; systems query through SystemContext::each().
    template <typename... Ts, typename Fn>
    void each(Fn&& fn) {
        eachFiltered<Ts...>(EntityFilter{}, std::forward<Fn>(fn));
    }
    // The same, only for entities with the filter's tag and layer (srs.fr.2.57).
    template <typename... Ts, typename Fn>
    void eachFiltered(const EntityFilter& filter, Fn&& fn);
    // world.query<PositionComponent>().withTag(tag).withLayer(2).each(fn)
    template <typename... Ts>
    [[nodiscard]] Query<World, Ts...> query() {
        return Query<World, Ts...>(*this);
    }

    // Singletons (D-16): the component of the one entity that has a T. Refused unless exactly one
    // entity has one.
    template <ComponentType T>
    [[nodiscard]] const T& single() const;
    template <ComponentType T>
        requires(!std::same_as<T, HierarchyComponent>)
    [[nodiscard]] T& single() {
        return const_cast<T&>(std::as_const(*this).single<T>());
    }
    // Creates a runtime entity that holds `value`, for world-level data such as the input state.
    template <ComponentType T>
    Entity createSingleton(T value = T{});

    // --- Systems (srs.fr.2.13 to 2.17) ---

    [[nodiscard]] SystemScheduler& systems() { return *systems_; }
    [[nodiscard]] const SystemScheduler& systems() const { return *systems_; }

    // --- Events (srs.fr.2.46 to 2.47) ---

    // Systems publish and subscribe through their SystemContext; the scheduler dispatches the
    // queue at the end of every tick phase (event bus design).
    [[nodiscard]] EventBus& events() { return events_; }
    [[nodiscard]] const EventBus& events() const { return events_; }

    // --- Runs ---

    // Starts a run: runtime IDs start again at their first value, so runs of the same content
    // give the same IDs (srs.fr.2.64), the gameplay random number generator starts the sequence
    // of the run's seed (srs.fr.7.5), and event sequence numbers start at 1 again (srs.fr.2.47);
    // events still queued from an earlier run are discarded. Refused while an entity with a
    // runtime ID is alive, because its ID would be given out again (srs.fr.2.2).
    void beginRun(std::uint64_t seed = 0);
    // How many runs were begun: code outside the simulation, such as the renderer, sees by it
    // that a new run started.
    [[nodiscard]] std::uint64_t runCount() const { return runCount_; }

    // --- Observers and warnings ---

    // Observers are told in the order they were added. They are not owned; one that goes
    // before the World removes itself first.
    void addObserver(IWorldObserver& observer) { observers_.push_back(&observer); }
    void removeObserver(IWorldObserver& observer) { std::erase(observers_, &observer); }
    // Told about the field writes of event handlers (srs.fr.8.19). Not owned.
    void addFieldWriteObserver(IFieldWriteObserver& observer) {
        fieldWriteObservers_.push_back(&observer);
    }
    void removeFieldWriteObserver(IFieldWriteObserver& observer) {
        std::erase(fieldWriteObservers_, &observer);
    }
    // Who asked for the change an observer is being told about: the running system or handler's
    // system, at command playback the system that recorded the command, otherwise the part of the
    // Engine named by a RequesterScope.
    [[nodiscard]] const Requester& requester() const { return requester_; }
    // Where warnings go, such as a skipped command at playback. Without a sink they are written
    // to the standard error output. The sink is not owned.
    void setLogSink(ILogSink* sink) { logSink_ = sink; }
    // Writes a warning about entity `id` to the log sink, such as a scene loader's.
    void warn(std::string message, EntityId id);

private:
    friend class CommandBuffer;
    friend class RequesterScope;
    friend class SystemContext;
    friend class SystemScheduler;

    // Writes an error of tick `tick` to the log sink, or to the standard error output.
    void logError(std::string message, Tick tick);
    // The same for an error about one entity.
    void logError(std::string message, EntityId id);
    // A component on `e` whose needs are met now but would not be without `type`, if there is one.
    [[nodiscard]] const ComponentTypeInfo* componentNeeding(Entity e, TypeId type) const;

    template <ComponentType T>
    [[nodiscard]] const ComponentTypeInfo& infoOf(std::string_view operation) const {
        const ComponentTypeInfo* info = types_->find<T>();
        if (info == nullptr) {
            throw RunError(std::string(operation) + ": component type " + std::string(T::typeName) +
                           " is not registered");
        }
        return *info;
    }

    template <ComponentType T>
    [[nodiscard]] const ComponentPool<T>& typedPool(std::string_view operation) const {
        return static_cast<const ComponentPool<T>&>(*pools_[infoOf<T>(operation).index]);
    }

    template <ComponentType T>
    [[nodiscard]] ComponentPool<T>& typedPool(std::string_view operation) {
        return const_cast<ComponentPool<T>&>(std::as_const(*this).typedPool<T>(operation));
    }

    void checkAlive(Entity e, std::string_view operation) const;
    [[nodiscard]] const ComponentTypeInfo& typeInfo(TypeId type, std::string_view operation) const;
    void checkNewId(EntityId id, std::string_view operation) const;
    // Structural changes are refused while a query runs (§7 rule 4).
    void checkNotQuerying(std::string_view operation) const;
    // Makes enabled-flag changes visible to queries; called when an outermost query starts.
    void applyPendingEnables();
    // "entity <id>" for messages; `e` must be alive.
    [[nodiscard]] std::string text(Entity e) const;
    void notifyCreated(Entity e, EntityId id);
    void notifyAdded(Entity e, TypeId type);
    void notifyRemoved(Entity e, TypeId type);
    // Remembers `e` for settleMoves() when it has children.
    void noteMoved(Entity e);

    // An entity created by a CommandBuffer: handle and ID now, components at playback (D-5).
    Entity reserveEntity();
    void addBuiltIns(Entity e, EntityId id);
    // Destroys `root` and its descendants without sorting the pools (the caller sorts).
    void destroyTree(Entity root);
    // Frees the slot of an entity that was created and destroyed in one playback and never got
    // components; nobody is told about it (§9), but copies of its ID are cleared like others.
    void releaseUnplayed(Entity e);
    // Sets every component field that refers to an entity destroyed since the last call to
    // noEntity (srs.fr.2.45, D-18). Walks only the types with EntityId fields.
    void clearReferences();
    // Why `child` cannot get `parent`, or nothing when it can.
    [[nodiscard]] std::optional<std::string> parentProblem(Entity child, Entity parent) const;
    // What to log when canKeepScaleUnder() refuses a reparent (srs.fr.3.45).
    [[nodiscard]] static std::string scaleProblem(EntityId child);
    // Moves `child` under `parent` (or to the roots); parentProblem() must have found nothing.
    void link(Entity child, Entity parent);
    // Inserts the unlinked `child` under `parent` before its child `before` (null: last).
    void insertChild(Entity child, Entity parent, Entity before);
    void unlink(Entity child);
    // Puts `e` after every other root in root order.
    void appendToRoots(Entity e);
    [[nodiscard]] Entity linked(EntityId id) const;
    [[nodiscard]] HierarchyComponent& hierarchyOf(Entity e);
    void collectSubtree(Entity root);
    void sortPools();

    template <EcsType E>
    [[nodiscard]] const EventTypeInfo& eventInfoOf(std::string_view operation) const {
        const EventTypeInfo* info = types_->findEvent<E>();
        if (info == nullptr) {
            throw RunError(std::string(operation) + ": event type " + std::string(E::typeName) +
                           " is not registered");
        }
        return *info;
    }

    const TypeRegistry* types_;
    EntityTable entities_;
    std::vector<std::unique_ptr<IComponentPool>> pools_; // by type index
    ComponentPool<HierarchyComponent>* hierarchies_ = nullptr;
    std::vector<IWorldObserver*> observers_;
    std::vector<IFieldWriteObserver*> fieldWriteObservers_;
    Requester requester_;
    const HandlerRun* handler_ = nullptr; // the event handler that runs now, set by the scheduler
    ILogSink* logSink_ = nullptr;
    // Scratch buffers of destroyTree(), kept so that destroying allocates nothing once warm.
    std::vector<Entity> subtree_;
    std::vector<Entity> pending_;
    // Entities whose enabled flag changed since the last query started (srs.fr.2.117).
    std::vector<Entity> pendingEnables_;
    std::size_t queryDepth_ = 0;
    std::uint64_t runCount_ = 0;
    std::vector<Entity> moved_; // since the last settleMoves()
    // The root order key of each entity slot (rootOrder()), and the last key given.
    std::vector<std::uint64_t> rootOrder_;
    std::uint64_t lastRootOrder_ = 0;
    GameplayRandom random_;
    // IDs of the entities destroyed since the last clearReferences().
    std::vector<EntityId> destroyed_;
    EventBus events_;
    std::unique_ptr<SystemScheduler> systems_;
    std::map<EntityId, std::vector<MissingComponent>> missing_;
    // Component orders set with setComponentOrder(); an entity without one uses registration
    // order, and a component added since comes last.
    std::map<EntityId, std::vector<TypeId>> componentOrders_;
};

// Names who asks for the World's changes while it exists, then restores the earlier requester. The
// scheduler and command playback name the systems; other Engine code that changes a running World,
// such as scene loading, names itself. `requester.name` must outlive the scope.
class RequesterScope {
public:
    RequesterScope(World& world, const Requester& requester)
        : world_(world)
        , earlier_(world.requester_) {
        world_.requester_ = requester;
    }
    ~RequesterScope() { world_.requester_ = earlier_; }
    RequesterScope(const RequesterScope&) = delete;
    RequesterScope& operator=(const RequesterScope&) = delete;
    RequesterScope(RequesterScope&&) = delete;
    RequesterScope& operator=(RequesterScope&&) = delete;

private:
    World& world_;
    Requester earlier_;
};

// --- templates ---

template <typename... Ts, typename Fn>
void World::eachFiltered(const EntityFilter& filter, Fn&& fn) {
    static_assert(sizeof...(Ts) > 0, "a query names at least one component type");
    if (queryDepth_ == 0) {
        applyPendingEnables();
    }
    const std::tuple<ComponentPool<std::remove_const_t<Ts>>*...> pools{
        &typedPool<std::remove_const_t<Ts>>("World::each")...};
    // Every entity has an EntityInfo.
    const ComponentPool<EntityInfoComponent>* infos =
        filter.isEmpty() ? nullptr : &typedPool<EntityInfoComponent>("World::query");
    // The smallest pool drives the loop; every pool is in ascending EntityId (D-3).
    const IComponentPool* driver = nullptr;
    std::apply(
        [&driver](const auto*... pool) {
            ((driver = (driver == nullptr || pool->size() < driver->size()) ? pool : driver), ...);
        },
        pools);
    struct DepthGuard {
        std::size_t& depth;
        ~DepthGuard() { --depth; }
    } guard{++queryDepth_};
    const std::size_t count = driver->size();
    for (std::size_t pos = 0; pos < count; ++pos) {
        const Entity e = driver->entityAt(pos);
        if (!entities_.isQueryEnabled(e)) {
            continue;
        }
        const bool matches = std::apply(
            [e](const auto*... pool) { return (pool->containsEnabled(e) && ...); }, pools);
        if (!matches || (infos != nullptr && !filter.matches(*infos->tryGet(e)))) {
            continue;
        }
        std::apply(
            [&fn, e](auto*... pool) {
                if constexpr (std::is_invocable_v<Fn&, Entity, Ts&...>) {
                    fn(e, *pool->tryGet(e)...);
                } else {
                    fn(*pool->tryGet(e)...);
                }
            },
            pools);
    }
}

template <ComponentType T>
const T& World::single() const {
    const ComponentPool<T>& components = typedPool<T>("World::single");
    if (components.size() != 1) {
        throw RunError("World::single: " + std::to_string(components.size()) + " entities have a " +
                       std::string(T::typeName) + " component, not exactly one");
    }
    return components.componentAt(0);
}

template <ComponentType T>
Entity World::createSingleton(T value) {
    const Entity e = createEntity();
    add(e, std::move(value));
    return e;
}

template <ComponentType T>
T& World::add(Entity e, T value) {
    checkNotQuerying("World::add");
    checkAlive(e, "World::add");
    const ComponentTypeInfo& info = infoOf<T>("World::add");
    ComponentPool<T>& components = typedPool<T>("World::add");
    if (components.contains(e)) {
        throw RunError("World::add: " + text(e) + " already has a " + info.name + " component");
    }
    components.add(e, entities_.idOf(e), std::move(value));
    components.sortIfDirty();
    notifyAdded(e, info.id);
    return *components.tryGet(e);
}

template <ComponentType T>
void World::remove(Entity e) {
    checkNotQuerying("World::remove");
    checkAlive(e, "World::remove");
    const ComponentTypeInfo& info = infoOf<T>("World::remove");
    if (info.builtIn) {
        throw RunError("World::remove: " + info.name + " is a built-in component");
    }
    ComponentPool<T>& components = typedPool<T>("World::remove");
    if (!components.removeIfPresent(e)) {
        throw RunError("World::remove: " + text(e) + " has no " + info.name + " component");
    }
    components.sortIfDirty();
    notifyRemoved(e, info.id);
}

template <ComponentType T>
void World::setComponentEnabled(Entity e, bool enabled) {
    checkAlive(e, "World::setComponentEnabled");
    const ComponentTypeInfo& info = infoOf<T>("World::setComponentEnabled");
    if (info.alwaysEnabled) {
        throw RunError("World::setComponentEnabled: " + info.name +
                       " has no enabled flag of its own");
    }
    ComponentPool<T>& components = typedPool<T>("World::setComponentEnabled");
    if (!components.contains(e)) {
        throw RunError("World::setComponentEnabled: " + text(e) + " has no " + info.name +
                       " component");
    }
    components.setEnabled(e, enabled);
}

template <ComponentType T>
bool World::isComponentEnabled(Entity e) const {
    checkAlive(e, "World::isComponentEnabled");
    const ComponentPool<T>& components = typedPool<T>("World::isComponentEnabled");
    if (!components.contains(e)) {
        throw RunError("World::isComponentEnabled: " + text(e) + " has no " +
                       std::string(T::typeName) + " component");
    }
    return components.containsEnabled(e);
}

} // namespace engine
