# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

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
- **Effort:** agent 0.2 h; total 0.5 h; human 0.3 h (total − agent); tokens ? (counted in HND-201.2, which carries the whole thread's tokens for US-14.7); measured (thread message times, filled in later by DEC-211.1: agent = 09:35–09:49 UTC on 2026-12-08 from the request to the CI report, total = to the hand-test reply at 10:08)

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
- **Effort:** agent 0.8 h; total 2.1 h; human 1.3 h (total − agent); tokens 41.40M for the whole US-14.7 thread with HND-201.1 (input 707, output 0.19M, cache write 1.10M, cache read 40.31M); measured (thread usage and message times, filled in later by DEC-211.1: agent = the thread's working spans from 10:08 UTC on 2026-12-08, including the scale-drift fix, the DEC-201.7 moves and the merge of main on 2026-12-09; total = message times with gaps capped at 30 minutes; tokens = the thread's cumulative usage)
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

### HND-211.1 — Fill the unknown Effort lines of HND-201.1 and HND-201.2
- **Date:** 2026-12-10
- **Agent:** claude-code/opus-5.5/211
- **Work:** no issue, PR on `docs/211-handoff-effort-fill`
- **Goal:** replace the `?` Effort lines that the US-14.7 cloud thread wrote with numbers from that thread (asked by Işık Dönger, 2026-12-09).
- **Result:** Done. Both lines now carry agent, total and human hours from the thread's message times, and the thread's tokens (DEC-211.1). HND-200.1 on PR #210's branch was filled the same way in that PR.
- **Files changed:** `docs/agents/state/handoff-log.md`, decision log and index.
- **Verified:** `check_ids.py` passes.
- **Not verified:** nothing else.
- **Repo state:** docs only; pushed.
- **Next:** a member reviews and merges.
- **Traps:** a project thread's usage is read with `list_events(session_<id>, kinds=["result"])`; the last result's `modelUsage` is the thread's cumulative tokens, and each result's `duration_ms` is a turn's working time.
- **Records:** DEC-211.1, HND-211.1.
- **Effort:** agent 0.5 h; total 0.5 h; human 0 h (total − agent); tokens 3.07M for the first thread (input 48, output 0.01M, cache write 0.12M, cache read 2.93M); measured (first thread: its message times up to 23:12 UTC on 2026-12-09 and its cumulative usage; plus 0.2 h agent time for the merge of main on 2026-12-10, 10:40–10:55 UTC in a second thread, whose tokens were still running when this line was written)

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

### HND-214.1 — Issues for the 240 later stories, story dependencies and blocked-by links in the story sync
- **Date:** 2026-12-10
- **Agent:** claude-code/opus-5.5/214
- **Work:** no issue, PR #214 on `ci/213-backlog-issues`
- **Goal:** give every later story an issue in Increment 2 or Final Product (DEC-214.1), decide the blocked-by dependencies of all later stories and keep them in the repository with the Increment 1 links (DEC-214.2), and throttle the sync's writes (DEC-214.3).
- **Result:** Done, awaiting review. 240 rows of `stories.md` say `new` with their milestone; `docs/requirements/dependencies.md` has 285 rows, 412 links; the sync adds missing links after it creates issues, never removes one; `check_requirements.py` validates the file.
- **Files changed:** `docs/requirements/stories.md`, `docs/requirements/dependencies.md` (new), `docs/requirements/README.md`, `tools/sync_stories.py`, `tools/check_requirements.py`, `tools/tests/test_story_tools.py`, `.github/workflows/story-sync.yml`, decision log and index.
- **Verified:** `python3 tools/check_requirements.py .`, `renumber_requirements.py --check .`, `apply_requirement_changes.py --check .`, `check_md_links.py .`, `check_ids.py .` pass; `python3 -m unittest discover -s tools/tests` 37 tests pass (10 new); `python3 tools/sync_stories.py --check .` plans 240 new issues (140 Increment 2, 100 Final Product), 33 epic body updates, 0 links to add now (the 60 Increment 1 links exist) and 352 once the new issues exist.
- **Not verified:** a real `--apply` (it runs after the merge); the dependencies API body was taken from the GitHub REST reference as recalled, since docs.github.com was not reachable from the container.
- **Repo state:** docs and Python tools only; pushed; draft PR.
- **Next:** 1) Işık Dönger gives the final OK on the epic split, and settles the three crossings listed at the end of `dependencies.md` (move US-15.6 and US-15.7 to Increment 2, US-33.10 and US-18.5 to Final Product, or other). 2) After the merge, watch the Story sync run (up to 180 min) and record the 240 new numbers in `stories.md` from its output in a follow-up PR. 3) Set the Increment 2 and Final Product due dates on GitHub.
- **Traps:** the branch is `ci/213-…` but the PR got #214 (#213 was opened a minute earlier), so every record id uses 214. The issue list API returns `issue_dependencies_summary` as null, so the sync reads blocked_by per open story issue; closed issues are skipped. The pending change file 212.md adds US-3.21 (Increment 1, `new`); it needs a dependencies row (US-3.4) after the batch apply.
- **Records:** DEC-214.1 to DEC-214.4, HND-214.1.
- **Effort:** agent 1.1 h; total 1.1 h; human 0 h (total − agent; the user's choices were made in the parent thread); tokens ? (not available: the cloud container keeps no session transcript for session_effort.py); estimated (container clock 10:45 to about 11:50 UTC on 2026-12-10, one delegated subagent run)
### HND-213.1 — Fix the SonarQube Cloud findings on main
- **Date:** 2026-12-10
- **Agent:** claude-code/opus-5.5/sonar-fixes
- **Work:** no-issue fix PR #213 on `fix/213-sonarqube-findings`
- **Goal:** fix the real findings of the latest SonarQube Cloud analysis (31 open issues, read 2026-12-10).
- **Result:** Done, awaiting review. Fixed: `contextItemName` index guard + `static_assert` (blocker), `EventBus::dispatch` no longer runs the allocating `finishDispatch()` from a destructor, sandbox option parsing has no side effect inside `||`, clearer error checks in `ScriptsFolderReader::readScript`, linear regexes for Markdown table rows, explicit `^`/`$` grouping in `sync_stories.py`/`close_epics.py`, `close_epics.main()` no longer returns a constant, `check_ids.py --base` refuses option-like values, CI jobs get their own token permissions, Windows ccache download is HTTPS-only, and `clang-format`/`pyyaml` installs are pinned and wheel-only.
- **Files changed:** `assistant/src/grounded/{context_assembly,scripts_folder_reader}.cpp`, `engine/ecs/src/event_bus.cpp`, `sandbox/src/main.cpp`, `tools/{apply_requirement_changes,check_requirements,sync_stories,close_epics,check_ids}.py`, `.github/workflows/{ci,label-sync}.yml`.
- **Verified:** Linux GCC 13 `headless`: 818 tests pass; `tools/tests` 27 pass; `check_ids.py`, `check_requirements.py`, `sync_stories.py` run clean on the repo; clang-format 19.1.7 clean; both workflow files parse.
- **Not verified:** `sandbox/` is not built by `headless` (CI builds it on Windows and macOS).
- **Repo state:** builds and tests pass; pushed.
- **Next:** in SonarQube Cloud, mark the remaining findings as the PR lists them (false positives / accepted). Pinning `ai-services` dependencies with a lock file is a separate team call.
- **Traps:** none.
- **Records:** HND-213.1.
- **Effort:** agent 0.4 h; total 0.4 h (thread messages 10:52–11:20 UTC on 2026-12-10); human 0 h; tokens ≈3M, estimated (the cloud container keeps no transcript for `session_effort.py`)

---

### HND-92.1 — US-19.2: selection and gizmos in the Scene view
- **Date:** 2026-12-13
- **Agent:** claude-code/opus-5.5/us-19.2
- **Work:** #92 (US-19.2) on `feat/us-19.2-selection-and-gizmos`, on Elifnur Özçelik's computer
- **Goal:** srs.fr.19.7 to 19.12.
- **Result:** Done, awaiting review. `scene_picking` (sprite under a point in draw order, box selection), `transform_gizmo` (tool state, targets, Pivot/Center origin, move/rotate/scale with snapping, handle hit tests), `SceneEditController` (press → handle, sprite or box; one undo step per drag; cancel for Play mode); the Scene panel draws the box and the Move, Rotate and Scale gizmos; `SpriteRenderer::imagePixels` gives picking the drawn image size (DEC-92.1, DEC-92.2).
- **Files changed:** `editor/` (`scene_picking.*`, `transform_gizmo.*`, `scene_edit_controller.*` new; `main_window_view.*`, CMake), `engine/rendering-raylib/` (`sprite_renderer.*`, `scene_view_renderer.hpp`), `tests/unit/editor/{scene_picking,transform_gizmo,scene_edit_controller}_test.cpp` (new), `tests/CMakeLists.txt`, decision log and index.
- **Verified:** Windows, Visual Studio 2022 Debug (`cmake --build --preset windows-debug`): clean build, no warnings; `ctest --preset windows-debug` 877/877 pass (40 new: 10 `ScenePickingTest`, 15 `TransformGizmo*`, 15 `SceneEditControllerTest`; the 16 US-19.1 `SceneView*` tests unchanged and passing); clang-format 19.1.7; `check_includes.py`, `check_ids.py`, `check_boot.py`, `check_md_links.py`, `check_requirements.py` pass. By hand, by Elifnur Özçelik in the Editor built from this branch (Windows 11, 1920×1080, Windows scaling 125 %), all passed: a click selects one entity and shows the Move gizmo; a click on the empty area keeps the selection; X-axis, Y-axis and free moves; box selection and moving several entities; a parent and child moving together, and the child moving on its own after unparenting; Undo and Redo of a drag; US-19.1's pan and zoom; UI scale 90, 100, 125 and 150 %; fullscreen and window resizing.
- **Not verified:** by hand: picking the sprite drawn last where sprites overlap (srs.fr.19.7) was not conclusive, though `ScenePickingTest.OverlappingSpritesPickTheOneDrawnLast` passes; Play mode turning selection and drags off (DEC-92.2) was not tried. By hand, until the stories that add their controls: Rotate and Scale gizmos, Center mode and grid snapping (US-17.1, #84); leaving out hidden and locked entities (US-18.3, #359); the Inspector's Position fields updating live (US-22.3, #100, adds the fields; the World is written live). GCC and Apple Clang (CI).
- **Repo state:** builds and tests pass; not yet committed (the member approves each commit and push, DEC-058).
- **Next:** 1. US-17.1 sets `MainWindowView::transformTools_` from the toolbar and keys and passes the Hand tool to `SceneViewInput::handTool` (DEC-91.1, DEC-92.1); it adds the Rect tool and Local axes. 2. US-18.3 replaces the "every entity" `PickableFilter` in `MainWindowView::updateSceneEdit`. 3. US-19.3 sets the grid step.
- **Traps:** a press on the gizmo's centre square starts a move, so clicking the middle of a selected sprite drags it instead of selecting what lies under it. `UndoHistory::perform` snapshots the scene, so a drag must put its start values back before the step (done in `SceneEditController::finish`).
- **Records:** DEC-92.1, DEC-92.2, HND-92.1.
- **Effort:** agent 1.3 h; total 2.8 h; human 1.5 h (total − agent); tokens 10.72M (input 136, output 0.08M, cache write 0.19M, cache read 10.45M); measured (session_effort.py --story US-19.2 --window US-19.2=2026-12-12T21:50/2026-12-13T00:22 UTC: from the request for the implementation plan, made on `main` before the branch existed, to these records; choosing the story from the open issues, before it, is not counted)

---

### HND-84.1 — US-17.1: transform tools on the toolbar, the Rect tool and Local axes
- **Date:** 2026-12-13
- **Agent:** claude-code/opus-5.5/us-17.1
- **Work:** #84 (US-17.1) on `feat/us-17.1-transform-tools`, stacked on `feat/us-19.2-selection-and-gizmos` (PR #456, `6383ef3`), on Elifnur Özçelik's computer
- **Goal:** srs.fr.17.1 to 17.8.
- **Result:** Done, awaiting review. The toolbar's five tools (Q, W, E, R, T) and the Pivot/Center (Z), Global/Local (X) and Snap (Ctrl+\) toggles set `MainWindowView::transformTools_`; the toggles flip their labels; the chosen tool and Snap are highlighted; they need a loaded scene, in Edit and Play mode, and their plain keys go to the game while it has the keyboard (DEC-84.5). The Hand tool pans and neither selects nor drags. The Rect tool's corner handles resize the last selected entity's sprite with the opposite corner fixed, at least 1 % per side and never mirrored, as one "Resize" undo step (DEC-84.1, DEC-84.2). Local axes turn the Move and Scale handles to the last selected entity's world rotation; snapping on a Local arrow rounds the distance along it (DEC-84.3, DEC-84.4). Global axes behave as in US-19.2.
- **Files changed:** `editor/` (`transform_gizmo.*`, `scene_edit_controller.*`, `main_menu.*`, `main_window_view.*`), `tests/unit/editor/{transform_gizmo,scene_edit_controller,main_menu}_test.cpp`, decision log and index, `history/problems/editor.md` and its index, `state/open-questions.md`.
- **Verified (automated):** Windows, Visual Studio 2022 Debug: clean build, no warnings; `ctest --preset windows-debug` 898/898 pass (21 new: 11 `TransformGizmo*`, 8 `SceneEditControllerTest`, 2 `MainMenuTest`; the 877 earlier tests, US-19.1's and US-19.2's included, pass unchanged); clang-format 19.1.7; `git diff --check`; `check_includes.py`, `check_ids.py`, `check_boot.py` (59.5 of 60 KB), `check_md_links.py`, `check_requirements.py` pass. Tests cover what was not tried by hand: Rect resizing of a mirrored sprite and of a child under a turned, scaled parent; the collider's fields staying unchanged while its outline follows the scale; the toolbar's shortcut texts.
- **Verified (by hand):** by Elifnur Özçelik in the Editor built from this branch (Windows 11, Turkish Q keyboard, temporary project), all passed: the tool buttons and Q, W, E, R, T; the Hand tool pans and keeps the selection; Rotate and Scale with one-step Undo; Rect on all four corners, the opposite corner fixed, the minimum size without flipping, a rotated sprite, the collider outline following, Undo; Pivot/Center with its label and rotating two boxes and a camera about their centre; Local/Global with its label, Local Move and Local Scale; Global and Local snapping through the Snap button; typing in a text field does not switch tools; Play mode does not edit and the Game view's keyboard capture keeps the tool keys; UI scale 90, 100, 125 and 150 %, fullscreen and windowed. Ctrl+\ typed as the Turkish Q layout writes it (Ctrl with AltGr + `*`) does not toggle Snap; Ctrl + the key left of Enter, the physical US backslash key, does (PRB-84.1).
- **Not verified:** by hand: Rect resizing of a mirrored sprite and of a parented sprite (automated only); Ctrl+\ on a US layout. GCC and Apple Clang (CI; while stacked, CI builds only `headless`, DEC-196.2).
- **Repo state:** builds and tests pass; not yet committed (the member approves each commit and push, DEC-058).
- **Next:** 1. Merge PR #456 with **Create a merge commit** (DEC-158.1); GitHub then retargets this PR to `main`. 2. Q-84.1 for Işık: shortcuts on non-US layouts, probably with US-14.6 (#344). 3. US-17.6 (#358) owns multi-selection gizmos and Rect with several entities. 4. US-18.3 (#359) hidden and locked; US-22.3 (#100) the Inspector's live Position fields; US-19.3 the grid step.
- **Traps:** shortcuts match physical keys (US positions), not typed characters (PRB-84.1). `TransformTool` lists the tools in the toolbar's order; `drawToolbar` relies on it for the highlight. `hitGizmo` and `scaleTargets` take the axes angle last with a default of 0, so US-19.2's Global behaviour is the same code path.
- **Records:** DEC-84.1 to DEC-84.5, PRB-84.1, Q-84.1, HND-84.1.
- **Effort:** agent 1.1 h; total 1.6 h; human 0.5 h (total − agent); tokens 19.90M (input 216, output 0.11M, cache write 0.25M, cache read 19.53M); measured (session_effort.py --story US-17.1 --window US-17.1=2026-12-13T01:57/2026-12-13T03:40 UTC: from the request to plan US-17.1, made on the US-19.2 branch before this branch existed, to these records)
