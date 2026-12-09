// The Inspector's entity header without a window (US-22.1, srs.fr.22.1 to 22.9) and the
// project's tag list it edits (srs.fr.2.54, 2.55, 2.81).
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

#include "editor/editor_types.hpp"
#include "editor/inspector.hpp"
#include "editor/project_paths.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/tag_id.hpp"
#include "engine/ecs/world.hpp"

namespace {

using editor::EntityHeader;
using editor::InspectorModel;
using editor::SharedComponent;
using editor::TagsAndLayers;
using engine::Entity;
using engine::EntityId;
using engine::TagId;

std::vector<std::string> namesOf(const std::vector<SharedComponent>& components) {
    std::vector<std::string> names;
    for (const SharedComponent& component : components) {
        names.push_back(component.name);
    }
    return names;
}

class InspectorTest : public testing::Test {
protected:
    Entity entity(std::uint64_t id, const std::string& name) {
        const Entity e = world_.createEntity(EntityId{id});
        (void)world_.get<engine::NameComponent>(e).name.assign(name);
        return e;
    }

    const engine::EntityInfoComponent& info(std::uint64_t id) {
        return world_.get<engine::EntityInfoComponent>(*world_.find(EntityId{id}));
    }

    std::string nameOf(std::uint64_t id) {
        return std::string(
            world_.get<engine::NameComponent>(*world_.find(EntityId{id})).name.view());
    }

    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
};

// srs.fr.22.1: one entity shows its own enabled flag, name, ID, tag and layer, and one foldout per
// component other than the built-in ones the header shows.
TEST_F(InspectorTest, BuildEntityHeader_OneEntity_ShowsItsValuesAndComponents) {
    const Entity ball = entity(42, "Ball");
    world_.add(ball, engine::PositionComponent{});
    world_.add(ball, engine::CircleColliderComponent{});
    world_.get<engine::EntityInfoComponent>(ball).tag = TagId{1};
    world_.get<engine::EntityInfoComponent>(ball).layer = 3;

    const std::optional<EntityHeader> header = editor::buildEntityHeader(world_, {EntityId{42}});

    ASSERT_TRUE(header.has_value());
    EXPECT_EQ(header->ids, std::vector<EntityId>{EntityId{42}});
    EXPECT_EQ(header->enabled, true);
    EXPECT_EQ(header->name, "Ball");
    EXPECT_EQ(header->id, EntityId{42});
    EXPECT_EQ(header->tag, TagId{1});
    EXPECT_EQ(header->layer, std::uint8_t{3});
    EXPECT_EQ(namesOf(header->components),
              (std::vector<std::string>{"Position", "CircleCollider"}));
}

// srs.fr.22.9: several entities show only the components they all have; values they disagree on
// are nothing ("—"), values they share are shown.
TEST_F(InspectorTest, BuildEntityHeader_SeveralEntities_SharesComponentsAndMarksDifferences) {
    const Entity a = entity(1, "Crate");
    const Entity b = entity(2, "Barrel");
    world_.add(a, engine::PositionComponent{});
    world_.add(a, engine::BoxColliderComponent{});
    world_.add(b, engine::PositionComponent{});
    world_.add(b, engine::CircleColliderComponent{});
    world_.setEnabled(b, false);
    world_.get<engine::EntityInfoComponent>(a).layer = 2;
    world_.get<engine::EntityInfoComponent>(b).layer = 2;

    const std::optional<EntityHeader> header =
        editor::buildEntityHeader(world_, {EntityId{1}, EntityId{2}});

    ASSERT_TRUE(header.has_value());
    EXPECT_EQ(header->enabled, std::nullopt);
    EXPECT_EQ(header->name, std::nullopt);
    EXPECT_EQ(header->id, std::nullopt);
    EXPECT_EQ(header->tag, engine::untaggedTag);
    EXPECT_EQ(header->layer, std::uint8_t{2});
    EXPECT_EQ(namesOf(header->components), std::vector<std::string>{"Position"});
}

TEST_F(InspectorTest, BuildEntityHeader_MissingIds_AreSkippedAndNoneLeftGivesNothing) {
    entity(1, "Ball");

    const std::optional<EntityHeader> header =
        editor::buildEntityHeader(world_, {EntityId{9}, EntityId{1}});
    ASSERT_TRUE(header.has_value());
    EXPECT_EQ(header->ids, std::vector<EntityId>{EntityId{1}});
    EXPECT_EQ(header->name, "Ball");

    EXPECT_FALSE(editor::buildEntityHeader(world_, {EntityId{9}}).has_value());
    EXPECT_FALSE(editor::buildEntityHeader(world_, {}).has_value());
}

// srs.fr.22.2: clearing the checkbox disables the entity, and queries (so every system) skip it.
TEST_F(InspectorTest, SetEntitiesEnabled_Cleared_QueriesSkipTheEntity) {
    world_.add(entity(1, "Ball"), engine::PositionComponent{});
    world_.add(entity(2, "Crate"), engine::PositionComponent{});

    EXPECT_TRUE(editor::setEntitiesEnabled(world_, {EntityId{1}}, false));
    EXPECT_FALSE(editor::setEntitiesEnabled(world_, {EntityId{1}}, false));

    std::vector<EntityId> seen;
    world_.each<engine::PositionComponent>(
        [&](Entity e, const engine::PositionComponent&) { seen.push_back(world_.idOf(e)); });
    EXPECT_EQ(seen, std::vector<EntityId>{EntityId{2}});
    EXPECT_FALSE(world_.isEnabled(*world_.find(EntityId{1})));
}

// srs.fr.22.3, 22.9: the name goes to every shown entity; an empty or too long one is refused.
TEST_F(InspectorTest, RenameEntities_GoodAndBadNames) {
    entity(1, "Crate");
    entity(2, "Barrel");

    EXPECT_TRUE(editor::renameEntities(world_, {EntityId{1}, EntityId{2}}, "Prop"));
    EXPECT_EQ(nameOf(1), "Prop");
    EXPECT_EQ(nameOf(2), "Prop");

    EXPECT_FALSE(editor::renameEntities(world_, {EntityId{1}}, "Prop"));
    EXPECT_FALSE(editor::renameEntities(world_, {EntityId{1}}, ""));
    EXPECT_FALSE(editor::renameEntities(world_, {EntityId{1}}, std::string(65, 'x')));
    EXPECT_EQ(nameOf(1), "Prop");
}

// srs.fr.22.5, 22.7, 22.9: tag and layer go to every shown entity; a layer past 31 is refused.
TEST_F(InspectorTest, SetEntitiesTagAndLayer_ChangeEveryShownEntity) {
    entity(1, "Crate");
    entity(2, "Barrel");
    const std::vector<EntityId> both{EntityId{1}, EntityId{2}};

    EXPECT_TRUE(editor::setEntitiesTag(world_, both, TagId{2}));
    EXPECT_FALSE(editor::setEntitiesTag(world_, both, TagId{2}));
    EXPECT_TRUE(editor::setEntitiesLayer(world_, both, 31));
    EXPECT_FALSE(editor::setEntitiesLayer(world_, both, 32));

    EXPECT_EQ(info(1).tag, TagId{2});
    EXPECT_EQ(info(2).tag, TagId{2});
    EXPECT_EQ(info(1).layer, 31);
    EXPECT_EQ(info(2).layer, 31);
}

// srs.fr.22.8: locked, the Inspector keeps its entities whatever the selection; clicking the
// padlock again shows the selection; a lock whose entities are gone opens by itself.
TEST_F(InspectorTest, InspectorModel_Lock_KeepsEntitiesUntilClickedAgainOrGone) {
    entity(1, "Ball");
    const Entity crate = entity(2, "Crate");
    InspectorModel model;

    EXPECT_EQ(model.shownEntities(world_, {EntityId{1}}), std::vector<EntityId>{EntityId{1}});
    model.toggleLock({EntityId{1}});
    EXPECT_TRUE(model.isLocked());
    EXPECT_EQ(model.shownEntities(world_, {EntityId{2}}), std::vector<EntityId>{EntityId{1}});
    EXPECT_EQ(model.shownEntities(world_, {}), std::vector<EntityId>{EntityId{1}});

    model.toggleLock({EntityId{1}});
    EXPECT_FALSE(model.isLocked());
    EXPECT_EQ(model.shownEntities(world_, {EntityId{2}}), std::vector<EntityId>{EntityId{2}});

    model.toggleLock({EntityId{2}});
    world_.destroyEntity(crate);
    EXPECT_EQ(model.shownEntities(world_, {EntityId{1}}), std::vector<EntityId>{EntityId{1}});
    EXPECT_FALSE(model.isLocked());
}

TEST_F(InspectorTest, InspectorModel_LockWithNothingShown_StaysOpen) {
    InspectorModel model;
    model.toggleLock({});
    EXPECT_FALSE(model.isLocked());
}

TEST_F(InspectorTest, HeaderStepName_NamesOneEntityOrCountsSeveral) {
    entity(1, "Ball");
    entity(2, "Crate");
    EXPECT_EQ(editor::headerStepName("Rename", world_, {EntityId{1}}), "Rename Ball");
    EXPECT_EQ(editor::headerStepName("Disable", world_, {EntityId{1}, EntityId{2}}),
              "Disable 2 Entities");
}

// srs.fr.2.81 with DEC-98.1: the new-project tags keep Obstacle at index 1.
TEST(InspectorLabelsTest, Labels_NewProjectListsAndUnnamedValues) {
    const TagsAndLayers labels;
    EXPECT_EQ(labels.tags, (std::vector<std::string>{"Untagged", "Obstacle", "Player"}));
    EXPECT_EQ(editor::tagLabel(labels, engine::untaggedTag), "Untagged");
    EXPECT_EQ(editor::tagLabel(labels, TagId{1}), "Obstacle");
    EXPECT_EQ(editor::tagLabel(labels, TagId{7}), "Tag 7");
    EXPECT_EQ(editor::layerLabel(labels, 0), "Default");
    EXPECT_EQ(editor::layerLabel(labels, 5), "Layer 5");
}

TEST(InspectorLabelsTest, ComponentLabel_SplitsWords) {
    EXPECT_EQ(editor::componentLabel("BoxCollider"), "Box Collider");
    EXPECT_EQ(editor::componentLabel("Position"), "Position");
    EXPECT_EQ(editor::componentLabel("RigidBody2"), "Rigid Body2");
}

// srs.fr.22.6: Add Tag… refuses empty, padded, too long and existing names (in any case).
TEST(InspectorLabelsTest, TagNameProblem_RefusesBadNames) {
    const TagsAndLayers labels;
    EXPECT_EQ(editor::tagNameProblem(labels, "Enemy"), "");
    EXPECT_NE(editor::tagNameProblem(labels, ""), "");
    EXPECT_NE(editor::tagNameProblem(labels, " Enemy"), "");
    EXPECT_NE(editor::tagNameProblem(labels, std::string(65, 'x')), "");
    EXPECT_EQ(editor::tagNameProblem(labels, "obstacle"), "The tag Obstacle already exists");
}

class ProjectTagsTest : public testing::Test {
protected:
    void SetUp() override {
        const testing::TestInfo* test = testing::UnitTest::GetInstance()->current_test_info();
        root_ = std::filesystem::temp_directory_path() / "aegis-inspector-tests" / test->name();
        std::error_code error;
        std::filesystem::remove_all(root_, error);
        std::filesystem::create_directories(root_);
        file_ = root_ / "aegis.project";
        metadata_.id = "x";
        metadata_.name = "n";
        ASSERT_EQ(editor::writeProjectMetadata(file_, metadata_), "");
    }

    void TearDown() override {
        std::error_code error;
        std::filesystem::remove_all(root_, error);
    }

    std::filesystem::path root_;
    std::filesystem::path file_;
    editor::ProjectMetadata metadata_;
};

// srs.fr.22.6: the new tag is added to the project's tag list on disk, after the others.
TEST_F(ProjectTagsTest, AddProjectTag_GoodName_IsWrittenToTheProjectFile) {
    const editor::AddTagResult added = editor::addProjectTag(file_, metadata_, "Enemy");

    ASSERT_EQ(added.error, "");
    EXPECT_EQ(added.tag, TagId{3});
    EXPECT_EQ(metadata_.tagsAndLayers.tags.back(), "Enemy");
    const editor::ProjectMetadataResult read = editor::readProjectMetadata(file_);
    ASSERT_TRUE(read.succeeded()) << read.error;
    EXPECT_EQ(read.metadata.tagsAndLayers, metadata_.tagsAndLayers);
}

TEST_F(ProjectTagsTest, AddProjectTag_BadName_ChangesNothing) {
    const editor::AddTagResult added = editor::addProjectTag(file_, metadata_, "Player");

    EXPECT_FALSE(added.tag.has_value());
    EXPECT_NE(added.error, "");
    EXPECT_EQ(metadata_.tagsAndLayers, TagsAndLayers{});
}

TEST_F(ProjectTagsTest, AddProjectTag_FileCannotBeWritten_KeepsTheList) {
    const editor::AddTagResult added =
        editor::addProjectTag(root_ / "missing" / "aegis.project", metadata_, "Enemy");

    EXPECT_FALSE(added.tag.has_value());
    EXPECT_NE(added.error, "");
    EXPECT_EQ(metadata_.tagsAndLayers, TagsAndLayers{});
}

// A project file from before US-22.1 has no lists: the new-project lists apply. A damaged tag
// list is replaced whole, since entities hold indexes; layer slot 0 stays Default.
TEST_F(ProjectTagsTest, ReadProjectMetadata_MissingOrDamagedLists) {
    std::ofstream(file_) << R"({"format":"aegis-project","version":1,"id":"x","name":"n"})";
    editor::ProjectMetadataResult read = editor::readProjectMetadata(file_);
    ASSERT_TRUE(read.succeeded()) << read.error;
    EXPECT_EQ(read.metadata.tagsAndLayers, TagsAndLayers{});

    std::ofstream(file_) << R"({"format":"aegis-project","version":1,"id":"x","name":"n",)"
                         << R"("tags":["Untagged",5],"layers":["Ground","Water",7]})";
    read = editor::readProjectMetadata(file_);
    ASSERT_TRUE(read.succeeded()) << read.error;
    EXPECT_EQ(read.metadata.tagsAndLayers.tags, TagsAndLayers{}.tags);
    EXPECT_EQ(read.metadata.tagsAndLayers.layers.at(0), "Default");
    EXPECT_EQ(read.metadata.tagsAndLayers.layers.at(1), "Water");
    EXPECT_EQ(read.metadata.tagsAndLayers.layers.at(2), "");
}

} // namespace
