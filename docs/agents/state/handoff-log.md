# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

### HND-362.1 — US-19.3: add the Scene view overlay controls
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #362 (US-19.3) on `feat/us-19.3-scene-view-overlays`, stacked on US-21.2, in a cloud copy. The issue belongs to Elifnur Özçelik; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** let the user choose the Scene view's helper graphics (srs.fr.19.13, 19.14)
- **Result:** The Scene view has a Grid toggle, a grid step field and a Gizmos menu for colliders, velocity arrows, camera bounds and entity IDs. The step sets the grid lines and the snapping; a value that is not a finite number above 0 is refused with the required message. Raycast debug is in the menu but disabled, because nothing records the rays of a run. The choices are not saved yet, because layouts do not exist (US-14.4). The merge closes the issue, so reopen it afterwards for both.
- **Files changed:** `editor/{scene_overlays,scene_view,transform_gizmo,main_window_view}`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1282/1282 (5 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** srs.fr.19.15 with US-14.4 (layouts); raycast debug needs a record of the rays cast in a tick.
- **Traps:** Snapping rounds in double, because a tiny grid step overflows the quotient in float.
- **Records:** HND-362.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:26 to 21:30 UTC.

### HND-274.1 — US-7.1: prove that a headless run matches a windowed one
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #274 (US-7.1) on `feat/us-7.1-headless-simulation`, stacked on US-19.3, in a cloud copy. The issue belongs to Işık Dönger; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** make sure that a headless run behaves exactly like a windowed run (srs.fr.7.1 to 7.6)
- **Result:** The parts already existed: headless mode in the game loop, the seeded PCG32 generator, input sources, physics and telemetry. What was missing was proof that they work together, so this adds an integration test: a small game with recorded input, physics, random numbers and telemetry runs headless twice and windowed once, and every position, velocity and event is equal at every tick.
- **Files changed:** `tests/integration/headless_run_test.cpp`, `docs/testing/headless-testing.md`, `sandbox/src/main.cpp` (comment)
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1286/1286 (4 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-7.2 (run limits and report).
- **Traps:** The windowed run uses a stand-in window, so the test needs no display.
- **Records:** HND-274.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:33 to 21:35 UTC.

### HND-427.1 — US-35.2: confirm a deletion that breaks references
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #427 (US-35.2) on `feat/us-35.2-delete-confirmation`, stacked on US-7.1, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** show what breaks before entities are deleted (srs.fr.35.5 to 35.8, 16.10, 16.11, 18.26)
- **Result:** Edit > Delete, Del and the Hierarchy's Delete remove the selected entities as one undo step. When an entity that stays refers to one of them, the Delete Confirmation dialog lists each reference and says that the deletion can be undone. Enter and Esc cancel; Delete needs a click. Assets are not covered, because the Project panel does not exist yet. The merge closes the issue, so reopen it afterwards for them.
- **Files changed:** `editor/{entity_deletion,main_menu,main_window_view}`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1290/1290 (4 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-16.3 (the other editing commands); asset deletion with US-23.3.
- **Traps:** A deleted target leaves the reference empty. The Missing state with its old ID (srs.fr.36.75, 36.76) is US-36.5 and later. Undo brings the reference back.
- **Records:** HND-427.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:35 to 21:39 UTC.

### HND-352.1 — US-16.3: rename, select all, frame and find from the keyboard
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #352 (US-16.3) on `feat/us-16.3-rename-select-frame-find`, stacked on US-35.2, in a cloud copy. The issue belongs to Elifnur Özçelik; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** edit with the standard keys (srs.fr.16.12 to 16.16)
- **Result:** F2 opens the selected entity's name in its Hierarchy row, Ctrl+A selects every listed row while the Hierarchy is active, F centres the Scene view on the selection and Ctrl+F puts the cursor in the search box of the Hierarchy or the Console. The Project, Event Bus and Semantic Graph panels do not exist yet, so nothing covers them, and Project Settings still opens the settings built so far. The merge closes the issue, so reopen it afterwards for these.
- **Files changed:** `editor/{main_menu,hierarchy_panel,scene_view_camera,main_window_view}`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1292/1292 (2 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** the same commands in the Project panel with US-23.1.
- **Traps:** The active panel is the one that had the focus last, because opening a menu takes the focus.
- **Records:** HND-352.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:39 to 21:41 UTC.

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
