// World::reset() (US-2.7, srs.fr.2.41): the Editor's reload of project-script types empties the
// World and gives it another registry.
#include <string_view>

#include <gtest/gtest.h>

#include "engine/core/logging.hpp"
#include "engine/core/run_error.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace {

struct ExtraComponent {
    static constexpr std::string_view typeName = "Extra";
    float value = 1.0f;
};

engine::TypeRegistry coreTypes(bool withExtra) {
    engine::TypeRegistry types;
    engine::registerCoreComponents(types);
    if (withExtra) {
        types.component<ExtraComponent>()
            .describe("An extra type.")
            .field("value", &ExtraComponent::value, engine::Unit::None, "A value");
    }
    types.finalize();
    return types;
}

TEST(WorldResetTest, EmptiesTheWorldAndUsesTheNewTypes) {
    const engine::TypeRegistry first = coreTypes(false);
    engine::World world(first);
    world.systems().defineGroup("Rules", engine::TickPhase::GameplayRules, "Test rules.");
    const engine::Entity e = world.createEntity(engine::EntityId{3});
    world.add(e, engine::PositionComponent{});
    (void)world.createEntity();

    const engine::TypeRegistry second = coreTypes(true);
    world.reset(second);

    EXPECT_EQ(&world.types(), &second);
    EXPECT_EQ(world.entityCount(), 0u);
    EXPECT_EQ(world.systems().size(), 0u);
    EXPECT_TRUE(world.systems().groups().empty());
    // The old entity's ID can be used again, and the new type has its pool.
    const engine::Entity again = world.createEntity(engine::EntityId{3});
    world.add(again, ExtraComponent{2.0f});
    EXPECT_FLOAT_EQ(world.get<ExtraComponent>(again).value, 2.0f);
    // Runtime IDs start again.
    EXPECT_EQ(world.idOf(world.createEntity()), engine::firstRuntimeEntityId);
}

TEST(WorldResetTest, RefusesARegistryThatIsNotFinalized) {
    const engine::TypeRegistry first = coreTypes(false);
    engine::World world(first);
    const engine::TypeRegistry open;
    EXPECT_THROW(world.reset(open), engine::RunError);
    EXPECT_EQ(&world.types(), &first);
}

} // namespace
