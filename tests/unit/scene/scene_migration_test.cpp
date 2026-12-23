// Field migration after a scripts rebuild (US-2.7, srs.fr.2.42): a value is kept only for a field
// of the same name and type; removed and retyped fields lose theirs with a warning.
#include <cstdint>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/scene/scene_file.hpp"

namespace {

namespace v1 {
struct Patrol {
    static constexpr std::string_view typeName = "Patrol";
    float speed = 2.0f;
    std::int32_t lives = 3;
    float oldOnly = 7.0f;
};
} // namespace v1

namespace v2 {
struct Patrol {
    static constexpr std::string_view typeName = "Patrol";
    float speed = 5.0f;
    float lives = 1.5f;
    float extra = 9.0f;
};
} // namespace v2

template <typename P>
engine::TypeRegistry registryWith() {
    engine::TypeRegistry types;
    auto builder = types.component<P>().describe("A patrol.");
    builder.field("speed", &P::speed, engine::Unit::None, "Speed");
    builder.field("lives", &P::lives, engine::Unit::None, "Lives");
    if constexpr (requires { &P::oldOnly; }) {
        builder.field("oldOnly", &P::oldOnly, engine::Unit::None, "Old");
    } else {
        builder.field("extra", &P::extra, engine::Unit::None, "New");
    }
    types.finalize();
    return types;
}

constexpr engine::AssetId scene{42};

TEST(SceneMigrationTest, KeepsSameFieldsDropsRemovedAndRetypedOnesWithWarnings) {
    const engine::TypeRegistry from = registryWith<v1::Patrol>();
    const engine::TypeRegistry to = registryWith<v2::Patrol>();

    engine::World before(from);
    const engine::Entity e = before.createEntity(engine::EntityId{5});
    (void)before.get<engine::NameComponent>(e).name.assign("Guard");
    before.get<engine::EntityInfoComponent>(e).sourceScene = scene;
    before.add(e, v1::Patrol{8.0f, 4, 6.5f});
    const engine::SceneSaveResult saved = engine::saveScene(before, scene);
    ASSERT_FALSE(saved.problem);

    const engine::SceneMigration migrated = engine::migrateSceneText(saved.text, from, to);
    EXPECT_TRUE(migrated.changed);
    ASSERT_EQ(migrated.warnings.size(), 2u);
    EXPECT_EQ(migrated.warnings[0], "entity 5 \"Guard\": Patrol.lives changed type from int32 to "
                                    "float; its value 4 was replaced by the default");
    EXPECT_EQ(migrated.warnings[1], "entity 5 \"Guard\": Patrol.oldOnly was removed from the "
                                    "scripts; its value 6.5 is lost");

    engine::World after(to);
    const engine::SceneLoadResult loaded = engine::loadScene(after, migrated.text, scene);
    ASSERT_FALSE(loaded.problem);
    EXPECT_TRUE(loaded.warnings.empty());
    const v2::Patrol& patrol = after.get<v2::Patrol>(*after.find(engine::EntityId{5}));
    EXPECT_FLOAT_EQ(patrol.speed, 8.0f); // same name and type: kept
    EXPECT_FLOAT_EQ(patrol.lives, 1.5f); // retyped: the new default
    EXPECT_FLOAT_EQ(patrol.extra, 9.0f); // new: its default
}

TEST(SceneMigrationTest, UnchangedTypesLeaveTheTextAsItWas) {
    const engine::TypeRegistry types = registryWith<v1::Patrol>();
    engine::World world(types);
    const engine::Entity e = world.createEntity(engine::EntityId{1});
    world.get<engine::EntityInfoComponent>(e).sourceScene = scene;
    world.add(e, v1::Patrol{});
    const engine::SceneSaveResult saved = engine::saveScene(world, scene);
    const engine::SceneMigration migrated = engine::migrateSceneText(saved.text, types, types);
    EXPECT_FALSE(migrated.changed);
    EXPECT_TRUE(migrated.warnings.empty());
    EXPECT_EQ(migrated.text, saved.text);
}

TEST(SceneMigrationTest, TextThatIsNotASceneIsReturnedUnchanged) {
    const engine::TypeRegistry types = registryWith<v1::Patrol>();
    const engine::SceneMigration migrated = engine::migrateSceneText("not json", types, types);
    EXPECT_EQ(migrated.text, "not json");
    EXPECT_FALSE(migrated.changed);
}

} // namespace
