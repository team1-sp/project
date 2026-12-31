// The Hierarchy panel's tree and search (US-18.1, srs.fr.18.1 to 18.7) and selection (US-18.2,
// srs.fr.18.8 to 18.11).
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "editor/editor_types.hpp"
#include "editor/entity_navigation.hpp"
#include "editor/hierarchy_panel.hpp"
#include "editor/inspector.hpp"
#include "editor/scene_view_camera.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"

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

    std::vector<std::uint64_t> selected() const {
        std::vector<std::uint64_t> result;
        for (const EntityId id : selection_.selectedEntities()) {
            result.push_back(static_cast<std::uint64_t>(id));
        }
        return result;
    }

    void click(std::uint64_t id, editor::RowClick modifiers = {}) {
        model_.click(model_.build(world_, "Level1"), EntityId{id}, modifiers, selection_);
    }

    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
    HierarchyPanelModel model_;
    editor::EntityNavigation selection_;
};

} // namespace

// srs.fr.18.1: the scene name is the root; rows are the entities in Hierarchy order, nested.
TEST_F(HierarchyPanelTest, SceneWithoutEntities_IsEmpty_WhateverTheSearch) {
    HierarchyPanelModel panel;
    EXPECT_TRUE(panel.build(world_, "Level1").sceneIsEmpty);
    panel.setSearch("sword");
    EXPECT_TRUE(panel.build(world_, "Level1").sceneIsEmpty);

    buildScene();
    const HierarchyView view = panel.build(world_, "Level1");
    EXPECT_FALSE(view.sceneIsEmpty);
    panel.setSearch("nothing has this name");
    EXPECT_FALSE(panel.build(world_, "Level1").sceneIsEmpty); // no match is not an empty scene
}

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
    model_.setSearch("t:box"); // part of the name is enough
    EXPECT_EQ(ids(model_.build(world_, "Level1")), (std::vector<std::uint64_t>{6, 3}));
}

// A bare t: or id: filters nothing yet: the full tree stays, with a hint of what to type.
TEST_F(HierarchyPanelTest, Build_BarePrefix_ShowsTheTreeWithAHint) {
    buildScene();
    for (const char* bare : {"t:", "t: ", "id:", "id: "}) {
        model_.setSearch(bare);
        const HierarchyView view = model_.build(world_, "Level1");
        EXPECT_FALSE(view.searching) << bare;
        EXPECT_FALSE(view.hint.empty()) << bare;
        EXPECT_EQ(view.rows.size(), 6U) << bare;
    }
    model_.setSearch("t:sprite");
    EXPECT_TRUE(model_.build(world_, "Level1").hint.empty());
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

// srs.fr.18.8: a click selects that entity alone; it becomes the primary that the Inspector and
// the Scene view outline read.
TEST_F(HierarchyPanelTest, Click_PlainClick_SelectsOnlyThatEntity) {
    buildScene();
    selection_.selectEntities({EntityId{1}, EntityId{3}});

    click(5);

    EXPECT_EQ(selected(), std::vector<std::uint64_t>{5});
    EXPECT_EQ(selection_.selectedEntity(), EntityId{5});
    EXPECT_TRUE(std::holds_alternative<editor::EntitySelection>(selection_.currentSelection()));
}

// srs.fr.18.9: Ctrl+click adds an entity, or removes it when it is already selected.
TEST_F(HierarchyPanelTest, Click_CtrlClick_TogglesTheEntityInTheSelection) {
    buildScene();
    click(2);
    click(6, {true, false});
    EXPECT_EQ(selected(), (std::vector<std::uint64_t>{2, 6}));
    EXPECT_EQ(selection_.selectedEntity(), EntityId{6});

    click(2, {true, false});
    EXPECT_EQ(selected(), std::vector<std::uint64_t>{6});
    click(6, {true, false});
    EXPECT_TRUE(selected().empty());
    EXPECT_FALSE(selection_.selectedEntity().has_value());
}

// srs.fr.18.10: Shift+click selects every shown row between the last clicked row and this one,
// either way round; the next Shift+click extends from the same row.
TEST_F(HierarchyPanelTest, Click_ShiftClick_SelectsTheShownRowsBetween) {
    buildScene(); // rows: 1, 2, 4, 5, 6, 3
    click(4);
    click(3, {false, true});
    EXPECT_EQ(selected(), (std::vector<std::uint64_t>{4, 5, 6, 3}));
    EXPECT_EQ(selection_.selectedEntity(), EntityId{3});

    click(1, {false, true});
    EXPECT_EQ(selected(), (std::vector<std::uint64_t>{4, 2, 1}));

    model_.toggleFold(world_, EntityId{2}, false); // rows: 1, 2, 3; the anchor 4 is hidden
    click(3, {false, true});
    EXPECT_EQ(selected(), std::vector<std::uint64_t>{3}); // acts as a plain click
}

TEST(EntityNavigation, SelectEvent_AfterEntities_ClearsTheEntities) {
    editor::EntityNavigation selection;
    selection.selectEntities({EntityId{1}, EntityId{2}});
    EXPECT_TRUE(selection.isSelected(EntityId{1}));

    selection.selectEvent(editor::EventSelection{1, 2, 3});

    EXPECT_TRUE(selection.selectedEntities().empty());
    EXPECT_FALSE(selection.isSelected(EntityId{1}));
}

// srs.fr.18.11: a double-click centres the Scene view camera on the entity's world position.
TEST_F(HierarchyPanelTest, SceneViewCamera_CentreOn_UsesTheWorldPosition) {
    buildScene();
    world_.add(*world_.find(EntityId{2}), engine::PositionComponent{3.0f, 1.0f, 0.0f, 2.0f, 2.0f});
    world_.add(*world_.find(EntityId{5}), engine::PositionComponent{1.0f, -1.0f, 0.0f, 1.0f, 1.0f});
    editor::SceneViewCamera camera;

    EXPECT_TRUE(camera.centreOn(world_, EntityId{5}));
    EXPECT_FLOAT_EQ(camera.center().x, 5.0f);
    EXPECT_FLOAT_EQ(camera.center().y, -1.0f);
    EXPECT_FALSE(camera.centreOn(world_, EntityId{99}));
    EXPECT_FLOAT_EQ(camera.center().x, 5.0f);
}

// srs.fr.16.15: Frame Selected centres on the middle of the selected entities.
TEST_F(HierarchyPanelTest, SceneViewCamera_Frame_CentresOnTheMiddleOfTheEntities) {
    buildScene();
    world_.add(*world_.find(EntityId{1}), engine::PositionComponent{-3.0f, 2.0f});
    world_.add(*world_.find(EntityId{3}), engine::PositionComponent{5.0f, 4.0f});
    editor::SceneViewCamera camera;
    camera.setZoom(2.0f);

    EXPECT_TRUE(camera.frame(world_, {EntityId{1}, EntityId{99}, EntityId{3}}));
    EXPECT_EQ(camera.center(), (engine::Vec2{1.0f, 3.0f}));
    EXPECT_FLOAT_EQ(camera.zoom(), 2.0f);
    EXPECT_TRUE(camera.frame(world_, {EntityId{3}}));
    EXPECT_EQ(camera.center(), (engine::Vec2{5.0f, 4.0f}));
    EXPECT_FALSE(camera.frame(world_, {}));
    EXPECT_EQ(camera.center(), (engine::Vec2{5.0f, 4.0f}));
}

// srs.fr.16.14: Select All takes the rows the panel lists.
TEST_F(HierarchyPanelTest, SelectAll_SelectsEveryListedRow) {
    buildScene();
    editor::EntityNavigation selection;
    HierarchyPanelModel::selectAll(model_.build(world_, "Level1"), selection);
    EXPECT_EQ(selection.selectedEntities().size(), 6U);

    model_.setSearch("t:box collider");
    HierarchyPanelModel::selectAll(model_.build(world_, "Level1"), selection);
    EXPECT_EQ(selection.selectedEntities(), std::vector<EntityId>{EntityId{3}});
}

// srs.fr.21.1: the name opened for editing is kept only when it is a valid, new name.
TEST_F(HierarchyPanelTest, RenameEntity_KeepsOnlyValidNewNames) {
    buildScene();
    model_.startRename(EntityId{2});
    EXPECT_EQ(model_.renaming(), EntityId{2});

    EXPECT_TRUE(editor::renameEntity(world_, EntityId{2}, "Hero"));
    EXPECT_FALSE(editor::renameEntity(world_, EntityId{2}, "Hero")); // the same name
    EXPECT_FALSE(editor::renameEntity(world_, EntityId{2}, ""));
    EXPECT_FALSE(editor::renameEntity(world_, EntityId{2}, std::string(65, 'x')));
    EXPECT_FALSE(editor::renameEntity(world_, EntityId{99}, "Ghost"));
    EXPECT_EQ(world_.get<engine::NameComponent>(*world_.find(EntityId{2})).name.view(), "Hero");

    model_.stopRename();
    EXPECT_EQ(model_.renaming(), engine::noEntity);
}

namespace {

std::vector<std::uint64_t> childIds(const engine::World& world, std::uint64_t parent) {
    std::vector<std::uint64_t> ids;
    for (EntityId child =
             world.get<engine::HierarchyComponent>(*world.find(EntityId{parent})).firstChild;
         child != engine::noEntity;
         child = world.get<engine::HierarchyComponent>(*world.find(child)).nextSibling) {
        ids.push_back(static_cast<std::uint64_t>(child));
    }
    return ids;
}

std::vector<std::uint64_t> rootIds(const engine::World& world) {
    std::vector<std::uint64_t> ids;
    for (const Entity root : world.roots()) {
        ids.push_back(static_cast<std::uint64_t>(world.idOf(root)));
    }
    return ids;
}

} // namespace

TEST(HierarchyDrop, DropPlaceAt_SplitsTheRowInQuarters) {
    EXPECT_EQ(editor::dropPlaceAt(0.1F), editor::DropPlace::Above);
    EXPECT_EQ(editor::dropPlaceAt(0.5F), editor::DropPlace::Onto);
    EXPECT_EQ(editor::dropPlaceAt(0.9F), editor::DropPlace::Below);
}

// srs.fr.18.18: above or below a row places the entity among that row's siblings.
TEST_F(HierarchyPanelTest, DropAboveOrBelow_ReordersAmongSiblings) {
    buildScene(); // Player: Sword, Shield
    using editor::DropPlace;

    EXPECT_TRUE(editor::dropEntity(world_, EntityId{5}, EntityId{4}, DropPlace::Above));
    EXPECT_EQ(childIds(world_, 2), (std::vector<std::uint64_t>{5, 4}));
    EXPECT_TRUE(editor::dropEntity(world_, EntityId{5}, EntityId{4}, DropPlace::Below));
    EXPECT_EQ(childIds(world_, 2), (std::vector<std::uint64_t>{4, 5}));
    // Gem leaves Shield and goes between Sword and Shield.
    EXPECT_TRUE(editor::dropEntity(world_, EntityId{6}, EntityId{4}, DropPlace::Below));
    EXPECT_EQ(childIds(world_, 2), (std::vector<std::uint64_t>{4, 6, 5}));
    EXPECT_TRUE(childIds(world_, 5).empty());
}

// DEC-89.1: beside a root, the entity is placed among the roots, in that order.
TEST_F(HierarchyPanelTest, DropBesideRoot_ReordersTheRoots) {
    buildScene(); // roots: Camera, Player, Door
    using editor::DropPlace;

    EXPECT_TRUE(editor::dropEntity(world_, EntityId{3}, EntityId{1}, DropPlace::Above));
    EXPECT_EQ(rootIds(world_), (std::vector<std::uint64_t>{3, 1, 2}));
    EXPECT_TRUE(editor::dropEntity(world_, EntityId{4}, EntityId{1}, DropPlace::Below));
    EXPECT_EQ(rootIds(world_), (std::vector<std::uint64_t>{3, 1, 4, 2}));
    EXPECT_TRUE(editor::dropEntity(world_, EntityId{3}, EntityId{2}, DropPlace::Below));
    EXPECT_EQ(rootIds(world_), (std::vector<std::uint64_t>{1, 4, 2, 3}));

    const HierarchyView view = model_.build(world_, "Level1");
    EXPECT_EQ(ids(view), (std::vector<std::uint64_t>{1, 4, 2, 5, 6, 3}));
}

// srs.fr.18.19: onto a row makes the entity its last child.
TEST_F(HierarchyPanelTest, DropOnto_MakesTheLastChild) {
    buildScene();
    EXPECT_TRUE(editor::dropEntity(world_, EntityId{1}, EntityId{5}, editor::DropPlace::Onto));
    EXPECT_EQ(childIds(world_, 5), (std::vector<std::uint64_t>{6, 1}));
    EXPECT_TRUE(editor::dropAtRoot(world_, EntityId{1}));
    EXPECT_EQ(rootIds(world_).back(), 1U);
    EXPECT_FALSE(editor::dropAtRoot(world_, EntityId{1})); // already a root
}

// srs.fr.3.41: a drop under another parent keeps the entity's place in the world.
TEST_F(HierarchyPanelTest, DropOnto_KeepsTheWorldPosition) {
    buildScene();
    const auto place = [this](std::uint64_t id, float x, float scale) {
        const Entity e = *world_.find(EntityId{id});
        if (!world_.has<engine::PositionComponent>(e)) {
            world_.add(e, engine::PositionComponent{});
        }
        world_.get<engine::PositionComponent>(e) =
            engine::PositionComponent{x, 0.0F, 0.0F, scale, scale};
        return e;
    };
    place(2, 10.0F, 2.0F);
    const Entity camera = place(1, 4.0F, 1.0F);
    EXPECT_TRUE(editor::dropEntity(world_, EntityId{1}, EntityId{2}, editor::DropPlace::Onto));
    EXPECT_FLOAT_EQ(world_.get<engine::PositionComponent>(camera).xMeters, -3.0F);
    EXPECT_FLOAT_EQ(world_.get<engine::PositionComponent>(camera).scaleX, 0.5F);
    EXPECT_TRUE(editor::dropAtRoot(world_, EntityId{1}));
    EXPECT_FLOAT_EQ(world_.get<engine::PositionComponent>(camera).xMeters, 4.0F);
}

// srs.fr.3.43, 3.45: a drop that cannot keep the scale is refused; an approximated row has a badge.
TEST_F(HierarchyPanelTest, DropUnderAHugeOrUnevenParent_IsRefusedOrMarked) {
    buildScene();
    const auto scale = [this](std::uint64_t id, float x, float y, float turn) {
        const Entity e = *world_.find(EntityId{id});
        if (!world_.has<engine::PositionComponent>(e)) {
            world_.add(e, engine::PositionComponent{});
        }
        world_.get<engine::PositionComponent>(e) = engine::PositionComponent{0, 0, turn, x, y};
    };
    using editor::DropPlace;
    scale(1, 1, 1, 0.5F);
    scale(2, 5000, 1, 0);
    EXPECT_FALSE(editor::dropKeepsScale(world_, EntityId{1}, EntityId{2}, DropPlace::Onto));
    EXPECT_FALSE(editor::dropKeepsScale(world_, EntityId{1}, EntityId{4}, DropPlace::Above));
    EXPECT_TRUE(editor::dropKeepsScale(world_, EntityId{1}, EntityId{2}, DropPlace::Above));
    EXPECT_FALSE(editor::dropEntity(world_, EntityId{1}, EntityId{2}, DropPlace::Onto));
    EXPECT_EQ(rootIds(world_).front(), 1U);

    scale(2, 5, 1, 0);
    EXPECT_FALSE(model_.build(world_, "Level1").rows.front().approximated);
    EXPECT_TRUE(editor::dropEntity(world_, EntityId{1}, EntityId{2}, DropPlace::Onto));
    const HierarchyView view = model_.build(world_, "Level1");
    for (const editor::HierarchyRow& row : view.rows) {
        EXPECT_EQ(row.approximated, row.id == EntityId{1});
    }
    EXPECT_TRUE(editor::buildEntityHeader(world_, {EntityId{1}})->approximated);
    EXPECT_FALSE(editor::buildEntityHeader(world_, {EntityId{2}})->approximated);
}

// srs.fr.18.20: a drop onto itself or a descendant is refused and changes nothing.
TEST_F(HierarchyPanelTest, DropIntoOwnSubtree_IsRefused) {
    buildScene();
    using editor::DropPlace;

    EXPECT_TRUE(editor::dropProblem(world_, EntityId{2}, EntityId{2}, DropPlace::Onto));
    EXPECT_TRUE(editor::dropProblem(world_, EntityId{2}, EntityId{6}, DropPlace::Onto));
    EXPECT_TRUE(editor::dropProblem(world_, EntityId{2}, EntityId{6}, DropPlace::Above));
    EXPECT_TRUE(editor::dropProblem(world_, EntityId{2}, EntityId{2}, DropPlace::Below));
    EXPECT_FALSE(editor::dropEntity(world_, EntityId{2}, EntityId{5}, DropPlace::Onto));
    EXPECT_EQ(childIds(world_, 2), (std::vector<std::uint64_t>{4, 5}));
    EXPECT_FALSE(editor::dropProblem(world_, EntityId{6}, EntityId{2}, DropPlace::Above));
}

// Just below an expanded parent the line is above its first child, so the drop goes there.
TEST_F(HierarchyPanelTest, ResolveDrop_BelowExpandedParent_IsAboveFirstChild) {
    buildScene();
    const HierarchyView view = model_.build(world_, "Level1");
    const HierarchyRow& player = view.rows[1];
    ASSERT_EQ(player.id, EntityId{2});

    EXPECT_EQ(editor::resolveDrop(world_, player, editor::DropPlace::Below, false),
              (editor::DropTarget{EntityId{4}, editor::DropPlace::Above}));
    EXPECT_EQ(editor::resolveDrop(world_, player, editor::DropPlace::Below, true),
              (editor::DropTarget{EntityId{2}, editor::DropPlace::Below}));
    model_.toggleFold(world_, EntityId{2}, false);
    const HierarchyRow folded = model_.build(world_, "Level1").rows[1];
    EXPECT_EQ(editor::resolveDrop(world_, folded, editor::DropPlace::Below, false),
              (editor::DropTarget{EntityId{2}, editor::DropPlace::Below}));
}

// srs.fr.18.37, 18.38: Expand All and Collapse All of the empty-area menu.
TEST_F(HierarchyPanelTest, CollapseAllThenExpandAll) {
    buildScene();
    model_.collapseAll(world_);
    EXPECT_EQ(ids(model_.build(world_, "Level1")), (std::vector<std::uint64_t>{1, 2, 3}));
    model_.expandAll();
    EXPECT_EQ(ids(model_.build(world_, "Level1")), (std::vector<std::uint64_t>{1, 2, 4, 5, 6, 3}));
}

// srs.fr.18.16: the row of the active camera's follow target shows the camera icon.
TEST_F(HierarchyPanelTest, CameraTarget_IsTheActiveCamerasFollowTarget) {
    buildScene();
    const engine::rendering::SceneOrder order;
    EXPECT_EQ(editor::cameraTarget(world_, order), engine::noEntity);
    engine::CameraComponent camera;
    camera.followTarget = EntityId{2};
    world_.add(*world_.find(EntityId{1}), camera);
    camera.followTarget = EntityId{6};
    world_.add(*world_.find(EntityId{4}), camera); // later in the Hierarchy: not active
    EXPECT_EQ(editor::cameraTarget(world_, order), EntityId{2});
    world_.setEnabled(*world_.find(EntityId{1}), false);
    EXPECT_EQ(editor::cameraTarget(world_, order), EntityId{6});
}

// srs.fr.14.20: the panel shows the row of a new selection once, so the user can fold it again.
TEST_F(HierarchyPanelTest, FollowSelection_NewEntity_ExpandsItsAncestorsOnce) {
    buildScene();
    model_.collapseAll(world_);

    EXPECT_EQ(model_.followSelection(world_, EntityId{6}), EntityId{6});
    EXPECT_EQ(ids(model_.build(world_, "Level1")), (std::vector<std::uint64_t>{1, 2, 4, 5, 6, 3}));

    model_.collapseAll(world_);
    EXPECT_EQ(model_.followSelection(world_, EntityId{6}), engine::noEntity);
    EXPECT_EQ(ids(model_.build(world_, "Level1")), (std::vector<std::uint64_t>{1, 2, 3}));
}

// srs.fr.14.20: locked, it keeps what it shows; unlocked, it shows the selection made meanwhile.
TEST_F(HierarchyPanelTest, FollowSelection_Locked_KeepsTheRowsUntilUnlocked) {
    buildScene();
    model_.collapseAll(world_);
    model_.setLocked(true);

    EXPECT_EQ(model_.followSelection(world_, EntityId{6}), engine::noEntity);
    EXPECT_EQ(ids(model_.build(world_, "Level1")), (std::vector<std::uint64_t>{1, 2, 3}));

    model_.setLocked(false);
    EXPECT_EQ(model_.followSelection(world_, EntityId{6}), EntityId{6});
    EXPECT_EQ(ids(model_.build(world_, "Level1")), (std::vector<std::uint64_t>{1, 2, 4, 5, 6, 3}));
}
