# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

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

### HND-55.1 — US-3.3: collision events with collider pairs, and raycasts
- **Date:** 2026-12-13
- **Agent:** claude (US-3.3 session), working with Zeynep Ertürk
- **Work:** #55 (US-3.3)
- **Goal:** CollisionEvents for contacts and sensors with collider pairs and the step's tick, and the raycast of srs.fr.3.17 (srs.fr.3.15 to 3.17, with 3.53, 3.54, 3.56, 3.62).
- **Result:** Done. The Box2D adapter keeps touching collider pairs per entity pair (contacts and sensors apart), applies Box2D's end then begin notifications in sorted order, and reports Begin/End when a set goes between empty and not empty; removing a shape or body drops its pairs with no End. PhysicsSyncOut publishes them as the ECS event `Collision` (`a`, `b`, `phase`, `sensor`, `colliderPairs` bit set; DEC-55.1). Raycast: layers (shape category bit = layer), sensors only when asked, ties to the lower EntityId, start inside = distance 0, errors for zero direction or a bad distance; gameplay reaches it through `PhysicsQueries`.
- **Files changed:** `engine/physics/*` (CollisionEvent, RaycastHit, LayerMask, ShapeDesc kind and layer, raycast signature), `engine/physics-box2d/*`, `engine/physics-sync/*`, `engine/ecs/physics_components.{hpp,cpp}` (ColliderKind, CollisionPhase, CollisionEvent), tests, `design/physics-adapter-design.md`, `design/ecs-event-bus-design.md`, decision log and index, current-status.
- **Verified (Linux, GCC, `headless` preset, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 829/829 (11 new); clang-format 19.1.7 clean; check_includes, check_ids, check_boot, check_md_links and the requirement checks pass.
- **Not verified:** Windows, macOS and windowed builds (CI).
- **Next:** US-6.3 (#65) can subscribe to `Collision`. US-3.4 (#56) and the layer collision matrix (srs.fr.3.24) are separate stories.
- **Traps:** raycasts are not declared in system descriptions, so the Semantic Graph does not show them. A collider kind must stay below 5 for the bit set. Shape categories are layer bits, but every shape still collides with every layer until srs.fr.3.24 is built.
- **Records:** DEC-55.1, HND-55.1.
- **Effort:** agent ? h; total 0.2 h; human ? h; tokens 26.45M (input 104, output 0.05M, cache write 0.54M, cache read 25.86M); measured (thread usage since the 2026-12-05 backfill total)

---

### HND-56.1 — US-3.4: one owner for position and velocity, Box2D settings
- **Date:** 2026-12-13
- **Agent:** claude (US-3.4 session), working with Zeynep Ertürk
- **Work:** #56 (US-3.4), stacked on the US-3.3 PR (#458)
- **Goal:** srs.fr.3.18 to 3.26: the ownership rules (most came with US-3.2), forces and impulses as commands, sub-steps, the layer collision matrix and runtime collider changes.
- **Result:** Done. `PhysicsCommands` queues forces and impulses for PhysicsSyncIn (DEC-56.1); pushes on non-dynamic bodies and Velocity writes to static bodies are dropped with one Info per entity (srs.fr.3.59). `Box2DPhysicsConfig` gets the sub-step count (1 to 8) and `layerCollisions`; shape masks follow the matrix. New `updateShape`; PhysicsSyncIn updates a changed collider in place or recreates it for an is-sensor or layer change. Collision events are compared with the last published state, so the adapter's own removals and re-adds publish nothing.
- **Files changed:** `engine/physics/*` (`updateShape`, `ShapeDesc` equality), `engine/physics-box2d/*`, `engine/physics-sync/*` (`PhysicsCommands`, shape tracking, optional log sink), tests, `design/physics-adapter-design.md`, decision log and index, current-status.
- **Verified (Linux, GCC, `headless` preset, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 837/837 (8 new); clang-format 19.1.7 clean; check_includes, check_ids, check_boot, check_md_links pass.
- **Not verified:** Windows, macOS and windowed builds (CI). Sub-steps and the matrix from the project's Physics settings: those settings do not exist yet (EP-27).
- **Next:** US-6.3 (#65) after US-3.3 merges. EP-27 passes its settings into `Box2DPhysicsConfig`.
- **Traps:** merge #458 with **Create a merge commit** (this PR is stacked on it, DEC-158.1). A layer change recreates the shape (srs.fr.3.61's own rules are not built). Commands are not in system declarations, so the Semantic Graph does not show them.
- **Records:** DEC-56.1, HND-56.1.
- **Effort:** agent ? h; total 0.1 h; human ? h; tokens 24.83M (input 100, output 0.03M, cache write 0.05M, cache read 24.74M); measured (thread usage since the US-3.3 measurement)

---

### HND-56.2 — US-3.3/3.4: merge main, fix the docs job, stack the two PRs
- **Date:** 2026-12-13
- **Agent:** claude-code/opus-5.5 (project thread "Fix US-3.3 and 3.4 PRs, stack them"), for Işık Dönger
- **Work:** #55 (US-3.3, PR #458) and #56 (US-3.4, PR #459)
- **Goal:** clear the merge conflicts with main, fix the failing `docs` job on #459 and make #458 → #459 a GitHub native stack.
- **Result:** Done. Merged main into the US-3.3 branch and that into the US-3.4 branch (merge commits, no rebase); only the union logs overlapped, and the entries were kept with their `---` separators. The `docs` job failed because #459 targeted main, so its diff held US-3.3's DEC-55.1/HND-55.1, which must use #56; with #459's base set to the US-3.3 branch only DEC-56.1/HND-56.x are new. No code or requirement changed.
- **Verified (Linux, GCC, `headless` preset, `ENGINE_WARNINGS_AS_ERRORS=ON`):** both branches build with no warnings; `ctest` 894/894 on US-3.3 and 902/902 on US-3.4; check_ids passes on both.
- **Not verified:** Windows, macOS and windowed builds (CI).
- **Next:** review #458 then #459. Merge #458 with **Create a merge commit** (DEC-158.1).
- **Traps:** none new.
- **Records:** HND-56.2.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent); tokens not available (cloud session, no transcript for session_effort.py); estimated from this thread's timestamps, 2026-12-13T10:41 (request) to 10:55 UTC (these records and the CI re-check after the base change).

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

---

### HND-84.2 — US-17.1 review fixes: Rotate handle and Ctrl+G for Grid snap
- **Date:** 2026-12-13
- **Agent:** claude-code/opus-5.5/us-17.1-review
- **Work:** #84 (US-17.1) on `feat/us-17.1-transform-tools` (PR #457, top of stack #460), in a cloud copy
- **Goal:** the two misses Işık Dönger found reviewing stack #460: the Rotate tool had no handle, and Ctrl+\ (Grid snap) cannot be typed on a Turkish keyboard.
- **Result:** Done, awaiting review. The Rotate ring has a knob on it at the last selected entity's rotation, joined to the centre by a spoke; dragging the knob (or the ring as before) turns the selection; while dragging, the swept wedge is shaded and the turn is shown in degrees (DEC-84.7). Grid snap is Ctrl+G (DEC-84.6) and, at Işık's follow-up, Preferences is Ctrl+Shift+E instead of Ctrl+, (DEC-84.8); `Key::Backslash` and `Key::Comma` removed. `requirements/changes/84.md` rewords srs.fr.17.3 and 17.8 and replaces srs.fr.16.18 with RC-84.1 at the end of US-14.7 (the Move line in `changes/201.md` is dropped, as one id may be changed by only one file); PRB-84.1 is Solved; Q-84.1 answered and archived.
- **Files changed:** `editor/` (`transform_gizmo.*`, `scene_edit_controller.*`, `main_menu.*`, `main_window_view.cpp`, `command.*`), `tests/unit/editor/{transform_gizmo,scene_edit_controller,main_menu}_test.cpp`, decision log and index, `history/problems/` (editor.md, README), `state/open-questions.md`, `history/questions-archive.md`, `requirements/changes/84.md`.
- **Verified (automated):** Linux (Ubuntu 24.04, GCC 13, raylib ON, Debug, Ninja): build with no warnings; `ctest` 902/902 pass (4 new: `TransformGizmo.TheRotateHandleSitsOnTheRingAtTheGivenAngle`, `TransformGizmoTest.TheRotateHandleFollowsTheLastSelectedEntitysRotation`, `SceneEditControllerTest.DraggingTheRotateHandleTurnsTheSelection`, `MainMenuTest.Shortcuts_BelongToOneCommandEach`); `check_ids.py`, `check_requirements.py`, `check_md_links.py`, `check_includes.py` pass; clang-format 18.1 on the changed files.
- **Not verified:** by hand: the handle's look and drag in the Editor, and Ctrl+G on a Turkish Q keyboard (Windows hand test for Işık or Elifnur). MSVC and Apple Clang (CI).
- **Repo state:** committed and pushed to `feat/us-17.1-transform-tools`.
- **Next:** 1. Hand test on Windows: E, hover and drag the knob, Undo; Ctrl+G toggles Snap; Ctrl+Shift+E opens Preferences. 2. Işık edits SRS srs.fr.17.3, 17.8 and 16.18 (and any shortcut table with Ctrl+\ or Ctrl+,). 3. Merge #456 then #457 as in HND-84.1.
- **Traps:** a requirement id may appear in only one pending change file (`apply_requirement_changes.py --check`, CI docs job). `hitGizmo` puts the Rotate handle before the ring, so a press at the ring's 0° point on an unrotated entity is a handle drag (same result). The degree sign is UTF-8 in a `snprintf` format.
- **Records:** DEC-84.6 to DEC-84.8, PRB-84.1 (updated), Q-84.1 (answered), HND-84.2.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent; the review that found the misses came before the request and is not counted; the user's one-line follow-up at 10:25 is inside the window); tokens not available (cloud session, no transcript for session_effort.py); estimated from this thread's timestamps, 2026-12-13T10:15 (request) to 10:27 UTC (these records, follow-up included).

---

### HND-65.1 — US-6.3: gameplay reacts to physics through events and component writes
- **Date:** 2026-12-13
- **Agent:** claude (US-6.3 session), working with Zeynep Ertürk
- **Work:** #65 (US-6.3), on `main` after US-3.3 (#458) and US-3.4 (#459)
- **Goal:** srs.fr.6.7 and 6.8: gameplay learns about contacts only from Collision events and raycasts, and changes physics only by writing components, applied in the next synchronization-in.
- **Result:** Done; no engine change was needed. Tests show it with a gameplay system registered through `addGameplay()`: a bounce pad writes Velocity on a Collision Begin, which reaches the body in the next PhysicsSyncIn; a crumbling platform sets its collider's is-sensor field and the player falls through. A test checks that the scripts SDK holds no physics headers or libraries, so project scripts cannot reach the Physics Adapter.
- **Files changed:** `tests/unit/physics-sync/gameplay_physics_test.cpp` (new), `tests/integration/sample_scripts_test.cpp`, `tests/CMakeLists.txt`, a comment in `physics_sync.hpp`, `design/ecs-design.md`.
- **Verified (Linux, GCC, `headless` preset, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` passes (3 new tests); clang-format 19.1.7 clean; check_includes, check_ids, check_boot, check_md_links pass.
- **Not verified:** Windows and macOS (CI).
- **Next:** US-3.6 (#245) disables a disabled entity's body; the enabled flag of srs.fr.6.8 takes effect in physics only then. `PhysicsQueries` and `PhysicsCommands` are not in the scripts SDK yet, so project scripts cannot raycast or push.
- **Traps:** a collider turned into a sensor while touching publishes a sensor Begin for the same pair; a handler that means solid contacts checks `!event.sensor`.
- **Records:** HND-65.1.
- **Effort:** agent ? h; total 0.2 h; human ? h; tokens ?; measured (thread message times; usage not read)

### HND-464.1 — Apply pending requirement changes (#84, #201, #212): US-3.21 gets its story row
- **Date:** 2026-12-13
- **Agent:** claude-code/opus-5.5/us-3.21-issue
- **Work:** no issue; PR #464 on `docs/464-apply-requirement-changes`
- **Goal:** create the US-3.21 issue (asked by Işık Dönger, 2026-12-13). US-3.21 lived only in `changes/212.md`; the batch apply (DEC-153.1) adds its story and `stories.md` row (`new`), and the Story sync creates the issue after the merge.
- **Result:** Done. `tools/apply_requirement_changes.py` applied all pending change files (#84, #201, #212) and renumbered: RC-212.1..5 → srs.fr.3.64..68, US-3.new2121 → US-3.21, RC-84.1 → srs.fr.14.46, srs.fr.27.29/27.31 → srs.fr.14.47/14.48, RC-201.1 → srs.fr.14.49, srs.fr.16.18 removed (its references point to srs.fr.14.46), and the srs.fr.16.x and 27.x after them shift down (table in `renumbering.md`, 2026-12-13). Added the `dependencies.md` row US-3.21 ← US-3.2, US-3.4 (HND-214.1's trap).
- **Files changed:** `docs/requirements/{stories,dependencies,renumbering}.md`, ten epic and non-functional files, `changes/{84,201,212}.md` (deleted), and id rewrites in comments only under `editor/`, `engine/`, `tests/`, `docs/design/physics-adapter-design.md`.
- **Verified:** `check_requirements.py .`, `apply_requirement_changes.py --check .` (0 pending), `renumber_requirements.py --check .`, `check_ids.py`, `check_md_links.py` pass; every changed code line is a comment (grep of the diff), so no build was run.
- **Not verified:** the Story sync run after the merge (it creates the US-3.21 issue with the Increment 1 milestone under EP-03 and its blocked-by links).
- **Repo state:** docs and comments only; pushed.
- **Next:** 1) After the merge, check that the Story sync created the US-3.21 issue, then assign it to isikdonger (`gh api -X POST repos/team1-sp/project/issues/<n>/assignees -f "assignees[]=isikdonger"`) and write its number in the `stories.md` row (a follow-up PR, like #455). 2) Open PR #463 (US-22.2) cites RC-84.1, srs.fr.16.18 and srs.fr.27.29: after this merges, those become srs.fr.14.46, srs.fr.14.46 and srs.fr.14.47.
- **Traps:** `apply_requirement_changes.py --help` is not a help flag: it runs the apply. Run it only on the PR branch.
- **Records:** HND-464.1.
- **Effort:** agent 0.2 h; total 0.2 h; human 0 h (total − agent); tokens not readable from inside this cloud thread; measured from the thread's timestamps (request 17:43 UTC, PR opened 17:48 UTC, 2026-12-13)
### HND-99.1 — US-22.2: component foldouts in the Inspector
- **Date:** 2026-12-13
- **Agent:** claude (US-22.2 session), working with Zeynep Ertürk
- **Work:** #99 (US-22.2), branch from `main` after US-3.4 (#459)
- **Goal:** srs.fr.22.10 to 22.21: each component's foldout with its arrow, checkbox, (i) popover and ⋮ menu (E-04): Reset, Remove Component with F-02, Move Up and Down, Copy, Paste Values, Paste as New, Ask AI, Open Documentation.
- **Result:** Done, with the physics part of the checkbox left to US-3.6 (DEC-99.1). Engine: per-entity component order kept by scene files, undo and copies; `removeComponent` by type; needs lists (srs.fr.3.34) and default values in the registry; component text for the clipboard. Editor: window-free functions in `inspector.hpp`, foldout states in Editor preferences, `askAboutEntity`, `IProcessLauncher::openUrl`, the panel in `inspector_panel.cpp`. `docs/components.md` §2 is the page Open Documentation opens.
- **Files changed:** `engine/ecs` (world, type registry, component registrations), `engine/scene` (scene file, entity copy), `editor` (inspector, preferences, assistant entry points, process launcher, scene state, panel, main), tests, docs below.
- **Verified (Linux, GCC):** `headless` preset with `ENGINE_WARNINGS_AS_ERRORS=ON` builds with no warnings and `ctest` 922/922 (20 new); the windowed Editor also builds with no warnings on Linux (raylib on, warnings as errors). Hand test of the Editor under Xvfb with a Crate scene: checkboxes only on Rigid Body and Box Collider, (i) popover, ⋮ menu with Move Up and the Paste items disabled when they should be, F-02 naming Rigid Body and Box Collider when removing Position, Enter cancels it, Move Up, a cleared checkbox and a collapsed foldout saved to the scene and the preferences. clang-format 19.1.7, check_ids, check_boot, check_md_links, check_includes, check_requirements pass.
- **Not verified:** Windows and macOS (CI); Paste, Ask AI and Open Documentation by hand (unit tests only; the Assistant has no service yet). Several selected entities by hand.
- **Next:** US-22.3 (#100) fills the foldouts with fields. US-3.6 (#245) makes a disabled collider or RigidBody leave physics and adds Inventory to Player Input's needs. "Read by / Written by" in the (i) popover lists the World's systems, so physics systems appear once physics runs in Play mode.
- **Traps:** a new DEC row in the decision index needs room: the boot files are at the 60 KB budget (DEC-55.1, 56.1 and 99.1 titles were shortened for it). `forEachComponent` now gives built-ins first and then the entity's order, not registration order.
- **Records:** DEC-99.1, HND-99.1.
- **Effort:** agent ? h; total 0.4 h; human ? h; tokens ?; measured (thread message times; usage not read)
