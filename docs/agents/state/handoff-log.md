# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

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
- **Next:** After the merge, check that the Story sync created the US-3.21 issue, then assign it to isikdonger (`gh api -X POST repos/team1-sp/project/issues/<n>/assignees -f "assignees[]=isikdonger"`) and write its number in the `stories.md` row (a follow-up PR, like #455). #463 (US-22.2) merged before this PR and added no id that the apply changes.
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

### HND-465.1 — US-3.21: physics in Play mode and built games
- **Date:** 2026-12-13
- **Agent:** claude-code/opus-5.5 (project thread "Build US-3.21 physics in Play mode"), for Işık Dönger
- **Work:** #465 (US-3.21), branch `feat/us-3.21-physics-in-play-mode`, not stacked
- **Goal:** srs.fr.3.64 to 3.68: Play and a built game create the physics world, every tick runs PhysicsSyncIn, the step and PhysicsSyncOut, Stop destroys the world before the snapshot is restored, and a Player stops at an Obstacle.
- **Result:** Done, awaiting review. New `engine::physics_sync::PhysicsRuntime` (DEC-465.1): connected once to the World, makes a Box2D world at `start()` and destroys it at `stop()`; `PhysicsSync` gets `attach`/`detach` and does nothing without a world. `PlayMode` takes it (start after the snapshot and `beginRun`, stop before runtime entities are destroyed and the snapshot restored); `addGameSystems`/`applyScriptTypes` add the two systems again after a script reload; the Aegis player starts it after the start scene loads and stops it at close. Default Physics settings until US-27.2 (DEC-465.2). `stories.md` row US-3.21 now names #465.
- **Files changed:** `engine/physics-sync/*` (`physics_runtime.hpp/.cpp`, attach/detach), `editor/include/editor/play_mode.hpp`, `editor/src/play_mode.cpp`, `editor/*/script_host.*`, `editor/src/main.cpp`, `player/src/main.cpp`, both CMakeLists, tests (`physics_runtime_test.cpp` 7, `play_mode_physics_test.cpp` 6), `design/physics-adapter-design.md` §7, decision log and index, `requirements/stories.md`.
- **Verified (Linux, GCC, `headless` preset, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 938/938 (13 new). The editor and the Aegis player also build on Linux with raylib and warnings as errors, and the player ran a falling-box scene for 120 ticks under Xvfb and exited 0. clang-format 18 clean; check_includes, check_ids, check_boot, check_md_links, check_requirements pass.
- **Not verified:** Windows and macOS builds (CI); the Windows hand test in the PR (Player stops at the Obstacle; Stop puts it back).
- **Next:** US-27.2 passes the project's Physics settings into the two adapter factories (`editor/src/main.cpp`, `player/src/main.cpp`).
- **Traps:** the agent boot files were 1 byte under the 60 KB budget on main; this PR shortened seven long decision-index rows to fit its two. `PhysicsQueries` binds one adapter, so a gameplay system that raycasts in Play mode would need one per run (project scripts have no physics API yet).
- **Records:** DEC-465.1, DEC-465.2, HND-465.1.
- **Effort:** agent 0.3 h; total 0.3 h; human 0.0 h (total − agent); tokens not available (cloud session, no transcript for session_effort.py); estimated from this thread's timestamps, 2026-12-13T18:20 (request) to 18:38 UTC (PR opened).

---
---

### HND-100.1 — US-22.3: editing fields in the Inspector
- **Date:** 2026-12-13
- **Agent:** claude (US-22.3 session), working with Zeynep Ertürk
- **Work:** #100 (US-22.3), branch from `main` after US-22.2 (#463)
- **Goal:** srs.fr.22.22 to 22.33: number, vector, colour, asset and body-type fields in the component foldouts, Edit Collider, one undo step per change.
- **Result:** Done except list fields (srs.fr.22.31), which wait for the ECS's list fields (DEC-100.1). `editor/field_editing.{hpp,cpp}`: rows (X and Y pairs), the ranges of srs.fr.22.56, the body-type rule, writing to every shown entity, `FieldDrag`, colour hex, `ProjectAssetCatalog` and the `AEGIS_ASSET` drop. `editor/collider_editing.{hpp,cpp}`: handles and their drags. The panel in `inspector_panel.cpp` (typed numbers, label drags, checkboxes, enum combos, asset picker with ✕, colour picker with hex, entity fields that take Hierarchy drops, Edit Collider). Engine: `FieldInfo::assetKind` and `rgbaColor`.
- **Files changed:** `engine/ecs` (field, type registry, component registrations), `editor` (field and collider editing, inspector, panel, main window, main), tests, docs below.
- **Verified (Linux, GCC):** `headless` with `ENGINE_WARNINGS_AS_ERRORS=ON` builds with no warnings and `ctest` passes (15 new tests); the windowed Editor builds on Linux with warnings as errors. Hand test under Xvfb: sprite picker lists the project's images and the picked sprite is drawn, tint by hex, width 0 and "abc" flash red and revert, Static hides the dynamic fields and greys Mass, a Friction label drag is one undo step, Edit Collider's right-edge drag keeps the left edge and is one undo step. clang-format 19.1.7, check_ids, check_boot, check_md_links, check_includes, check_requirements pass.
- **Not verified:** Windows and macOS (CI); drops from a Project panel (none exists yet); several selected entities by hand.
- **Next:** EP-23 (#102) replaces `ProjectAssetCatalog` and sends `AEGIS_ASSET` drops. List fields with + and − when the ECS gets lists (Inventory). Polygon vertex handles with srs.fr.22.57.
- **Traps:** the boot files are at the 60 KB budget again: DEC-036, 53.1, 55.1, 56.1 and 99.1 index titles were shortened to fit DEC-100.1. Number boxes keep the typed text only while focused, so a value that changes during typing is overwritten on Enter.
- **Records:** DEC-100.1, HND-100.1.
- **Effort:** agent ? h; total 0.4 h; human ? h; tokens ?; measured (thread message times; usage not read)

### HND-101.1 — US-22.5: adding components (Add Component picker and Component menu)
- **Date:** 2026-12-13
- **Agent:** claude-code/opus-5.5 (project thread "Build US-22.5 on stack 468"), for Işık Dönger
- **Work:** #101 (US-22.5), branch `feat/us-22.5-adding-components`, stacked on #466 (US-3.21) in stack 468 (#467 US-22.3 → #466 → this PR)
- **Goal:** srs.fr.22.47 to 22.55: the Inspector's Add Component button opens the picker (F-03) with search, categories, a description pane and disabled rows; the Component menu (D-05) adds to every selected entity and opens the picker.
- **Result:** Done, awaiting review. Window-free `editor/component_picker.{hpp,cpp}`: the menu layout, the picker catalog (with a Custom category for project-script types), `ComponentPickerModel` (search, category, Back, highlight, choose), `addComponentToEntities` (adds last in the component order, reports skipped entities) and the Console warning text. `component_picker_panel.cpp` draws the button and the popup (search focused, arrow keys and Enter, hover highlights, right pane); the Component menu is enabled only with a selection (`Menu::enabled`), and its items call the same add path. DEC-101.1.
- **Files changed:** `editor/include/editor/component_picker.hpp`, `editor/src/component_picker.cpp`, `editor/src/component_picker_panel.cpp`, `editor/include/editor/main_menu.hpp`, `editor/src/main_menu.cpp`, `editor/src/main_window_view.{hpp,cpp}`, `editor/src/inspector_panel.cpp`, `editor/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/unit/editor/component_picker_test.cpp` (12), `tests/unit/editor/main_menu_test.cpp` (1), decision log and index.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 985/985 before formatting, the 32 picker and menu tests after. Hand test under Xvfb: Component menu greyed without a selection; picker opens under the button with the search focused, "coll" lists the three colliders and Collectible, Down + Enter adds Circle Collider at the bottom, open; Component ▸ Physics ▸ Circle Collider again logs "Entity already has a Circle Collider; it was not added again."; Search… opens the picker in the middle, Physics lists the colliders with Circle Collider greyed and explained. clang-format 19.1.7; check_ids, check_boot, check_includes, check_md_links, check_requirements pass.
- **Not verified:** Windows and macOS builds (CI); several selected entities by hand; Play mode by hand.
- **Next:** the Audio Source and Inventory stories only register their types; the menu and the picker then enable them.
- **Traps:** the boot files were over the 60 KB budget with this PR's index row; four long index titles (DEC-048, 049, 055, 059) were shortened. Under Xvfb with no window manager, keys only reach raylib after a click in the window, and a key press must last over one frame.
- **Records:** DEC-101.1, HND-101.1.
- **Effort:** agent 0.2 h; total 0.2 h; human 0.0 h (total − agent); tokens not available (cloud session, no transcript for session_effort.py); estimated from this thread's timestamps, 2026-12-13T19:38 (request) to 19:48 UTC (PR ready to open).

### HND-120.1 — US-33.4: AI service state and per-question consent
- **Date:** 2026-12-14
- **Agent:** claude-code/opus-5.5 (US-33.4 session)
- **Work:** #120 (US-33.4), branch `feat/us-33.4-service-state-and-consent` from `main`
- **Goal:** srs.fr.33.21 to 33.27: the service state, no sending while offline, and the AI Data Consent dialog (F-11).
- **Result:** Done, awaiting review. `ConsentingQuestionSender` is the only way from the chat to the service; it assembles the context once, asks per category, removes denied data and sends that same context (DEC-120.1). Also fixed, from US-33.2: a long context chip pushed its ✕ and the + button out of the panel; chips are now shortened to fit and wrap to the next row.
- **Files changed:** `assistant/.../grounded/data_consent.{hpp,cpp}` (new) and the grounded pipeline, `editor/question_consent.{hpp,cpp}` and `consent_dialog.{hpp,cpp}` (new), AI settings, chat services and panel, the bridge's failure kind, tests, docs below.
- **Verified (macOS, `macos-debug` with `AEGIS_WITH_GRPC_BRIDGE=ON` and `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds; `ctest` 1028/1028. Ten rules broken one at a time each fail a test. By hand in the Editor against a fake gRPC service: checked and connected on open; a `door.cpp` Console error opens the source code dialog; Enter answers nothing; Esc sends nothing and keeps the question; Deny sends the question without the message and shows the note; Allow Once sends it and asks again next time, listing the earlier messages; Always Allow turns on only source code; a stopped service gives the toast, the grey dot and a blocked Send.
- **Not verified:** Windows and Linux (CI); the real Python service; the telemetry dialog by hand (no Editor source gives telemetry without a run), only in tests.
- **Next:** 1. review DEC-120.1. 2. Request preview and Show what was sent can use the same assembled context.
- **Traps:** a synthetic click that presses and releases within one frame is missed by the Editor: hold the button about 0.15 s. The boot files are at the 60 KB budget: two index titles were shortened.
- **Records:** DEC-120.1, HND-120.1.
- **Effort:** agent 0.4 h; total 0.4 h; human 0.0 h (total − agent); tokens 12.29M (input 108, output 0.10M, cache write 0.83M, cache read 11.36M); measured (session_effort.py)

### HND-120.2 — US-33.4: fix the macOS CI build (-Wdangling-gsl)
- **Date:** 2026-12-14
- **Agent:** claude-code/opus-5.5 (project thread "Fix macOS build error on PR 471"), for Işık Dönger
- **Work:** #120 (US-33.4), PR #471, branch `feat/us-33.4-service-state-and-consent`
- **Goal:** make the `build (macos-latest, macos-debug)` job pass.
- **Result:** Done. The runner's Apple clang failed `question_consent_test.cpp:330` with `-Werror,-Wdangling-gsl`: a `const std::string&` bound to `.text` of an element reached through the `std::span` returned by `settledMessages()`. Clang treats the temporary span as an owner, so it warns; the reference was not really dangling, but the test now copies the string.
- **Files changed:** `tests/unit/editor/question_consent_test.cpp`, this log.
- **Verified:** CI on the PR (macOS job log read; fix is one line).
- **Not verified:** local macOS build (cloud Linux session).
- **Traps:** a local macOS clang can pass where the runner's newer Apple clang flags `-Wdangling-gsl`; copy instead of binding a reference into a temporary `std::span`.
- **Records:** HND-120.2.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent); tokens not available (cloud session, no transcript for session_effort.py); estimated from this thread's timestamps, 2026-12-14T14:52 (request) to 14:58 UTC (push).
