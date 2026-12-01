# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

### HND-50.1 — Safe entity references and the event bus (US-2.8)
- **Date:** 2026-11-30
- **Agent:** claude-code/opus-5.5/us-2.8
- **Work:** US-2.8 #50 on `feat/us-2.8-entity-references-event-bus`, stacked on US-2.4 (#165); pull request not opened yet
- **Goal:** srs.fr.2.42 to 2.47: entity references that are emptied when their target is destroyed, and an event bus on which systems publish typed events and subscribe to them.
- **Result:** Done. `EventBus` (`event_bus.hpp`, `event.hpp`) owned by `World`: `TypeRegistry::event<E>()`, `SystemContext::publish` and `subscribe`, dispatch at the end of every phase before command playback, handler events at the next dispatch point, disabled subscribers skipped, only later events for new subscribers. Reference clearing after playback and `World::destroyEntity`. The schema lists event types and each subscription's `runsIn`.
- **Files changed:** `engine/ecs/` (`event.hpp`, `event_bus.hpp`, `event_bus.cpp`, `type_registry.*`, `system_access.*`, `system_context.hpp`, `system_scheduler.*`, `schema.*`, `world.*`, `component_pool.hpp`, `command_buffer.*`, `CMakeLists.txt`), `tests/unit/ecs/` (`event_bus_test.cpp`, `entity_reference_test.cpp`, `schema_test.cpp`, `ecs_test_helpers.hpp`), `tests/unit/scene/scene_file_test.cpp`, `tests/CMakeLists.txt`, docs listed in DEC-50.1.
- **Verified:** `windows-debug` (MSVC 19.44) and `headless` presets with `-DENGINE_WARNINGS_AS_ERRORS=ON` build clean; CTest 484/484 and 471/471; no leak report in Debug; clang-format 19.1.7 dry run clean; `tools/check_ids.py`, `check_md_links.py`, `check_includes.py` and `check_requirements.py` pass.
- **Not verified:** GCC and Apple Clang (CI). `tools/check_boot.py` fails: the DEC-50.1 index row does not fit the 50 KB agent boot budget (DEC-152.1).
- **Repo state:** builds and tests pass; committed only after the member approves (DEC-058).
- **Next:** US-2.12 (ID ranges, collision remapping on load, copy and duplicate remapping of references, srs.fr.2.62 to 2.67).
- **Traps:** handlers run in the publishing phase with the subscriber's context, so their writes happen there; the schema's `runsIn` shows where. A subscription made in setup() receives events from the first tick; one made in a handler, from after that dispatch point.
- **Records:** DEC-50.1, HND-50.1.

---

### HND-51.1 — One stable entity ID across save, load and copies (US-2.12)
- **Date:** 2026-11-30
- **Agent:** claude-code/opus-5.5/us-2.12
- **Work:** US-2.12 #51 on `feat/us-2.12-stable-entity-ids`, stacked on US-2.8 and US-2.4 (#165); pull request not opened yet
- **Goal:** srs.fr.2.62 to 2.67: Editor IDs from a watermark, runtime IDs per run, new IDs for IDs in use on load, references only inside a scene, new IDs and remapped references for copies.
- **Result:** Done, except srs.fr.2.67 and the prefab part of 2.66, which wait for the prefab stories (EP-36). New in `engine/scene`: `EditorIdAllocator` (`editor_ids.hpp`), `copyEntities` (`entity_copy.hpp`), `SceneLoadOptions`, `highestId` in scene files, `sceneHighestId()`. srs.fr.2.63 was built in US-2.1.
- **Files changed:** `engine/scene/**`, `tests/unit/scene/` (`editor_ids_test.cpp`, `entity_copy_test.cpp`, `scene_file_test.cpp`), `tests/CMakeLists.txt`, docs listed in DEC-51.1.
- **Verified:** `windows-debug` (MSVC 19.44) and `headless` presets with `-DENGINE_WARNINGS_AS_ERRORS=ON` build clean; CTest 498/498 and 485/485; no leak report in Debug; clang-format 19.1.7 dry run clean; `tools/check_ids.py`, `check_md_links.py`, `check_includes.py` and `check_requirements.py` pass.
- **Not verified:** GCC and Apple Clang (CI). `tools/check_boot.py` fails: the DEC-50.1 and DEC-51.1 index rows do not fit the 50 KB agent boot budget (DEC-152.1).
- **Repo state:** builds and tests pass; committed only after the member approves (DEC-058).
- **Next:** the Editor's project and scene stories store the watermark and pass the allocator; the prefab stories add prefab-local IDs.
- **Traps:** an entity and its copy share a pool, so read the original's component after adding the copy's; every new ID is issued before the World changes.
- **Records:** DEC-51.1, HND-51.1.

---

### HND-63.1 — Gameplay logic only in gameplay systems (US-6.1)
- **Date:** 2026-11-30
- **Agent:** claude-code/opus-5.5/us-6.1
- **Work:** US-6.1 #63 on `feat/us-6.1-gameplay-systems`, stacked on US-2.12, US-2.8 and US-2.4; pull request not opened yet
- **Goal:** srs.fr.6.1 to 6.4: gameplay logic, decisions, state and randomness only in gameplay systems.
- **Result:** Done. `SystemScheduler::addGameplay()` and `isGameplay()`; `SystemSchema::gameplay`; the rules of srs.fr.6.2 and 6.3 in `ecs-design.md` §3.
- **Files changed:** `engine/ecs/` (`system_scheduler.*`, `schema.*`), `tests/unit/ecs/gameplay_system_test.cpp`, `tests/CMakeLists.txt`, docs listed in DEC-63.1.
- **Verified:** `windows-debug` (MSVC 19.44) and `headless` presets with `-DENGINE_WARNINGS_AS_ERRORS=ON` build clean; CTest 502/502 and 489/489; clang-format 19.1.7 dry run clean; repository checks pass except `tools/check_boot.py` (agent boot budget, DEC-152.1).
- **Not verified:** GCC and Apple Clang (CI).
- **Repo state:** builds and tests pass; committed only after the member approves (DEC-058).
- **Next:** US-6.2 (Player Input, movement from input actions).
- **Traps:** engine systems keep `add()`; only project scripts and game code use `addGameplay()`.
- **Records:** DEC-63.1, HND-63.1.
### HND-61.1 — Turn key presses into named input actions (US-5.1)
- **Date:** 2026-11-30
- **Agent:** claude-code/opus-5.5/us-5.1
- **Work:** US-5.1 #61 on `feat/us-5.1-input-actions`, from `main`; pull request not opened yet
- **Goal:** srs.fr.5.1 to 5.4: keys turned into input actions with an Input Map, a new project's default actions and bindings, the Playtest Agent's actions through the keyboard's interface, and input recordings.
- **Result:** Done. New in `engine/core`: `keys.hpp` (`Key`, `KeyEvent`), `input_map.hpp` (`InputMap`, `KeyTranslator`), `input_recording.hpp` (`InputRecorder`, `inputRecordingPath`), `AgentInputSource`; `IWindow::keyEvents()`, `ApplicationConfig::inputMap` and `inputRecorder`. `RaylibWindow` reports key changes. Format: `docs/design/input-recording-format.md`.
- **Files changed:** `engine/core/**` (headers and sources above, `application.*`, `window.hpp`, `input_source.*`, `CMakeLists.txt`), `engine/rendering-raylib/` (`raylib_window.*`), `tests/unit/core/` (`input_map_test.cpp`, `input_recording_test.cpp`, `application_test.cpp`), `tests/CMakeLists.txt`, docs listed in DEC-61.1.
- **Verified:** `windows-debug` (MSVC 19.44) and `headless` presets with `-DENGINE_WARNINGS_AS_ERRORS=ON` build clean; CTest 473/473 and 460/460; no leak report in Debug; clang-format 19.1.7 dry run clean; `tools/check_ids.py`, `check_md_links.py`, `check_includes.py` and `check_requirements.py` pass.
- **Not verified:** GCC and Apple Clang (CI); real keys in a window (no interactive check was made). `tools/check_boot.py` fails: the DEC-61.1 index row does not fit the 50 KB agent boot budget (DEC-152.1).
- **Repo state:** builds and tests pass; committed only after the member approves (DEC-058).
- **Next:** US-6.1 and US-6.2 read the input actions; the Editor's Play mode and the headless runner open an `InputRecorder` with the run number (srs.fr.7.12); US-5.3 adds focus loss.
- **Traps:** in the Editor, keys typed into panels also reach the game while Play mode runs, until focus handling (US-5.3) exists. `RaylibWindow` sees key state once per poll.
- **Records:** DEC-61.1, HND-61.1.

---

### HND-64.1 — Read gameplay input only through input actions and Player Input (US-6.2)
- **Date:** 2026-11-30
- **Agent:** claude-code/opus-5.5/us-6.2
- **Work:** US-6.2 #64 on `feat/us-6.2-player-input`, stacked on US-6.1 with US-5.1 merged in; pull request not opened yet
- **Goal:** srs.fr.6.5, 6.6: gameplay reads input only as the tick's input action states, and the Engine moves every enabled Player Input entity from the movement vector times its speed.
- **Result:** Done, as designed in `ecs-design.md` §2 and §3 (DEC-042); no new decision. New in `engine/ecs`: `InputStateComponent`, `PlayerInputComponent` and `registerInputComponents()` (`input_components.hpp`), `InputApplicationSystem`, `PlayerMovementSystem` and `addInputSystems()` (`input_systems.hpp`), `SystemContext::tickInput()` for engine systems only. `engine::movementVector()` (srs.fr.5.23) is in `engine/core`.
- **Files changed:** `engine/core/` (`input_actions.*`), `engine/ecs/` (the files above, `system_context.hpp`, `system_scheduler.*`, `CMakeLists.txt`), `tests/unit/ecs/` (`input_systems_test.cpp`, `ecs_test_helpers.hpp`), `tests/CMakeLists.txt`, `docs/design/ecs-design.md`.
- **Verified:** `windows-debug` (MSVC 19.44) and `headless` presets with `-DENGINE_WARNINGS_AS_ERRORS=ON` build clean; CTest 526/526 and 513/513; no leak report in Debug; clang-format 19.1.7 dry run clean; repository checks pass except `tools/check_boot.py` (agent boot budget, DEC-152.1).
- **Not verified:** GCC and Apple Clang (CI); a player moved by real keys in a window.
- **Repo state:** builds and tests pass; committed only after the member approves (DEC-058).
- **Next:** the demo loop (US-12.2) spawns a player with Player Input; hosts call `addInputSystems()`.
- **Traps:** the InputState entity is a runtime entity, so the host destroys runtime entities before the next `World::beginRun()`. PlayerMovement needs InputApplication in the same World.
- **Records:** HND-64.1.
### HND-166.1 — Raise the agent boot budget to 60 KB (#166)
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/166
- **Work:** pull request #166 on `ci/166-raise-agent-boot-budget`, no issue
- **Goal:** let pull requests that record decisions pass `tools/check_boot.py` again.
- **Result:** Done. The budget is 60 KB (DEC-166.1); `docs/agents/README.md` says so.
- **Files changed:** `tools/check_boot.py`, `docs/agents/README.md`, decision log and index, this log.
- **Verified:** `tools/check_boot.py`, `check_ids.py` and `check_md_links.py` pass.
- **Not verified:** CI on GitHub until the pull request runs.
- **Repo state:** committed only after the member approves (DEC-058).
- **Next:** the waiting story pull requests (US-2.8, US-2.12, US-5.1, US-6.1, US-6.2) merge `main` and open.
- **Traps:** the index still grows with every decision; see DEC-166.1 for what to do when the budget fills again.
- **Records:** DEC-166.1, HND-166.1.

---

### HND-173.1 — Compiler cache for the CI build jobs
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/173
- **Work:** PR #173 (no issue)
- **Goal:** stop the CI `build` job from compiling everything from scratch on each run (DEC-173.1).
- **Result:** Done, awaiting review. macOS and Ubuntu (`headless`) build jobs and `bridge-benchmark` use ccache with an Actions cache each; `python` and `bridge-benchmark` cache pip; Windows unchanged.
- **Files changed:** `.github/workflows/ci.yml`, `docs/history/{decision-log,decision-index}.md`, this log.
- **Verified:** the workflow parses as YAML; `check_ids.py`, `check_boot.py`, `check_md_links.py` pass.
- **Not verified:** speed-up until a second run finds a warm cache (the PR's first run fills it; `main` fills its own after merge).
- **Next:** compare `ccache --show-stats` hit rates and job times on the next PRs; if Windows becomes the slowest, try Ninja plus sccache (DEC-173.1 item 2).
- **Traps:** the cache key uses `github.sha`, so a re-run of the same commit cannot save (a warning only). A PR's caches are visible only to that PR; `main`'s are visible to every PR.
- **Records:** DEC-173.1, HND-173.1.

---

### HND-58.1 — US-4.1: sprites drawn from a window-free draw list
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/8c89, working with Elifnur Özçelik on her computer (DEC-061)
- **Work:** #58 (US-4.1), branch `feat/us-4.1-draw-sprites`
- **Goal:** draw every enabled entity with Position and an enabled Sprite, sorted, tinted, flipped, with the Unlockable sprite choice, reading the ECS only (srs.fr.4.1 to 4.5).
- **Result:** Done, awaiting review. `SpriteComponent` and `UnlockableComponent` (`engine/ecs/render_components.hpp`); new window-free target `engine/rendering`: `buildSpriteDrawList`, `spriteToDraw`, `toScreen`, `ISpriteAssets`/`MapSpriteAssets`; `rendering_raylib::SpriteRenderer` draws the list, loads images once and draws a tinted 1 m placeholder for unknown assets (DEC-58.1).
- **Verified (Windows, MSVC, `windows-debug`):** builds with no warnings; `ctest --preset windows-debug` 542/542 (16 new: 2 component, 11 draw list and assets, 3 screen mapping); clang-format 19.1.7; `check_includes.py`, `check_ids.py`, `check_boot.py`, `check_md_links.py`, `check_requirements.py` pass. On screen: a throwaway harness in the git-ignored `build/sprite-check/` (not committed) ran `SpriteRenderer` through `Application` and `RaylibWindow` and saved a screenshot. It showed flips, a 45° turn at 2× scale with tint, a child turned with its 90° parent, order in layer, the locked sprite of an Unlockable, gold placeholders for an unknown asset with one warning, and no disabled sprite.
- **Not verified:** macOS and headless Linux builds (CI). The editor does not host `SpriteRenderer` yet (Game view stories).
- **Repo state:** three commits on `feat/us-4.1-draw-sprites` (components, draw list, raylib renderer), each approved by the member before it was made (DEC-058); `origin/main` merged in afterwards.
- **Next:** the Game view (US-20.1, US-17.2) and the camera (US-4.2) host `SpriteRenderer` and replace the fixed view (world origin at the screen centre); US-15.1 fills `SceneOrder`; US-12.2 adds the Unlock system that writes `isUnlocked`.
- **Traps:** a disabled parent does not hide its children (DEC-48.1). `SpriteRenderer` keeps references to the World, assets and scene order; they must outlive it. Rows of the decision index from DEC-49.1 on sit below the "Still open" paragraph, outside the Active table (as noted in HND-158.1); this entry's row follows them. On Windows the pre-commit hook can fail because `python3` is the Microsoft Store alias (PRB-58.1); never skip it.
- **Records:** DEC-58.1, HND-58.1, PRB-58.1.
### HND-80.1 — Create, open and save scenes in the Editor (US-15.1)
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-15.1
- **Work:** US-15.1 #80 on `feat/us-15.1-create-open-and-save-scenes`; draft pull request; US-16.1 and US-17.2 are stacked on it
- **Goal:** srs.fr.15.1 to 15.10, with the project-opening enabling step first (DEC-80.1).
- **Result:** Done. `editor --project <folder>` opens or creates a project (`ProjectPaths`, `openProjectFolder`). The Editor has an ECS World; `SceneWorkspace` does New Scene, Open Scene, Open Recent, Save and Save As with the unsaved-changes check, minimal toasts and the Unsaved Changes dialog (DEC-80.2). `NativeSceneFileDialogs` opens the OS pickers with nativefiledialog-extended (DEC-80.3).
- **Files changed:** `editor/` (`project_paths.*`, `scene_workspace.*`, `scene_file_dialogs.*`, `main.cpp`, `main_menu.*`, `main_window_view.*`, `CMakeLists.txt`), `cmake/Dependencies.cmake`, `tests/unit/editor/` (`project_paths_test.cpp`, `scene_workspace_test.cpp`, `main_menu_test.cpp`), `tests/CMakeLists.txt`, decision log and index, `current-status.md`.
- **Verified:** `headless` preset (GCC 13): build clean, CTest 542/542. Linux raylib Debug build of `editor` clean; under Xvfb, `--project` created the project, Ctrl+N gave "Untitled*", a second Ctrl+N showed the Unsaved Changes dialog, Ctrl+S opened the GTK picker and wrote `Assets/Level1.scene`, the recent list and the "Saved" toast. clang-format 19.1.7 clean; `check_ids`, `check_boot`, `check_md_links`, `check_includes`, `check_requirements` pass.
- **Not verified:** MSVC and Apple Clang (CI); the Windows and macOS pickers; Open Recent and Save As by hand (unit tests only).
- **Repo state:** builds and tests pass; pushed (cloud copy, DEC-058).
- **Next:** US-4.2 adds the Camera component to New Scene's Camera; US-18.x and US-22.x call `SceneWorkspace::markChanged()`; US-15.3 and US-35.3 replace the minimal dialog and toasts.
- **Traps:** a Linux raylib build needs `libgtk-3-dev`. The file picker blocks the main window, so the Console may say the simulation ran slower than real time.
- **Records:** DEC-80.1, DEC-80.2, DEC-80.3, HND-80.1.

---

### HND-82.1 — Undo and redo every scene change (US-16.1)
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-16.1
- **Work:** US-16.1 #82 on `feat/us-16.1-undo-and-redo`, stacked on US-15.1 (#175)
- **Goal:** srs.fr.16.1 to 16.5.
- **Result:** Done (DEC-82.1). `UndoHistory` in `editor_core`; Edit > Undo and Redo with named labels; cleared by New, Open and Open Recent, remapped by Save As.
- **Files changed:** `editor/` (`undo_history.*`, `command.*`, `main_menu.*`, `main_window_view.*`, `main.cpp`, `CMakeLists.txt`), `tests/unit/editor/` (`undo_history_test.cpp`, `main_menu_test.cpp`), `tests/CMakeLists.txt`, decision log and index.
- **Verified:** `headless` preset: CTest 551/551. Linux raylib build of `editor` clean; under Xvfb the Edit menu shows Undo and Redo disabled with no step.
- **Not verified:** MSVC and Apple Clang (CI). No Increment 1 command makes a step yet, so undo was not tried by hand.
- **Repo state:** builds and tests pass; pushed.
- **Next:** US-18.4, US-22.x: wrap each user action in `UndoHistory::perform()`.
- **Traps:** undo recreates entities, so `engine::Entity` handles to scene entities go stale after it; keep `EntityId`s.
- **Records:** DEC-82.1, HND-82.1.
### HND-85.1 — Play, pause and step the game in the Editor (US-17.2)
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-17.2
- **Work:** US-17.2 #85 on `feat/us-17.2-play-pause-step`, stacked on US-16.1 (#176)
- **Goal:** srs.fr.17.9 to 17.18.
- **Result:** Done (DEC-85.1). `PlayMode` and `scene_state` in `editor_core`; Run menu and toolbar Play, Pause, Step; tick counter; tint and Inspector bar during Play.
- **Files changed:** `editor/` (`play_mode.*`, `scene_state.*`, `undo_history.*`, `main_menu.*`, `main_window_view.*`, `theme.hpp`, `main.cpp`, `CMakeLists.txt`), `tests/unit/editor/` (`play_mode_test.cpp`, `main_menu_test.cpp`), `tests/CMakeLists.txt`, decision log and index.
- **Verified:** `headless` preset: CTest 561/561. Linux raylib build of `editor` clean; under Xvfb Ctrl+P played (blue Play, Game panel, Inspector bar, counter running), Ctrl+Shift+P paused, Ctrl+Alt+P stepped one tick, Ctrl+P stopped back to Edit mode.
- **Not verified:** MSVC and Apple Clang (CI). No Increment 1 scene has gameplay systems yet, so restoring changed entities on Stop was only tested in unit tests.
- **Repo state:** builds and tests pass; pushed.
- **Next:** demo gameplay systems and physics join the Editor's World; US-22.x shows live values in the Inspector.
- **Traps:** Stop recreates the scene's entities, so `engine::Entity` handles go stale; keep `EntityId`s.
- **Records:** DEC-85.1, HND-85.1.

---

### HND-59.1 — US-4.2: camera view, clear colour, frame rate and texture filter
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-4.2
- **Work:** #59 (US-4.2) on `feat/us-4.2-camera-view`, stacked on US-4.1 (#180)
- **Goal:** srs.fr.4.6 to 4.11.
- **Result:** Done, awaiting review (DEC-59.1). `CameraComponent`; `findActiveCamera`, `cameraView`, `activeView`, `clampToBounds`, `worldToScreen`/`screenToWorld`; `forEachInHierarchyOrder` shared with the draw list; `RenderingSettings`, `applyFrameRate`, `filterFor`; `WindowConfig::vsync`; `SpriteRenderer` clears, uses the view and the filter; `aegis.project` keeps `rendering`; New Scene's Camera has a Camera component; `sandbox/camera_demo`.
- **Files changed:** `engine/ecs` (render components), `engine/rendering` (`camera_view.*`, `rendering_settings.*`, `scene_order.*`, `sprite_assets.*`, `sprite_draw_list.*`, `sprite_view.*`), `engine/rendering-raylib` (`raylib_window.cpp`, `sprite_renderer.*`), `engine/core/window.hpp`, `editor` (`editor_types.*`, `project_paths.*`, `scene_workspace.cpp`, `main.cpp`), `sandbox/` (`camera_demo.cpp`), tests, docs above.
- **Verified:** Linux GCC 13 Debug with raylib: build clean, `engine_tests` all pass. Under Xvfb, `camera_demo --clear 203040 --fps 30` showed the clear colour and the view held inside the bounds; `--zoom 2 --no-bounds` showed the view following the player at twice the size.
- **Not verified:** MSVC, Apple Clang (CI); VSync on a real monitor (Xvfb has none); the texture filter by eye (no image in the repo).
- **Repo state:** builds and tests pass; pushed.
- **Next:** US-20.1 hosts `SpriteRenderer` in the Game view (follow off in Edit mode); US-4.3/4.6/4.7 extend `cameraView`; EP-27 edits `RenderingSettings`.
- **Traps:** `SpriteRenderer` clears the whole target with the clear colour, so a Game view must draw it into its own render texture. The "No active camera" warning is once per `SpriteRenderer`, so make a new one per run.
- **Records:** DEC-59.1, HND-59.1.

---

### HND-87.1 — US-18.1: Hierarchy tree and search
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-18.1
- **Work:** #87 (US-18.1) on `feat/us-18.1-hierarchy-tree`, stacked on US-4.2 (#181)
- **Goal:** srs.fr.18.1 to 18.7.
- **Result:** Done, awaiting review (DEC-87.1). `HierarchyPanelModel` (tree, text/`t:`/`id:` search, highlights, fold and Alt+fold, `reveal`); the Hierarchy panel draws it with a search box and ✕; `SceneWorkspace::world()`.
- **Files changed:** `editor/` (`hierarchy_panel.*`, `scene_workspace.hpp`, `main_window_view.*`, `theme.hpp`, `CMakeLists.txt`), `tests/unit/editor/hierarchy_panel_test.cpp`, `tests/CMakeLists.txt`, decision log and index.
- **Verified:** Linux GCC 13 Debug with raylib: build clean, `engine_tests` pass (10 new). Under Xvfb, with a project whose `Level1.scene` has a nested tree: Open Recent showed the tree under "Level1" with the disabled Door muted; typing "ge" kept Player > Shield > Gem with "Ge" highlighted; ✕ cleared it; the fold arrow collapsed Player.
- **Not verified:** MSVC, Apple Clang (CI); Alt+click by hand (unit test only).
- **Repo state:** builds and tests pass; pushed.
- **Next:** US-18.2 makes the rows selectable; US-18.3 adds the eye, lock and badges.
- **Traps:** the icon font is merged into the regular font only, so an icon drawn with `themeFonts().semiBold` shows "?".
- **Records:** DEC-87.1, HND-87.1.

---

### HND-88.1 — US-18.2: select one or several entities in the Hierarchy
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-18.2
- **Work:** #88 (US-18.2) on `feat/us-18.2-hierarchy-selection`, stacked on US-18.1 (#182)
- **Goal:** srs.fr.18.8 to 18.11.
- **Result:** Done, awaiting review (DEC-88.1). `EntityNavigation` holds several entities; `HierarchyPanelModel::click` (plain, Ctrl, Shift); `SceneViewCamera::centreOn`; Hierarchy rows are selectable; the Inspector lists the selection and the Scene view names its camera centre until their stories.
- **Files changed:** `editor/` (`entity_navigation.*`, `hierarchy_panel.*`, `scene_view_camera.*`, `main_window_view.*`, `main.cpp`, `CMakeLists.txt`), `tests/unit/editor/hierarchy_panel_test.cpp`, decision log and index.
- **Verified:** Linux GCC 13 Debug with raylib: build clean, `engine_tests` pass (5 new). Under Xvfb: click Sword then Ctrl+click Gem listed both in the Inspector with Gem as primary; click Camera then Shift+click Shield selected Camera, Player, Sword, Shield; a double-click on Gem selected it alone.
- **Not verified:** MSVC, Apple Clang (CI); the double-click centre by hand with a positioned entity (unit test only).
- **Repo state:** builds and tests pass; pushed.
- **Next:** US-22.1 replaces `drawSelectionSummary`; US-19.1 replaces `drawSceneViewSummary` and draws through `SceneViewCamera`.
- **Traps:** a selected entity destroyed by undo stays in the selection list; skip IDs the World cannot find.
- **Records:** DEC-88.1, HND-88.1.

---

### HND-96.1 — US-21.1: create empty, shaped and demo entities from the Entity menu
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-21.1
- **Work:** #96 (US-21.1) on `feat/us-21.1-entity-menu-create`, stacked on US-18.2 (#183)
- **Goal:** srs.fr.21.1 to 21.7 with the srs.fr.21.13 placement.
- **Result:** Done, awaiting review (DEC-96.1). Entity ▸ Create Empty (Ctrl+Shift+N), 2D Object and Demo create entities as one undo step each, select them and reveal their row; Create Empty opens its name for editing in the row. `CollectibleComponent` and `ObjectiveComponent` added.
- **Files changed:** `engine/ecs` (`gameplay_components.*`, CMake), `editor/` (`entity_creation.*`, `editor_types.cpp`, `scene_workspace.*`, `main_menu.*`, `hierarchy_panel.*`, `main_window_view.*`, CMake), tests (`entity_creation_test.cpp`, main menu, scene workspace, hierarchy), `design/ecs-design.md`, decision log and index.
- **Verified:** Linux GCC 13 Debug: build clean with and without raylib, all tests pass (10 new). Under Xvfb: Ctrl+Shift+N made "Entity" with its name selected, typing "Spawn" + Enter renamed it; 2D Object ▸ Box with Spawn selected became Spawn's child; Demo ▸ Player with Box selected became Box's child; Edit showed "Undo Create Player".
- **Not verified:** MSVC, Apple Clang (CI); the entities drawn (no Scene view yet, US-19.1).
- **Repo state:** builds and tests pass; pushed.
- **Next:** US-18.4 puts `buildCreateEntityEntries` behind the Hierarchy's + button; US-12.2 adds Inventory to the demo Player.
- **Traps:** xdotool `key ctrl+shift+n` is too fast for ImGui under Xvfb; press and release each key with short sleeps.
- **Records:** DEC-96.1, HND-96.1.
