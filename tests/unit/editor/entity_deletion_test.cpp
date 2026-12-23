// Deleting entities and the references the Delete Confirmation dialog lists (US-35.2;
// srs.fr.35.5 to 35.7, 16.10, 16.11).
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "editor/editor_types.hpp"
#include "editor/entity_deletion.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace {

using engine::EntityId;

// A camera (1) that follows a child (3) of a player (2), and a camera (4) that follows nothing.
class EntityDeletionTest : public testing::Test {
protected:
    EntityDeletionTest() {
        entity(1, "Main Camera");
        entity(2, "Player");
        entity(3, "Head");
        entity(4, "Side Camera");
        world_.setParent(at(3), at(2));
        engine::CameraComponent camera;
        world_.add(at(4), camera);
        camera.followTarget = EntityId{3};
        world_.add(at(1), camera);
    }
    engine::Entity at(std::uint64_t id) { return *world_.find(EntityId{id}); }
    void entity(std::uint64_t id, const char* name) {
        const engine::Entity e = world_.createEntity(EntityId{id});
        world_.get<engine::NameComponent>(e).name.assign(name);
        entities_.push_back(e);
    }
    std::vector<editor::EntityReference> references(std::vector<EntityId> ids) {
        return editor::referencesTo(world_, entities_, ids);
    }

    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
    std::vector<engine::Entity> entities_;
};

TEST_F(EntityDeletionTest, References_NameTheComponentAndFieldOfWhatStays) {
    const std::vector<editor::EntityReference> expected{
        {EntityId{1}, EntityId{3}, "Main Camera: Camera, Follow target: Head"}};
    EXPECT_EQ(references({EntityId{3}}), expected);
    EXPECT_EQ(references({EntityId{2}}), expected); // the child goes with its parent
}

TEST_F(EntityDeletionTest, NothingThatStaysRefers_NoReferences) {
    EXPECT_TRUE(references({EntityId{1}}).empty());
    EXPECT_TRUE(references({EntityId{4}}).empty());
    EXPECT_TRUE(references({EntityId{1}, EntityId{2}}).empty()); // the camera goes too
}

TEST_F(EntityDeletionTest, Delete_TakesDescendantsAndEmptiesReferences) {
    EXPECT_EQ(editor::deletionSubject(world_, {EntityId{2}}), "Player");
    EXPECT_EQ(editor::deletionSubject(world_, {EntityId{2}, EntityId{3}}), "2 entities");
    editor::deleteEntities(world_, {EntityId{2}, EntityId{3}, EntityId{99}});
    EXPECT_FALSE(world_.find(EntityId{2}));
    EXPECT_FALSE(world_.find(EntityId{3}));
    EXPECT_EQ(world_.get<engine::CameraComponent>(at(1)).followTarget, engine::noEntity);
    EXPECT_TRUE(world_.find(EntityId{4}));
}

} // namespace
