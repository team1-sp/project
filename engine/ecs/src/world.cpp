#include "engine/ecs/world.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <utility>

#include "engine/ecs/core_components.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/transform.hpp"
#include "engine/ecs/world_transform.hpp"

namespace engine {

namespace {

std::string text(EntityId id) {
    return "entity " + std::to_string(static_cast<std::uint64_t>(id));
}

} // namespace

World::World(const TypeRegistry& types)
    : types_(&types)
    , events_(types) {
    if (!types.isFinalized()) {
        throw RunError("World: the type registry must be finalized first");
    }
    for (const ComponentTypeInfo& info : types.components()) {
        pools_.push_back(types.makePool(info));
    }
    hierarchies_ = &typedPool<HierarchyComponent>("World");
    systems_ = std::make_unique<SystemScheduler>(*this);
}

World::~World() = default;

void World::reset(const TypeRegistry& types) {
    checkNotQuerying("World::reset");
    if (!types.isFinalized()) {
        throw RunError("World::reset: the type registry must be finalized first");
    }
    // Systems first: their instances may come from a project-script library whose types go now.
    systems_.reset();
    missing_.clear();
    componentOrders_.clear();
    hierarchies_ = nullptr;
    pools_.clear();
    types_ = &types;
    entities_ = EntityTable{};
    events_.reset(types);
    subtree_.clear();
    pending_.clear();
    pendingEnables_.clear();
    rootOrder_.clear();
    lastRootOrder_ = 0;
    random_ = GameplayRandom{};
    destroyed_.clear();
    moved_.clear();
    for (const ComponentTypeInfo& info : types.components()) {
        pools_.push_back(types.makePool(info));
    }
    hierarchies_ = &typedPool<HierarchyComponent>("World::reset");
    systems_ = std::make_unique<SystemScheduler>(*this);
}

Entity World::createEntity() {
    return createEntity(allocateRuntimeId());
}

Entity World::createEntity(EntityId id) {
    checkNotQuerying("World::createEntity");
    checkNewId(id, "World::createEntity");
    const Entity e = entities_.create(id);
    addBuiltIns(e, id);
    sortPools();
    notifyCreated(e, id);
    return e;
}

void World::destroyEntity(Entity e) {
    checkNotQuerying("World::destroyEntity");
    checkAlive(e, "World::destroyEntity");
    destroyTree(e);
    clearReferences();
    sortPools();
}

EntityId World::idOf(Entity e) const {
    checkAlive(e, "World::idOf");
    return entities_.idOf(e);
}

void World::setEnabled(Entity e, bool enabled) {
    checkAlive(e, "World::setEnabled");
    if (entities_.isEnabled(e) == enabled) {
        return;
    }
    entities_.setEnabled(e, enabled);
    pendingEnables_.push_back(e);
    if (!hierarchies_->contains(e)) {
        return; // created by a CommandBuffer and not played back: observers have not heard of it
    }
    for (IWorldObserver* observer : observers_) {
        observer->onEntityEnabledChanged(e, enabled);
    }
}

bool World::isEnabled(Entity e) const {
    checkAlive(e, "World::isEnabled");
    return entities_.isEnabled(e);
}

void World::setParent(Entity child, Entity parent) {
    checkNotQuerying("World::setParent");
    if (const std::optional<std::string> problem = parentProblem(child, parent)) {
        throw RunError("World::setParent: " + *problem);
    }
    link(child, parent);
}

void World::setParent(Entity child, Entity parent, Entity before) {
    checkNotQuerying("World::setParent");
    if (const std::optional<std::string> problem = parentProblem(child, parent)) {
        throw RunError("World::setParent: " + *problem);
    }
    if (before != nullEntity) {
        const EntityId parentId = parent == nullEntity ? noEntity : entities_.idOf(parent);
        if (before == child || !entities_.isAlive(before) ||
            hierarchyOf(before).parent != parentId) {
            throw RunError("World::setParent: entity " +
                           (entities_.isAlive(before) ? text(before) : std::string("handle")) +
                           (parent == nullEntity ? " is not another root"
                                                 : " is not another child of " + text(parent)));
        }
    }
    if (parent != nullEntity) {
        unlink(child);
        insertChild(child, parent, before);
        return;
    }
    // Among the roots: renumber them in their new order, `child` just before `before`.
    unlink(child);
    std::vector<Entity> order = roots();
    order.erase(std::find(order.begin(), order.end(), child));
    order.insert(before == nullEntity ? order.end() : std::find(order.begin(), order.end(), before),
                 child);
    for (const Entity root : order) {
        rootOrder_[root.index] = ++lastRootOrder_;
    }
}

void World::reparent(Entity child, Entity parent, Entity before) {
    const bool sameParent =
        entities_.isAlive(child) &&
        hierarchyOf(child).parent == (parent == nullEntity ? noEntity : idOf(parent));
    const bool hasPosition = types_->find(typeIdOf<PositionComponent>()) != nullptr &&
                             entities_.isAlive(child) && has<PositionComponent>(child);
    if (sameParent || !hasPosition) {
        setParent(child, parent, before); // a new place among the same siblings, or no Position
        return;
    }
    if (!parentProblem(child, parent) && !canKeepScaleUnder(*this, child, parent)) {
        throw RunError("World::reparent: " + scaleProblem(entities_.idOf(child)));
    }
    const WorldTransform kept = worldTransformOf(*this, child);
    const bool wasApproximated = isShapeApproximated(*this, child);
    setParent(child, parent, before);
    const WorldTransform above =
        parent == nullEntity ? worldOrigin : worldTransformOf(*this, parent);
    get<PositionComponent>(child) = localFromWorld(above, kept);
    if (isShapeApproximated(*this, child) != wasApproximated) {
        const std::string name(get<NameComponent>(child).name.view());
        warn(text(child) + " \"" + name + "\": its world shape is " +
                 (wasApproximated ? "exact again" : "approximated") + " under its new parent",
             entities_.idOf(child));
    }
}

std::string World::scaleProblem(EntityId child) {
    return "cannot reparent entity " + std::to_string(static_cast<std::uint64_t>(child)) +
           ": its local scale would be below 0.001";
}

std::uint64_t World::rootOrder(Entity e) const {
    checkAlive(e, "World::rootOrder");
    return rootOrder_[e.index];
}

std::vector<Entity> World::roots() const {
    std::vector<Entity> result;
    const ComponentPool<HierarchyComponent>& links = *hierarchies_;
    for (std::size_t pos = 0; pos < links.size(); ++pos) {
        const Entity e = links.entityAt(pos);
        if (links.componentAt(pos).parent == noEntity) {
            result.push_back(e);
        }
    }
    std::sort(result.begin(), result.end(),
              [this](Entity a, Entity b) { return rootOrder_[a.index] < rootOrder_[b.index]; });
    return result;
}

void World::appendToRoots(Entity e) {
    if (rootOrder_.size() <= e.index) {
        rootOrder_.resize(e.index + 1, 0);
    }
    rootOrder_[e.index] = ++lastRootOrder_;
}

const IComponentPool* World::pool(TypeId type) const {
    const ComponentTypeInfo* info = types_->find(type);
    return info == nullptr ? nullptr : pools_[info->index].get();
}

void World::forEachComponent(
    Entity e, const std::function<void(const ComponentTypeInfo&, const void*)>& fn) const {
    checkAlive(e, "World::forEachComponent");
    for (const ComponentTypeInfo& info : types_->components()) {
        if (!info.builtIn) {
            continue;
        }
        if (const void* component = pools_[info.index]->rawOf(e)) {
            fn(info, component);
        }
    }
    for (const TypeId type : componentOrder(e)) {
        const ComponentTypeInfo& info = *types_->find(type);
        fn(info, pools_[info.index]->rawOf(e));
    }
}

std::vector<TypeId> World::componentOrder(Entity e) const {
    checkAlive(e, "World::componentOrder");
    std::vector<TypeId> order;
    const auto has = [this, e](TypeId type) {
        const ComponentTypeInfo* info = types_->find(type);
        return info != nullptr && !info->builtIn && pools_[info->index]->contains(e);
    };
    if (const auto set = componentOrders_.find(entities_.idOf(e)); set != componentOrders_.end()) {
        for (const TypeId type : set->second) {
            if (has(type)) {
                order.push_back(type);
            }
        }
    }
    // Components the set order does not name, such as ones added since, follow in registration
    // order. Without a set order that is every component.
    for (const ComponentTypeInfo& info : types_->components()) {
        if (has(info.id) && std::find(order.begin(), order.end(), info.id) == order.end()) {
            order.push_back(info.id);
        }
    }
    return order;
}

void World::setComponentOrder(Entity e, std::span<const TypeId> order) {
    checkAlive(e, "World::setComponentOrder");
    componentOrders_[entities_.idOf(e)].assign(order.begin(), order.end());
}

void World::removeComponent(Entity e, TypeId type) {
    checkNotQuerying("World::removeComponent");
    checkAlive(e, "World::removeComponent");
    const ComponentTypeInfo& info = typeInfo(type, "World::removeComponent");
    if (info.builtIn) {
        throw RunError("World::removeComponent: " + info.name + " is a built-in component");
    }
    IComponentPool& components = *pools_[info.index];
    if (!components.removeIfPresent(e)) {
        throw RunError("World::removeComponent: " + text(e) + " has no " + info.name +
                       " component");
    }
    components.sortIfDirty();
    notifyRemoved(e, info.id);
}

void* World::addComponent(Entity e, TypeId type) {
    checkNotQuerying("World::addComponent");
    checkAlive(e, "World::addComponent");
    const ComponentTypeInfo& info = typeInfo(type, "World::addComponent");
    IComponentPool& components = *pools_[info.index];
    if (components.contains(e)) {
        throw RunError("World::addComponent: " + text(e) + " already has a " + info.name +
                       " component");
    }
    components.addDefault(e, entities_.idOf(e));
    components.sortIfDirty();
    notifyAdded(e, info.id);
    return components.rawOf(e);
}

std::vector<TypeId> World::addRequiredComponents(Entity e, TypeId type) {
    checkNotQuerying("World::addRequiredComponents");
    checkAlive(e, "World::addRequiredComponents");
    const ComponentTypeInfo& start = typeInfo(type, "World::addRequiredComponents");
    std::vector<TypeId> added;
    std::string names;
    const auto addFor = [&](const auto& self, const ComponentTypeInfo& info) -> void {
        for (const std::vector<TypeId>& anyOf : info.requiredComponents) {
            const ComponentTypeInfo* first = nullptr;
            bool met = false;
            for (const TypeId option : anyOf) {
                const ComponentTypeInfo* candidate = types_->find(option);
                if (candidate == nullptr) {
                    continue; // a type that is not registered is never asked for
                }
                first = first == nullptr ? candidate : first;
                met = met || option == type || pools_[candidate->index]->contains(e);
            }
            if (met || first == nullptr) {
                continue;
            }
            IComponentPool& components = *pools_[first->index];
            components.addDefault(e, entities_.idOf(e));
            components.sortIfDirty();
            notifyAdded(e, first->id);
            added.push_back(first->id);
            names += (names.empty() ? "" : ", ") + first->name;
            self(self, *first);
        }
    };
    addFor(addFor, start);
    if (!added.empty() && logSink_ != nullptr) {
        LogEntry entry;
        entry.severity = LogSeverity::Info;
        entry.message = "Added " + names + " to " + text(e) + ": " + start.name + " needs " +
                        (added.size() == 1 ? "it" : "them");
        entry.entity = entities_.idOf(e);
        logSink_->write(std::move(entry));
    }
    return added;
}

const ComponentTypeInfo* World::componentNeeding(Entity e, TypeId type) const {
    for (const ComponentTypeInfo& info : types_->components()) {
        if (info.id == type || !pools_[info.index]->contains(e)) {
            continue;
        }
        for (const std::vector<TypeId>& anyOf : info.requiredComponents) {
            const auto isMet = [&](bool without) {
                return std::any_of(anyOf.begin(), anyOf.end(), [&](TypeId option) {
                    const ComponentTypeInfo* candidate = types_->find(option);
                    return candidate != nullptr && !(without && option == type) &&
                           pools_[candidate->index]->contains(e);
                });
            };
            if (isMet(false) && !isMet(true)) {
                return &info;
            }
        }
    }
    return nullptr;
}

const void* World::component(Entity e, TypeId type) const {
    checkAlive(e, "World::component");
    return pools_[typeInfo(type, "World::component").index]->rawOf(e);
}

void* World::component(Entity e, TypeId type) {
    checkAlive(e, "World::component");
    const ComponentTypeInfo& info = typeInfo(type, "World::component");
    if (info.id == typeIdOf<HierarchyComponent>()) {
        throw RunError("World::component: the Hierarchy component is changed only by setParent()");
    }
    return pools_[info.index]->rawOf(e);
}

void World::setComponentEnabled(Entity e, TypeId type, bool enabled) {
    checkAlive(e, "World::setComponentEnabled");
    const ComponentTypeInfo& info = typeInfo(type, "World::setComponentEnabled");
    IComponentPool& components = *pools_[info.index];
    if (!components.hasEnabledFlags()) {
        throw RunError("World::setComponentEnabled: " + info.name +
                       " has no enabled flag of its own");
    }
    if (!components.contains(e)) {
        throw RunError("World::setComponentEnabled: " + text(e) + " has no " + info.name +
                       " component");
    }
    components.setEnabled(e, enabled);
}

bool World::isComponentEnabled(Entity e, TypeId type) const {
    checkAlive(e, "World::isComponentEnabled");
    const ComponentTypeInfo& info = typeInfo(type, "World::isComponentEnabled");
    const IComponentPool& components = *pools_[info.index];
    if (!components.contains(e)) {
        throw RunError("World::isComponentEnabled: " + text(e) + " has no " + info.name +
                       " component");
    }
    if (!components.hasEnabledFlags()) {
        return true;
    }
    // The pool is sorted by EntityId, so the entry is found by binary search.
    const EntityId id = entities_.idOf(e);
    std::size_t low = 0;
    std::size_t high = components.size();
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2;
        if (components.idAt(middle) < id) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return components.enabledAt(low);
}

void World::addMissingComponent(Entity e, MissingComponent component) {
    checkAlive(e, "World::addMissingComponent");
    missing_[entities_.idOf(e)].push_back(std::move(component));
}

std::span<const MissingComponent> World::missingComponents(Entity e) const {
    checkAlive(e, "World::missingComponents");
    const auto found = missing_.find(entities_.idOf(e));
    if (found == missing_.end()) {
        return {};
    }
    return found->second;
}

const ComponentTypeInfo& World::typeInfo(TypeId type, std::string_view operation) const {
    const ComponentTypeInfo* info = types_->find(type);
    if (info == nullptr) {
        throw RunError(std::string(operation) + ": the component type is not registered");
    }
    return *info;
}

void World::beginRun(std::uint64_t seed) {
    if (entities_.hasAliveRuntimeEntity()) {
        throw RunError("World::beginRun: entities with runtime IDs from an earlier run are still "
                       "alive, and their IDs would be given out again");
    }
    entities_.resetRuntimeIds();
    random_.reseed(seed);
    events_.beginRun();
    ++runCount_;
}

void World::checkNotQuerying(std::string_view operation) const {
    if (queryDepth_ > 0) {
        throw RunError(std::string(operation) +
                       ": structural changes are not allowed while a query runs; record them in a "
                       "CommandBuffer");
    }
}

void World::applyPendingEnables() {
    for (const Entity e : pendingEnables_) {
        if (entities_.isAlive(e)) {
            entities_.setQueryEnabled(e, entities_.isEnabled(e));
        }
    }
    pendingEnables_.clear();
}

void World::checkAlive(Entity e, std::string_view operation) const {
    if (!entities_.isAlive(e)) {
        throw RunError(std::string(operation) + ": the entity handle (index " +
                       std::to_string(e.index) + ", generation " + std::to_string(e.generation) +
                       ") is not alive");
    }
}

void World::checkNewId(EntityId id, std::string_view operation) const {
    if (id == noEntity) {
        throw RunError(std::string(operation) + ": 0 is not an entity ID");
    }
    if (id >= firstRuntimeEntityId) {
        if (!entities_.isReservedRuntimeId(id)) {
            throw RunError(std::string(operation) + ": " + engine::text(id) +
                           " is in the runtime range but was not reserved with "
                           "allocateRuntimeId(), or an entity already used it");
        }
    } else if (entities_.find(id)) {
        throw RunError(std::string(operation) + ": " + engine::text(id) +
                       " is already used by a loaded entity");
    }
}

std::string World::text(Entity e) const {
    return engine::text(entities_.idOf(e));
}

void World::notifyCreated(Entity e, EntityId id) {
    for (IWorldObserver* observer : observers_) {
        observer->onEntityCreated(e, id);
    }
}

void World::notifyAdded(Entity e, TypeId type) {
    for (IWorldObserver* observer : observers_) {
        observer->onComponentAdded(e, type);
    }
    if (type == typeIdOf<PositionComponent>()) {
        noteMoved(e);
    }
}

void World::notifyRemoved(Entity e, TypeId type) {
    for (IWorldObserver* observer : observers_) {
        observer->onComponentRemoved(e, type);
    }
    if (type == typeIdOf<PositionComponent>()) {
        noteMoved(e);
    }
}

void World::noteMoved(Entity e) {
    const HierarchyComponent* links = hierarchies_->tryGet(e);
    if (links != nullptr && links->firstChild != noEntity &&
        (moved_.empty() || moved_.back() != e)) {
        moved_.push_back(e);
    }
}

void World::settleMoves() {
    for (const Entity e : moved_) {
        if (!entities_.isAlive(e)) {
            continue;
        }
        for (IWorldObserver* observer : observers_) {
            observer->onAncestorMoved(*this, e);
        }
    }
    moved_.clear();
}

Entity World::reserveEntity() {
    return entities_.create(allocateRuntimeId());
}

void World::addBuiltIns(Entity e, EntityId id) {
    typedPool<NameComponent>("World").add(e, id, NameComponent{});
    typedPool<EntityInfoComponent>("World").add(e, id, EntityInfoComponent{});
    hierarchies_->add(e, id, HierarchyComponent{});
    appendToRoots(e);
}

void World::destroyTree(Entity root) {
    collectSubtree(root);
    unlink(root);
    for (const Entity e : subtree_) {
        const EntityId id = entities_.idOf(e);
        destroyed_.push_back(id);
        for (IWorldObserver* observer : observers_) {
            observer->onEntityDestroyed(e, id);
        }
    }
    for (const Entity e : subtree_) {
        for (const std::unique_ptr<IComponentPool>& components : pools_) {
            components->removeIfPresent(e);
        }
        missing_.erase(entities_.idOf(e));
        componentOrders_.erase(entities_.idOf(e));
        entities_.destroy(e);
    }
}

void World::releaseUnplayed(Entity e) {
    destroyed_.push_back(entities_.idOf(e));
    entities_.destroy(e);
}

void World::clearReferences() {
    if (destroyed_.empty()) {
        return;
    }
    std::sort(destroyed_.begin(), destroyed_.end());
    const EntityId none = noEntity;
    for (const EntityReferenceField& field : types_->entityReferences()) {
        IComponentPool& components = *pools_[field.typeIndex];
        for (std::size_t pos = 0; pos < components.size(); ++pos) {
            std::byte* reference = static_cast<std::byte*>(components.rawAt(pos)) + field.offset;
            EntityId target = noEntity;
            std::memcpy(&target, reference, sizeof target);
            if (target != noEntity &&
                std::binary_search(destroyed_.begin(), destroyed_.end(), target)) {
                std::memcpy(reference, &none, sizeof none);
                for (IWorldObserver* observer : observers_) {
                    observer->onReferenceCleared(components.entityAt(pos),
                                                 types_->components()[field.typeIndex].id,
                                                 field.offset, target);
                }
            }
        }
    }
    destroyed_.clear();
}

std::optional<std::string> World::parentProblem(Entity child, Entity parent) const {
    if (!entities_.isAlive(child)) {
        return "the child handle is not alive";
    }
    if (!hierarchies_->contains(child)) {
        return text(child) + " has no Hierarchy component yet";
    }
    if (parent == nullEntity) {
        return std::nullopt;
    }
    if (!entities_.isAlive(parent)) {
        return "the parent handle is not alive";
    }
    if (!hierarchies_->contains(parent)) {
        return text(parent) + " has no Hierarchy component yet";
    }
    // `parent` must not be `child` or one of its descendants: walk up from `parent`.
    const EntityId childId = entities_.idOf(child);
    for (EntityId ancestor = entities_.idOf(parent); ancestor != noEntity;
         ancestor = hierarchies_->tryGet(linked(ancestor))->parent) {
        if (ancestor == childId) {
            return text(parent) + " cannot become the parent of " + engine::text(childId) +
                   ", because it is that entity or one of its descendants";
        }
    }
    return std::nullopt;
}

void World::link(Entity child, Entity parent) {
    const EntityId parentId = parent == nullEntity ? noEntity : entities_.idOf(parent);
    if (hierarchyOf(child).parent == parentId) {
        return; // already there; its place among the siblings stays
    }
    unlink(child);
    if (parent == nullEntity) {
        return;
    }
    insertChild(child, parent, nullEntity);
}

void World::insertChild(Entity child, Entity parent, Entity before) {
    const EntityId childId = entities_.idOf(child);
    HierarchyComponent& parentLinks = hierarchyOf(parent);
    // The new neighbours: `before` and the sibling ahead of it, or the last child and nothing.
    EntityId prev = noEntity;
    EntityId next = noEntity;
    if (before != nullEntity) {
        next = entities_.idOf(before);
        prev = hierarchyOf(before).prevSibling;
    } else {
        for (EntityId sibling = parentLinks.firstChild; sibling != noEntity;
             sibling = hierarchyOf(linked(sibling)).nextSibling) {
            prev = sibling;
        }
    }
    if (prev == noEntity) {
        parentLinks.firstChild = childId;
    } else {
        hierarchyOf(linked(prev)).nextSibling = childId;
    }
    if (next != noEntity) {
        hierarchyOf(linked(next)).prevSibling = childId;
    }
    ++parentLinks.childCount;
    HierarchyComponent& childLinks = hierarchyOf(child);
    childLinks.parent = entities_.idOf(parent);
    childLinks.prevSibling = prev;
    childLinks.nextSibling = next;
}

void World::unlink(Entity child) {
    HierarchyComponent* childLinks = hierarchies_->tryGet(child);
    if (childLinks == nullptr || childLinks->parent == noEntity) {
        return;
    }
    HierarchyComponent& parentLinks = hierarchyOf(linked(childLinks->parent));
    if (childLinks->prevSibling == noEntity) {
        parentLinks.firstChild = childLinks->nextSibling;
    } else {
        hierarchyOf(linked(childLinks->prevSibling)).nextSibling = childLinks->nextSibling;
    }
    if (childLinks->nextSibling != noEntity) {
        hierarchyOf(linked(childLinks->nextSibling)).prevSibling = childLinks->prevSibling;
    }
    --parentLinks.childCount;
    childLinks->parent = noEntity;
    childLinks->prevSibling = noEntity;
    childLinks->nextSibling = noEntity;
    appendToRoots(child);
}

Entity World::linked(EntityId id) const {
    const std::optional<Entity> e = entities_.find(id);
    if (!e) {
        // setParent() and destroyTree() keep every link pointing at a live entity.
        throw RunError("World: a hierarchy link points at " + engine::text(id) +
                       ", which is not loaded");
    }
    return *e;
}

HierarchyComponent& World::hierarchyOf(Entity e) {
    HierarchyComponent* links = hierarchies_->tryGet(e);
    if (links == nullptr) {
        throw RunError("World: " + text(e) + " has no Hierarchy component");
    }
    return *links;
}

void World::collectSubtree(Entity root) {
    // Depth first, each parent before its children and children in sibling order.
    subtree_.clear();
    pending_.clear();
    pending_.push_back(root);
    while (!pending_.empty()) {
        const Entity e = pending_.back();
        pending_.pop_back();
        subtree_.push_back(e);
        const HierarchyComponent* links = hierarchies_->tryGet(e);
        if (links == nullptr) {
            continue; // created by a CommandBuffer and not played back: no children
        }
        const std::size_t firstPushed = pending_.size();
        for (EntityId child = links->firstChild; child != noEntity;
             child = hierarchies_->tryGet(linked(child))->nextSibling) {
            pending_.push_back(linked(child));
        }
        std::reverse(pending_.begin() + static_cast<std::ptrdiff_t>(firstPushed), pending_.end());
    }
}

void World::sortPools() {
    for (const std::unique_ptr<IComponentPool>& components : pools_) {
        components->sortIfDirty();
    }
}

void World::warn(std::string message, EntityId id) {
    if (logSink_ == nullptr) {
        std::cerr << "warning: " << message << '\n';
        return;
    }
    LogEntry entry;
    entry.severity = LogSeverity::Warning;
    entry.message = std::move(message);
    entry.entity = id;
    logSink_->write(std::move(entry));
}

void World::logError(std::string message, EntityId id) {
    if (logSink_ == nullptr) {
        std::cerr << "error: " << message << '\n';
        return;
    }
    LogEntry entry;
    entry.severity = LogSeverity::Error;
    entry.message = std::move(message);
    entry.entity = id;
    logSink_->write(std::move(entry));
}

void World::logError(std::string message, Tick tick) {
    if (logSink_ == nullptr) {
        std::cerr << "error: " << message << '\n';
        return;
    }
    LogEntry entry;
    entry.severity = LogSeverity::Error;
    entry.message = std::move(message);
    entry.tick = tick;
    logSink_->write(std::move(entry));
}

} // namespace engine
