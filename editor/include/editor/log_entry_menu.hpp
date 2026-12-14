#pragma once

#include <string>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/logging.hpp"

// The Console's log entry context menu (E-06, US-24.2, srs.fr.24.12 to 24.18) without a window:
// which items it has, which are enabled for an entry, and the texts it copies and shows.
namespace editor {

enum class LogEntryAction {
    Copy,
    CopyWithStackTrace,
    SelectEntity,
    JumpToTick,
    OpenSource,
    CollapseDuplicates,
    AskAiToExplain,
};

struct LogEntryMenuItem {
    LogEntryAction action = LogEntryAction::Copy;
    std::string label;
    bool enabled = true;
    // Why the item is disabled; empty when there is nothing to say.
    std::string tooltip;
};

// The menu's items for `entry`, in the order they are shown. `runHasRecording` says whether the
// run that logged the entry has a telemetry recording, which Jump to Tick needs (srs.fr.24.15).
[[nodiscard]] std::vector<LogEntryMenuItem> logEntryMenu(const engine::LogEntry& entry,
                                                         bool runHasRecording);

// srs.fr.24.12: the message.
[[nodiscard]] std::string logEntryCopyText(const engine::LogEntry& entry);
// srs.fr.24.13: the message and, on the lines below it, the stack trace when the entry has one.
[[nodiscard]] std::string logEntryCopyTextWithStackTrace(const engine::LogEntry& entry);

// The toast for an entity that is not in the World any more (srs.fr.35.20). A log entry stores
// only the entity's ID, so the text has no name.
[[nodiscard]] std::string missingEntityText(engine::EntityId entity);

} // namespace editor
