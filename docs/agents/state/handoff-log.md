# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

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

---

### HND-91.1 — US-19.1: Scene view pan, zoom and helpers
- **Date:** 2026-12-09
- **Agent:** claude-code/opus-5.5/us-19.1
- **Work:** #91 (US-19.1) on `feat/us-19.1-scene-view-navigation`, on Elifnur Özçelik's computer
- **Goal:** srs.fr.19.1 to 19.6.
- **Result:** Done, awaiting review. `SceneViewModel` (pan, zoom about the cursor, reset, cursor coordinates), `gridLines`, `colliderOutlines`, `cameraBoundsOutlines`; `SceneViewRenderer` and `SpriteRenderer::drawSprites`; the Scene panel draws them with the zoom button and the coordinates (DEC-91.1, DEC-91.2).
- **Files changed:** `editor/` (`scene_view.*` new, `scene_view_camera.hpp`, `main_window_view.*`, `main.cpp`, CMake), `engine/rendering/world_line.hpp` (new), `engine/rendering-raylib/` (`scene_view_renderer.*` new, `sprite_renderer.*`, CMake), `tests/unit/editor/scene_view_test.cpp` (new), decision log and index, `current-status.md`.
- **Verified:** Windows, Visual Studio 2022 Debug (`cmake --build --preset windows-debug`): clean build; `ctest --preset windows-debug` 746/746 pass (14 new `SceneView*` tests); clang-format 19.1.7; `check_includes.py`, `check_ids.py`, `check_boot.py`, `check_md_links.py` pass.
- **Not verified:** the Scene view by hand in the Editor (pan, wheel zoom, reset button, coordinates, high-DPI scaling); GCC and Apple Clang (CI).
- **Repo state:** builds and tests pass; not yet committed (the member approves each commit and push, DEC-058).
- **Next:** 1. Hand test in the Editor with a scene that has sprites, colliders and a bounded camera. 2. US-17.1 passes the active tool as `SceneViewInput::handTool` (DEC-91.1). 3. US-19.3 makes the grid step and the helpers configurable.
- **Traps:** the `cmake` and `ctest` on this computer are Visual Studio 2022's, not on the Git Bash PATH. `session_effort.py` needs `PYTHONIOENCODING=utf-8` in a Turkish-locale Windows console. Işık's draft PR #207 also changes `main_window_view.*`.
- **Records:** DEC-91.1, DEC-91.2, HND-91.1.
- **Effort:** agent 0.3 h; total 0.4 h; human 0.1 h (total − agent); tokens 9.32M (input 90, output 0.05M, cache write 0.08M, cache read 9.19M); measured (session_effort.py --story US-19.1; the planning before the branch was created, on `main`, is not counted)
### HND-201.1 — US-14.7 Fullscreen main window: resizable window and F11 borderless fullscreen
- **Date:** 2026-12-08
- **Agent:** claude-code/opus-5.5/us-14.7
- **Work:** #201 (US-14.7), draft PR on `feat/us-14.7-fullscreen-main-window`
- **Goal:** srs.fr.14.42 to 14.45: Maximize, title-bar double-click and edge resizing work and the layout fills the size; F11 switches borderless fullscreen and back; F11 never reaches the game; the Editor always opens windowed.
- **Result:** Done, awaiting review and a hand test on Windows 11.
- **Files changed:** `engine/core` (`window.hpp`, `application.{hpp,cpp}`, new `fullscreen_switch.{hpp,cpp}`), `engine/rendering-raylib/.../raylib_window.{hpp,cpp}`, `editor/src/{main.cpp,main_window_view.{hpp,cpp}}`, `tests/unit/core/{fullscreen_switch_test.cpp,application_test.cpp}`, `tests/CMakeLists.txt`, `docs/architecture/engine-layer.md`, decision log and index.
- **Verified:** Linux (GCC 13, raylib on, warnings as errors): `engine_tests` 733 pass (7 new); `headless` preset build and `ctest`. Under Xvfb with xdotool: the editor opened at 1280 × 720, F11 made it 1920 × 1080 at 0,0, F11 again returned it to 1280 × 720 at 320,180; after resizing to 1400 × 900 a screenshot showed the menu bar, toolbar, dock space and status bar filling the new size. clang-format 19, `check_includes.py`, `check_ids.py`, `check_boot.py`, `check_md_links.py` pass.
- **Not verified:** anything on Windows 11 (Maximize button, title-bar double-click, edge drag, the 960 × 540 minimum, maximized → F11 → maximized, multiple monitors). Xvfb has no window manager, so the minimum size was not enforced there.
- **Repo state:** builds and tests pass; pushed.
- **Next:** a member runs the hand test in the PR on Windows 11.
- **Traps:** while an edge is dragged on Windows no frame is drawn (the system's resize loop), so the last frame stretches until release. raylib's `MaximizeWindow`/`RestoreWindow` do nothing on a non-resizable window.
- **Records:** DEC-201.1, DEC-201.2, HND-201.1.
- **Effort:** agent ? h; total ? h; human ? h; tokens ?; unknown (run as a subagent; no session transcript in the cloud container for session_effort.py)

### HND-201.2 — US-14.7 follow-up: UI scale with the window, Edit ▸ Preferences and a saved main window
- **Date:** 2026-12-08
- **Agent:** claude-code/opus-5.5/us-14.7
- **Work:** #201 (US-14.7), draft PR #207 on `feat/us-14.7-fullscreen-main-window`
- **Goal:** the hand test of PR #207 on Windows 11 asked that text grows a little with the window, that Edit ▸ Preferences changes the font size, and that the window size and font size survive a restart.
- **Result:** Done, awaiting review and a second hand test on Windows 11. Text and sizes follow UI scale × window factor (DEC-201.3); Preferences window with UI scale 90/100/125/150 %, Auto-scale with window and Reset to Defaults (DEC-201.5); per-user `editor-settings.json` with the window's normal rectangle and maximized state, restored onto a visible monitor (DEC-201.4). The toolbar's tick counter ends in "…" when space runs out.
- **Files changed:** `engine/core` (`window.hpp`, new `window_placement.{hpp,cpp}`, `application.{hpp,cpp}`, `fullscreen_switch.hpp`), `engine/rendering-raylib/.../raylib_window.{hpp,cpp}`, `editor/` (new `editor_preferences.{hpp,cpp}`, `main_menu.{hpp,cpp}`, `main.cpp`, `main_window_view.{hpp,cpp}`, `theme.{hpp,cpp}`, `CMakeLists.txt`), tests (new `window_placement_test.cpp`, `editor_preferences_test.cpp`; `main_menu_test.cpp`, `fullscreen_switch_test.cpp`, `application_test.cpp`), `docs/requirements/changes/201.md`, `architecture/engine-layer.md`, decision log and index.
- **Verified:** Linux (GCC 13, raylib on): `ctest` 763 pass, `headless` preset 750 pass (24 new tests). Under Xvfb with xdotool: Ctrl+, opened Preferences; at 1900 × 1060 the UI drew at 120 % with sharp text; the settings file held the moved window; a saved position at x = −5000 reopened centred at 360,190; 150 % applied at start. clang-format 19 and the repo's check scripts pass.
- **Not verified:** Windows 11 (maximized restore, Restore button size after a maximized start, multiple monitors, %APPDATA% file, display scaling above 100 %), macOS.
- **Repo state:** builds and tests pass; pushed.
- **Next:** a member repeats the hand test steps in the PR on Windows 11; the team decides whether srs.fr.27.31 moves into US-14.7 and whether finer font sizes than the SRS's four values are wanted.
- **Traps:** UI scale changes take effect from the next frame (set after the last widget). At 150 % near the 960 px minimum width the toolbar groups can touch. Dear ImGui writes no `imgui.ini`; the dock layout is still the Default layout on every start.
- **Records:** DEC-201.3, DEC-201.4, DEC-201.5, HND-201.2.
- **Effort:** agent ? h; total ? h; human ? h; tokens ?; unknown (run as a subagent; no session transcript in the cloud container for session_effort.py)
### HND-98.1 — Inspector entity header (US-22.1)
- **Date:** 2026-12-09
- **Agent:** claude-code/opus-5.5/us-22.1
- **Work:** #98 US-22.1 on `feat/us-22.1-entity-header`, draft PR to follow
- **Goal:** the Inspector's entity header (srs.fr.22.1 to 22.9): enabled, name, ID copy, Tag ▾ with Add Tag…, Layer ▾, padlock, several entities, and a foldout per shared component.
- **Result:** Done except srs.fr.22.7's physics half, which needs US-3.3 (#55).
- **Files changed:** `editor/include/editor/inspector.hpp`, `editor/src/inspector.cpp` (window-free model), `editor/src/inspector_panel.cpp` (ImGui), `editor/include/editor/project_paths.hpp`, `editor/src/project_paths.cpp` (tags and layers in `aegis.project`), `editor/src/main_window_view.{hpp,cpp}`, `editor/src/main.cpp`, `editor/CMakeLists.txt`, `tests/unit/editor/inspector_test.cpp`, `tests/CMakeLists.txt`, `engine/ecs/include/engine/ecs/tag_id.hpp` (comment), design/ecs-design.md, ecs-api-design.md, scene-file-format.md, decision log and index.
- **Verified:** `cmake --build --preset windows-debug` (no warnings); `engine_tests.exe` 742 passed, 16 of them new; clang-format 19.1.7 dry run, `check_ids.py`, `check_md_links.py`, `check_includes.py`, `check_boot.py` clean. Elifnur Özçelik's hand test in the Editor with a temporary project (HeaderTest.scene), nine checks passed: entity header for one entity, enabled checkbox, rename on Enter, ID copy with the "Copied" toast, tag pick, Add Tag… (written to `aegis.project`), layer pick, padlock, component foldouts.
- **Not verified:** by hand: several selected entities (srs.fr.22.9: shared components, "—", editing all), the mixed enabled checkbox, undo of header edits, and Play-mode behaviour (live edits, Add Tag… disabled); these are covered only by unit tests of the window-free model, or not at all for the ImGui and Play-mode parts. srs.fr.22.7's run-time physics effect of a layer change (srs.fr.3.61): no layer filtering in the Physics Adapter until US-3.3 (#55). macOS and Linux builds (CI). The PR is about 1,040 changed code and test lines, over the ~400 guideline; it was kept whole because the panel needs its model.
- **Repo state:** builds, tests pass; branch from `origin/main` 7b76ecb, not stacked on #208.
- **Next:** 1) CI and review; a reviewer hand-tests several entities, the mixed checkbox, undo and Play mode. 2) US-22.2 (#99) fills the foldouts in `MainWindowView::drawInspectorPanel` (`inspector_panel.cpp`) from `EntityHeader::components`. 3) US-3.3 applies `EntityInfo.layer` changes per srs.fr.3.61, then the last box of #98 can be checked.
- **Traps:** tags are indexes: never reorder `TagsAndLayers::tags`, only append (Obstacle is 1, DEC-98.1). The Name field commits on Enter only. #207 and #208 also touch `main_window_view.{hpp,cpp}`, `main.cpp` and `editor/CMakeLists.txt`; expect small conflicts in the declaration block and the CMake source list.
- **Records:** DEC-98.1, HND-98.1.
- **Effort:** agent 0.6 h; total 0.7 h; human 0.1 h (total − agent); tokens 11.30M (input 138, output 0.05M, cache write 0.11M, cache read 11.14M); measured (session_effort.py --story US-22.1; idle gaps are capped at 30 minutes, so much of the hand test falls outside the measured total)
### HND-212.1 — New story US-3.21: physics in Play mode and built games
- **Date:** 2026-12-09
- **Agent:** claude-code/opus-5.5/physics-play-story
- **Work:** no issue; PR #212 on `docs/212-physics-play-mode-story` (story change only, no code)
- **Goal:** record as a story the gap found in the Editor: Play mode and the built game never create the physics world or run sync-in, step and sync-out, so physics never runs there.
- **Result:** Done, awaiting review. `docs/requirements/changes/212.md` adds US-3.21 (3 SP, Increment 1, RC-212.1 to RC-212.5) at the end of EP-03; DEC-212.1 says why it is a new story and not part of US-3.4, and which overlapping requirements stay in their stories.
- **Files changed:** `docs/requirements/changes/212.md`, `docs/history/decision-log.md`, `docs/history/decision-index.md`, this entry.
- **Verified:** `python3 tools/apply_requirement_changes.py --check` (all valid); a trial apply on a scratch worktree gave `## US-3.21 Physics in Play mode and built games` and the stories.md row `| US-3.21 | 3 | Increment 1 | new | all |`; `tools/check_ids.py`, `check_md_links.py`, `check_requirements.py .` pass.
- **Not verified:** the story sync (it creates the issue only after the merge and the batch apply).
- **Repo state:** docs only; pushed; draft PR.
- **Next:** 1) Team review: points (3 SP) and the assignee (physics is Zeynep Ertürk's area; Play mode and build hosts were Işık Dönger's). 2) After the batch apply, the story sync creates the US-3.21 issue under EP-03. 3) The builder wires the Box2D adapter into the Play mode and built-game hosts; the acceptance test is RC-212.5.
- **Traps:** US-3.5 already exists ("Motion write timing"); new stories always go at the end of the epic. A script that writes Position teleports a body through colliders by design (srs.fr.3.22); that is not this story's bug.
- **Records:** DEC-212.1, HND-212.1.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent); tokens ? (not available: the cloud container keeps no session transcript for session_effort.py); measured (thread timestamps: user message 23:21:48 UTC, agent work 23:21:58 to 23:25 UTC on the container clock, one prompt and no hand test)
### HND-200.1 — US-2.7 project scripts: build, load, hot reload, built games and the edge-patrol sample
- **Date:** 2026-12-09
- **Agent:** claude-code/opus-5.5/us-2.7
- **Work:** #200 (US-2.7), draft PR on `feat/us-2.7-custom-component-and-system-types`
- **Goal:** srs.fr.2.37 to 2.42 with the user's choices A to E (DEC-200.2 to DEC-200.6) and a sample script that moves an entity between the screen edges.
- **Result:** Done, awaiting review and a Windows 11 hand test. New `engine/scripting` (script API, loader, developer SDK files), `World::reset`, `migrateSceneText`, `editor::ScriptHost` (build at open and on save, reload outside Play mode), built games ship and load the library, `samples/edge-patrol/`.
- **Files changed:** `engine/scripting/` (new), `engine/ecs` (`world`, `type_registry`, `command_buffer`), `engine/scene/scene_file`, `engine/game/game_manifest`, `editor/` (new `script_host`, `scripts_build`; `scene_workspace`, `game_build`, `build_controller`, `main.cpp`), `player/src/main.cpp`, `tests/` (new `scripting/` fixtures, unit and integration tests), root `CMakeLists.txt` (position-independent code), docs.
- **Verified:** Linux (GCC 13, Ninja): `headless` preset 818 tests pass, 37 new, including `SampleScriptsTest`, which builds the sample with the real SDK, loads it and checks the turn at the edge. Editor and player built with raylib on; under Xvfb the Editor opened a copy of the sample, built and loaded its scripts and exited cleanly; a hand-made game folder with the library ran in the player, and a missing library stopped it with the reason. clang-format 19.1.7, `check_includes.py`, `check_md_links.py`, `check_boot.py`, `check_ids.py` clean.
- **Not verified:** Windows 11 and macOS (Visual Studio generator scripts build, `_wpopen` quoting, DLL copy and unload, Build with scripts); hot reload by hand in a running Editor (covered by unit tests with two real libraries).
- **Repo state:** builds and tests pass; pushed.
- **Next:** a member hand-tests on Windows 11 with the steps in the PR. Later stories keep their parts (DEC-200.6).
- **Traps:** a World must be destroyed or reset before the `GameTypes` whose library it uses. The scripts SDK is the build tree's own; an Editor copied elsewhere cannot build scripts. Closing the Editor waits for a running scripts build.
- **Records:** DEC-200.1 to DEC-200.6, HND-200.1.
- **Effort:** agent 0.5 h; total 0.6 h; human 0.1 h (total − agent); tokens 37.25M (input 295, output 0.14M, cache write 0.32M, cache read 36.79M); measured (thread usage of the cloud build thread, filled in after the entry was written: agent = sum of its turn durations, total = its message times 20:15–20:50 UTC on 2026-12-09, tokens = its cumulative usage; the Windows hand test is not yet counted)

### HND-200.2 — US-2.7: sample projects move to the private repository team1-sp/samples
- **Date:** 2026-12-10
- **Agent:** claude-code/opus-5.5/us-2.7
- **Work:** #200 (US-2.7), PR #210 on `feat/us-2.7-custom-component-and-system-types`
- **Goal:** the user's choice "No link, separate repos" (DEC-200.7): no `samples/` folder and no blobs in this repository; sample projects and builds in a separate private repository.
- **Result:** Done. Created private https://github.com/team1-sp/samples with `aegis-projects/edge-patrol/` (moved from `samples/edge-patrol/`), an ignored `builds/` folder and READMEs saying built games go on that repository's GitHub Releases. Removed `samples/` here; `SampleScriptsTest` now builds the test copy `tests/scripting/edge-patrol-project/`, so CI needs no second repository.
- **Files changed:** `samples/` (removed), `tests/scripting/edge-patrol-project/` (new test copy and README), `tests/CMakeLists.txt`, `tests/integration/sample_scripts_test.cpp` (comment), `docs/design/project-scripts.md`, `docs/guidelines/repository-structure.md`, decision log and index.
- **Verified:** Linux GCC 13 `headless`: `SampleScriptsTest` passes with the new path (only the fixture path changed, so the other 817 tests were not re-run locally; CI runs them all). `check_md_links.py`, `check_ids.py`, `check_boot.py` clean.
- **Not verified:** the Windows 11 hand test from the new samples clone (steps in the PR).
- **Repo state:** builds and tests pass; pushed. team1-sp/samples `main` has one commit.
- **Next:** a member hand-tests on Windows 11 from `D:\Projects\CTIS\senior-project\samples`. The user's existing local sample and build folders in `D:\Projects\CTIS\senior-project` were not moved; they can be added to team1-sp/samples later.
- **Traps:** the CI copy and the sample in team1-sp/samples can drift; change the test copy only when the test needs it.
- **Records:** DEC-200.7, HND-200.2.
- **Effort:** agent 0.1 h; total 0.1 h (thread messages 10:23–10:29 UTC on 2026-12-10, agent time ≈ total, most of it a local CMake build); human 0 h so far (the user's two messages and card choice in the master thread, about 5 min, are counted there); tokens ≈2.5M, estimated (about 30 turns at 60–90k cached context each; the cloud container keeps no transcript for `session_effort.py`)
