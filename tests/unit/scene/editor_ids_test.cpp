// The Editor's entity ID watermark (US-2.12; srs.fr.2.63, 2.104).
#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/entity_id.hpp"
#include "engine/core/run_error.hpp"
#include "engine/scene/editor_ids.hpp"

using engine::EditorIdAllocator;
using engine::EditorIdResult;
using engine::EntityId;

// srs.fr.2.63: each new ID is one higher than the watermark, which is saved before the ID is
// issued.
TEST(EditorIds, Next_SavesTheNewWatermarkBeforeIssuingIt) {
    std::vector<EntityId> saved;
    EditorIdAllocator ids{EntityId{41}, [&saved](EntityId watermark) {
                              saved.push_back(watermark);
                              return true;
                          }};

    const EditorIdResult first = ids.next();
    const EditorIdResult second = ids.next();

    EXPECT_EQ(first.id, EntityId{42});
    EXPECT_EQ(second.id, EntityId{43});
    EXPECT_FALSE(first.problem.has_value());
    EXPECT_EQ(saved, (std::vector<EntityId>{EntityId{42}, EntityId{43}}));
    EXPECT_EQ(ids.watermark(), EntityId{43});
}

// srs.fr.2.63: when the watermark cannot be saved, no ID is issued and nothing changes.
TEST(EditorIds, FailedSave_IssuesNoId) {
    EditorIdAllocator ids{EntityId{7}, [](EntityId) { return false; }};

    const EditorIdResult result = ids.next();

    EXPECT_EQ(result.id, engine::noEntity);
    ASSERT_TRUE(result.problem.has_value());
    EXPECT_NE(result.problem->find("could not be saved"), std::string::npos);
    EXPECT_EQ(ids.watermark(), EntityId{7});
}

// srs.fr.2.63, 2.104: Editor IDs stay below the runtime range; when none remains, creation fails.
TEST(EditorIds, NoIdRemains_AtTheTopOfTheEditorRange) {
    EditorIdAllocator ids{engine::lastEditorEntityId};

    const EditorIdResult result = ids.next();

    EXPECT_EQ(result.id, engine::noEntity);
    EXPECT_TRUE(result.problem.has_value());
    EXPECT_EQ(static_cast<std::uint64_t>(engine::lastEditorEntityId), (std::uint64_t{1} << 32) - 1);
}

// srs.fr.2.63: the watermark is raised to the highest ID of each scene, and never decreases.
TEST(EditorIds, RaiseTo_NeverLowersTheWatermark) {
    EditorIdAllocator ids{EntityId{10}};

    ids.raiseTo(EntityId{25});
    ids.raiseTo(EntityId{3});

    EXPECT_EQ(ids.watermark(), EntityId{25});
    EXPECT_EQ(ids.next().id, EntityId{26});
    EXPECT_THROW(ids.raiseTo(engine::firstRuntimeEntityId), engine::RunError);
}
