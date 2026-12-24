#include "engine/headless/bug_checks.hpp"

#include <algorithm>
#include <cstddef>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/tag_id.hpp"
#include "engine/ecs/world.hpp"
#include "engine/ecs/world_transform.hpp"

namespace engine::headless {
namespace {

template <typename... Components>
bool hasEnabledOneOf(const World& world, Entity e) {
    return ((world.has<Components>(e) && world.isComponentEnabled<Components>(e)) || ...);
}

// srs.fr.9.18, 9.45: a disabled role does not make an entity need a collider.
bool needsCollider(const World& world, Entity e) {
    return world.get<EntityInfoComponent>(e).tag == obstacleTag ||
           hasEnabledOneOf<RigidBodyComponent, CollectibleComponent, UnlockableComponent,
                           ObjectiveComponent>(world, e);
}

bool hasCollider(const World& world, Entity e) {
    return hasEnabledOneOf<BoxColliderComponent, CircleColliderComponent, PolygonColliderComponent>(
        world, e);
}

// The edge counts as inside (srs.fr.9.20).
bool contains(const MapBounds& bounds, Vec2 at) {
    return at.x >= bounds.min.x && at.x <= bounds.max.x && at.y >= bounds.min.y &&
           at.y <= bounds.max.y;
}

} // namespace

const char* bugClassName(BugClass bugClass) {
    return bugClass == BugClass::MissingCollider ? "Missing collider" : "Out of bounds";
}

std::vector<BugClass> BugChecks::classes() const {
    std::vector<BugClass> looked;
    if (missingCollider) {
        looked.push_back(BugClass::MissingCollider);
    }
    if (outOfBounds && !mapBounds.empty()) {
        looked.push_back(BugClass::OutOfBounds);
    }
    return looked;
}

BugDetector::BugDetector(const World& world, BugChecks checks)
    : world_(world)
    , checks_(std::move(checks)) {
}

void BugDetector::record(BugClass bugClass, EntityId entity, Tick tick) {
    if (known_.emplace(bugClass, entity).second) {
        bugs_.push_back({bugClass, tick, {entity}});
    }
}

bool BugDetector::check(Tick tick) {
    const std::size_t before = bugs_.size();
    const bool lookOutside = checks_.outOfBounds && !checks_.mapBounds.empty();
    bool playerSeen = false;
    // Every entity has a Name, and a pool is in ascending EntityId between ticks.
    const ComponentPool<NameComponent>& all = world_.pool<NameComponent>();
    for (std::size_t pos = 0; pos < all.size(); ++pos) {
        const Entity e = all.entityAt(pos);
        if (!world_.isEnabled(e)) {
            continue;
        }
        if (checks_.missingCollider && needsCollider(world_, e) && !hasCollider(world_, e)) {
            record(BugClass::MissingCollider, all.idAt(pos), tick);
        }
        // The player is the first entity with an enabled Player Input (srs.fr.9.22).
        if (lookOutside && !playerSeen && hasEnabledOneOf<PlayerInputComponent>(world_, e)) {
            playerSeen = true;
            const Vec2 at = worldTransformOf(world_, e).position;
            if (std::ranges::none_of(checks_.mapBounds, [at](const MapBounds& bounds) {
                    return contains(bounds, at);
                })) {
                record(BugClass::OutOfBounds, all.idAt(pos), tick);
            }
        }
    }
    return bugs_.size() != before;
}

} // namespace engine::headless
