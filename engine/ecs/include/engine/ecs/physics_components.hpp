#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"

namespace engine {

class TypeRegistry;

// The components that give an entity a physics body (design/ecs-design.md §2, US-3.1). An entity
// with at least one collider gets one body; its RigidBody, if any, sets how it moves, and without
// one the body is static (srs.fr.3.2). Plain data (R-8): PhysicsSyncIn turns them into bodies and
// shapes through the Physics Adapter (DEC-041). Units: meters, kilograms, y up (DEC-036).

// How a body moves. The values match engine::physics::BodyType, which the ECS cannot include.
enum class RigidBodyType : std::uint8_t {
    Static,    // never moves: floors, walls
    Kinematic, // moves only at its Velocity: moving platforms
    Dynamic,   // moved by gravity, forces and collisions
};

// How the entity's body moves (srs.fr.3.2, srs.fr.3.6).
struct RigidBodyComponent {
    static constexpr std::string_view typeName = "RigidBody";
    RigidBodyType bodyType = RigidBodyType::Dynamic;
    float massKilograms = 1.0f; // dynamic bodies only (srs.fr.3.46)
    float gravityScale = 1.0f;
    float linearDamping = 0.0f;
    bool fixedRotation = false;
};

// A box shape on the entity's body (srs.fr.3.3, srs.fr.3.7).
struct BoxColliderComponent {
    static constexpr std::string_view typeName = "BoxCollider";
    float widthMeters = 1.0f;
    float heightMeters = 1.0f;
    float offsetXMeters = 0.0f;
    float offsetYMeters = 0.0f;
    float friction = 0.6f;
    float restitution = 0.0f;
    bool isSensor = false;
};

// A circle shape on the entity's body (srs.fr.3.4, srs.fr.3.7).
struct CircleColliderComponent {
    static constexpr std::string_view typeName = "CircleCollider";
    float radiusMeters = 0.5f;
    float offsetXMeters = 0.0f;
    float offsetYMeters = 0.0f;
    float friction = 0.6f;
    float restitution = 0.0f;
    bool isSensor = false;
};

// A convex polygon shape on the entity's body, 3 to 8 vertices (srs.fr.3.5, srs.fr.3.7). The
// vertices are separate fields because the ECS has no array field type yet; only the first
// `vertexCount` are used. The default is a 1 m square.
struct PolygonColliderComponent {
    static constexpr std::string_view typeName = "PolygonCollider";
    std::uint8_t vertexCount = 4;
    Vec2 vertex0{-0.5f, -0.5f};
    Vec2 vertex1{0.5f, -0.5f};
    Vec2 vertex2{0.5f, 0.5f};
    Vec2 vertex3{-0.5f, 0.5f};
    Vec2 vertex4{};
    Vec2 vertex5{};
    Vec2 vertex6{};
    Vec2 vertex7{};
    float offsetXMeters = 0.0f;
    float offsetYMeters = 0.0f;
    float friction = 0.6f;
    float restitution = 0.0f;
    bool isSensor = false;
};

// The collider component types, as the number that identifies a collider of an entity in
// collision events (srs.fr.3.54). PhysicsSyncIn gives each shape its kind.
enum class ColliderKind : std::uint8_t { Box, Circle, Polygon };
inline constexpr std::size_t colliderKindCount = 3;

// Begin: an entity pair started touching in a step; End: it stopped (srs.fr.3.53).
enum class CollisionPhase : std::uint8_t { Begin, End };

// Published by PhysicsSyncOut for each entity pair whose touching colliders went from none to
// some (Begin) or back (End) in the step, contacts and sensor overlaps separately (srs.fr.3.15,
// 3.16, 3.53). The tick is the event's own (EventInfo::publishedTick).
struct CollisionEvent {
    static constexpr std::string_view typeName = "Collision";
    EntityId a = noEntity; // the lower EntityId of the two
    EntityId b = noEntity;
    CollisionPhase phase = CollisionPhase::Begin;
    bool sensor = false; // a sensor overlap, not a contact
    // The collider pairs added (Begin) or removed (End) in the step, one bit per pair; read it
    // with hasColliderPair(). A list field comes when the ECS has one (DEC-55.1).
    std::uint32_t colliderPairs = 0;
};

// Whether the event's collider pairs include a's `onA` collider touching b's `onB` collider. Bit
// 5 × onA + onB, the same numbering as engine::physics::colliderPairBit.
[[nodiscard]] constexpr bool hasColliderPair(const CollisionEvent& event, ColliderKind onA,
                                             ColliderKind onB) {
    const auto bit = static_cast<std::uint32_t>(onA) * 5u + static_cast<std::uint32_t>(onB);
    return (event.colliderPairs >> bit & 1u) != 0;
}

// Registers RigidBodyType, ColliderKind, CollisionPhase, the four components above and the
// Collision event with their descriptions.
void registerPhysicsComponents(TypeRegistry& types);

} // namespace engine
