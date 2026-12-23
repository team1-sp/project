// The Hierarchy's eye and lock icons (US-18.3; srs.fr.18.12, 18.13).
#include <gtest/gtest.h>

#include "editor/scene_view_marks.hpp"
#include "engine/core/entity_id.hpp"

namespace {

using engine::EntityId;

constexpr EntityId player{1};
constexpr EntityId door{2};

TEST(SceneViewMarks, HiddenOrLockedEntity_CannotBePickedUntilToggledBack) {
    editor::SceneViewMarks marks;
    marks.toggleHidden(player);
    marks.toggleLocked(door);
    EXPECT_TRUE(marks.isHidden(player));
    EXPECT_FALSE(marks.isLocked(player));
    EXPECT_FALSE(marks.isHidden(door)); // locked, but still shown
    EXPECT_FALSE(marks.isPickable(player));
    EXPECT_FALSE(marks.isPickable(door));
    EXPECT_TRUE(marks.isPickable(EntityId{3}));

    marks.toggleHidden(player);
    marks.toggleLocked(door);
    EXPECT_TRUE(marks.isPickable(player));
    EXPECT_TRUE(marks.isPickable(door));
}

// Save As gives the copy's entities new IDs (srs.fr.2.85); the marks go along.
TEST(SceneViewMarks, SaveAs_KeepsTheMarksOnTheNewIds) {
    editor::SceneViewMarks marks;
    marks.toggleHidden(player);
    marks.toggleLocked(door);
    marks.sceneReplaced({{player, EntityId{11}}, {door, EntityId{12}}});
    EXPECT_TRUE(marks.isHidden(EntityId{11}));
    EXPECT_FALSE(marks.isLocked(EntityId{11}));
    EXPECT_TRUE(marks.isLocked(EntityId{12}));
}

} // namespace
