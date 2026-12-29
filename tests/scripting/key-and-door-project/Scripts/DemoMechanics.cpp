#include "DemoMechanics.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

#include "engine/core/tick_phase.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/transform.hpp"
#include "engine/scripting/script_api.hpp"

namespace {

using engine::Entity;
using engine::EventContext;
using engine::SystemContext;

// The player: the enabled entity with an enabled Player Input and the lowest ID (srs.fr.9.22).
std::optional<Entity> playerOf(EventContext ctx) {
    std::optional<Entity> player;
    ctx.each<const engine::PlayerInputComponent>(
        [&](Entity e, const engine::PlayerInputComponent&) {
            if (!player) {
                player = e;
            }
        });
    return player;
}

// The entity the player started to touch in this event, if it did.
std::optional<Entity> touchedByPlayer(EventContext& ctx, const engine::CollisionEvent& hit,
                                      Entity player) {
    const engine::EntityId id = ctx.idOf(player);
    if (hit.phase != engine::CollisionPhase::Begin || (hit.a != id && hit.b != id)) {
        return std::nullopt;
    }
    const std::optional<Entity> other = ctx.find(hit.a == id ? hit.b : hit.a);
    return other && ctx.isEnabled(*other) ? other : std::nullopt;
}

engine::Vec2 worldPositionOf(EventContext ctx, Entity e) {
    std::vector<Entity> chain{e};
    for (;;) {
        const auto parent =
            ctx.find(ctx.get<const engine::HierarchyComponent>(chain.back()).parent);
        if (!parent) {
            break;
        }
        chain.push_back(*parent);
    }
    engine::WorldTransform world = engine::worldOrigin;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        if (const auto* position = ctx.tryGet<const engine::PositionComponent>(*it)) {
            world = engine::compose(world, *position);
        }
    }
    return world.position;
}

} // namespace

void CollectSystem::describe(engine::SystemDescription& d) const {
    d.name("Collect")
        .purpose("Adds a touched Collectible's item to the player's Inventory and disables it.")
        .group("Demo mechanics")
        .reads<engine::PlayerInputComponent, engine::CollectibleComponent>()
        .writes<engine::InventoryComponent>()
        .togglesEnabled()
        .subscribes<engine::CollisionEvent>()
        .publishes<ItemCollectedEvent>();
}

void CollectSystem::setup(SystemContext& ctx) {
    ctx.subscribe<engine::CollisionEvent>(&CollectSystem::onCollision);
}

void CollectSystem::onCollision(const engine::EventInfo& /*info*/,
                                const engine::CollisionEvent& hit, EventContext& ctx) {
    const std::optional<Entity> player = playerOf(ctx);
    const std::optional<Entity> item = player ? touchedByPlayer(ctx, hit, *player) : std::nullopt;
    if (!item || !ctx.has<engine::CollectibleComponent>(*item) ||
        !ctx.isComponentEnabled<engine::CollectibleComponent>(*item) ||
        !ctx.has<engine::InventoryComponent>(*player)) {
        return;
    }
    const engine::AssetId itemId = ctx.get<const engine::CollectibleComponent>(*item).itemId;
    auto items = ctx.get<const engine::InventoryComponent>(*player).items;
    if (!items.add(itemId)) {
        return; // the Inventory is full: the item stays where it is
    }
    ctx.set(*player, &engine::InventoryComponent::items, items);
    ctx.setEnabled(*item, false);
    ctx.publish(ItemCollectedEvent{ctx.idOf(*player), ctx.idOf(*item), itemId});
}

void ObjectiveSystem::describe(engine::SystemDescription& d) const {
    d.name("Objective")
        .purpose("Reports an Objective that the player touches, once per run.")
        .group("Demo mechanics")
        .reads<engine::PlayerInputComponent, engine::ObjectiveComponent>()
        .writes<ReachedComponent>()
        .subscribes<engine::CollisionEvent>()
        .publishes<ObjectiveReachedEvent>();
}

void ObjectiveSystem::setup(SystemContext& ctx) {
    ctx.subscribe<engine::CollisionEvent>(&ObjectiveSystem::onCollision);
}

void ObjectiveSystem::onCollision(const engine::EventInfo& /*info*/,
                                  const engine::CollisionEvent& hit, EventContext& ctx) {
    const std::optional<Entity> player = playerOf(ctx);
    const std::optional<Entity> objective =
        player ? touchedByPlayer(ctx, hit, *player) : std::nullopt;
    if (!objective || !ctx.has<engine::ObjectiveComponent>(*objective) ||
        !ctx.isComponentEnabled<engine::ObjectiveComponent>(*objective) ||
        ctx.has<ReachedComponent>(*objective)) {
        return;
    }
    if (tick_ != ctx.tick()) {
        tick_ = ctx.tick();
        now_.clear();
    }
    const engine::EntityId id = ctx.idOf(*objective);
    if (std::find(now_.begin(), now_.end(), id) != now_.end()) {
        return;
    }
    now_.push_back(id);
    ctx.commands().add(*objective, ReachedComponent{});
    ctx.publish(ObjectiveReachedEvent{ctx.idOf(*player), id});
}

void UnlockSystem::describe(engine::SystemDescription& d) const {
    d.name("Unlock")
        .purpose("Unlocks the nearest locked Unlockable in range on Interact, if the player holds "
                 "the item it needs.")
        .group("Demo mechanics")
        .reads<engine::InputStateComponent, engine::PlayerInputComponent,
               engine::InventoryComponent, engine::PositionComponent, engine::HierarchyComponent>()
        .writes<engine::UnlockableComponent>()
        .publishes<UnlockedEvent, UnlockFailedEvent>();
}

void UnlockSystem::update(SystemContext& ctx) {
    const std::optional<Entity> player = playerOf(ctx);
    if (!player || !engine::isPressed(ctx.single<const engine::InputStateComponent>(),
                                      engine::InputAction::Interact)) {
        return;
    }
    const engine::Vec2 at = worldPositionOf(ctx, *player);
    std::optional<Entity> target;
    float nearest = std::numeric_limits<float>::infinity();
    // In ascending ID, so the lower one wins at the same distance (srs.fr.12.6).
    ctx.each<const engine::UnlockableComponent>(
        [&](Entity e, const engine::UnlockableComponent& unlockable) {
            const engine::Vec2 there = worldPositionOf(ctx, e);
            const float distance = std::hypot(there.x - at.x, there.y - at.y);
            if (!unlockable.isUnlocked && distance <= unlockable.interactionRangeMeters &&
                distance < nearest) {
                target = e;
                nearest = distance;
            }
        });
    if (!target) {
        return;
    }
    // A disabled Inventory counts as an empty one (srs.fr.9.45).
    engine::FixedArray<engine::AssetId, 8> items;
    if (ctx.has<engine::InventoryComponent>(*player) &&
        ctx.isComponentEnabled<engine::InventoryComponent>(*player)) {
        items = ctx.get<const engine::InventoryComponent>(*player).items;
    }
    const engine::AssetId needed = ctx.get<const engine::UnlockableComponent>(*target).requiredItem;
    const engine::EntityId playerId = ctx.idOf(*player);
    const engine::EntityId targetId = ctx.idOf(*target);
    const auto held = items.view();
    if (std::find(held.begin(), held.end(), needed) == held.end()) {
        ctx.publish(UnlockFailedEvent{playerId, targetId, needed, items});
        return;
    }
    ctx.set(*target, &engine::UnlockableComponent::isUnlocked, true);
    ctx.publish(UnlockedEvent{playerId, targetId, needed, items});
}

static const engine::scripting::ScriptRegistration demoMechanics{
    [](engine::scripting::ScriptRegistrar& r) {
        using engine::Unit;
        r.types().component<ReachedComponent>().describe(
            "The player reached this Objective in this run.");
        r.types()
            .event<ItemCollectedEvent>()
            .describe("The player collected an item.")
            .field("collector", &ItemCollectedEvent::collector, Unit::None, "The player")
            .field("item", &ItemCollectedEvent::item, Unit::None, "The Collectible entity")
            .field("itemId", &ItemCollectedEvent::itemId, Unit::None, "The item it gave");
        r.types()
            .event<UnlockedEvent>()
            .describe("The player unlocked an Unlockable.")
            .field("player", &UnlockedEvent::player, Unit::None, "Who unlocked it")
            .field("unlockable", &UnlockedEvent::unlockable, Unit::None, "The unlocked entity")
            .field("requiredItem", &UnlockedEvent::requiredItem, Unit::None, "The item it needed")
            .field("inventory", &UnlockedEvent::inventory, Unit::None,
                   "The player's items at the attempt");
        r.types()
            .event<UnlockFailedEvent>()
            .describe("The player tried to unlock an Unlockable without the item it needs.")
            .field("player", &UnlockFailedEvent::player, Unit::None, "Who tried")
            .field("unlockable", &UnlockFailedEvent::unlockable, Unit::None,
                   "The entity that stayed locked")
            .field("requiredItem", &UnlockFailedEvent::requiredItem, Unit::None,
                   "The item it needs")
            .field("inventory", &UnlockFailedEvent::inventory, Unit::None,
                   "The player's items at the attempt");
        r.types()
            .event<ObjectiveReachedEvent>()
            .describe("The player reached an Objective for the first time in the run.")
            .field("player", &ObjectiveReachedEvent::player, Unit::None, "Who reached it")
            .field("objective", &ObjectiveReachedEvent::objective, Unit::None, "The Objective");
        r.group("Demo mechanics", engine::TickPhase::GameplayRules,
                "Collecting, unlocking and reaching Objectives (srs.fr.12.2 to 12.7).");
        r.system<CollectSystem>();
        r.system<ObjectiveSystem>();
        r.system<UnlockSystem>();
    }};
