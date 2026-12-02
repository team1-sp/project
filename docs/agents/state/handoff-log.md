# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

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

---

### HND-89.1 — US-18.4: create entities and drag them into place in the Hierarchy
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-18.4
- **Work:** #89 (US-18.4) on `feat/us-18.4-hierarchy-create-drag`, stacked on US-21.1 (#184)
- **Goal:** srs.fr.18.17 to 18.23, with a saved top-level order (the human's choice).
- **Result:** Done except 18.21/18.22 (need the Project panel, EP-23), awaiting review (DEC-89.1). `World` root order + `setParent(child, parent, before)`; Hierarchy + button, drag above/onto/below with blue line and highlight, refusal, empty-area drop to root; E-01/E-02 menus; root order used by Hierarchy, renderer, scene save, snapshots, Save As.
- **Files changed:** `engine/ecs` (`world.*`), `engine/rendering` (`scene_order.*`, `sprite_draw_list.hpp`), `engine/scene/src/scene_file.cpp`, `editor/` (`hierarchy_panel.*`, `scene_state.cpp`, `scene_workspace.cpp`, `main_window_view.*`), tests (world hierarchy, scene file, hierarchy panel, undo, sprite draw list), `design/scene-file-format.md`, `design/ecs-api-design.md`, `requirements/changes/89.md`, decision log and index, handoff rotation.
- **Verified:** Linux GCC 13 Debug: build clean with and without raylib, all tests pass. Under Xvfb: P dragged above Camera (blue line) moved to the top; Circle dropped onto Camera (highlight) became its child; P dropped onto its child Sprite was refused; E-01 and E-02 menus open with the built items enabled.
- **Not verified:** MSVC, Apple Clang (CI); the not-allowed cursor (Xvfb screenshots do not show the cursor).
- **Repo state:** builds and tests pass; pushed.
- **Next:** apply `requirements/changes/89.md` with the next batch; US-18.5/18.6 enable the rest of E-01/E-02; EP-23 brings 18.21/18.22.
- **Traps:** do not list roots by filtering the EntityInfo pool (that is ID order); use `World::roots()`.
- **Records:** DEC-89.1, HND-89.1.

### HND-94.1 — US-20.1: Game view size, sound and stats controls
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-20.1
- **Work:** #94 (US-20.1) on `feat/us-20.1-game-view-size-sound-and-stats-controls`
- **Goal:** srs.fr.20.1 to 20.8.
- **Result:** Done, awaiting review (DEC-94.1). The Game view draws the World offscreen (`GameViewRenderer`) at Free Aspect, 1280×720, 1920×1080 or a Custom size, letterboxed and scaled 1× to 4×; Maximize on Play, Mute (volume factor only, no audio yet), Stats overlay; a click in Play mode captures the keyboard for the game until Esc (`ApplicationConfig::acceptKey`).
- **Files changed:** `engine/core` (`application.*`), `engine/rendering-raylib` (`game_view_renderer.*`, `sprite_renderer.*`, CMake), `editor/` (`game_view.*`, `play_mode.*`, `main_window_view.*`, `main.cpp`, CMake), tests (`game_view_test.cpp`, `play_mode_test.cpp`, `application_test.cpp`), `requirements/changes/94.md`, decision log and index, current-status.
- **Verified:** Linux GCC 13 Debug with raylib and warnings as errors: build clean, `ctest` 655/655; headless preset builds. Under Xvfb with a new scene and a Demo Player: the Game view showed the placeholder square; Custom… with width 100 showed "Enter a whole number from 320 to 7 680" and disabled Apply; 1640×640 letterboxed; Stats showed FPS, frame, physics, entities, draw calls; Ctrl+P, a click on the image showed the capture hint, Esc removed it; Maximize on Play covered the panels in Play mode and the layout came back on Stop.
- **Not verified:** MSVC, Apple Clang (CI); the red FPS on a real monitor (Xvfb reports no refresh rate); high-DPI Free Aspect sizes.
- **Repo state:** builds and tests pass; pushed.
- **Next:** the audio stories read `GameViewModel::gameVolume()`; EP-23 fills the sprite assets; EP-27 changes the Rendering settings live.
- **Traps:** `SpriteRenderer::renderFrame` uses the window size; inside `BeginTextureMode` call `drawWorld` with the texture's size instead. The game sees no key presses until the Game view is clicked in Play mode.
- **Records:** DEC-94.1, HND-94.1.

---

---

### HND-109.1 — US-28.1: build settings and a basic build with the Aegis player
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-28.1
- **Work:** #109 (US-28.1) on `feat/us-28.1-build-settings`, bottom of the US-28.x / US-15.2 stack
- **Goal:** srs.fr.28.1 to 28.9.
- **Result:** Done, awaiting review (DEC-109.1). `player/` (the Aegis player), `engine/game` (standard types, Rendering JSON, `game.json`), `BuildSettings` + storage, `planGameBuild`/`buildGame`, `BuildController`, the Build Settings window and the unsaved-changes question in `MainWindowView`, the folder picker, `SystemProcessLauncher`.
- **Files changed:** `CMakeLists.txt`, `player/`, `engine/game/`, `engine/core` (`executable_path.*`), `engine/rendering-raylib` (`text_overlay_renderer.*`), `editor/` (`build_settings.*`, `game_build.*`, `build_controller.*`, `process_launcher.*`, `project_paths.*`, `editor_types.cpp`, `scene_file_dialogs.*`, `main_window_view.*`, `main.cpp`, CMake), tests (`build_*`, `game_build_test.cpp`, `game/game_manifest_test.cpp`), `design/game-build.md`, repository structure, current status, decision log and index.
- **Verified:** Linux GCC 13 Debug with raylib and warnings as errors: build clean, all `engine_tests` pass (46 new). `tools/check_includes.py`: 0 violations.
- **Not verified:** MSVC, Apple Clang (CI); the dialog by hand (it is opened from the File menu in US-15.2, which is stacked on this PR; the hand test is there).
- **Repo state:** builds and tests pass; pushed.
- **Next:** US-15.2 adds File ▸ Build Settings… / Build and Run; US-28.2 replaces the result toasts with the F-12 progress dialog.
- **Traps:** `aegis_player` must sit next to the editor executable; a custom output folder for the editor breaks Build unless the player follows it.
- **Records:** DEC-109.1, HND-109.1.

---

### HND-125.1 — US-15.2: File ▸ Build Settings… and Build and Run
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-15.2
- **Work:** #125 (US-15.2, in part) on `feat/us-15.2-build-from-file-menu`, stacked on US-28.1 (#109)
- **Goal:** srs.fr.15.13, 15.14.
- **Result:** Done, awaiting review (DEC-125.1). File ▸ Build Settings... (Ctrl+Shift+B) and Build and Run (Ctrl+B) through `IEditorActions`; `BuildController::hasSceneInBuild`/`buildAndRunFromMenu`; no build during Play mode.
- **Files changed:** `editor/` (`main_menu.*`, `build_controller.*`, `main_window_view.*`), tests (`main_menu_test.cpp`, `build_controller_test.cpp`), `design/game-build.md`, decision log and index.
- **Verified:** Linux GCC 13 Debug with raylib: build clean, all `engine_tests` pass (4 new). Under Xvfb with a project holding `Assets/Level1.scene` (Camera + Box): File showed Build Settings... enabled and Build and Run disabled; Ctrl+Shift+B opened the dialog; Add Open Scene listed `Assets/Level1.scene` as 0; Development build ticked; Browse... (GTK folder picker, Ctrl+L + path) set the folder; Build and Run wrote `My Game`, `Data/game.json`, `Data/Assets/Level1.scene` and started the game, which drew the Box placeholder with the stats overlay.
- **Not verified:** MSVC, Apple Clang (CI); the Windows console and message box of the player.
- **Repo state:** builds and tests pass; pushed.
- **Next:** US-28.2 (progress dialog) is stacked on this branch.
- **Traps:** under Xvfb (no window manager) the first click after a GTK dialog closes is lost; click once elsewhere first.
- **Records:** DEC-125.1, HND-125.1.

### HND-110.1 — US-28.2: build progress, log, cancel and result buttons
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-28.2
- **Work:** #110 (US-28.2) on `feat/us-28.2-build-progress`, stacked on US-15.2 (#125)
- **Goal:** srs.fr.28.10 to 28.16.
- **Result:** Done, awaiting review (DEC-110.1). `BuildJob` (background thread), `IBuildProgress` + `runGameBuild` (staging folder in `Temp/Build/Staging`, cancel before publish), the modal Build dialog, Open Folder / Run through `IProcessLauncher::openFolder/start`, Show Errors to the Console.
- **Files changed:** `editor/` (`build_job.*` new, `game_build.*`, `build_controller.*`, `process_launcher.*`, `main_window_view.*`), tests (`build_job_test.cpp` new, `build_controller_test.cpp`, `build_test_support.hpp`), `design/game-build.md`, decision log and index.
- **Verified:** Linux GCC 13 Debug with raylib: build clean, all `engine_tests` pass. Under Xvfb: a build showed its log lines, 100% and Open Folder / Run / Close; with the scene file moved away the dialog showed "Build failed · 1 error", the red error line, Show Errors / Close.
- **Not verified:** clicking Show Errors and Cancel by hand (Show Errors clicks did not reach the modal under Xvfb; a build of one scene is too quick to cancel). Both are covered by unit tests (`BuildProgressTest`, `BuildCancelTest`). MSVC, Apple Clang (CI); Windows Explorer for Open Folder.
- **Repo state:** builds and tests pass; pushed.
- **Next:** US-28.3 (manifest rules on publish) is stacked on this branch.
- **Traps:** `BuildController::waitForBuild()` + `poll()` finish a build in tests; never read `buildStatus()` from the worker.
- **Records:** DEC-110.1, HND-110.1.

---

### HND-196.1 — Faster CI builds for stacked PRs
- **Date:** 2026-12-02
- **Agent:** claude-code/opus-5.5/196
- **Work:** PR #196 (no issue)
- **Goal:** cut the time the human waits for checks while merging a stack one PR at a time (DEC-196.1).
- **Result:** Done, awaiting review. The `build` and `bridge-benchmark` jobs compile one file per core; the Windows build sets `CL=/MP` (DEC-196.1). A PR stacked on another PR builds only `headless`, and `check_blockers.py` only warns for it, until it targets `main` (DEC-196.2, the human's choice).
- **Files changed:** `.github/workflows/ci.yml`, `tools/check_blockers.py`, `docs/guidelines/git-workflow.md`, `docs/history/{decision-log,decision-index}.md`, this log.
- **Verified:** the workflow parses as YAML; the matrix step gives 3 platforms for base `main` and 1 for another base; `check_ids.py`, `check_boot.py`, `check_md_links.py` pass. Diagnosis from the logs of runs 46957179058, 46957843929 and 46518025593 (a 15 to 35 minute gap after dozens of compiles started at once).
- **Not verified:** the new job times until this PR's own CI runs (it changes `ci.yml`, so every build job runs).
- **Next:** watch the first stack after merge: an upper PR's Windows/macOS result appears only after GitHub retargets it to `main`.
- **Traps:** a bare `--parallel` means "unlimited" for make; always pass a number.
- **Records:** DEC-196.1, DEC-196.2, HND-196.1.
### HND-111.1 — US-28.3: build manifest and safe copy into the output folder
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-28.3
- **Work:** #111 (US-28.3) on `feat/us-28.3-build-staging`, stacked on US-28.2 (#110)
- **Goal:** srs.fr.28.17.
- **Result:** Done, awaiting review (DEC-111.1). `editor/build_output.*` (new): `BuildManifest`, `readBuildManifest`, `outputConflicts`, `publishBuild`; `runGameBuild` copies through `publishBuild`.
- **Files changed:** `editor/` (`build_output.*` new, `game_build.*`, CMake), tests (`build_output_test.cpp` new), `design/game-build.md`, decision log and index.
- **Verified:** Linux GCC 13 Debug with raylib: build clean, all 721 `engine_tests` pass (11 new).
- **Not verified:** by hand in the Editor (the Build dialog shows these errors like any other, DEC-110.1); MSVC, Apple Clang (CI).
- **Repo state:** builds and tests pass; pushed.
- **Next:** US-28.4 (put back on a failed copy) is stacked on this branch.
- **Traps:** an output folder written by a US-28.1/28.2 build has no manifest, so the next build fails on its files until they are deleted (intended, DEC-111.1 point 2).
- **Records:** DEC-111.1, HND-111.1.
