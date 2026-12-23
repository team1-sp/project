// Entity reference fields and the Pick Entity dialog's list (US-36.5; srs.fr.36.36 to 36.38).
#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "editor/editor_types.hpp"
#include "editor/entity_reference.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/world.hpp"

namespace {

using engine::Entity;
using engine::EntityId;

constexpr EntityId camera{1};
constexpr EntityId player{2};
constexpr EntityId elsewhere{13};

// Main Camera (1) and Player (2) in one scene, Door (13) in another.
class EntityReferenceTest : public testing::Test {
protected:
    EntityReferenceTest() {
        entity(camera, "Main Camera", engine::AssetId{7});
        entity(player, "Player", engine::AssetId{7});
        entity(elsewhere, "Door", engine::AssetId{8});
    }

    void entity(EntityId id, const char* name, engine::AssetId scene) {
        const Entity e = world_.createEntity(id);
        (void)world_.get<engine::NameComponent>(e).name.assign(name);
        world_.get<engine::EntityInfoComponent>(e).sourceScene = scene;
        entities_.push_back(e);
    }

    std::vector<std::string> choices(const char* search) const {
        std::vector<std::string> texts;
        for (const editor::EntityChoice& choice :
             editor::entityChoices(world_, entities_, {camera}, search)) {
            texts.push_back(choice.text);
        }
        return texts;
    }

    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
    std::vector<Entity> entities_;
};

TEST_F(EntityReferenceTest, Text_IsTheNameAndTheId) {
    EXPECT_EQ(editor::entityReferenceText(world_, player), "Player #2");
    EXPECT_EQ(editor::entityReferenceText(world_, engine::noEntity), "None");
    EXPECT_EQ(editor::entityReferenceText(world_, EntityId{99}), "Missing (was ID 99)");
}

TEST_F(EntityReferenceTest, TargetInAnotherScene_IsRefused) {
    EXPECT_EQ(editor::referenceProblem(world_, {camera}, player), "");
    EXPECT_EQ(editor::referenceProblem(world_, {camera}, camera), "");
    EXPECT_EQ(editor::referenceProblem(world_, {camera}, engine::noEntity), "");
    EXPECT_EQ(editor::referenceProblem(world_, {camera}, elsewhere),
              "References must stay in the same scene");
    // One shown entity in another scene is enough.
    EXPECT_NE(editor::referenceProblem(world_, {camera, elsewhere}, player), "");
    EXPECT_NE(editor::referenceProblem(world_, {camera}, EntityId{99}), "");
}

TEST_F(EntityReferenceTest, Choices_AreTheFieldsScene_FilteredByNameOrId) {
    EXPECT_EQ(choices(""), (std::vector<std::string>{"Main Camera #1", "Player #2"}));
    EXPECT_EQ(choices("PLAY"), (std::vector<std::string>{"Player #2"}));
    EXPECT_EQ(choices("1"), (std::vector<std::string>{"Main Camera #1"}));
    EXPECT_TRUE(choices("door").empty());
}

} // namespace
