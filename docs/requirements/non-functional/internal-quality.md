# Internal Quality Requirements

These requirements are as binding as those of the other non-functional files: they are implemented, reviewed and checked in continuous integration and against the Definition of Done in the same way. They are kept out of the SRS only because the course instructor asked for a shorter Section 7 (DEC-198.1); the docs repository's sync never reads this file.

## Usability

- **srs.nfr.7.1** Every discrete command of the Editor's menus, toolbars and context menus shall have a menu path, and save, undo, redo, duplicate, delete, rename, Play/Stop, pause, step and frame selected shall always allow a keyboard shortcut (srs.fr.27.35).
- **srs.nfr.7.2** Every action that permanently deletes project content, or discards unsaved authoring changes or a user layout, shall either be undoable or ask for confirmation first; stopping Play mode (srs.fr.17.25) and clearing the Console are not such actions.
- **srs.nfr.7.3** Every error message shown to the user shall, in plain English, name the item affected, say what went wrong and why, and say what the user can do next; when the user cannot correct it, the message shall say whether the operation can be retried and where the log is. An internal error code may follow the text but not replace it.

## Performance

- **srs.nfr.7.4** The Editor shall allow one instance of a given project to be open on a device at a time (srs.fr.13.8); different devices may open the same project at the same time, and the Editor provides no version control or synchronisation between them.

## Software System Attributes

- **srs.nfr.7.5** Repeated headless runs that meet every prerequisite of srs.fr.7.28 shall produce identical entity positions and events, compared as stated in srs.fr.7.15, at every tick number (ip.fr.7.3, srs.fr.7.6).
- **srs.nfr.7.6** Authoring, building, simulation, telemetry, bug detection, the Semantic Graph and stored chats shall work without a network connection; only AI requests and external web pages may be unavailable, and they shall not block local work.
- **srs.nfr.7.7** The AI Assistant Layer shall not transmit project source code or telemetry to an external AI service unless the user has explicitly allowed it (ip.nfr.2.1).
- **srs.nfr.7.8** If the AI service needs an access key, the key shall be stored in the operating system's credential store and never in project files, like the other AI and Privacy settings that stay out of the shared project settings (srs.fr.27.5, srs.nfr.7.16).
- **srs.nfr.7.9** The AI Assistant Layer shall not change game content, source code, shared project settings or simulation state (ip.fr.11.6); it may write only chats and feedback (srs.fr.11.12, srs.fr.33.20).
- **srs.nfr.7.10** Only the Physics Adapter shall include Box2D headers, and only the rendering and platform/audio wrappers shall include raylib headers, with no raylib type in their public interfaces, so that either library can be replaced without changes elsewhere (srs.fr.4.24).
- **srs.nfr.7.11** All C++ code shall follow the team's C++ coding standards kept in the code repository [R3].
- **srs.nfr.7.12** All C++ code shall pass clang-format 19 with the repository's committed `.clang-format` file.
- **srs.nfr.7.13** Continuous integration shall reject a change that fails the clang-format check of srs.nfr.7.12.
- **srs.nfr.7.14** The Engine and Editor shall run on Windows 11 (x64) and on macOS on Macs with Apple silicon (M-series) processors, in every macOS version that runs on them.
- **srs.nfr.7.15** The Engine and Editor shall use no compiler-specific language extensions, so that each platform can use the compiler it needs.
- **srs.nfr.7.16** Operating-system-specific code (file dialogs, file browser, credential store) shall be kept in one platform module, so that the platforms of srs.nfr.7.14 differ only there.

## Error Handling

| ID | Error | Source | Response |
| --- | --- | --- | --- |
| srs.nfr.7.17 | Invalid value typed into a field (not a number, out of range, illegal name) | Actor | Warn user: the field flashes red or shows the error under it, and the previous value is kept. |
| srs.nfr.7.18 | Project folder moved or missing, or a folder that is not an Aegis project is opened | Actor | Warn user: the row is marked "Not found" with Locate… and Remove, or "Not an Aegis project" is shown. |
| srs.nfr.7.19 | Unsupported or invalid file imported (asset or template) | Actor | Warn user with an error toast; nothing is copied. |
| srs.nfr.7.20 | A scene file names an unknown component type | Actor | Log and proceed: the rest of the scene loads, the component's data is kept unchanged as a non-executing placeholder that is saved back and restored when the type is registered (srs.fr.2.22, srs.fr.2.102), and a warning names the entity and type. |
| srs.nfr.7.21 | A referenced asset file is missing | Actor | Substitute and keep the reference: a missing sprite is drawn as a placeholder, missing audio plays silence, a missing data asset follows srs.fr.2.28 and a missing prefab or base follows srs.fr.2.36, srs.fr.2.99, srs.fr.2.109 and srs.fr.2.126; a warning is logged. |
| srs.nfr.7.22 | Saving a file fails (disk full, no permission) | Actor | Warn user with the item and the reason; the item keeps its unsaved state and its previous file, other saves that succeeded are kept (srs.fr.15.23), and the user can retry without limit. |
| srs.nfr.7.23 | AI service unreachable or times out | Actor | Warn user ("AI service unavailable"), keep the question and disable sending (srs.fr.33.22); the question request's deadline is the one of the AgentBridge contract (srs.nfr.4.11), and a successful Test Connection restores sending (srs.fr.33.21); the rest of the Editor keeps working. |
| srs.nfr.7.24 | AI service returns an answer without answer text, or with citations that do not decode into the forms of srs.fr.11.4 | Actor | Log and proceed: the answer is shown as an error card, no citation chips are made from invalid citations, and the raw response is written to the log; the answer schema is part of the AgentBridge contract (srs.nfr.4.11). |
| srs.nfr.7.25 | An entity ID or asset reference read from a scene, prefab, data asset, input recording or agent action is invalid, or a system writes a non-finite physics value | System | Log and proceed: the operation is rejected before it changes any state, the previous valid value is kept and never passed to physics, an error names the operation, ID or value and tick, and other entities continue. An invalid entity handle or missing component in a system's own world access is an invariant violation and is unrecoverable (srs.fr.1.11). |
| srs.nfr.7.26 | A recoverable exception in the Engine during a headless run | System | Stop the run with outcome "Error" and the message, finalize its report and recording when possible, and keep the Editor running; a failed precondition or access check is handled as stated in srs.fr.1.11. |
| srs.nfr.7.27 | Unrecoverable failure of the Engine (out of memory, graphics cannot start) | System | Shut down: when possible, write the reason and the last tick ("before tick 0" at start-up) to the log; exit with a non-zero code (srs.fr.1.11); the Editor's recovery copies are kept, and an Editor not affected by the failure keeps running. |

## Other

- **srs.nfr.7.28** The formats of the scene file, telemetry export, Semantic Graph export and headless run report shall be documented so that other tools can read them.
- **srs.nfr.7.29** Every built-in component type shall have a documentation page that the Editor can open (srs.fr.22.21).
- **srs.nfr.7.30** The user interface shall be in English.
- **srs.nfr.7.31** All user-visible text shall be kept separate from code so that other languages can be added later.
- **srs.nfr.7.32** Aegis shall not collect personal identifiers; anonymous usage data is limited to srs.fr.13.61.
