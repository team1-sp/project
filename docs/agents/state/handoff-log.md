# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

### HND-344.1 — US-14.6: keep shortcuts out of dialogs, the game and other panels
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #344 (US-14.6) on `feat/us-14.6-shortcut-focus`, stacked on US-16.3, in a cloud copy. The issue belongs to Elifnur Özçelik; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** keep the shortcuts from changing the scene by accident (srs.fr.14.37 to 14.41)
- **Result:** One rule now decides whether a shortcut acts: none while a modal dialog is open; keys without Ctrl, Alt or Cmd not while the game has the keyboard or a menu is open; and Del, F2 and F only while the Hierarchy or the Scene view has the focus. Text fields already kept their keys through Dear ImGui.
- **Files changed:** `editor/{command,main_menu,main_window_view}`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1293/1293 (1 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** Duplicate, Cut, Copy and Paste take the same rule when they are built (US-16.2).
- **Traps:** The menu items themselves work whatever panel has the focus; only the shortcuts ask. F11 is a window key and works everywhere (srs.fr.14.43).
- **Records:** HND-344.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:42 to 21:44 UTC.

### HND-428.1 — US-35.3: let toasts stay, close and carry an action link
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #428 (US-35.3) on `feat/us-35.3-toasts`, stacked on US-14.6, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** confirm actions and report errors in toasts (srs.fr.35.9 to 35.12)
- **Result:** Information toasts hide after 5 seconds, error toasts stay until their ✕ is clicked, and a toast can carry an action link that runs the action and closes the toast. A successful build shows "Build done" with Open Folder.
- **Files changed:** `editor/{toast,scene_workspace,build_controller,main_window_view}`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1298/1298 (5 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** run results with Open Report (US-29.3) and exports with Open Folder (US-30.x, US-32.x) use `Toast::action`.
- **Traps:** An equal toast that is still shown is replaced, not stacked. Toast equality compares the action's label only.
- **Records:** HND-428.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:44 to 21:46 UTC.

### HND-426.1 — US-35.1: give every dialog the same keys and validation
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #426 (US-35.1) on `feat/us-35.1-dialog-keys`, stacked on US-35.3, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** Enter triggers the primary button, Esc and the close button cancel, and the primary button waits for valid fields, in every dialog.
- **Result:** Every dialog reads its keys through one rule. Unsaved Changes, Unsaved Changes before a build, Add Tag, Custom Resolution and Confirm data sharing got the keys or the close button they lacked, and Add Tag shows its error while typing and disables Add until the name is valid.
- **Files changed:** `editor/include/editor/dialog_keys.hpp` and `.cpp` (`dialogAnswer`), `editor/src/dialog_input.hpp`, `main_window_view.cpp`, `inspector_panel.cpp`, `tests/unit/editor/dialog_keys_test.cpp`.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1301/1301 (3 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-35.4 for the progress and multi-line exceptions.
- **Traps:** A modal opened with a close button must handle the frame in which `BeginPopupModal` returns false with `open` false, or its pending state stays set and the dialog opens again.
- **Records:** HND-426.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:47 to 21:51 UTC.

### HND-343.1 — US-14.5: show the first steps in an empty Hierarchy and Inspector
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #343 (US-14.5) on `feat/us-14.5-empty-project-state`, stacked on US-35.1, in a cloud copy. The issue belongs to Elifnur Özçelik; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** An empty scene shows how to start.
- **Result:** A scene without entities shows + Create Entity and + Add Demo Player in the Hierarchy, and the Inspector says what to select while nothing is selected.
- **Files changed:** `HierarchyView::sceneIsEmpty` in `editor/hierarchy_panel`, `MainWindowView::drawEmptyHierarchy`, `inspector_panel.cpp`, `tests/unit/editor/hierarchy_panel_test.cpp`.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1302/1302 (1 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** Import Asset… comes with the Project panel (US-23.1); the hint texts of the Console, Game and other panels need the user's wording.
- **Traps:** A new scene has a Camera, so it is not empty: the two buttons show only after its last entity is deleted.
- **Records:** HND-343.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:53 to 21:55 UTC.

### HND-439.1 — US-36.5: pick, drop and follow entity references
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #439 (US-36.5) on `feat/us-36.5-entity-references`, stacked on US-14.5, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** An entity reference field shows its target and is set by a drop, a dialog or a click on an entity.
- **Result:** The Inspector shows a reference as name and ID, refuses a drop from another scene with a toast, opens the Pick Entity dialog, takes a click in the Scene view or Hierarchy while the dialog is open, and selects the target on a double-click.
- **Files changed:** `editor/entity_reference.hpp` and `.cpp` (`entityReferenceText`, `referenceProblem`, `entityChoices`), `drawEntityField`, `drawPickEntityDialog` and `pickEntity` in `inspector_panel.cpp`, `updateSceneEdit` in `main_window_view.cpp`, `tests/unit/editor/entity_reference_test.cpp`.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1305/1305 (3 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-36.13 adds the Missing state: a deletion still empties the field, as the Delete dialog says.
- **Traps:** The Pick Entity dialog is not modal, so every place that selects an entity by a click must ask `pickEntity()` first.
- **Records:** HND-439.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:55 to 21:59 UTC.

### HND-378.1 — US-25.1: add the Systems panel
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #378 (US-25.1) on `feat/us-25.1-systems-list`, stacked on US-36.5, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** See, disable and reorder the systems of a tick.
- **Result:** The Systems panel lists every system by tick phase with its last time, turns systems off, reorders them by drag, shows what each reads and writes, and resets the order. The order is saved in aegis.project and goes into a built game.
- **Files changed:** `editor/systems_panel.hpp` and `.cpp` (`systemPhases`, `SystemsController`), `editor/src/systems_panel_view.cpp`, `SystemScheduler::defaultOrder` and `setSavedOrder`, `engine/game/system_order_json.hpp`, `Panel::Systems`, tests in `systems_panel_test.cpp` and `system_order_test.cpp`.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1314/1314 (9 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-25.2 (Per render frame row), US-25.3 (tooltip of the engine systems) and US-36.6 (groups and rules) build on this panel.
- **Traps:** A scripts reload makes the scheduler anew, so `SystemsController::apply()` must follow every reload. The default order is now by name, not by registration, in the Editor and in a built game.
- **Records:** HND-378.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T22:00 to 22:08 UTC.

### HND-381.1 — US-26.1: Components panel with filters, search and sorting
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #381 (US-26.1) on `feat/us-26.1-component-list`, stacked on US-25.1, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** List every registered component type with its use (srs.fr.26.1 to 26.9).
- **Result:** The Components tab lists every component type with category, fields, entity count, reading and writing systems and where it is defined, with the All, Built in and Project filters, search, sorting by any column and Refresh. New Component Script… in the no-results state is disabled until US-26.3.
- **Files changed:** `editor/components_panel.hpp` (`ComponentsPanelModel`), `components_panel_view.cpp`, `Panel::Components`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1319/1319 (5 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-26.2 adds the details pane and the row menu; US-26.3 enables New Component Script….
- **Traps:** The list is a copy taken on Refresh, when the tab appears and after a scripts reload or scene change; "Defined in" is found by searching the Scripts files for the component's `typeName`, because the registry does not keep the file.
- **Records:** HND-381.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T22:08 to 22:12 UTC.

### HND-379.1 — US-25.2: per render frame row in the Systems panel
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #379 (US-25.2) on `feat/us-25.2-render-frame-row`, stacked on US-26.1, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** Show that rendering and presentation run per render frame, outside the tick order (srs.fr.25.7).
- **Result:** Below the tick phases the Systems panel shows a read-only Per render frame row with a lock and no handle or checkbox. Reset Order never touches it, because it is no system of the scheduler.
- **Files changed:** `editor/src/systems_panel_view.cpp`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1319/1319 (0 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-25.3, the tooltip on the engine systems.
- **Traps:** The row is fixed text and shows no time; the design draws one (2.12), but srs.fr.25.7 asks for none.
- **Records:** HND-379.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T22:12 to 22:13 UTC.

### HND-380.1 — US-25.3: engine systems say why they cannot be changed
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #380 (US-25.3) on `feat/us-25.3-engine-systems-tooltip`, stacked on US-25.2, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** Show PhysicsSyncIn and PhysicsSyncOut as engine systems that always run (srs.fr.25.8).
- **Result:** The disabled checkbox and drag handle of PhysicsSyncIn and PhysicsSyncOut show the tooltip "Engine system: always runs". Their rows, times and place after Reset Order came with US-25.1; a test now covers the reset.
- **Files changed:** `editor/src/systems_panel_view.cpp`, `systems_panel_test.cpp`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1320/1320 (1 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-25.4 and later stories of the Systems panel.
- **Traps:** none
- **Records:** HND-380.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T22:13 to 22:14 UTC.

### HND-316.1 — US-9.18: the Playtest Agent plays through the AgentBridge
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.18
- **Work:** #316 (US-9.18) on `feat/us-9.18-agent-bridge`, on top of US-25.3 (PR #542, stack 490), on Arda Sarıtaş's computer.
- **Goal:** Observations out, input in, the same for an agent in this process and in Python (srs.fr.9.51).
- **Result:** Done, awaiting review. `BridgedAgent` (`engine/playtest`) is a run's input source over any `AgentBridge`; `InProcessAgentBridge` and the gRPC client carry it; `aegis_ai_services.playtest_service` serves a Python function as the agent.
- **Files changed:** `engine/playtest/`, `engine/bridge/`, `proto/agent_bridge.proto`, `ai-services/`, their tests, docs named in DEC-316.1.
- **Verified (macOS, Apple Clang):** `headless` preset: `ctest` 1312/1312 (18 new). With `AEGIS_WITH_GRPC_BRIDGE` and warnings as errors: `bridge_grpc_tests` 3/3. `macos-debug`: `editor` and `player` build. pytest 17/17, Ruff. By hand: a 600-tick run played by a Python agent ended at the same position, to the last bit, as in process; a killed and a missing agent ended the run with Error and the tick.
- **Not verified:** Windows and Linux (CI).
- **Next:** US-9.10 (Inventory and map bounds are missing in the engine), US-9.19 (Stop during an exchange, finalizing the report), US-9.1.
- **Traps:** an unlocked entity's collider is reported as a sensor (srs.fr.12.8), but physics still blocks on it until US-12.3.
- **Records:** DEC-316.1.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent); tokens 3.66M (input 26, output 0.05M, cache write 0.18M, cache read 3.42M); measured (session_effort.py)

### HND-316.2 — US-9.18: GCC 13 Release build fixed
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.18-ci
- **Work:** #316 (US-9.18, PR #543) on `feat/us-9.18-agent-bridge`, in a cloud copy.
- **Goal:** Make CI on PR #543 pass.
- **Result:** `observeEntity()` reserves its colliders, which removes a false GCC 13 warning that stopped the Release build of the `bridge-benchmark` job. No change in behaviour.
- **Files changed:** `engine/playtest/src/agent_observation.cpp`, `history/problems/`.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1312/1312. Release with `AEGIS_WITH_GRPC_BRIDGE` and the bridge benchmarks: `ctest` 1316/1316, with the 3 `bridge_grpc_tests`. clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows (CI, once the PR targets `main`).
- **Next:** US-9.19 (#317), when Arda Sarıtaş says so. Its report and its Stopped outcome need US-7.2 (#275), which `dependencies.md` does not list.
- **Traps:** none
- **Records:** PRB-316.1.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-317.1 — US-9.19: agent failures and Stop during an exchange
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.19
- **Work:** #317 (US-9.19) on `feat/us-9.19-agent-connection-failures`, stacked on #543, in a cloud copy.
- **Goal:** A crashed, silent or wrong agent ends the run with Error; Stop never waits for the agent (srs.fr.9.52).
- **Result:** Done, awaiting review, except the report: there is none before US-7.2 (#275). `Application::requestStop()` ends a headless run as Stopped and cancels a pending exchange.
- **Files changed:** `engine/core` (`application`, `input_source`), `engine/bridge` (new `exchange_cancellation.hpp`, `exchange()` takes it), `engine/playtest`, `GroundedAgentBridge`, their tests, docs named in DEC-317.1.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1323/1323 (11 new; one test had to run again alone, see Traps). Release with `AEGIS_WITH_GRPC_BRIDGE`: 1331/1331 (4 more new gRPC tests). pytest 17/17, Ruff, clang-format 19.1.7 and the check tools pass. ThreadSanitizer: 3000 runs with Stop racing the start of a wait, clean. By hand with a real Python agent: killed, silent (error after 2.0 s) and unknown action end with Error at tick 30; Stop after 0.7 s of a silent agent ends at once as Stopped.
- **Not verified:** Windows and macOS (CI, once the PR targets `main`).
- **Next:** US-7.2 (#275): the report must also be written for a run an agent failure ended.
- **Traps:** the Python service has one worker and does not notice a cancelled call, so a stuck agent function blocks the next run's exchanges until it returns. Two test suites cannot run at the same time on one computer: `SampleScriptsTest` uses a fixed folder in the temp directory.
- **Records:** DEC-317.1.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-308.1 — US-9.10: the agent sees the Inventory and the map bounds
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.10
- **Work:** #308 (US-9.10) on `feat/us-9.10-agent-observations`, stacked on #544, in a cloud copy.
- **Goal:** complete the agent's allowed inputs (srs.fr.9.41).
- **Result:** Done, awaiting review. New: the Inventory component (`FixedArray` field), optional Map Bounds in scene files, `findMapBounds()`, and both in the `Observation`, in process and over gRPC.
- **Files changed:** `engine/{core,ecs,scene,bridge,playtest}`, `proto/`, `editor` (demo Player, picker, Inspector, `SceneWorkspace` keeps the bounds), their tests, docs named in DEC-308.1.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1339/1339 (16 new). Release with `AEGIS_WITH_GRPC_BRIDGE`: 1347/1347. The Editor with raylib builds. GCC 15.2 compiles every changed C++ file of the headless build. pytest 17/17, Ruff, clang-format 19.1.7 and the check tools pass. By hand: a real Python agent got the items and the bounds, given and inferred, of a scene file.
- **Not verified:** Windows and macOS (CI, once the PR targets `main`); the Inspector's Inventory row was compiled, not looked at.
- **Next:** US-12.2 (#74) fills the Inventory in a run; US-9.1 uses `findMapBounds()` for the out-of-bounds check and the report.
- **Traps:** CI's Linux runner has GCC 15.2, which gives warnings GCC 13 does not. A conda-forge `gxx_linux-64=15.2` reproduces them.
- **Records:** DEC-308.1.
- **Effort:** agent 0.3 h; total 0.3 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-299.1 — US-9.1: the Playtest Agent plays a scene
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.1
- **Work:** #299 (US-9.1) on `feat/us-9.1-playtest-agent`, stacked on #546, in a cloud copy.
- **Goal:** an agent that plays the game headless with two strategies, in several runs.
- **Result:** Done, awaiting review. New: `PlaytestAgent` (random exploration; objective-seeking with a path around walls to an Objective), `runPlaytestSession()`, and the command-line tool `aegis_playtest`.
- **Files changed:** `engine/playtest`, `sandbox/` (now also built without raylib), `tests/`, docs named in DEC-299.1.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1361/1361 (22 new). Release with `AEGIS_WITH_GRPC_BRIDGE`: 1369/1369. The build with raylib on compiles. GCC 15.2 compiles the new C++ files. pytest 17/17, Ruff, clang-format 19.1.7 and the check tools pass. By hand with `aegis_playtest`: the Objective behind a wall is reached, also from a start off the grid; a closed wall and a missing player behave as specified; the same seeds give the same output.
- **Not verified:** Windows and macOS (CI, once the PR targets `main`); a real game's scene, because there is none yet.
- **Next:** US-7.2 (#275) for the report, Stop on objective and input recordings; #74, then US-9.3 (#301) for keys and locked doors.
- **Traps:** without map bounds, a player that starts outside the box around the other colliders only explores (DEC-299.1). A gap exactly as wide as the player may be planned but not passed.
- **Records:** DEC-299.1.
- **Effort:** agent 0.3 h; total 0.3 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-301.1 — US-9.3: the Playtest Agent fetches keys and opens doors
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-9.3
- **Work:** #301 (US-9.3) on `feat/us-9.3-agent-strategies`, stacked on #547, in a cloud copy. #301 and #74 are assigned to elifnur-ozcelik; Arda Sarıtaş asked for this work.
- **Goal:** the full target order of srs.fr.9.15.
- **Result:** Done, awaiting review. The agent goes to an Objective, else to a door it has the key of, else to a key that a door needs. New for that: the demo mechanics (srs.fr.12.2 to 12.7) as a project script, the sensor rule of unlocked entities (srs.fr.12.8) and `aegis_playtest --scripts`.
- **Files changed:** `engine/playtest`, `engine/physics-sync`, `sandbox/`, `tests/scripting/key-and-door-project/`, tests, docs named in DEC-301.1.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1375/1375 (14 new). Release with `AEGIS_WITH_GRPC_BRIDGE`: 1383/1383. The build with raylib on compiles. GCC 15.2 compiles the changed C++ files. clang-format 19.1.7 and the check tools pass. With the sensor rule switched off, the two door tests fail. By hand with `aegis_playtest`: the agent reaches the Objective behind the locked door, and never does without the key.
- **Not verified:** Windows and macOS (CI, once the PR targets `main`); the new project was not opened in the Editor.
- **Next:** #74 for the demo game itself; #275 for the report and Stop on objective.
- **Traps:** without `--scripts` no game rules run, so an Objective is never reached.
- **Records:** DEC-301.1.
- **Effort:** agent 0.3 h; total 0.3 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.
