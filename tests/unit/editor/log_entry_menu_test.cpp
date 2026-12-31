#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "editor/log_entry_menu.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/core/logging.hpp"

namespace {

using editor::LogEntryAction;
using editor::LogEntryMenuItem;

constexpr bool recorded = true;
constexpr bool notRecorded = false;

engine::LogEntry message(std::string text) {
    engine::LogEntry entry;
    entry.severity = engine::LogSeverity::Error;
    entry.message = std::move(text);
    return entry;
}

LogEntryMenuItem itemOf(const engine::LogEntry& entry, LogEntryAction action,
                        bool runHasRecording = notRecorded) {
    const std::vector<LogEntryMenuItem> items = editor::logEntryMenu(entry, runHasRecording);
    const auto found = std::find_if(items.begin(), items.end(),
                                    [action](const auto& item) { return item.action == action; });
    if (found == items.end()) {
        ADD_FAILURE() << "the menu has no such item";
        return {};
    }
    return *found;
}

} // namespace

TEST(LogEntryMenu, Items_FollowTheOrderOfTheRequirements) {
    std::vector<std::string> labels;
    for (const LogEntryMenuItem& item : editor::logEntryMenu(message("Door"), notRecorded)) {
        labels.push_back(item.label);
    }

    EXPECT_EQ(labels, (std::vector<std::string>{"Copy", "Copy with Stack Trace", "Select Entity",
                                                "Jump to Tick", "Open Source",
                                                "Collapse Duplicates", "Ask AI to Explain"}));
}

TEST(LogEntryMenu, BareMessage_EnablesOnlyTheItemsThatNeedNothingElse) {
    const engine::LogEntry entry = message("Door");

    EXPECT_TRUE(itemOf(entry, LogEntryAction::Copy).enabled);
    EXPECT_TRUE(itemOf(entry, LogEntryAction::CopyWithStackTrace).enabled);
    EXPECT_FALSE(itemOf(entry, LogEntryAction::SelectEntity).enabled);
    EXPECT_FALSE(itemOf(entry, LogEntryAction::JumpToTick).enabled);
    EXPECT_FALSE(itemOf(entry, LogEntryAction::OpenSource).enabled);
    EXPECT_TRUE(itemOf(entry, LogEntryAction::CollapseDuplicates).enabled);
    EXPECT_TRUE(itemOf(entry, LogEntryAction::AskAiToExplain).enabled);
}

// srs.fr.24.12
TEST(LogEntryMenu, CopyText_IsTheWholeMessageOnly) {
    engine::LogEntry entry = message("Door is locked\nkey missing");
    entry.stackTrace = "openDoor()";

    EXPECT_EQ(editor::logEntryCopyText(entry), "Door is locked\nkey missing");
}

// srs.fr.24.13
TEST(LogEntryMenu, CopyWithStackTrace_PutsTheTraceUnderTheMessage) {
    engine::LogEntry entry = message("Door is locked");
    entry.stackTrace = "openDoor()\nupdate()";

    EXPECT_EQ(editor::logEntryCopyTextWithStackTrace(entry),
              "Door is locked\nopenDoor()\nupdate()");
}

TEST(LogEntryMenu, CopyWithStackTrace_WithoutATraceIsTheMessage) {
    engine::LogEntry entry = message("Door is locked");
    EXPECT_EQ(editor::logEntryCopyTextWithStackTrace(entry), "Door is locked");

    entry.stackTrace = "";
    EXPECT_EQ(editor::logEntryCopyTextWithStackTrace(entry), "Door is locked");
}

// srs.fr.24.14
TEST(LogEntryMenu, SelectEntity_NeedsANamedEntity) {
    engine::LogEntry entry = message("Door");
    entry.entity = engine::EntityId{17};
    EXPECT_TRUE(itemOf(entry, LogEntryAction::SelectEntity).enabled);

    entry.entity = engine::noEntity;
    EXPECT_FALSE(itemOf(entry, LogEntryAction::SelectEntity).enabled);
}

// srs.fr.24.15
TEST(LogEntryMenu, JumpToTick_NeedsATickAndARecordingAndSaysWhyNot) {
    engine::LogEntry entry = message("Door");
    const LogEntryMenuItem noTick = itemOf(entry, LogEntryAction::JumpToTick, recorded);
    EXPECT_FALSE(noTick.enabled);
    EXPECT_EQ(noTick.tooltip, "No telemetry recorded for this run");

    // Tick 0 is a tick like any other.
    entry.tick = 0;
    const LogEntryMenuItem noRecording = itemOf(entry, LogEntryAction::JumpToTick, notRecorded);
    EXPECT_FALSE(noRecording.enabled);
    EXPECT_EQ(noRecording.tooltip, "No telemetry recorded for this run");

    const LogEntryMenuItem available = itemOf(entry, LogEntryAction::JumpToTick, recorded);
    EXPECT_TRUE(available.enabled);
    EXPECT_TRUE(available.tooltip.empty());
}

// srs.fr.24.16
TEST(LogEntryMenu, OpenSource_NeedsANamedFile) {
    engine::LogEntry entry = message("Door");
    entry.source = engine::SourceLocation{"Scripts/door.cpp", 12};
    EXPECT_TRUE(itemOf(entry, LogEntryAction::OpenSource).enabled);

    entry.source = engine::SourceLocation{"", 12};
    EXPECT_FALSE(itemOf(entry, LogEntryAction::OpenSource).enabled);
}

// srs.fr.24.14, 35.20: the toast for an entity the scene no longer has.
TEST(LogEntryMenu, MissingEntityText_NamesTheId) {
    EXPECT_EQ(editor::missingEntityText(engine::EntityId{17}), "Entity (ID 17) no longer exists");
}
