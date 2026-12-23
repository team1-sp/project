// Entity references in component fields (US-2.8; srs.fr.2.43, 2.44; D-18).
#include <algorithm>
#include <cstddef>

#include <gtest/gtest.h>

#include "ecs_test_helpers.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/command_buffer.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace {

using ecs_test::FollowComponent;
using ecs_test::runTick;
using ecs_test::testSystem;
using engine::Entity;
using engine::EntityId;
using engine::noEntity;
using engine::SystemContext;
using engine::SystemDescription;
using engine::TickPhase;
using engine::World;

Entity follower(World& world, EntityId target) {
    const Entity e = world.createEntity();
    world.add(e, FollowComponent{target, 2.5f});
    return e;
}

EntityId targetOf(const World& world, Entity e) {
    return world.get<FollowComponent>(e).target;
}

} // namespace

// srs.fr.2.43: a component field refers to another entity by its entity ID; the registry lists
// such fields for reference clearing, without the hierarchy links.
TEST(EntityReference, Field_HoldsTheEntityIdOfAnotherEntity) {
    const engine::TypeRegistry& types = ecs_test::types();
    const engine::ComponentTypeInfo& follow = *types.find<FollowComponent>();
    const auto references = types.entityReferences();
    ASSERT_EQ(references.size(), 1u);
    EXPECT_EQ(references[0].typeIndex, follow.index);
    EXPECT_EQ(references[0].offset, offsetof(FollowComponent, target));

    World world{types};
    const Entity leader = world.createEntity();
    const Entity e = follower(world, world.idOf(leader));

    EXPECT_EQ(world.find(targetOf(world, e)), leader);
}

// srs.fr.2.45: destroying an entity empties every reference to it and to its destroyed
// descendants; other references and fields stay.
TEST(EntityReference, DestroyEntity_EmptiesEveryReferenceToIt) {
    World world{ecs_test::types()};
    const Entity leader = world.createEntity();
    const Entity child = world.createEntity();
    world.setParent(child, leader);
    const Entity other = world.createEntity();
    const Entity toLeader = follower(world, world.idOf(leader));
    const Entity toChild = follower(world, world.idOf(child));
    const Entity toOther = follower(world, world.idOf(other));

    world.destroyEntity(leader);

    EXPECT_EQ(targetOf(world, toLeader), noEntity);
    EXPECT_EQ(targetOf(world, toChild), noEntity);
    EXPECT_EQ(targetOf(world, toOther), world.idOf(other));
    EXPECT_EQ(world.get<FollowComponent>(toLeader).distanceMeters, 2.5f);
}

// srs.fr.2.45, 2.116: a destruction request empties the references at the end of the phase;
// until then the systems of the phase still read the old ID.
TEST(EntityReference, DestroyRequest_EmptiesReferencesAtTheEndOfThePhase) {
    World world{ecs_test::types()};
    const Entity leader = world.createEntity();
    const EntityId leaderId = world.idOf(leader);
    const Entity e = follower(world, leaderId);
    EntityId seenInPhase = noEntity;
    world.systems().add(testSystem(
        [](SystemDescription& d) {
            d.name("Destroyer").purpose("Destroys the leader.").phase(TickPhase::GameplayRules);
            d.destroysEntities();
        },
        [leader](SystemContext& ctx) {
            if (ctx.isAlive(leader)) {
                ctx.commands().destroy(leader);
            }
        }));
    world.systems().add(testSystem(
        [](SystemDescription& d) {
            d.name("Watcher").purpose("Reads the reference.").phase(TickPhase::GameplayRules);
            d.reads<FollowComponent>();
        },
        [e, &seenInPhase](SystemContext& ctx) {
            seenInPhase = ctx.get<const FollowComponent>(e).target;
        }));

    runTick(world, 0);

    EXPECT_EQ(seenInPhase, leaderId);
    EXPECT_EQ(targetOf(world, e), noEntity);
}

// srs.fr.2.45, design §9: an entity created and destroyed in one phase never appears, but a
// reference to it stored in that phase is emptied too.
TEST(EntityReference, EntityCreatedAndDestroyedInOnePhase_LeavesNoReference) {
    World world{ecs_test::types()};
    const Entity e = follower(world, noEntity);
    world.systems().add(testSystem(
        [](SystemDescription& d) {
            d.name("Spawner")
                .purpose("Spawns and drops an entity.")
                .phase(TickPhase::GameplayRules);
            d.createsEntities().destroysEntities().writes<FollowComponent>();
        },
        [e](SystemContext& ctx) {
            const Entity spawned = ctx.commands().createEntity();
            ctx.get<FollowComponent>(e).target = ctx.idOf(spawned);
            ctx.commands().destroy(spawned);
        }));

    runTick(world, 0);

    EXPECT_EQ(targetOf(world, e), noEntity);
}

// srs.fr.2.45: a component added in the playback that destroys its target refers to nothing.
TEST(EntityReference, ReferenceAddedInTheSamePlayback_IsEmptied) {
    World world{ecs_test::types()};
    const Entity leader = world.createEntity();
    const Entity e = world.createEntity();
    engine::CommandBuffer& commands = world.systems().commands();
    commands.destroy(leader);
    commands.add(e, FollowComponent{world.idOf(leader), 1.0f});

    commands.playback();

    EXPECT_EQ(targetOf(world, e), noEntity);
}
