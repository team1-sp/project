// The rules of the missing collider and out of bounds checks (US-9.4; srs.fr.9.4, 9.7, 9.18 to
// 9.22, 9.45).
#include <cstdint>
#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "../ecs/ecs_test_helpers.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/ecs_simulation.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/tag_id.hpp"
#include "engine/headless/bug_checks.hpp"
#include "engine/headless/headless_run.hpp"
#include "engine/scripting/script_library.hpp"

namespace {

using engine::Entity;
using engine::EntityId;
using engine::RunOutcome;
using engine::Vec2;
using engine::headless::BugChecks;
using engine::headless::BugClass;
using engine::headless::BugDetector;
using engine::headless::DetectedBug;

class BugChecksTest : public ::testing::Test {
protected:
    Entity entity(std::uint64_t id, Vec2 at = {}) {
        const Entity e = world.createEntity(EntityId{id});
        world.add(e, engine::PositionComponent{at.x, at.y});
        return e;
    }
    std::vector<EntityId> missing() {
        BugChecks checks;
        checks.outOfBounds = false;
        BugDetector detector(world, checks);
        detector.check(0);
        std::vector<EntityId> found;
        for (const DetectedBug& bug : detector.bugs()) {
            EXPECT_EQ(bug.bugClass, BugClass::MissingCollider);
            found.insert(found.end(), bug.entities.begin(), bug.entities.end());
        }
        return found;
    }
    // Moves entity `e` to `at` in tick `tick` of a run.
    void moveIn(engine::Tick tick, Entity e, Vec2 at) {
        world.systems().add(ecs_test::testSystem(
            [](engine::SystemDescription& d) {
                ecs_test::named("Mover", engine::TickPhase::GameplayRules)(d);
                d.writes<engine::PositionComponent>();
            },
            [this, tick, e, at](engine::SystemContext& ctx) {
                if (ctx.tick() == tick) {
                    world.get<engine::PositionComponent>(e) = {at.x, at.y};
                }
            }));
    }

    std::unique_ptr<engine::scripting::GameTypes> types = engine::scripting::GameTypes::standard();
    engine::World world{types->types()};
};

} // namespace

TEST_F(BugChecksTest, EntitiesWithAnActiveRole_NeedACollider) {
    entity(1); // decoration
    world.add(entity(2), engine::RigidBodyComponent{});
    world.add(entity(3), engine::CollectibleComponent{});
    world.add(entity(4), engine::UnlockableComponent{});
    world.add(entity(5), engine::ObjectiveComponent{});
    world.get<engine::EntityInfoComponent>(entity(6)).tag = engine::obstacleTag;
    world.add(entity(7), engine::PlayerInputComponent{}); // no role of srs.fr.9.18
    EXPECT_EQ(missing(),
              (std::vector{EntityId{2}, EntityId{3}, EntityId{4}, EntityId{5}, EntityId{6}}));
}

TEST_F(BugChecksTest, DisabledRolesAndEntities_NeedNone_DisabledCollidersDoNotCount) {
    const Entity role = entity(1);
    world.add(role, engine::ObjectiveComponent{});
    world.setComponentEnabled<engine::ObjectiveComponent>(role, false);
    const Entity off = entity(2);
    world.add(off, engine::ObjectiveComponent{});
    world.setEnabled(off, false);
    const Entity covered = entity(3);
    world.add(covered, engine::ObjectiveComponent{});
    world.add(covered, engine::CircleColliderComponent{});
    EXPECT_TRUE(missing().empty());
    world.setComponentEnabled<engine::CircleColliderComponent>(covered, false);
    EXPECT_EQ(missing(), std::vector{EntityId{3}});
}

TEST_F(BugChecksTest, ABugIsRecordedOnce_AtItsFirstTick) {
    const Entity goal = entity(4);
    BugDetector detector(world, {});
    EXPECT_FALSE(detector.check(0));
    world.add(goal, engine::ObjectiveComponent{});
    EXPECT_TRUE(detector.check(7));
    EXPECT_FALSE(detector.check(8));
    EXPECT_EQ(detector.bugs(),
              (std::vector{DetectedBug{BugClass::MissingCollider, 7, {EntityId{4}}}}));
}

// srs.fr.9.20: outside every rectangle; the edge is inside. srs.fr.9.22: the lowest ID.
TEST_F(BugChecksTest, OutOfBounds_IsThePlayerOutsideEveryRectangle) {
    const Entity player = entity(1);
    world.add(player, engine::PlayerInputComponent{});
    const Entity second = entity(2, {50.0F, 0.0F});
    world.add(second, engine::PlayerInputComponent{});
    BugChecks checks;
    checks.mapBounds = {{{0.0F, 0.0F}, {4.0F, 4.0F}}, {{10.0F, 0.0F}, {12.0F, 4.0F}}};
    BugDetector detector(world, checks);
    auto& at = world.get<engine::PositionComponent>(player);
    for (const Vec2 inside : {Vec2{2.0F, 2.0F}, Vec2{4.0F, 0.0F}, Vec2{10.0F, 4.0F}}) {
        at = {inside.x, inside.y};
        EXPECT_FALSE(detector.check(1));
    }
    at = {7.0F, 2.0F}; // between the two
    EXPECT_TRUE(detector.check(2));
    world.setEnabled(player, false); // now the other one is the player
    EXPECT_TRUE(detector.check(3));
    EXPECT_FALSE(detector.check(4));
    EXPECT_EQ(detector.bugs(), (std::vector{DetectedBug{BugClass::OutOfBounds, 2, {EntityId{1}}},
                                            DetectedBug{BugClass::OutOfBounds, 3, {EntityId{2}}}}));
}

TEST_F(BugChecksTest, WithoutMapBounds_OutOfBoundsIsNotLookedFor) { // srs.fr.9.21
    world.add(entity(1, {1e6F, 0.0F}), engine::PlayerInputComponent{});
    BugDetector detector(world, {});
    EXPECT_FALSE(detector.check(0));
    EXPECT_EQ(BugChecks{}.classes(), std::vector{BugClass::MissingCollider});
    BugChecks both;
    both.mapBounds.push_back({{0.0F, 0.0F}, {1.0F, 1.0F}});
    EXPECT_EQ(both.classes(), (std::vector{BugClass::MissingCollider, BugClass::OutOfBounds}));
}

// srs.fr.7.9, 9.8: the report lists the bugs, and Stop on failure ends the run at the first.
TEST_F(BugChecksTest, HeadlessRun_ReportsBugs_AndStopsOnlyWhenAsked) {
    const Entity player = entity(1);
    world.add(player, engine::PlayerInputComponent{});
    moveIn(3, player, {5.0F, 0.0F});
    engine::EcsSimulation simulation(world);
    engine::headless::HeadlessRunConfig config;
    config.settings.maxTicks = 6;
    config.bugChecks.emplace();
    config.bugChecks->mapBounds = {{{-1.0F, -1.0F}, {1.0F, 1.0F}}};
    const std::vector expected{DetectedBug{BugClass::OutOfBounds, 3, {EntityId{1}}}};

    const engine::headless::RunReport all =
        engine::headless::HeadlessRun(world, simulation).run(config).report;
    EXPECT_EQ(all.outcome, RunOutcome::MaxTicks);
    EXPECT_EQ(all.bugs, expected);
    EXPECT_EQ(all.checkedBugClasses, config.bugChecks->classes());

    world.get<engine::PositionComponent>(player) = {};
    config.settings.stopOnFailure = true;
    const engine::headless::RunReport stopped =
        engine::headless::HeadlessRun(world, simulation).run(config).report;
    EXPECT_EQ(stopped.outcome, RunOutcome::Failure);
    EXPECT_EQ(stopped.ticksExecuted, 4U);
    EXPECT_EQ(stopped.bugs, expected);
}

// srs.fr.9.4: checked at tick 0, before any system could repair or remove the entity.
TEST_F(BugChecksTest, HeadlessRun_ChecksTheStartState) {
    const Entity goal = entity(1);
    world.add(goal, engine::ObjectiveComponent{});
    world.systems().add(ecs_test::testSystem(
        ecs_test::named("Hider", engine::TickPhase::GameplayRules),
        [this, goal](engine::SystemContext&) { world.setEnabled(goal, false); }));
    engine::EcsSimulation simulation(world);
    engine::headless::HeadlessRunConfig config;
    config.settings.maxTicks = 2;
    config.bugChecks.emplace();
    EXPECT_EQ(engine::headless::HeadlessRun(world, simulation).run(config).report.bugs,
              (std::vector{DetectedBug{BugClass::MissingCollider, 0, {EntityId{1}}}}));
}
