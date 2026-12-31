#include "editor/log_entry_menu.hpp"

#include <cstdint>

namespace editor {

namespace {

constexpr const char* noTelemetryTooltip = "No telemetry recorded for this run";

} // namespace

std::vector<LogEntryMenuItem> logEntryMenu(const engine::LogEntry& entry, bool runHasRecording) {
    const bool namesEntity = entry.entity && *entry.entity != engine::noEntity;
    const bool namesFile = entry.source && !entry.source->file.empty();
    const bool hasTelemetry = entry.tick && runHasRecording;
    return {
        {LogEntryAction::Copy, "Copy", true, {}},
        {LogEntryAction::CopyWithStackTrace, "Copy with Stack Trace", true, {}},
        {LogEntryAction::SelectEntity, "Select Entity", namesEntity, {}},
        {LogEntryAction::JumpToTick, "Jump to Tick", hasTelemetry,
         hasTelemetry ? "" : noTelemetryTooltip},
        {LogEntryAction::OpenSource, "Open Source", namesFile, {}},
        {LogEntryAction::CollapseDuplicates, "Collapse Duplicates", true, {}},
        {LogEntryAction::AskAiToExplain, "Ask AI to Explain", true, {}},
    };
}

std::string logEntryCopyText(const engine::LogEntry& entry) {
    return entry.message;
}

std::string logEntryCopyTextWithStackTrace(const engine::LogEntry& entry) {
    if (!entry.stackTrace || entry.stackTrace->empty()) {
        return entry.message;
    }
    return entry.message + "\n" + *entry.stackTrace;
}

std::string missingEntityText(engine::EntityId entity) {
    return "Entity (ID " + std::to_string(static_cast<std::uint64_t>(entity)) +
           ") no longer exists";
}

} // namespace editor
