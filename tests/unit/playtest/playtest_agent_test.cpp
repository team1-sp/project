// The Playtest Agent's two strategies (US-9.1; srs.fr.9.2, 9.12 to 9.17, 9.22, 9.26 to 9.37, 9.45,
// 9.48 to 9.50, 12.6).
#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/run_error.hpp"
#include "engine/playtest/playtest_agent.hpp"

namespace {

using engine::EntityId;
using engine::Vec2;
using engine::bridge::ActionTransition;
using engine::bridge::Observation;
using engine::bridge::ObservedBodyType;
using engine::bridge::ObservedBounds;
using engine::bridge::ObservedColliderKind;
using engine::bridge::ObservedEntity;
using engine::playtest::agentStartProblem;
using engine::playtest::AgentStrategy;
using engine::playtest::PlaytestAgent;
using Transitions = std::vector<ActionTransition>;

constexpr float speed = 6.0F; // 0.1 m a tick

ObservedEntity box(std::uint64_t id, Vec2 at, Vec2 size = {1.0F, 1.0F}) {
    ObservedEntity entity;
    entity.id = EntityId{id};
    entity.positionMeters = at;
    entity.colliders.push_back({ObservedColliderKind::Box,
                                {{at.x - size.x / 2.0F, at.y - size.y / 2.0F},
                                 {at.x + size.x / 2.0F, at.y + size.y / 2.0F}},
                                false,
                                true,
                                ObservedBodyType::Static});
    return entity;
}

ObservedEntity player(Vec2 at) {
    ObservedEntity entity = box(1, at);
    entity.colliders[0].bodyType = ObservedBodyType::Dynamic;
    entity.playerInput = engine::bridge::ObservedPlayerInput{true, speed};
    return entity;
}

ObservedEntity objective(std::uint64_t id, Vec2 at) {
    ObservedEntity entity = box(id, at);
    entity.colliders[0].sensor = true;
    entity.objective = engine::bridge::ObservedObjective{};
    return entity;
}

ObservedEntity door(std::uint64_t id, Vec2 at, float range) {
    ObservedEntity entity = box(id, at);
    entity.unlockable = engine::bridge::ObservedUnlockable{true, 5, range, false};
    return entity;
}

ObservedEntity key(std::uint64_t id, Vec2 at, std::uint64_t item) {
    ObservedEntity entity = box(id, at);
    entity.colliders[0].sensor = true;
    entity.collectible = engine::bridge::ObservedCollectible{true, item};
    return entity;
}

engine::bridge::ObservedEvent event(const char* type, const char* field, std::uint64_t id) {
    return {1, type, {{field, id}}};
}

// A room of 8 x 6 cells of 1 m from (0, 0). The entities come in ascending ID, the player first.
Observation room(std::vector<ObservedEntity> entities) {
    Observation seen;
    seen.entities = std::move(entities);
    seen.inputActions = {"MoveUp", "MoveDown", "MoveLeft", "MoveRight", "Interact"};
    seen.mapBounds = {{{0.0F, 0.0F}, {8.0F, 6.0F}}};
    return seen;
}

ActionTransition down(const char* action) {
    return {action, true};
}
ActionTransition up(const char* action) {
    return {action, false};
}

// Moves the player by what it holds, without walls: a stand-in for a run.
class Walk {
public:
    Walk(AgentStrategy strategy, std::uint32_t seed, Observation start)
        : agent(strategy, seed)
        , seen(std::move(start)) {}

    Transitions tick() {
        const Transitions answer = agent.decide(seen);
        for (const ActionTransition& transition : answer) {
            // srs.fr.9.34: never an up without a down before it, nor two downs.
            EXPECT_NE(held[transition.action], transition.down) << transition.action;
            held[transition.action] = transition.down;
        }
        const int moves = held["MoveUp"] + held["MoveDown"] + held["MoveLeft"] + held["MoveRight"];
        EXPECT_LE(moves, 1); // srs.fr.9.32
        const float step = speed / 60.0F;
        Vec2& at = *seen.entities[0].positionMeters;
        at.x += static_cast<float>(held["MoveRight"] - held["MoveLeft"]) * step;
        at.y += static_cast<float>(held["MoveUp"] - held["MoveDown"]) * step;
        ++seen.sequence;
        return answer;
    }

    PlaytestAgent agent;
    Observation seen;
    std::map<std::string, bool> held;
};

} // namespace

// srs.fr.9.12: holds of 10 to 60 ticks of every movement action or none.
TEST(RandomExploration, HoldsOneMoveOrNoneForTenToSixtyTicks) {
    Walk walk(AgentStrategy::RandomExploration, 3, room({player({4.0F, 3.0F})}));
    std::map<std::string, int> chosen;
    std::uint64_t since = 0;
    for (std::uint64_t tick = 0; tick < 20'000; ++tick) {
        const Transitions answer = walk.tick();
        if (answer.empty()) {
            continue;
        }
        if (tick > 0) {
            EXPECT_GE(tick - since, 10U);
        }
        since = tick;
        ASSERT_LE(answer.size(), 2U);
        if (answer.size() == 2) { // srs.fr.9.32: the old action goes up first
            EXPECT_FALSE(answer[0].down);
            EXPECT_TRUE(answer[1].down);
        }
        ++chosen[answer.back().down ? answer.back().action : "none"];
    }
    EXPECT_EQ(chosen.size(), 5U);
    for (const auto& [action, times] : chosen) {
        EXPECT_GT(times, 50) << action; // about 570 holds, a fifth each
    }
}

TEST(RandomExploration, TheSeedDecidesTheInput) {
    const auto input = [](std::uint32_t seed) {
        Walk walk(AgentStrategy::RandomExploration, seed, room({player({4.0F, 3.0F})}));
        std::vector<Transitions> all;
        for (int i = 0; i < 500; ++i) {
            all.push_back(walk.tick());
        }
        return all;
    };
    EXPECT_EQ(input(1), input(1));
    EXPECT_NE(input(1), input(2));
}

TEST(RandomExploration, SendsOnlyActionsOfTheInputMap) {
    Observation seen = room({player({4.0F, 3.0F}), door(2, {4.0F, 4.0F}, 5.0F)});
    seen.inputActions = {"MoveLeft"};
    Walk walk(AgentStrategy::RandomExploration, 1, seen);
    for (int i = 0; i < 1000; ++i) {
        for (const ActionTransition& transition : walk.tick()) {
            EXPECT_EQ(transition.action, "MoveLeft");
        }
    }
}

// srs.fr.9.33, 12.6: a pulse of one tick, every 10 ticks, only near a locked Unlockable.
TEST(RandomExploration, PressesInteractForTheGameplayTargetOnly) {
    Observation seen = room({player({4.0F, 3.0F}), door(2, {4.0F, 4.0F}, 1.5F)});
    PlaytestAgent agent(AgentStrategy::RandomExploration, 1);
    const auto interacts = [&] {
        std::vector<std::pair<std::uint64_t, bool>> at;
        for (int i = 0; i < 25; ++i, ++seen.sequence) {
            for (const ActionTransition& transition : agent.decide(seen)) {
                if (transition.action == "Interact") {
                    at.emplace_back(seen.sequence, transition.down);
                }
            }
        }
        return at;
    };
    EXPECT_EQ(interacts(),
              (std::vector<std::pair<std::uint64_t, bool>>{
                  {0, true}, {1, false}, {10, true}, {11, false}, {20, true}, {21, false}}));
    seen.entities[1].unlockable->unlocked = true;
    EXPECT_TRUE(interacts().empty());
    seen.entities[1].unlockable->unlocked = false;
    seen.entities[1].positionMeters = Vec2{4.0F, 4.6F};
    EXPECT_TRUE(interacts().empty());
}

TEST(ObjectiveSeeking, WalksToTheObjective) {
    Walk walk(AgentStrategy::ObjectiveSeeking, 1,
              room({player({1.5F, 1.5F}), objective(2, {5.5F, 1.5F})}));
    EXPECT_EQ(walk.tick(), Transitions{down("MoveRight")});
    for (int i = 1; i < 38; ++i) {
        EXPECT_TRUE(walk.tick().empty()) << i;
    }
}

// srs.fr.9.14, 9.29: the wall from y = 0 to 4 leaves only the row at the top.
TEST(ObjectiveSeeking, GoesAroundAWall_AndNeverIntoIt) {
    Walk walk(AgentStrategy::ObjectiveSeeking, 1,
              room({player({1.5F, 1.5F}), box(2, {3.5F, 2.5F}, {1.0F, 5.0F}),
                    objective(3, {5.5F, 1.5F})}));
    const auto reached = [&] {
        const Vec2 at = *walk.seen.entities[0].positionMeters;
        return std::abs(at.x - 5.5F) < 0.2F && std::abs(at.y - 1.5F) < 0.2F;
    };
    int ticks = 0;
    for (; ticks < 300 && !reached(); ++ticks) {
        walk.tick();
        const Vec2 at = *walk.seen.entities[0].positionMeters;
        const bool besideTheWall = at.x + 0.5F <= 3.0F + 0.001F || at.x - 0.5F >= 4.0F - 0.001F;
        EXPECT_TRUE(besideTheWall || at.y - 0.5F >= 5.0F - 0.06F) << at.x << ' ' << at.y;
    }
    EXPECT_TRUE(reached());
    EXPECT_LT(ticks, 135); // 12 cells of 10 ticks, and the turns
}

TEST(ObjectiveSeeking, ChoosesTheShorterPath_ThenTheLowerId) {
    Walk nearer(
        AgentStrategy::ObjectiveSeeking, 1,
        room({player({3.5F, 2.5F}), objective(2, {7.5F, 2.5F}), objective(3, {1.5F, 2.5F})}));
    EXPECT_EQ(nearer.tick(), Transitions{down("MoveLeft")});
    Walk same(AgentStrategy::ObjectiveSeeking, 1,
              room({player({3.5F, 2.5F}), objective(2, {5.5F, 2.5F}), objective(3, {1.5F, 2.5F})}));
    EXPECT_EQ(same.tick(), Transitions{down("MoveRight")});
}

// srs.fr.9.45: a disabled role or entity is no target; srs.fr.9.14: nor does it block.
TEST(ObjectiveSeeking, IgnoresInactiveObjectivesAndDisabledWalls) {
    ObservedEntity disabledRole = objective(2, {1.5F, 2.5F});
    disabledRole.objective->enabled = false;
    ObservedEntity wall = box(3, {5.5F, 3.0F}, {1.0F, 6.0F});
    wall.enabled = false;
    Walk walk(AgentStrategy::ObjectiveSeeking, 1,
              room({player({3.5F, 2.5F}), disabledRole, wall, objective(4, {7.5F, 2.5F})}));
    EXPECT_EQ(walk.tick(), Transitions{down("MoveRight")});
}

// srs.fr.9.14: a crate can be pushed; a locked door blocks even with a dynamic body.
TEST(ObjectiveSeeking, DynamicBodiesDoNotBlock_LockedDoorsDo) {
    ObservedEntity crate = box(2, {5.5F, 3.0F}, {1.0F, 6.0F});
    crate.colliders[0].bodyType = ObservedBodyType::Dynamic;
    Observation seen = room({player({3.5F, 2.5F}), crate, objective(4, {7.5F, 2.5F})});
    EXPECT_EQ(PlaytestAgent(AgentStrategy::ObjectiveSeeking, 1).decide(seen),
              Transitions{down("MoveRight")});

    seen.entities[1].unlockable = engine::bridge::ObservedUnlockable{true, 5, 0.1F, false};
    PlaytestAgent locked(AgentStrategy::ObjectiveSeeking, 1);
    PlaytestAgent exploring(AgentStrategy::RandomExploration, 1);
    for (int i = 0; i < 120; ++i, ++seen.sequence) { // srs.fr.9.16: explores for 120 ticks
        EXPECT_EQ(locked.decide(seen), exploring.decide(seen)) << i;
    }
    seen.entities[1].unlockable->unlocked = true; // srs.fr.9.23
    seen.entities[1].colliders[0].sensor = true;
    const Transitions answer = locked.decide(seen);
    ASSERT_FALSE(answer.empty());
    EXPECT_EQ(answer.back(), down("MoveRight"));
}

// srs.fr.9.16: no step closer in 120 ticks excludes the target for 600 ticks.
TEST(ObjectiveSeeking, StuckPlayer_GivesTheTargetUpForAWhile) {
    Observation seen =
        room({player({3.5F, 2.5F}), objective(2, {5.5F, 2.5F}), objective(3, {0.5F, 2.5F})});
    PlaytestAgent agent(AgentStrategy::ObjectiveSeeking, 1);
    std::vector<std::pair<std::uint64_t, Transitions>> changes;
    for (; seen.sequence < 240; ++seen.sequence) {
        if (Transitions answer = agent.decide(seen); !answer.empty()) {
            changes.emplace_back(seen.sequence, std::move(answer));
        }
    }
    ASSERT_EQ(changes.size(), 2U);
    EXPECT_EQ(changes[0], (std::pair{std::uint64_t{0}, Transitions{down("MoveRight")}}));
    EXPECT_EQ(changes[1],
              (std::pair{std::uint64_t{120}, Transitions{up("MoveRight"), down("MoveLeft")}}));
}

// srs.fr.9.38, 9.24: the game's event says that an Objective is reached; the next one follows.
TEST(ObjectiveSeeking, ReachedObjective_IsNotedOnce_AndTheNextOneChosen) {
    Observation seen =
        room({player({3.5F, 2.5F}), objective(2, {4.5F, 2.5F}), objective(3, {0.5F, 2.5F})});
    PlaytestAgent agent(AgentStrategy::ObjectiveSeeking, 1);
    EXPECT_EQ(agent.decide(seen), Transitions{down("MoveRight")});
    ++seen.sequence;
    seen.events = {event("Collision", "a", 2)};
    EXPECT_TRUE(agent.decide(seen).empty());
    EXPECT_TRUE(agent.reachedObjectives().empty());
    ++seen.sequence;
    seen.events = {event("ObjectiveReached", "objective", 2),
                   event("ObjectiveReached", "objective", 2)};
    EXPECT_EQ(agent.decide(seen), (Transitions{up("MoveRight"), down("MoveLeft")}));
    EXPECT_EQ(agent.reachedObjectives(), std::vector<EntityId>{EntityId{2}});
}

// srs.fr.9.15: an Objective comes first, then a door the player has the key of, then a key that a
// locked door needs.
TEST(ObjectiveSeeking, ChoosesObjective_ThenOpenableDoor_ThenNeededKey) {
    Observation seen = room({player({3.5F, 2.5F}), key(2, {3.5F, 4.5F}, 5), key(3, {4.5F, 2.5F}, 6),
                             door(4, {0.5F, 2.5F}, 1.5F), objective(5, {3.5F, 0.5F})});
    const auto first = [&seen] {
        return PlaytestAgent(AgentStrategy::ObjectiveSeeking, 1).decide(seen);
    };
    EXPECT_EQ(first(), Transitions{down("MoveDown")});
    seen.entities[4].enabled = false;
    EXPECT_EQ(first(), Transitions{down("MoveUp")}); // no door needs the nearer key
    seen.entities[0].inventory = engine::bridge::ObservedInventory{true, {5}};
    EXPECT_EQ(first(), Transitions{down("MoveLeft")});
    seen.entities[0].inventory->enabled = false; // srs.fr.9.45: counts as empty
    EXPECT_EQ(first(), Transitions{down("MoveUp")});
}

// srs.fr.9.33, 9.36, 9.38, 9.50: it goes only as near as the door's range needs, stands still and
// presses Interact; the open door is no target any more.
TEST(ObjectiveSeeking, DoorInRange_IsInteractedWith_StandingStill) {
    Observation start = room({player({1.5F, 2.5F}), door(2, {6.5F, 2.5F}, 2.0F)});
    start.entities[0].inventory = engine::bridge::ObservedInventory{true, {5}};
    Walk walk(AgentStrategy::ObjectiveSeeking, 1, start);
    int ticks = 0;
    while (!walk.held["Interact"] && ticks < 100) {
        walk.tick();
        ++ticks;
    }
    EXPECT_NEAR(walk.seen.entities[0].positionMeters->x, 4.5F, 0.11F);
    EXPECT_FALSE(walk.held["MoveRight"]);
    EXPECT_EQ(walk.tick(), Transitions{up("Interact")});
    for (int i = 0; i < 8; ++i) { // not again within 10 ticks
        EXPECT_TRUE(walk.tick().empty());
    }
    EXPECT_EQ(walk.tick(), Transitions{down("Interact")});
    walk.seen.entities[1].unlockable->unlocked = true;
    walk.tick();
    for (int i = 0; i < 50; ++i) {
        walk.tick();
        EXPECT_FALSE(walk.held["Interact"]);
    }
}

// srs.fr.9.36: a door that another one is nearer to everywhere has no approach cell.
TEST(ObjectiveSeeking, DoorBehindANearerDoor_IsNoTarget) {
    ObservedEntity behind = door(3, {7.5F, 2.5F}, 0.9F); // only its neighbours are in range
    ObservedEntity wall = box(4, {7.5F, 1.5F});
    ObservedEntity other = box(5, {7.5F, 3.5F});
    ObservedEntity nearer = door(6, {6.5F, 2.5F}, 1.5F);
    nearer.unlockable->requiredItemId = 7; // not held
    Observation seen = room({player({3.5F, 2.5F}), behind, wall, other, nearer});
    seen.entities[0].inventory = engine::bridge::ObservedInventory{true, {5}};
    PlaytestAgent seeking(AgentStrategy::ObjectiveSeeking, 1);
    PlaytestAgent exploring(AgentStrategy::RandomExploration, 1);
    EXPECT_EQ(seeking.decide(seen), exploring.decide(seen));
}

// srs.fr.9.33: on the way to something else it leaves the doors it passes alone.
TEST(ObjectiveSeeking, PassedDoor_IsNotInteractedWith) {
    Walk walk(
        AgentStrategy::ObjectiveSeeking, 1,
        room({player({1.5F, 1.5F}), door(2, {3.5F, 2.5F}, 5.0F), objective(3, {6.5F, 1.5F})}));
    for (int i = 0; i < 45; ++i) {
        walk.tick();
        EXPECT_FALSE(walk.held["Interact"]) << i;
    }
}

// srs.fr.9.16: UnlockFailed excludes the door at once.
TEST(ObjectiveSeeking, FailedUnlock_ExcludesTheDoor) {
    Observation seen =
        room({player({3.5F, 2.5F}), door(2, {5.5F, 2.5F}, 0.5F), door(3, {0.5F, 2.5F}, 1.5F)});
    seen.entities[1].unlockable->interactionRangeMeters = 1.2F;
    seen.entities[0].inventory = engine::bridge::ObservedInventory{true, {5}};
    PlaytestAgent agent(AgentStrategy::ObjectiveSeeking, 1);
    EXPECT_EQ(agent.decide(seen), Transitions{down("MoveRight")});
    ++seen.sequence;
    seen.events = {event("UnlockFailed", "unlockable", 3)};
    EXPECT_TRUE(agent.decide(seen).empty()); // not its target
    ++seen.sequence;
    seen.events = {event("UnlockFailed", "unlockable", 2)};
    EXPECT_EQ(agent.decide(seen), (Transitions{up("MoveRight"), down("MoveLeft")}));
}

// srs.fr.9.24: a collected item ends the exploration, which would take 120 ticks.
TEST(ObjectiveSeeking, CollectedItem_MakesItChooseAgain) {
    Observation seen = room({player({3.5F, 2.5F}), door(2, {6.5F, 2.5F}, 1.5F)});
    PlaytestAgent agent(AgentStrategy::ObjectiveSeeking, 1);
    (void)agent.decide(seen); // nothing to do without a key
    ++seen.sequence;
    seen.entities[0].inventory = engine::bridge::ObservedInventory{true, {5}};
    seen.events = {event("ItemCollected", "item", 9)};
    const Transitions answer = agent.decide(seen);
    ASSERT_FALSE(answer.empty());
    EXPECT_EQ(answer.back(), down("MoveRight"));
}

// srs.fr.9.34: a new target releases the action, even when the same one follows.
TEST(ObjectiveSeeking, NewTarget_ReleasesTheHeldAction) {
    Observation seen =
        room({player({3.5F, 2.5F}), objective(2, {4.5F, 2.5F}), objective(3, {6.5F, 2.5F})});
    PlaytestAgent agent(AgentStrategy::ObjectiveSeeking, 1);
    EXPECT_EQ(agent.decide(seen), Transitions{down("MoveRight")});
    ++seen.sequence;
    seen.entities[1].objective->enabled = false;
    EXPECT_EQ(agent.decide(seen), (Transitions{up("MoveRight"), down("MoveRight")}));
    ++seen.sequence;
    EXPECT_TRUE(agent.decide(seen).empty());
}

// srs.fr.9.49: a new wall on the next cell makes it plan again at once.
TEST(ObjectiveSeeking, BlockedPath_IsPlannedAgain) {
    Observation seen = room({player({3.5F, 2.5F}), objective(2, {6.5F, 2.5F})});
    PlaytestAgent agent(AgentStrategy::ObjectiveSeeking, 1);
    EXPECT_EQ(agent.decide(seen), Transitions{down("MoveRight")});
    ++seen.sequence;
    seen.entities.push_back(box(5, {4.5F, 2.5F}));
    const Transitions answer = agent.decide(seen);
    ASSERT_EQ(answer.size(), 2U);
    EXPECT_EQ(answer[0], up("MoveRight"));
    EXPECT_TRUE(answer[1] == down("MoveUp") || answer[1] == down("MoveDown"));
}

// srs.fr.9.49: an obstacle anywhere on the rest of the path, not only in the next cell.
TEST(ObjectiveSeeking, PathBlockedFartherOn_IsPlannedAgainAtOnce) {
    Observation seen =
        room({player({3.5F, 2.5F}), objective(2, {6.5F, 2.5F}), box(3, {5.0F, 3.5F}, {2.0F, 1.0F}),
              box(4, {5.0F, 1.5F}, {2.0F, 1.0F})});
    PlaytestAgent agent(AgentStrategy::ObjectiveSeeking, 1);
    EXPECT_EQ(agent.decide(seen), Transitions{down("MoveRight")}); // through the corridor
    ++seen.sequence;
    seen.entities.push_back(box(5, {5.5F, 2.5F})); // its far end
    const Transitions answer = agent.decide(seen);
    ASSERT_EQ(answer.size(), 2U);
    EXPECT_EQ(answer[0], up("MoveRight"));
    EXPECT_TRUE(answer[1] == down("MoveUp") || answer[1] == down("MoveDown"));
}

// srs.fr.9.27: what the player's colliders become later does not change the plan.
TEST(ObjectiveSeeking, Footprint_StaysAsItWasAtTheStart) {
    Walk walk(AgentStrategy::ObjectiveSeeking, 1,
              room({player({1.5F, 2.5F}), objective(2, {6.5F, 2.5F}),
                    box(3, {4.0F, 3.5F}, {4.0F, 1.0F}), box(4, {4.0F, 1.5F}, {4.0F, 1.0F})}));
    walk.tick();
    walk.seen.entities[0].colliders[0].bounds = {{0.0F, 0.0F}, {3.0F, 5.0F}};
    for (int i = 0; i < 60; ++i) {
        walk.tick();
    }
    EXPECT_NEAR(walk.seen.entities[0].positionMeters->x, 6.5F, 0.2F);
    EXPECT_NEAR(walk.seen.entities[0].positionMeters->y, 2.5F, 0.2F);
}

// srs.fr.9.45: a disabled Inventory is an empty one, and disabled roles are none.
TEST(ObjectiveSeeking, InactiveInventoryKeyAndDoor_AreIgnored) {
    ObservedEntity carrier = player({3.5F, 2.5F});
    carrier.inventory = engine::bridge::ObservedInventory{true, {5}};
    const Observation seen = room({carrier, door(2, {6.5F, 2.5F}, 1.2F), key(3, {0.5F, 2.5F}, 5)});
    const auto first = [&](auto change) {
        Observation changed = seen;
        change(changed);
        return PlaytestAgent(AgentStrategy::ObjectiveSeeking, 1).decide(changed);
    };
    const Transitions exploring = PlaytestAgent(AgentStrategy::RandomExploration, 1).decide(seen);
    EXPECT_EQ(first([](Observation&) {}), Transitions{down("MoveRight")});
    const auto noInventory = [](Observation& o) { o.entities[0].inventory->enabled = false; };
    EXPECT_EQ(first(noInventory), Transitions{down("MoveLeft")});
    EXPECT_EQ(first([&](Observation& o) {
                  noInventory(o);
                  o.entities[2].collectible->enabled = false;
              }),
              exploring);
    EXPECT_EQ(first([&](Observation& o) {
                  noInventory(o);
                  o.entities[1].unlockable->enabled = false; // so nothing needs the key
              }),
              exploring);
}

// srs.fr.9.37, 9.38: an Objective that is also a locked Unlockable blocks like a door, and is
// reached like an Objective: by going there, not by Interact from a distance.
TEST(ObjectiveSeeking, LockedObjective_BlocksItsCells_AndIsNoDoorToOpen) {
    ObservedEntity vault = objective(2, {6.5F, 2.5F});
    vault.unlockable = engine::bridge::ObservedUnlockable{true, 5, 2.0F, false};
    Walk walk(AgentStrategy::ObjectiveSeeking, 1, room({player({3.5F, 2.5F}), vault}));
    EXPECT_EQ(walk.tick(), Transitions{down("MoveRight")});
    for (int i = 0; i < 28; ++i) {
        EXPECT_EQ(walk.tick(), Transitions{}) << i;
    }

    vault.unlockable->interactionRangeMeters = 0.1F;
    vault.colliders[0].sensor = false;
    const Observation solid = room({player({3.5F, 2.5F}), vault});
    EXPECT_EQ(PlaytestAgent(AgentStrategy::ObjectiveSeeking, 1).decide(solid),
              PlaytestAgent(AgentStrategy::RandomExploration, 1).decide(solid));
}

// srs.fr.9.26: without map bounds, the box around the other colliders, one player larger.
TEST(ObjectiveSeeking, WithoutMapBounds_PlansAroundTheColliders) {
    Observation seen =
        room({player({2.0F, 1.0F}), box(2, {3.5F, 1.0F}), objective(3, {5.0F, 1.0F})});
    seen.mapBounds.clear(); // so the area is (2, -0.5) to (6.5, 2.5): there is a row on each side
    Walk walk(AgentStrategy::ObjectiveSeeking, 1, seen);
    for (int i = 0; i < 80; ++i) {
        walk.tick();
    }
    EXPECT_NEAR(walk.seen.entities[0].positionMeters->x, 5.0F, 0.2F);
    EXPECT_NEAR(walk.seen.entities[0].positionMeters->y, 1.0F, 0.2F);
}

// srs.fr.9.30, 9.31.
TEST(PlaytestAgentStart, RefusesWhatItCannotPlay) {
    const Observation good = room({player({1.5F, 1.5F}), objective(2, {5.5F, 1.5F})});
    EXPECT_FALSE(agentStartProblem(AgentStrategy::RandomExploration, good));
    EXPECT_FALSE(agentStartProblem(AgentStrategy::ObjectiveSeeking, good));
    const auto problem = [&](auto change, AgentStrategy strategy) {
        Observation seen = good;
        change(seen);
        return agentStartProblem(strategy, seen).value_or("");
    };
    constexpr AgentStrategy random = AgentStrategy::RandomExploration;
    constexpr AgentStrategy seeking = AgentStrategy::ObjectiveSeeking;
    const auto noPlayer = [](Observation& o) { o.entities[0].playerInput->enabled = false; };
    EXPECT_EQ(problem(noPlayer, random),
              "No player: add an enabled Player Input to an enabled entity");
    const auto noMoves = [](Observation& o) { o.inputActions = {"Interact"}; };
    EXPECT_EQ(problem(noMoves, random), "The Input Map has no movement actions");
    const auto noInteract = [](Observation& o) { o.inputActions.pop_back(); };
    EXPECT_EQ(problem(noInteract, random), "");
    EXPECT_EQ(problem(noInteract, seeking),
              "Objective-seeking needs Move Up, Move Down, Move Left, Move Right and Interact");
    const auto noCollider = [](Observation& o) { o.entities[0].colliders[0].enabled = false; };
    EXPECT_EQ(problem(noCollider, random), "");
    EXPECT_EQ(problem(noCollider, seeking), "The player has no collider");
    const auto flat = [](Observation& o) {
        o.entities[0].colliders[0].bounds.max.y = o.entities[0].colliders[0].bounds.min.y;
    };
    EXPECT_EQ(problem(flat, seeking), "The player's colliders have zero size");
    const auto nothingElse = [](Observation& o) {
        o.mapBounds.clear();
        o.entities.pop_back();
    };
    EXPECT_EQ(problem(nothingElse, seeking),
              "Objective-seeking needs map bounds or colliders other than the player's");
    const auto huge = [](Observation& o) { o.mapBounds[0].max = {1e6F, 1e6F}; };
    EXPECT_NE(problem(huge, seeking).find("too large"), std::string::npos);

    Observation seen = good;
    noPlayer(seen);
    EXPECT_THROW((void)PlaytestAgent(random, 1).decide(seen), engine::RunError);
}

// srs.fr.9.22: the enabled player with the lowest ID; losing it is no error.
TEST(ObjectiveSeeking, PlayerThatDisappears_LeavesTheAgentExploring) {
    Observation seen = room({player({3.5F, 2.5F}), objective(2, {6.5F, 2.5F})});
    PlaytestAgent agent(AgentStrategy::ObjectiveSeeking, 1);
    EXPECT_EQ(agent.decide(seen), Transitions{down("MoveRight")});
    seen.entities[0].enabled = false;
    for (++seen.sequence; seen.sequence < 300; ++seen.sequence) {
        EXPECT_NO_THROW((void)agent.decide(seen));
    }
}
