#pragma once

#include <cstdint>

#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"

namespace engine::physics {

// Our handle for one body (physics-adapter-design.md section 2). Opaque: only the adapter
// implementation knows what the number means; 64 bits so it can hold a library's own handle.
enum class BodyId : std::uint64_t {};
inline constexpr BodyId noBody{0};

// Our handle for one collider shape on a body. Opaque, like BodyId.
enum class ShapeId : std::uint64_t {};
inline constexpr ShapeId noShape{0};

// Where a body is and how it moves, read back after a step (written to the ECS by
// PhysicsSyncOut). Meters, radians, y up (DEC-036).
struct BodyState {
    Vec2 positionMeters{};
    float angleRadians = 0.0f;
    Vec2 linearVelocityMetersPerSecond{};
    float angularVelocityRadiansPerSecond = 0.0f;
};

enum class ContactPhase {
    Begin, // the two entities started touching in this step
    End,   // they stopped touching in this step
};

// A collider is identified by its entity and its kind, a small number the caller gives each
// collider component type in ShapeDesc::colliderKind (srs.fr.3.54). At most maxColliderKinds.
inline constexpr std::uint32_t maxColliderKinds = 5;

// The bit of a collider pair in CollisionEvent::colliderPairs: the collider kind on entityA, then
// the one on entityB. 5 kinds give 25 bits.
[[nodiscard]] constexpr std::uint32_t colliderPairBit(std::uint8_t kindA, std::uint8_t kindB) {
    return std::uint32_t{1} << (kindA * maxColliderKinds + kindB);
}

// One entity pair that started or stopped touching in the last step (srs.fr.3.15, 3.16, 3.53):
// published when its set of touching collider pairs went from empty to not empty (Begin) or back
// (End). Contacts and sensor overlaps are counted separately. Entities, never library handles.
struct CollisionEvent {
    EntityId entityA = noEntity; // always the smaller id of the two
    EntityId entityB = noEntity;
    ContactPhase phase = ContactPhase::Begin;
    bool sensor = false; // a sensor overlap, not a contact
    // The collider pairs added (Begin) or removed (End) in that step, as colliderPairBit()s.
    std::uint32_t colliderPairs = 0;
};

// Layers as a bit set: bit n is layer n (0 to 31, srs.fr.2.55).
using LayerMask = std::uint32_t;
inline constexpr LayerMask allLayers = 0xFFFF'FFFF;

// The nearest collider a ray hits (srs.fr.3.17).
struct RaycastHit {
    EntityId entity = noEntity;
    Vec2 pointMeters{};
    Vec2 normal{}; // unit vector out of the surface hit; zero when the ray starts inside it
    float distanceMeters = 0.0f;
};

} // namespace engine::physics
