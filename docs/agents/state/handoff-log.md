# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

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

### HND-341.1 — US-14.3: panels and docking
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/editor-panels
- **Work:** #341 (US-14.3) on `feat/us-14.3-panels-and-docking`, stacked on US-25.3 (#542), in a cloud copy.
- **Goal:** Move, split, float, close, maximize and lock panels (srs.fr.14.12 to 14.21).
- **Result:** Done. The panel tab menu (E-07) opens from a dock's ⋮ button or a right-click on a tab, with Maximize (Shift+Space), Close Tab (Ctrl+W), Add Tab, Lock and Reset Layout.
- **Files changed:** `editor/panel_layout.hpp` and `.cpp`, `editor/src/panel_dock.hpp` and `.cpp`, `buildPanelTabMenu`, `Panel::Assistant`, `HierarchyPanelModel::followSelection`, `main_window_view.cpp`; tests `panel_layout_test.cpp`, `panel_dock_test.cpp`, more in `main_menu_test.cpp` and `hierarchy_panel_test.cpp`.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1350/1350 (30 new). In a virtual display: the menu, Maximize, Close Tab, the Inspector's Lock and floating the Console. clang-format 19.1.7 and the check tools pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-14.4 (layouts) can build on `PanelLayout::reset()`; the layout is not saved yet.
- **Traps:** Dear ImGui draws its own icon on a dock's menu button; `PanelDock::drawMenuButtons` paints the ⋮ over it. A panel docked in this frame can only come to the front in the next one.
- **Records:** HND-341.1, DEC-341.1.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-425.1 — US-34.2: About Aegis and the shortcut reference
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/editor-panels
- **Work:** #425 (US-34.2) on `feat/us-34.2-about-and-shortcut-reference`, stacked on US-14.3 (#552), in a cloud copy.
- **Goal:** Show version details, licences and every shortcut (srs.fr.34.5 to 34.8).
- **Result:** Done. Help > About Aegis and Help > Keyboard Shortcuts open their dialogs; Edit in Preferences opens Preferences with its new Shortcuts list unfolded.
- **Files changed:** `editor/about.hpp`, `editor/shortcut_reference.hpp` and their `.cpp`; `editor/src/help_dialogs.*`, `editor/src/licences.*`; `editor/CMakeLists.txt`; tests `about_test.cpp`, `shortcut_reference_test.cpp`, one in `main_menu_test.cpp`.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1358/1358 (8 new). In a virtual display: both dialogs, the search, a licence text and Edit in Preferences. clang-format 19.1.7 and the check tools pass.
- **Not verified:** Windows and macOS (CI); About in a build with the gRPC bridge.
- **Repo state:** committed and pushed.
- **Next:** US-34.1 adds the two web links. US-27.7 makes the Shortcuts list editable.
- **Traps:** a new third-party library needs an `embed_file()` line and a row in `licences.cpp`.
- **Records:** HND-425.1, DEC-425.1.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.

### HND-424.1 — US-34.1: Help menu
- **Date:** 2026-12-24
- **Agent:** claude-code/opus-5.6/editor-panels
- **Work:** #424 (US-34.1) on `feat/us-34.1-help-menu`, stacked on US-34.2 (#553), in a cloud copy.
- **Goal:** Open the documentation, the shortcut reference, the new-issue page and About (srs.fr.34.1 to 34.4).
- **Result:** Done. Documentation opens `docs/README.md` on GitHub and Report a Bug opens a new issue with the repository's bug form. The two dialogs came with US-34.2. When no browser opens, a toast gives the address.
- **Files changed:** `helpMenu` and the two addresses in `main_menu.*`, `MainWindowView::openWebPage` (also used by a component's Open Documentation), one new test in `main_menu_test.cpp`.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1359/1359 (1 new). In a virtual display: both items hand the right address to a stand-in for `xdg-open`, and the toast shows without one. clang-format 19.1.7 and the check tools pass.
- **Not verified:** Windows and macOS (CI); a real web browser.
- **Repo state:** committed and pushed.
- **Next:** none for EP-34.
- **Traps:** the addresses are constants in `main_menu.hpp`; change them when user documentation gets its own page.
- **Records:** HND-424.1; no decision entry.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps.
