#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"

// What the Engine and the Playtest Agent tell each other between two ticks (srs.fr.9.41, 9.51), as
// plain engine-owned values. proto/agent_bridge.proto holds the same messages for an agent in
// another process; no protocol-library type appears here (DEC-038). Units: meters, seconds, y up.
namespace engine::bridge {

// A world axis-aligned bounding box (srs.fr.9.48).
struct ObservedBounds {
    Vec2 min{};
    Vec2 max{};

    friend bool operator==(const ObservedBounds&, const ObservedBounds&) = default;
};

enum class ObservedColliderKind : std::uint8_t { Box, Circle, Polygon };
enum class ObservedBodyType : std::uint8_t { Static, Kinematic, Dynamic };

struct ObservedCollider {
    ObservedColliderKind kind = ObservedColliderKind::Box;
    ObservedBounds bounds;
    bool sensor = false; // in effect: also while its entity is unlocked (srs.fr.12.8)
    bool enabled = true; // the collider component's own flag
    ObservedBodyType bodyType = ObservedBodyType::Static;

    friend bool operator==(const ObservedCollider&, const ObservedCollider&) = default;
};

// The gameplay roles of an entity. `enabled` is the component's own flag: a role is active only
// when the entity is enabled too (srs.fr.9.45).
struct ObservedPlayerInput {
    bool enabled = true;
    float speedMetersPerSecond = 0.0F;

    friend bool operator==(const ObservedPlayerInput&, const ObservedPlayerInput&) = default;
};
struct ObservedInventory {
    bool enabled = true;                // a disabled one counts as empty (srs.fr.9.45)
    std::vector<std::uint64_t> itemIds; // AssetIds, in the order they were collected

    friend bool operator==(const ObservedInventory&, const ObservedInventory&) = default;
};
struct ObservedCollectible {
    bool enabled = true;
    std::uint64_t itemId = 0; // an AssetId; 0 is none

    friend bool operator==(const ObservedCollectible&, const ObservedCollectible&) = default;
};
struct ObservedUnlockable {
    bool enabled = true;
    std::uint64_t requiredItemId = 0; // an AssetId; 0 is none
    float interactionRangeMeters = 0.0F;
    bool unlocked = false;

    friend bool operator==(const ObservedUnlockable&, const ObservedUnlockable&) = default;
};
struct ObservedObjective {
    bool enabled = true;

    friend bool operator==(const ObservedObjective&, const ObservedObjective&) = default;
};

struct ObservedEntity {
    EntityId id = noEntity;
    bool enabled = true;
    std::uint32_t tag = 0;                   // index in the project's tag list; 1 is Obstacle
    std::optional<Vec2> positionMeters;      // in the world; none for an entity without a Position
    std::vector<ObservedCollider> colliders; // at most one of each kind, in kind order
    std::optional<ObservedPlayerInput> playerInput;
    std::optional<ObservedInventory> inventory;
    std::optional<ObservedCollectible> collectible;
    std::optional<ObservedUnlockable> unlockable;
    std::optional<ObservedObjective> objective;

    friend bool operator==(const ObservedEntity&, const ObservedEntity&) = default;
};

// A payload field of an event. Entity and asset references are the unsigned 64-bit value; an
// enumeration is its value's name.
using ObservedValue = std::variant<bool, std::int64_t, std::uint64_t, double, Vec2, std::string,
                                   std::vector<std::uint64_t>>;
struct ObservedField {
    std::string name;
    ObservedValue value;

    friend bool operator==(const ObservedField&, const ObservedField&) = default;
};
struct ObservedEvent {
    std::uint64_t sequence = 0; // its number in the run, in publication order
    std::string type;
    std::vector<ObservedField> fields;

    friend bool operator==(const ObservedEvent&, const ObservedEvent&) = default;
};

// Everything the agent may know (srs.fr.9.41): the state after the last completed tick.
struct Observation {
    std::uint64_t gameInstanceId = 0;
    // The tick the answer is for. The state is the one after tick `sequence` - 1 or, for 0, the
    // one the run starts with.
    std::uint64_t sequence = 0;
    std::vector<ObservedEntity> entities;  // ascending EntityId, disabled ones too
    std::vector<ObservedEvent> events;     // published in tick `sequence` - 1, in that order
    std::vector<std::string> inputActions; // the actions of the Input Map in use
    // The map is what at least one of these covers (srs.fr.9.19); empty: the map has no bounds.
    std::vector<ObservedBounds> mapBounds;

    friend bool operator==(const Observation&, const Observation&) = default;
};

// An action that goes down or up, by its name in the Input Map.
struct ActionTransition {
    std::string action;
    bool down = false;

    friend bool operator==(const ActionTransition&, const ActionTransition&) = default;
};

// The agent's input for tick `sequence`, in the order it happens; it is applied by the rules of
// keyboard input (srs.fr.5.6), so an action stays held until it goes up.
struct Action {
    std::uint64_t gameInstanceId = 0;
    std::uint64_t sequence = 0;
    std::vector<ActionTransition> transitions;

    friend bool operator==(const Action&, const Action&) = default;
};

} // namespace engine::bridge
