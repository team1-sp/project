# Console and Structured Logging

Status: implemented for US-24.1 (srs.fr.24.1 to 24.11, DEC-068) and US-24.2 (srs.fr.24.12 to 24.18,
DEC-377.1). Jump to Tick opens the Telemetry panel once US-30.2 builds it (RC-377.1).

## Contract and ownership

`engine::LogEntry` in `engine/core/logging.hpp` is the only log-entry representation. It owns its
message and optional stack trace and source path, and carries:

- `LogSeverity` (`Info`, `Warning`, or `Error`);
- the complete message;
- an optional simulation tick (absent only outside a run);
- an optional stack trace;
- an optional source file and one-based line;
- an optional `EntityId`.

`ILogSink::write(LogEntry)` transfers an entry to its destination. `ApplicationConfig::logSink` is
an optional, non-owning pointer which must outlive `init()` and `run()`. `Application` calls it only
on its own thread. Without a sink, command-line and headless behavior is unchanged: messages go to
stderr. `Application` attaches its current tick to run warnings and `RunError`s.

The Editor owns one `ConsoleModel` for its lifetime. The model implements `ILogSink`, owns a
`std::vector<LogEntry>` in insertion order, and is used only on the Editor/game-loop thread. It has
no global instance and no locking. Each accepted entry updates severity counters and
`EditorStatus.lastConsoleMessage`; Clear empties both entries and counters, clears selection, and
removes the status message.

## View projection

Severity toggles, search, and Collapse operate on a projection returned as `ConsoleRow` values.
Each row contains an index into the owned entry vector and a display count. They never erase,
reorder, or change entries.

Search is a case-insensitive substring search over the complete message. An empty search matches
all messages. Collapse preserves the first occurrence's insertion position and groups entries only
when every `LogEntry` field is equal: severity, complete message, tick, stack trace, source file and
line, and entity. In particular, equal text from different ticks does not collapse because its
inspection context differs.

Selecting a row stores its entry index. The detail pane reads that canonical entry and shows its
complete message, optional tick, and optional stack trace. Double-click activation asks both
applicable injected services: `IExternalCodeEditor` for a source location and `IEntityNavigator`
for an entity.

## Log entry context menu

`editor/log_entry_menu.hpp` holds the menu (E-06) without a window: `logEntryMenu()` gives the items
for one entry, in order, with their enabled state and the tooltip of a disabled one, and the copy
functions give the clipboard text. `MainWindowView` draws the items, selects the right-clicked entry
and runs the chosen item after the rows are drawn, on a copy of the entry.

| Item | Enabled | Does |
| --- | --- | --- |
| Copy | always | copies the complete message |
| Copy with Stack Trace | always | copies the message and, below it, the stack trace if there is one |
| Select Entity | the entry names an entity | selects the entity with that ID, or shows the toast "Entity (ID n) no longer exists"; matching and replay for recorded runs come with US-35.6 |
| Jump to Tick | the entry has a tick and its run has a recording | nothing yet: no run has a recording until US-8.1, and US-30.2 opens the panel (RC-377.1), so it is always disabled, with the tooltip "No telemetry recorded for this run" |
| Open Source | the entry names a file | opens the file at the line; a failed start shows a toast |
| Collapse Duplicates | always | turns Collapse on |
| Ask AI to Explain | always | opens the AI Assistant with the entry as a Log entry chip and the question "Explain this log entry." in the message box; nothing is sent until the user sends it |

## Play lifecycle and Error Pause

`ConsoleModel::onPlayStarted()` is the event seam owned by the future Play controller in US-17.2
(#85). It resets the first-error gate and clears entries when Clear on Play is enabled.
`onPlayStopped()` ends the run scope. This is the smallest integration point needed before that
controller exists; #85 calls it at the same transition that starts/stops its game-loop run.

While Error Pause is enabled, the first Error with a tick after `onPlayStarted()` calls the injected
pause callback once. The Editor wires that callback to `Application::requestPause()`. If the error
is logged inside a tick, the existing loop completes that tick, takes the request at its boundary,
drops the render frame's remaining scheduled ticks, and continues rendering in the paused state
(DEC-060). Clearing the Console does not reset the gate; only another Play start does.

## Platform and navigation seams

`ProcessExternalCodeEditor` launches without a shell, so paths are passed as one argument and no
test starts an application. The executable is `AEGIS_CODE_EDITOR` when set and otherwise `code`;
the request is `--goto <file>:<line>`. A later Preferences story can supply the same constructor
from project settings without changing the Console.

`EntityNavigation` is the minimal shared selection state until the Hierarchy, Scene, and Inspector
selection stories land. Navigating selects the referenced `EntityId`; the Console view also focuses
the Hierarchy tab. Scene-qualified and historical references belong to the later srs.fr.35.20+
stories and can replace the interface parameter without changing stored `LogEntry` ownership.

## Tests

`tests/unit/editor/console_model_test.cpp` covers entry ownership, optional ticks, counters and tab
label, Clear and Clear on Play, full-field collapse identity, independent filters, search, details,
status updates, first-error gating, and injected activation requests. `ApplicationTest` verifies a
structured headless `RunError` and that Error Pause stops a multi-tick render frame at the error
tick boundary. `tests/unit/editor/log_entry_menu_test.cpp` covers the context menu's items, enabled
states, tooltip and copied texts. All tests build without raylib or a window.
