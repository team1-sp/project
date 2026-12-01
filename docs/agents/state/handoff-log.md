# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

### HND-153.1 — Requirement changes batched through pending change files
- **Date:** 2026-11-24
- **Agent:** claude-code/opus-5.5/6r0a
- **Work:** PR #153 (no issue)
- **Goal:** take requirement editing and renumbering out of feature PRs while keeping continuous ids, as Işık Dönger asked (DEC-153.1).
- **Result:** Done, awaiting review. `tools/apply_requirement_changes.py` (new) applies `docs/requirements/changes/<n>.md` files, rewrites `RC-` ids and removed ids, and runs the renumber script; CI runs its `--check`. Playbook, README, P-13 and the protocol updated.
- **Verified:** on a copy, one change file (2 adds, NFR add, reword, remove with replacement, cross-epic move) applied: 12 ids renumbered in 8 files, every reference rewritten, the file deleted; `check_requirements.py`, `renumber_requirements.py --check`, `apply_requirement_changes.py --check`, `check_md_links.py`, `check_boot.py` pass on the branch.
- **Not verified:** CI on the PR until its checks finish; the docs-repository warning for pending files (follow-up there).
- **Next:** the docs repository's `sync_from_project.py --check` should warn while project change files are pending.
- **Traps:** an apply PR renumbers; branches open during it fail CI until they use the final ids from `renumbering.md`.
- **Records:** DEC-153.1, HND-153.1.

---

### HND-158.1 — Merge commits for PRs with stacked PRs, and a reminder workflow
- **Date:** 2026-11-24
- **Agent:** claude-code/opus-5.5/158-stacks
- **Work:** PR #158 (no issue)
- **Goal:** stop stacked PRs from conflicting with `main` after the PR below them is squash-merged, as Işık Dönger chose (DEC-158.1).
- **Result:** Done, awaiting review. New `tools/flag_stacks.py` and `.github/workflows/stack-flag.yml` (label `has-stacked-prs` plus one comment per stacked PR); the rule is in `git-workflow.md` §4, CONTRIBUTING, AGENT-PROTOCOL 23a and the PR template.
- **Files changed:** `tools/flag_stacks.py`, `.github/workflows/stack-flag.yml`, `.github/labels.yml`, `.github/pull_request_template.md`, `CONTRIBUTING.md`, `docs/guidelines/git-workflow.md`, `docs/agents/AGENT-PROTOCOL.md`, `docs/history/{decision-log,decision-index}.md`.
- **Verified:** `flag_stacks.py` dry run against the repository (no stacks open now); its stack detection on a fake list (two PRs on one base, a chain, a fork head ignored); `check_ids.py`, `check_boot.py`, `check_md_links.py`.
- **Not verified:** the workflow on GitHub until a stacked PR is opened (it can also be run by hand from the Actions tab).
- **Next:** the `Protect Main` ruleset must allow the "Merge" method (it allows only squash now); the repository's default merge commit title should be the PR title. Both are admin settings.
- **Traps:** the agent boot files sit at the 50 KB budget; 23a and two index rows were shortened to fit. DEC-46.1 to DEC-48.1 rows had landed below the "Still open" paragraph of the index (outside the table) after the ECS stack merges; moved back into Active.
- **Records:** DEC-158.1, HND-158.1.

---

### HND-53.1 — US-3.1: Box2D Physics Adapter, physics components and PhysicsSyncIn
- **Date:** 2026-11-26
- **Agent:** claude (US-3.1 session), working with Zeynep Ertürk
- **Work:** #53 (US-3.1), one PR in three parts: (1) adapter, (2) components, (3) PhysicsSyncIn.
- **Result:** Ready for review. (1) Interface split into bodies and shapes plus `setBodyType` (DEC-53.1); `Box2DPhysicsAdapter` implements every operation: mass per srs.fr.3.46, friction, restitution, sensors, gravity scale, damping, fixed rotation, offset boxes and circles, convex polygons (3 to 8 vertices; concave refused), basic begin/end contacts and closest-hit raycast; errors go to an optional `ILogSink`. (2) `RigidBody`, `BoxCollider`, `CircleCollider`, `PolygonCollider` in `engine/ecs/physics_components.hpp`, registered by `registerPhysicsComponents`. (3) `engine/physics-sync`: `PhysicsSync` (observer and body map) and `PhysicsSyncInSystem` create, reshape, retype and destroy bodies from the components (srs.fr.3.2, 3.8).
- **Verified (Linux, GCC, `headless` preset, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 422/422 (15 adapter, 3 component, 8 PhysicsSyncIn tests new); clang-format 19.1.7 clean; `check_includes.py`, `check_ids.py`, `check_boot.py`, `check_md_links.py` and the requirement checks pass.
- **Not verified:** Windows and macOS builds and the windowed (raylib) preset (CI).
- **Next:** US-3.2 (#54): PhysicsStep in the game loop, PhysicsSyncOut write-back, gravity from the Physics settings. US-3.3 refines events and raycast; US-3.6 handles disabled entities and components (each() skips them, so PhysicsSyncIn creates no body for them yet).
- **Traps:** `b2Rot_GetAngle` is approximate (research/box2d.md). The adapter always uses density 1 and overrides the mass. Changes to RigidBody or collider fields after the body exists are not applied yet (srs.fr.3.25, 3.57). The boot files were at the 50 KB budget: two current-status bullets were reworded shorter to fit the new index row.
- **Records:** DEC-53.1, HND-53.1.

---

### HND-54.1 — US-3.2: the ECS and the physics world in step
- **Date:** 2026-11-26
- **Agent:** claude (US-3.2 session), working with Zeynep Ertürk
- **Work:** #54 (US-3.2), stacked on the US-3.1 PR (#161).
- **Result:** Ready for review once #161 is merged. ECS write tracking as designed in D-27: `tracksWrites()` on Position and Velocity, a `pending_` array in `ComponentPool`, marks from a system's non-const `get`/`tryGet`/`each`, `writesUntracked<…>()` and `ctx.writeUntracked`, `hasPendingWrite`/`clearPendingWrite`. `engine/ecs/transform.hpp`: `compose` (srs.fr.3.49) and `localFromWorld`. PhysicsSyncIn creates bodies at world transforms with their Velocity, applies pending Position and Velocity writes and clears the marks, and moves static and kinematic children with their parent. New PhysicsSyncOutSystem writes position (local to the parent) and velocity back untracked, skipping marked components. `connectPhysics()` wires the observer, both systems and the 1/60 s PhysicsStep.
- **Decided by Zeynep:** parents are handled in this story (local conversion of srs.fr.3.12 and children following their parent), not left to US-3.7.
- **Verified (Linux, GCC, `headless` preset, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 441/441 (6 write-tracking, 4 transform, 9 sync tests new); clang-format 19.1.7 clean; doc and id checks pass.
- **Not verified:** Windows, macOS and windowed builds (CI). Gravity from the project's Physics settings (srs.fr.3.9): the settings do not exist yet (EP-27); gravity comes from `Box2DPhysicsConfig`.
- **Next:** US-3.4 (#56) and US-3.3 (#55), both unblocked once this merges.
- **Traps:** the CI blocker check fails for this PR until #53 closes. Merge #161 with a merge commit (it has a PR stacked on it, DEC-158.1). Spawn code that changes Position or Velocity after a body exists must call `World::markWritten` for the change to reach the body.
- **Records:** HND-54.1.

---

### HND-49.1 — Save a scene to a `.scene` file and load it back (US-2.4)
- **Date:** 2026-11-30
- **Agent:** claude-code/opus-5.5/us-2.4
- **Work:** US-2.4 #49 on `feat/us-2.4-save-load-scene`; pull request not opened yet
- **Goal:** srs.fr.2.19 to 2.21: a documented, text-based `.scene` file with the entities, components, field values and parent-child relations of a scene, loaded back with the saved IDs, and unregistered component types kept as placeholders.
- **Result:** Done. New target `engine::scene` (`saveScene`, `loadScene`, `saveSceneFile`, `loadSceneFile`) on nlohmann/json v3.12.0; the format is `docs/design/scene-file-format.md`. `World` gained type-erased `addComponent`, `component`, `setComponentEnabled`, `isComponentEnabled`, `MissingComponent` placeholders and a public `warn()`; `assetIdFromName()` hashes asset names.
- **Files changed:** `engine/scene/**`, `engine/ecs/` (`asset_id.hpp`, `component_pool.hpp`, `missing_component.hpp`, `world.hpp`, `world.cpp`), `engine/CMakeLists.txt`, `cmake/Dependencies.cmake`, `tests/unit/scene/scene_file_test.cpp`, `tests/CMakeLists.txt`, docs listed in DEC-49.1.
- **Verified:** `windows-debug` (MSVC 19.44) and `headless` presets with `-DENGINE_WARNINGS_AS_ERRORS=ON` build clean; CTest 464/464 and 451/451; save, load and save again gives the same text; clang-format 19.1.7 dry run clean; `tools/check_ids.py`, `check_md_links.py`, `check_includes.py`, `check_boot.py`, `check_requirements.py` and `renumber_requirements.py --check` pass.
- **Not verified:** GCC and Apple Clang (CI).
- **Repo state:** builds and tests pass; committed only after the member approves (DEC-058).
- **Next:** US-2.8 (references, event bus), then US-2.12, which adds ID remapping on load (srs.fr.2.64) and the scene's highest-ID record (srs.fr.2.62).
- **Traps:** the agent boot files are at the 50 KB budget; the US-2.x index rows were shortened again to fit DEC-49.1. A scene's asset ID comes from the caller (the asset system), not from the file.
- **Records:** DEC-49.1, HND-49.1.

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
