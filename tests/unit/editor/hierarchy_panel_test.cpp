// The Hierarchy panel's tree and search (US-18.1, srs.fr.18.1 to 18.7).
#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "editor/editor_types.hpp"
#include "editor/hierarchy_panel.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/world.hpp"

namespace {

using editor::HierarchyPanelModel;
using editor::HierarchyRow;
using editor::HierarchyView;
using editor::TextRange;
using engine::Entity;
using engine::EntityId;

class HierarchyPanelTest : public testing::Test {
protected:
    Entity entity(std::uint64_t id, const std::string& name) {
        const Entity e = world_.createEntity(EntityId{id});
        (void)world_.get<engine::NameComponent>(e).name.assign(name);
        return e;
    }

    // Level1 scene:
    //   1 Camera
    //   2 Player
    //       4 Sword
    //       5 Shield
    //           6 Gem
    //   3 Door (disabled)
    void buildScene() {
        entity(1, "Camera");
        const Entity player = entity(2, "Player");
        const Entity door = entity(3, "Door");
        world_.setEnabled(door, false);
        world_.add(door, engine::BoxColliderComponent{});
        world_.setParent(entity(4, "Sword"), player);
        const Entity shield = entity(5, "Shield");
        world_.setParent(shield, player);
        world_.setParent(entity(6, "Gem"), shield);
    }

    std::vector<std::uint64_t> ids(const HierarchyView& view) const {
        std::vector<std::uint64_t> result;
        for (const HierarchyRow& row : view.rows) {
            result.push_back(static_cast<std::uint64_t>(row.id));
        }
        return result;
    }

    const HierarchyRow& row(const HierarchyView& view, std::uint64_t id) const {
        for (const HierarchyRow& r : view.rows) {
            if (r.id == EntityId{id}) {
                return r;
            }
        }
        ADD_FAILURE() << "no row " << id;
        return view.rows.front();
    }

    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
    HierarchyPanelModel model_;
};

} // namespace

// srs.fr.18.1: the scene name is the root; rows are the entities in Hierarchy order, nested.
TEST_F(HierarchyPanelTest, Build_Scene_ShowsTreeInHierarchyOrderUnderTheSceneName) {
    buildScene();

    const HierarchyView view = model_.build(world_, "Level1");

    EXPECT_EQ(view.sceneName, "Level1");
    EXPECT_FALSE(view.searching);
    EXPECT_EQ(ids(view), (std::vector<std::uint64_t>{1, 2, 4, 5, 6, 3}));
    EXPECT_EQ(row(view, 2).depth, 0);
    EXPECT_EQ(row(view, 5).depth, 1);
    EXPECT_EQ(row(view, 6).depth, 2);
    EXPECT_TRUE(row(view, 2).hasChildren);
    EXPECT_FALSE(row(view, 4).hasChildren);
    EXPECT_EQ(row(view, 4).name, "Sword");
}

// srs.fr.18.2: a disabled entity's row is muted; its own flag only (DEC-48.1).
TEST_F(HierarchyPanelTest, Build_DisabledEntity_RowIsNotEnabled) {
    buildScene();

    const HierarchyView view = model_.build(world_, "Level1");

    EXPECT_FALSE(row(view, 3).enabled);
    EXPECT_TRUE(row(view, 2).enabled);
}

// srs.fr.18.3: rows whose name does not contain the text are hidden, ignoring case; parents of
// matching rows stay; the matching text is highlighted.
TEST_F(HierarchyPanelTest, Build_TextSearch_KeepsMatchesAndTheirParentsAndHighlights) {
    buildScene();
    model_.setSearch("GE");

    const HierarchyView view = model_.build(world_, "Level1");

    EXPECT_TRUE(view.searching);
    EXPECT_EQ(ids(view), (std::vector<std::uint64_t>{2, 5, 6}));
    EXPECT_TRUE(row(view, 2).highlights.empty()); // kept as a parent, not a match
    EXPECT_EQ(row(view, 6).highlights, (std::vector<TextRange>{{0, 2}}));
}

TEST(HierarchyPanel, FindMatches_SeveralOccurrences_FindsEachIgnoringCase) {
    EXPECT_EQ(editor::findMatches("Banana", "an"), (std::vector<TextRange>{{1, 2}, {3, 2}}));
    EXPECT_TRUE(editor::findMatches("Door", "").empty());
    EXPECT_TRUE(editor::findMatches("Do", "Door").empty());
}

// srs.fr.18.4: t: shows only entities that have the component; name ignores case and spaces.
TEST_F(HierarchyPanelTest, Build_ComponentSearch_ShowsOnlyEntitiesWithThatComponent) {
    buildScene();
    world_.add(*world_.find(EntityId{6}), engine::BoxColliderComponent{});

    model_.setSearch("t:box collider");
    EXPECT_EQ(ids(model_.build(world_, "Level1")), (std::vector<std::uint64_t>{6, 3}));
    model_.setSearch("t:Position");
    EXPECT_TRUE(model_.build(world_, "Level1").rows.empty());
    model_.setSearch("t:Name"); // every entity has the built-in Name
    EXPECT_EQ(model_.build(world_, "Level1").rows.size(), 6U);
}

// srs.fr.18.5: id: shows only that entity; a number that is not an ID shows nothing.
TEST_F(HierarchyPanelTest, Build_IdSearch_ShowsOnlyThatEntity) {
    buildScene();

    model_.setSearch("id:6");
    const HierarchyView view = model_.build(world_, "Level1");
    EXPECT_EQ(ids(view), std::vector<std::uint64_t>{6});
    EXPECT_EQ(view.rows[0].depth, 0);

    model_.setSearch("id:99");
    EXPECT_TRUE(model_.build(world_, "Level1").rows.empty());
    model_.setSearch("id:x");
    EXPECT_TRUE(model_.build(world_, "Level1").rows.empty());
}

// srs.fr.18.6: ✕ clears the search and shows all rows again.
TEST_F(HierarchyPanelTest, ClearSearch_AfterSearch_ShowsAllRows) {
    buildScene();
    model_.setSearch("Gem");
    model_.clearSearch();

    EXPECT_EQ(model_.search(), "");
    EXPECT_EQ(model_.build(world_, "Level1").rows.size(), 6U);
}

// srs.fr.18.7: the fold arrow collapses and expands the children; Alt+click does it for every
// descendant.
TEST_F(HierarchyPanelTest, ToggleFold_ClickAndAltClick_CollapseChildrenOrAllDescendants) {
    buildScene();

    model_.toggleFold(world_, EntityId{2}, false);
    HierarchyView view = model_.build(world_, "Level1");
    EXPECT_EQ(ids(view), (std::vector<std::uint64_t>{1, 2, 3}));
    EXPECT_FALSE(row(view, 2).expanded);
    EXPECT_TRUE(model_.isExpanded(EntityId{5})); // a plain click leaves the descendants alone

    model_.toggleFold(world_, EntityId{2}, true); // Alt+click expands Player and all below it
    EXPECT_EQ(ids(model_.build(world_, "Level1")), (std::vector<std::uint64_t>{1, 2, 4, 5, 6, 3}));

    model_.toggleFold(world_, EntityId{2}, true); // Alt+click again collapses them all
    EXPECT_FALSE(model_.isExpanded(EntityId{5}));
    model_.toggleFold(world_, EntityId{2}, false);
    EXPECT_EQ(ids(model_.build(world_, "Level1")), (std::vector<std::uint64_t>{1, 2, 4, 5, 3}));
}

// A search shows matches inside folded rows; the fold state comes back after it.
TEST_F(HierarchyPanelTest, Build_SearchInsideFoldedRow_ShowsMatchAndKeepsFoldState) {
    buildScene();
    model_.toggleFold(world_, EntityId{2}, false);
    model_.setSearch("gem");

    EXPECT_EQ(ids(model_.build(world_, "Level1")), (std::vector<std::uint64_t>{2, 5, 6}));
    model_.clearSearch();
    EXPECT_EQ(ids(model_.build(world_, "Level1")), (std::vector<std::uint64_t>{1, 2, 3}));
}

// reveal() expands the ancestors of an entity selected elsewhere.
TEST_F(HierarchyPanelTest, Reveal_FoldedAncestors_ExpandsThem) {
    buildScene();
    model_.toggleFold(world_, EntityId{2}, true);

    model_.reveal(world_, EntityId{6});

    EXPECT_TRUE(model_.isExpanded(EntityId{2}));
    EXPECT_TRUE(model_.isExpanded(EntityId{5}));
}
