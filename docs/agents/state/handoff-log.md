# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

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
- **Effort:** agent 0.2 h; total 0.5 h; human 0.3 h (total − agent); tokens 22.33M (input 1711, output 0.05M, cache write 0.20M, cache read 22.07M); backfilled (split by SP from the stack total, thread usage)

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
- **Effort:** agent 0.1 h; total 0.3 h; human 0.2 h (total − agent); tokens 14.89M (input 1140, output 0.04M, cache write 0.13M, cache read 14.71M); backfilled (split by SP from the stack total, thread usage)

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
- **Effort:** agent 0.2 h; total 0.5 h; human 0.3 h (total − agent); tokens 22.33M (input 1711, output 0.05M, cache write 0.20M, cache read 22.07M); backfilled (split by SP from the stack total, thread usage)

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
- **Effort:** agent 0.2 h; total 0.5 h; human 0.3 h (total − agent); tokens 22.33M (input 1711, output 0.05M, cache write 0.20M, cache read 22.07M); backfilled (split by SP from the stack total, thread usage)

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
- **Effort:** agent 0.2 h; total 0.8 h; human 0.6 h (total − agent); tokens 25.40M (input 211, output 0.06M, cache write 0.53M, cache read 24.80M); backfilled (thread usage)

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
- **Effort:** agent 0.3 h; total 1.0 h; human 0.7 h (total − agent); tokens 37.04M (input 2322, output 0.09M, cache write 0.35M, cache read 36.60M); backfilled (split by SP from the stack total, thread usage)

---

### HND-195.1 — User story changes and the story sync with GitHub
- **Date:** 2026-12-02
- **Agent:** claude-code/opus-5.5/osc3de
- **Work:** PR #195 (no issue), branch `ci/194-story-sync` (opened as #195: #194 was taken)
- **Goal:** a workflow for adding, rewording, removing and splitting stories, and keeping the GitHub issues in step with `docs/requirements/` (DEC-195.1 to DEC-195.4).
- **Result:** Done, awaiting review. `requirements/stories.md` (story index, seeded from the issues), story operations in change files, continuous story ids in `renumber_requirements.py` with a branch guard, `tools/sync_stories.py` and the `Story sync` workflow, 10 tests in `tools/tests/`.
- **Files changed:** `tools/{apply_requirement_changes,renumber_requirements,check_requirements,sync_stories}.py`, `tools/tests/test_story_tools.py`, `.github/workflows/{ci,story-sync}.yml`, `docs/requirements/{README,stories}.md`, `docs/requirements/changes/README.md`, `docs/agents/playbooks/change-requirements.md`, decision log and index, this log.
- **Verified:** `python3 -m unittest discover -s tools/tests` 11/11 (on an example epic, not the real ids); `check_requirements.py`, `renumber_requirements.py --check`, `apply_requirement_changes.py --check`, `check_md_links.py` pass. `sync_stories.py --check` against the real issues lists 93 differences: 49 story titles, 8 story bodies and 36 epic bodies; labels, milestones and parents already match.
- **Not verified:** `--apply` (it runs after the merge); creating an issue for a `new` row and closing a removed story's issue against GitHub.
- **Repo state:** pushed; draft PR.
- **Next:** the user applies the docs-repository patch for DEC-195.4. After the first sync, check a renamed issue and an epic's "Later stories".
- **Traps:** the sync puts back issue text edited on GitHub. A removed story's id is reused by the next story, so never cite a story id in history without its date.
- **Records:** DEC-195.1 to DEC-195.4, HND-195.1.
- **Effort:** agent 0.3 h; total 1.3 h; human 1.0 h (total − agent); tokens 22.20M (input 210, output 0.10M, cache write 0.31M, cache read 21.80M); backfilled (thread usage)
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
- **Effort:** agent 0.1 h; total 0.4 h; human 0.3 h (total − agent); tokens 14.82M (input 929, output 0.03M, cache write 0.14M, cache read 14.64M); backfilled (split by SP from the stack total, thread usage)
### HND-197.1 — Scope changes: Editor fullscreen and US-2.7 in Increment 1
- **Date:** 2026-12-02
- **Agent:** claude-code/opus-5.5/scope
- **Work:** PR #197 (no issue), branch `ci/196-editor-fullscreen-scope` (opened as #197: #196 was taken), stacked on #195
- **Goal:** record the user's scope changes with the story workflow of #195: Editor fullscreen (DEC-197.1) and US-2.7 in Increment 1 (DEC-197.2).
- **Result:** Done, awaiting review. `requirements/changes/197.md` adds the story "Fullscreen main window" at the end of EP-14 (2 points, Increment 1); `requirements/stories.md` plans US-2.7 for Increment 1 (Issue `new`).
- **Files changed:** `docs/requirements/changes/197.md`, `docs/requirements/stories.md`, decision log and index, this log.
- **Verified:** see the PR.
- **Not verified:** the story sync creating its issue (runs after the change is applied on main).
- **Repo state:** pushed; draft PR.
- **Next:** the human edits SRS-A/SRS-B. No new button: the title bar's Maximize button works once the window is resizable. US-2.7 is built with a demo script that moves an entity between the screen edges.
- **Traps:** merge #195 first (merge commit, DEC-158.1).
- **Records:** DEC-197.1, DEC-197.2, HND-197.1.
- **Effort:** agent 0.1 h; total 1.3 h; human 1.2 h (total − agent); tokens 15.73M (input 172, output 0.04M, cache write 0.42M, cache read 15.27M); backfilled (thread usage, whole scope-changes thread)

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
- **Effort:** agent 0.2 h; total 0.6 h; human 0.4 h (total − agent); tokens 22.22M (input 1393, output 0.05M, cache write 0.21M, cache read 21.96M); backfilled (split by SP from the stack total, thread usage)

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
- **Effort:** agent 0.05 h; total 0.2 h; human 0.2 h (total − agent); tokens 7.41M (input 464, output 0.02M, cache write 0.07M, cache read 7.32M); backfilled (split by SP from the stack total, thread usage)

### HND-112.1 — US-28.4: put the previous build back when the copy fails
- **Date:** 2026-12-01
- **Agent:** claude-code/opus-5.5/us-28.4
- **Work:** #112 (US-28.4) on `feat/us-28.4-publish-rollback`, stacked on US-28.3 (#111)
- **Goal:** srs.fr.28.18.
- **Result:** Done, awaiting review (DEC-112.1). `publishBuild(PublishFolders, files, onFile, IOutputFiles&)` backs up, records each change and puts it back on failure; `buildBackupFolder()` = `Temp/Build/Backup`.
- **Files changed:** `editor/` (`build_output.*`, `game_build.*`), tests (`build_output_test.cpp`), `design/game-build.md`, decision log and index.
- **Verified:** Linux GCC 13 Debug with raylib: build clean, all 726 `engine_tests` pass (5 new `PublishRollbackTest`: failure part way, first copy fails, backup fails, put-back fails, locked executable).
- **Not verified:** a real locked executable on Windows (the PR's hand test covers it); MSVC, Apple Clang (CI).
- **Repo state:** builds and tests pass; pushed.
- **Next:** the US-28.x / US-15.2 stack is complete; review and merge bottom up.
- **Traps:** `FailingFiles` in the test counts copies per file name, and the backup copy of a file is its first copy.
- **Records:** DEC-112.1, HND-112.1.
- **Effort:** agent 0.05 h; total 0.2 h; human 0.2 h (total − agent); tokens 7.41M (input 464, output 0.02M, cache write 0.07M, cache read 7.32M); backfilled (split by SP from the stack total, thread usage)

---

### HND-196.1 — Faster CI builds for stacked PRs
- **Date:** 2026-12-02
- **Agent:** claude-code/opus-5.5/196
- **Work:** PR #196 (no issue)
- **Goal:** cut the time the human waits for checks while merging a stack one PR at a time (DEC-196.1).
- **Result:** Done, awaiting review. The `build` and `bridge-benchmark` jobs compile one file per core; Windows builds through ccache (DEC-196.3). A PR stacked on another PR builds only `headless`, and `check_blockers.py` only warns for it, until it targets `main` (DEC-196.2, the human's choice).
- **Files changed:** `.github/workflows/ci.yml`, `tools/check_blockers.py`, `docs/guidelines/git-workflow.md`, `docs/history/{decision-log,decision-index}.md`, this log.
- **Verified:** the workflow parses as YAML; the matrix step gives 3 platforms for base `main` and 1 for another base; `check_ids.py`, `check_boot.py`, `check_md_links.py` pass. Diagnosis from the logs of runs 46957179058, 46957843929 and 46518025593 (a 15 to 35 minute gap after dozens of compiles started at once).
- **Not verified:** the new job times until this PR's own CI runs (it changes `ci.yml`, so every build job runs).
- **Next:** watch the first stack after merge: an upper PR's Windows/macOS result appears only after GitHub retargets it to `main`.
- **Traps:** a bare `--parallel` means "unlimited" for make; always pass a number. Git Bash rewrites `/X` switches into paths unless `MSYS_NO_PATHCONV=1`.
- **Records:** DEC-196.1, DEC-196.2, DEC-196.3, HND-196.1.
- **Effort:** agent 0.2 h; total 0.6 h; human 0.4 h (total − agent); tokens 25.06M (input 1745, output 0.07M, cache write 0.22M, cache read 24.78M); backfilled (thread usage)

---

### HND-204.1 — Hours and tokens per story in every handoff entry
- **Date:** 2026-12-03
- **Agent:** claude-code/opus-5.5/effort-thread
- **Work:** PR #204 (no issue)
- **Goal:** record real effort per story for the SRS A Section 10 rework (DEC-204.1).
- **Result:** Done, awaiting review. Handoff template, protocol step 26, review rule, the `record-effort` playbook with the one-time backfill, `tools/session_effort.py` (+ 6 tests) and the `check_ids.py` Effort check.
- **Files changed:** `tools/session_effort.py`, `tools/tests/test_session_effort.py`, `tools/check_ids.py`, `docs/agents/{AGENT-PROTOCOL.md,README.md,templates/handoff.md,playbooks/record-effort.md,state/handoff-log.md}`, `docs/process/code-review.md`, `docs/guidelines/git-workflow.md`, decision log and index.
- **Verified:** `python3 -m unittest discover -s tools/tests` pass; `check_ids.py`, `check_boot.py` (54.9 of 60 KB), `check_md_links.py` pass; `session_effort.py` on this cloud session's own transcript printed its time and tokens.
- **Not verified:** a transcript from Windows Claude Code (folder naming under `~/.claude/projects/` assumed the same rule); Codex transcripts are not read.
- **Repo state:** no build change; pushed.
- **Next:** before merge, each member's agent runs the backfill in `playbooks/record-effort.md` and pushes one commit `<github-login>: Handoff log backfill` to this branch; after merge, the SRS Section 10 rework reads the Effort lines and the `Review:` lines of approving reviews.
- **Traps:** a session started outside the repository folder records branch `HEAD`; use `--window`. Streamed replies repeat a message id with the same usage; count each id once.
- **Records:** DEC-204.1, DEC-204.2, DEC-204.3, HND-204.1.
- **Effort:** agent 0.3 h; total 0.3 h; human 0.0 h (total − agent); tokens 20.84M (input 168, output 0.04M, cache write 0.13M, cache read 20.67M); measured (session_effort.py --since 13:58 --until 14:20 UTC; the cloud session ran outside the repo folder, so no branch split)

---

### HND-205.1 — SonarQube Cloud quality reports and the engine layer include rule
- **Date:** 2026-12-03
- **Agent:** claude-code/opus-5.5/205
- **Work:** PR #205 (no issue) on `ci/205-sonarcloud`
- **Goal:** a non-blocking code quality report (DEC-205.1) and a blocking engine → editor/assistant include rule (DEC-205.2).
- **Result:** Done, awaiting review. `.sonarcloud.properties`; `check_includes.py` layer rules with tests; `testing/code-quality.md`; README badge.
- **Files changed:** `.sonarcloud.properties`, `tools/check_includes.py`, `tools/tests/test_check_includes.py`, `.github/workflows/ci.yml` (filters, step names), `README.md`, `docs/README.md`, `docs/testing/code-quality.md`, `docs/guidelines/repository-structure.md`, decision log and index.
- **Verified:** `check_includes.py` reports 0 on the repository and 1 when `#include "editor/selection.hpp"` is added to `engine/core/.../application.hpp`; `python3 -m unittest discover -s tools/tests` passes (7 new tests).
- **Not verified:** the Sonar analysis itself, which starts only after a human imports the repository on sonarcloud.io; until then the README badge shows "project not found".
- **Next:** the human imports the organization and repository on sonarcloud.io (`testing/code-quality.md` §1).
- **Traps:** a CI-based Sonar scan and automatic analysis cannot both be on; turn automatic analysis off first if a CI scan is ever added.
- **Records:** DEC-205.1, DEC-205.2, HND-205.1.
- **Effort:** agent 0.6 h; total 1.3 h; human 0.7 h (total − agent); tokens 10.10M (input 139, output 0.03M, cache write 0.25M, cache read 9.82M); measured (session_effort.py from PR #204 with --window 15:09/16:30 UTC; the cloud session ran outside the repo folder, so no branch split; includes reading the first Sonar report)
