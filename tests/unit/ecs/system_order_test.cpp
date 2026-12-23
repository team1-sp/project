// The run order of systems (US-2.3, US-2.9; srs.fr.2.14, 2.49 to 2.53).
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ecs_test_helpers.hpp"
#include "engine/core/run_error.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"

using ecs_test::named;
using ecs_test::testSystem;
using engine::RunError;
using engine::SystemDescription;
using engine::SystemId;
using engine::TickPhase;
using engine::World;

namespace {

constexpr TickPhase rules = TickPhase::GameplayRules;

// A system in GameplayRules with optional before/after rules.
engine::SystemFactory ruled(std::string name, std::vector<std::string> before,
                            std::vector<std::string> after, std::string group = "") {
    return testSystem([=](SystemDescription& d) {
        d.name(name).purpose("Ordered system " + name + ".");
        if (group.empty()) {
            d.phase(rules);
        } else {
            d.group(group);
        }
        for (const std::string& target : before) {
            d.runsBefore(target);
        }
        for (const std::string& target : after) {
            d.runsAfter(target);
        }
    });
}

std::vector<std::string> namesInOrder(const World& world, TickPhase phase) {
    std::vector<std::string> names;
    for (const SystemId id : world.systems().runOrder(phase)) {
        names.push_back(world.systems().declaration(id).name);
    }
    return names;
}

} // namespace

TEST(SystemOrder, WithoutRules_IsTheRegistrationOrderPerPhase) {
    World world{ecs_test::types()};
    world.systems().add(testSystem(named("A", rules)));
    world.systems().add(testSystem(named("Early", TickPhase::GameplayInput)));
    world.systems().add(testSystem(named("B", rules)));

    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"A", "B"}));
    EXPECT_EQ(namesInOrder(world, TickPhase::GameplayInput), (std::vector<std::string>{"Early"}));
    EXPECT_EQ(world.systems().orderIndex(world.systems().find("Early").value()), 0u);
}

// srs.fr.2.50, 2.50: before/after rules reorder, the rest keeps registration order.
TEST(SystemOrder, RunsAfter_PlacesTheSystemAfterTheOther) {
    World world{ecs_test::types()};
    world.systems().add(ruled("Collect", {}, {"Move"}));
    world.systems().add(ruled("Score", {}, {}));
    world.systems().add(ruled("Move", {}, {}));

    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"Score", "Move", "Collect"}));
}

// A rule naming a group applies to each system in it.
TEST(SystemOrder, RuleNamingAGroup_AppliesToItsMembers) {
    World world{ecs_test::types()};
    world.systems().defineGroup("Physicsy", rules, "Systems that run first.");
    world.systems().add(ruled("Last", {}, {"Physicsy"}));
    world.systems().add(ruled("G1", {}, {}, "Physicsy"));
    world.systems().add(ruled("G2", {}, {}, "Physicsy"));

    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"G1", "G2", "Last"}));
}

// srs.fr.2.51: the manual order is kept where the rules allow it.
TEST(SystemOrder, ManualOrder_IsKeptWhereTheRulesAllow) {
    World world{ecs_test::types()};
    const SystemId a = world.systems().add(ruled("A", {}, {}));
    const SystemId b = world.systems().add(ruled("B", {}, {}));
    const SystemId c = world.systems().add(ruled("C", {"A"}, {})); // C before A

    const std::vector<SystemId> manual = {a, b, c};
    EXPECT_TRUE(world.systems().setManualOrder(manual).accepted);
    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"B", "C", "A"}));

    const std::vector<SystemId> incomplete = {a, b};
    EXPECT_FALSE(world.systems().setManualOrder(incomplete).accepted);
}

// srs.fr.25.6: the default order goes by group, then built-in before project systems, then name.
TEST(SystemOrder, DefaultOrder_IsByGroupOriginAndName) {
    World world{ecs_test::types()};
    world.systems().defineGroup("Second", rules, "Defined first.");
    world.systems().defineGroup("First", rules, "Defined second.");
    world.systems().addGameplay(ruled("Zed", {}, {}, "First"));
    world.systems().addGameplay(ruled("Alpha", {}, {}, "First"));
    world.systems().add(ruled("Engine", {}, {}, "First"));
    world.systems().addGameplay(ruled("Beta", {}, {}, "Second"));
    world.systems().add(ruled("Loose", {}, {}));

    EXPECT_TRUE(world.systems().setSavedOrder({}).accepted);
    EXPECT_EQ(namesInOrder(world, rules),
              (std::vector<std::string>{"Loose", "Beta", "Engine", "Alpha", "Zed"}));
}

// srs.fr.25.3: a saved order skips systems that are gone; a new system goes to its default place.
TEST(SystemOrder, SavedOrder_FitsChangedSystems) {
    World world{ecs_test::types()};
    for (const char* name : {"D", "C", "B", "A"}) {
        world.systems().add(ruled(name, {}, {}));
    }
    const std::vector<std::string> saved = {"D", "Gone", "B", "D", "A"}; // C is new
    EXPECT_TRUE(world.systems().setSavedOrder(saved).accepted);
    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"D", "B", "C", "A"}));
}

// srs.fr.2.52: a cycle is refused, the last valid order stays and the cycle is named.
TEST(SystemOrder, Cycle_IsRefusedAndTheLastValidOrderStays) {
    World world{ecs_test::types()};
    world.systems().add(ruled("A", {}, {}));
    world.systems().add(ruled("B", {}, {"A"}));
    world.systems().add(ruled("Bystander", {}, {}));

    try {
        world.systems().add(ruled("C", {"A"}, {"B"})); // A < B < C < A
        FAIL() << "the cycle was accepted";
    } catch (const RunError& error) {
        const std::string message = error.what();
        EXPECT_NE(message.find("cycle"), std::string::npos) << message;
        EXPECT_NE(message.find("A, B, C"), std::string::npos) << message;
        EXPECT_EQ(message.find("Bystander"), std::string::npos) << message;
    }
    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"A", "B", "Bystander"}));
    EXPECT_FALSE(world.systems().find("C").has_value());
}

// srs.fr.2.52: a rule across phases is fine when the phase order keeps it, refused otherwise.
TEST(SystemOrder, RulesAcrossPhases_AreIgnoredOrRefusedByThePhaseOrder) {
    World world{ecs_test::types()};
    world.systems().add(testSystem(named("Input", TickPhase::GameplayInput)));
    world.systems().add(ruled("Fine", {}, {"Input"})); // GameplayRules after GameplayInput: kept

    try {
        world.systems().add(ruled("Wrong", {"Input"}, {}));
        FAIL() << "the contradicting rule was accepted";
    } catch (const RunError& error) {
        const std::string message = error.what();
        EXPECT_NE(message.find("GameplayRules"), std::string::npos) << message;
        EXPECT_NE(message.find("GameplayInput"), std::string::npos) << message;
    }
    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"Fine"}));
}

// srs.fr.2.52: only the systems in the cycle are named, not those that run after it.
TEST(SystemOrder, SystemsAfterACycle_AreNotNamed) {
    World world{ecs_test::types()};
    world.systems().add(ruled("A", {"B"}, {}));
    world.systems().add(ruled("C", {"D"}, {}));
    world.systems().add(ruled("Between", {"C"}, {"A"}));
    world.systems().add(ruled("D", {}, {}));
    try {
        world.systems().add(ruled("B", {"A"}, {}));
        FAIL() << "the cycle was accepted";
    } catch (const RunError& error) {
        const std::string message = error.what();
        EXPECT_NE(message.find("cycle between A, B"), std::string::npos) << message;
        EXPECT_EQ(message.find("Between"), std::string::npos) << message;
        EXPECT_EQ(message.find("C,"), std::string::npos) << message;
    }
}

// srs.fr.2.50, 2.52: rules that name groups can form a cycle and can contradict the phases.
TEST(SystemOrder, RulesNamingGroups_AreCheckedLikeRulesNamingSystems) {
    World world{ecs_test::types()};
    world.systems().defineGroup("Doors", rules, "Door rules.");
    world.systems().defineGroup("Keys", rules, "Key rules.");
    world.systems().defineGroup("Reading", TickPhase::GameplayInput, "Reads the input.");
    world.systems().add(ruled("Open", {"Keys"}, {}, "Doors"));
    world.systems().add(ruled("PickUp", {}, {}, "Keys"));
    world.systems().add(ruled("Read", {}, {}, "Reading"));

    const auto refusal = [&world](const engine::SystemFactory& factory) -> std::string {
        try {
            world.systems().add(factory);
        } catch (const RunError& error) {
            return error.what();
        }
        return "";
    };
    // Turn runs before the group Doors, but Open of Doors runs before Turn's group Keys.
    EXPECT_NE(refusal(ruled("Turn", {"Doors"}, {}, "Keys")).find("cycle between Open, Turn"),
              std::string::npos);
    const std::string phases = refusal(ruled("Late", {"Reading"}, {}));
    EXPECT_NE(phases.find("Late runs before Read"), std::string::npos) << phases;
    EXPECT_NE(phases.find("GameplayRules and GameplayInput"), std::string::npos) << phases;
    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"Open", "PickUp"}));
}

// srs.fr.2.51: a refused change also keeps the user's manual order.
TEST(SystemOrder, ManualOrder_StaysAfterARefusedSystem) {
    World world{ecs_test::types()};
    const SystemId a = world.systems().add(ruled("A", {}, {}));
    const SystemId b = world.systems().add(ruled("B", {}, {}));
    ASSERT_TRUE(world.systems().setManualOrder(std::vector<SystemId>{b, a}).accepted);

    EXPECT_THROW(world.systems().add(ruled("C", {"A"}, {"A"})), RunError);
    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"B", "A"}));

    world.systems().add(ruled("D", {}, {}));
    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"B", "A", "D"}));
}

// srs.fr.2.53: a disabled group keeps its place, so enabling it brings the same order back.
TEST(SystemOrder, DisabledGroup_KeepsItsPlace) {
    World world{ecs_test::types()};
    world.systems().defineGroup("Doors", rules, "Door rules.");
    world.systems().add(ruled("Open", {}, {}, "Doors"));
    world.systems().add(ruled("Score", {}, {"Doors"}));
    world.systems().setGroupEnabled("Doors", false);
    EXPECT_FALSE(world.systems().isGroupEnabled("Doors"));

    world.systems().add(ruled("First", {"Doors"}, {}));

    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"First", "Open", "Score"}));
    EXPECT_THROW(world.systems().setGroupEnabled("Windows", false), RunError);
}

TEST(SystemOrder, RuleNamingAnUnknownSystem_IsIgnored) {
    World world{ecs_test::types()};
    world.systems().add(ruled("A", {"Ghost"}, {"Phantom"}));

    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"A"}));
}

// srs.fr.3.47: a fixed place wins over registration and the manual order; a rule against it is
// refused like a cycle.
TEST(SystemOrder, FixedPlaces_HoldWhateverTheManualOrder) {
    World world{ecs_test::types()};
    const auto placed = [](std::string name, engine::PhasePlace place) {
        return testSystem([=](SystemDescription& d) {
            d.name(name).purpose("Placed system.").phase(rules).place(place);
        });
    };
    world.systems().add(placed("Last", engine::PhasePlace::AfterDispatch));
    world.systems().add(ruled("A", {}, {}));
    world.systems().add(placed("First", engine::PhasePlace::First));
    world.systems().add(ruled("B", {}, {}));

    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"First", "A", "B", "Last"}));
    EXPECT_TRUE(world.systems().setManualOrder(std::vector<SystemId>{0, 3, 1, 2}).accepted);
    EXPECT_EQ(namesInOrder(world, rules), (std::vector<std::string>{"First", "B", "A", "Last"}));
    EXPECT_THROW(world.systems().add(ruled("C", {"First"}, {})), RunError);
}

// srs.fr.2.128
TEST(SystemOrder, FixedPlace_IsRefusedInAGroup) {
    World world{ecs_test::types()};
    world.systems().defineGroup("Rules", rules, "The game's rules.");
    EXPECT_THROW(world.systems().add(testSystem([](SystemDescription& d) {
        d.name("Eager").purpose("Wants a group.").group("Rules").place(engine::PhasePlace::First);
    })),
                 RunError);
}

TEST(SystemOrder, FixedPlace_IsRefusedForAGameplaySystem) {
    World world{ecs_test::types()};
    world.systems().defineGroup("Rules", rules, "The game's rules.");
    EXPECT_THROW(world.systems().addGameplay(testSystem([](SystemDescription& d) {
        d.name("Eager")
            .purpose("Wants to be first.")
            .group("Rules")
            .place(engine::PhasePlace::First);
    })),
                 RunError);
}
