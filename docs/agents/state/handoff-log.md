# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

### HND-271.1 — US-5.8: recover interrupted input recordings
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #271 (US-5.8) on `feat/us-5.8-recover-recordings`, stacked on US-5.5, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** an interrupted recording plays up to the point it was safely written (srs.fr.5.27, 5.20)
- **Result:** A recording whose run had no normal end is read up to its last complete marker. The marker gives the length, only that part is checked, and the file isn't changed. A warning states how many entries were ignored.
- **Files changed:** `engine/core/{input_playback.hpp,.cpp}`, `sandbox/src/main.cpp`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1268/1268 (5 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** the label Incomplete in the Editor's run list comes with US-29.3.
- **Traps:** A last line without its line end is never trusted: "executed 12" can be the start of "executed 120".
- **Records:** HND-271.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:15 to 21:16 UTC.

### HND-359.1 — US-18.3: add the Hierarchy's eye, lock, badge and camera icons
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #359 (US-18.3) on `feat/us-18.3-hierarchy-row-icons`, stacked on US-5.8, in a cloud copy. The issue belongs to Elifnur Özçelik; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** control what the Scene view shows and notice problems from the tree (srs.fr.18.12 to 18.16)
- **Result:** A row's eye icon hides its entity in the Scene view and its lock icon keeps the Scene view from selecting it. A red badge names what is wrong with the entity, and a click on it shows the same lines at the top of the Inspector. The active camera's follow target has a camera icon.
- **Files changed:** `editor/{scene_view_marks,entity_problems,hierarchy_panel,main_window_view,scene_view}`, `engine/rendering-raylib/{sprite,scene_view}_renderer`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1273/1273 (5 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-36.5 adds Missing entity references to `entityProblems()` (srs.fr.36.75), which don't exist as a state yet.
- **Traps:** A row is one ImGui item over its whole width with AllowOverlap, so its icon buttons are drawn after the drag target and the context menu, which use the row as the last item.
- **Records:** HND-359.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:16 to 21:23 UTC.

### HND-364.1 — US-21.2: add camera target and sprite order to the Entity menu
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #364 (US-21.2) on `feat/us-21.2-arrange-entities`, stacked on US-18.3, in a cloud copy. The issue belongs to Elifnur Özçelik; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** arrange the selected entity from the Entity menu (srs.fr.21.9 to 21.12, 18.31)
- **Result:** Set as Camera Target makes the active camera follow the selected entity, from the Entity menu and the row's context menu. Move to Front and Move to Back change the order in layer of the selected sprite. Create Prefab from Selection stays disabled until prefabs exist (US-2.6); the merge closes the issue, so reopen it afterwards.
- **Files changed:** `editor/{entity_arranging,main_menu,command,main_window_view}`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1277/1277 (4 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** srs.fr.21.8 with US-2.6 (prefabs).
- **Traps:** The requirements speak of the selected entity in the singular, so these three items are enabled for exactly one selected entity.
- **Records:** HND-364.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:23 to 21:26 UTC.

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

### HND-429.1 — US-35.4: safe Enter and Esc in destructive, progress and consent dialogs
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/us-35.4
- **Work:** #429 (US-35.4) on `feat/us-35.4-dialog-key-exceptions`, stacked on #536, in a cloud copy.
- **Goal:** no key press deletes data, sends it or closes a running operation by accident (srs.fr.35.13 to 35.16).
- **Result:** Done, awaiting review. The Build dialog got a ✕; Esc and ✕ cancel the build and do nothing once it copies into the output folder. The consent dialog and multi-line fields follow the same rule set.
- **Files changed:** `editor` (`dialog_keys`, `dialog_input`, `build_job`, `game_build`, `consent_dialog`, `main_window_view`, `inspector_panel`), their tests, docs named in DEC-429.1.
- **Verified (Linux, GCC 13, warnings as errors):** `headless` preset: `ctest` 1283/1283 (9 new). The Editor with raylib builds. By hand in a virtual display with a 1500-scene build: Esc and ✕ while staging cancel it, during the copy they do nothing, and after the end Enter, Esc and ✕ close the dialog. A throwaway Dear ImGui program showed Enter and Ctrl+Enter in a multi-line field. The consent and Remove Component dialogs were not opened by hand. Merged with the other two stories of this session onto #549: `ctest` 1422/1422. clang-format 19.1.7 and the check tools pass.
- **Not verified:** Windows and macOS (CI, once the PR targets `main`).
- **Next:** US-35.5 for the order of the rules. Replace or Variant, Clear Recent List and Delete run use `DialogRule::Destructive` when they are built.
- **Traps:** a modal begun with `p_open` is closed by ImGui itself when its ✕ is clicked, so a progress dialog uses `titleBarCloseClicked()`. With the three branches merged into the top of the playtest stack (#549), the boot files are 0.2 KB over their budget: trim them when merging.
- **Records:** DEC-429.1.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-24T21:55 to 22:14 UTC, split over US-7.12, US-8.7 and US-35.4.
