#pragma once

// The demo's mechanics as project scripts (srs.fr.12.2 to 12.7): collect items, unlock entities and
// reach Objectives. The components are the engine's; the events and the rules are the game's.

#include <string_view>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/tick.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/event.hpp"
#include "engine/ecs/fixed_array.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/system.hpp"

struct ItemCollectedEvent {
    static constexpr std::string_view typeName = "ItemCollected";
    engine::EntityId collector = engine::noEntity;
    engine::EntityId item = engine::noEntity;
    engine::AssetId itemId{};
};

struct UnlockedEvent {
    static constexpr std::string_view typeName = "Unlocked";
    engine::EntityId player = engine::noEntity;
    engine::EntityId unlockable = engine::noEntity;
    engine::AssetId requiredItem{};
    engine::FixedArray<engine::AssetId, 8> inventory; // the player's items at the attempt
};

struct UnlockFailedEvent {
    static constexpr std::string_view typeName = "UnlockFailed";
    engine::EntityId player = engine::noEntity;
    engine::EntityId unlockable = engine::noEntity;
    engine::AssetId requiredItem{};
    engine::FixedArray<engine::AssetId, 8> inventory;
};

struct ObjectiveReachedEvent {
    static constexpr std::string_view typeName = "ObjectiveReached";
    engine::EntityId player = engine::noEntity;
    engine::EntityId objective = engine::noEntity;
};

// Added to an Objective that the player reached, so that it is reached once per run.
struct ReachedComponent {
    static constexpr std::string_view typeName = "Reached";
};

// Puts a touched Collectible's item into the player's Inventory and disables it (srs.fr.12.2).
class CollectSystem final : public engine::ISystem {
public:
    void describe(engine::SystemDescription& d) const override;
    void setup(engine::SystemContext& ctx) override;
    void update(engine::SystemContext& /*ctx*/) override {}

private:
    void onCollision(const engine::EventInfo& info, const engine::CollisionEvent& hit,
                     engine::SystemContext& ctx);
};

// Reports an Objective that the player touches, once per run (srs.fr.12.5).
class ObjectiveSystem final : public engine::ISystem {
public:
    void describe(engine::SystemDescription& d) const override;
    void setup(engine::SystemContext& ctx) override;
    void update(engine::SystemContext& /*ctx*/) override {}

private:
    void onCollision(const engine::EventInfo& info, const engine::CollisionEvent& hit,
                     engine::SystemContext& ctx);

    // Reached in `tick_`: their Reached component appears only at the end of the phase, and a
    // contact and a sensor overlap with the same Objective are two events.
    engine::Tick tick_ = 0;
    std::vector<engine::EntityId> now_;
};

// Unlocks the nearest locked Unlockable in range when the player presses Interact and holds the
// item it needs (srs.fr.12.3, 12.4, 12.6, 12.7).
class UnlockSystem final : public engine::ISystem {
public:
    void describe(engine::SystemDescription& d) const override;
    void update(engine::SystemContext& ctx) override;
};
