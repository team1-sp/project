# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

### HND-219.1 — US-2.10: layer collision matrix, tag and layer queries, deleting tags and layers
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #219 (US-2.10) on `feat/us-2.10-tags-and-layers`, stacked on US-6.4, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.2.54 to 2.58: the project says which layers collide, queries filter by tag and layer, and deleting a tag or layer leaves no entity with a wrong one.
- **Result:** Done as an engine and Editor part without a window, awaiting review; the tabs that use it are US-36.7. 1222/1222 tests pass on Linux, 0 warnings. The user chose that deleting a tag closes the gap in the numbers.
- **Files changed:** engine/ecs (query.hpp, World, SystemContext), engine/physics (layer_collisions.hpp), engine/game (layer_collisions_json, game_manifest), engine/scene (label_removal), editor (project_labels, project_paths, undo_history, build_controller, main), player.
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1222/1222 (18 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-2.16 (default tags).
- **Traps:** a script that writes a tag as a number (`TagId{4}`) isn't updated when an earlier tag is deleted. `ProjectLabels` refuses during Play mode and when any scene file can't be read. A query with a tag or layer filter needs EntityInfoComponent declared. `with`, `without` and `includeDisabled` of the query design aren't built.
- **Records:** HND-219.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:45 to 20:53 UTC.

### HND-224.1 — US-2.16: built-in tags and layer that every project keeps
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #224 (US-2.16) on `feat/us-2.16-default-tags`, stacked on US-2.10, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.2.81: Untagged, Obstacle and Default are in every project, so checks that rely on them work.
- **Result:** Done, awaiting review. 1225/1225 tests pass on Linux, 0 warnings. A new project already had the three tags and the Default layer.
- **Files changed:** engine/ecs (tag_id.hpp), editor (project_labels, project_paths, entity_creation).
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1225/1225 (3 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-2.9 (system groups and ordering), which looks mostly built.
- **Traps:** a tag list without Untagged and Obstacle at places 0 and 1 is read as damaged and replaced by the new-project list. The Tags and Layers tab (US-36.7) should call `layerNameProblem()` before it names a slot.
- **Records:** HND-224.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:53 to 20:56 UTC.

### HND-218.1 — US-2.9: cycle report names only the systems in the cycle, order rules tested
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #218 (US-2.9) on `feat/us-2.9-system-groups`, stacked on US-2.16, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.2.49 to 2.53: groups, before/after rules, the manual order and turning groups off.
- **Result:** Done on the engine side, awaiting review. 1229/1229 tests pass on Linux, 0 warnings. US-2.3 had built nearly all of it; the cycle report could name a system that was only between two cycles.
- **Files changed:** engine/ecs (system_scheduler.cpp), tests (system_order_test).
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1229/1229 (4 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-4.3 (camera selection).
- **Traps:** the Systems panel, where the user reorders and disables, is a later story.
- **Records:** HND-218.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:56 to 20:57 UTC.

### HND-260.1 — US-4.3: camera choice and its messages per run
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #260 (US-4.3) on `feat/us-4.3-camera-selection`, stacked on US-2.9, in a cloud copy. The issue belongs to Elifnur Özçelik; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.4.12 to 4.18: a clear rule for which camera is used, with messages that explain it.
- **Result:** Done, awaiting review. 1235/1235 tests pass on Linux, 0 warnings. US-4.2 had built the choice itself; "No active camera" was logged once per program start, also in Edit mode, and now once per run.
- **Files changed:** engine/rendering (game_camera, camera_view), engine/rendering-raylib (sprite_renderer), engine/ecs (World::runCount).
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1235/1235 (6 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-4.5 to US-4.7 (view transform, retained follow position, lost targets).
- **Traps:** when the target is lost the view goes back to the camera's authored position until US-4.6 retains the followed one. The window-size and VSync parts of srs.fr.4.18 rest on US-1.3 and US-20.1.
- **Records:** HND-260.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T20:57 to 21:00 UTC.

### HND-262.1 — US-4.5: follow then bounds in a run, authored view in Edit mode
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #262 (US-4.5) on `feat/us-4.5-view-transform`, stacked on US-4.3, in a cloud copy. The issue belongs to Elifnur Özçelik; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.4.25 and 4.26: following changes only what is seen.
- **Result:** Done, awaiting review. 1237/1237 tests pass on Linux, 0 warnings. US-4.2 built the view transform and US-20.1 the Edit mode view; these tests hold both through `GameCamera`.
- **Files changed:** tests (rendering/game_camera_test).
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1237/1237 (2 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-4.6 (the view stays at the last followed position).
- **Traps:** the start position while the follow target is lost comes with US-4.6 and US-4.7.
- **Records:** HND-262.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:00 to 21:01 UTC.

### HND-263.1 — US-4.6: the view stays where the camera last followed
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #263 (US-4.6) on `feat/us-4.6-retained-follow-position`, stacked on US-4.5, in a cloud copy. The issue belongs to Elifnur Özçelik; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.4.27: the view doesn't jump back to the authored start when the target goes away.
- **Result:** Done, awaiting review. 1240/1240 tests pass on Linux, 0 warnings.
- **Files changed:** engine/rendering (game_camera, camera_view).
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1240/1240 (3 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-4.7 (a target that was destroyed).
- **Traps:** the Engine empties the reference when the target is destroyed, so a destroyed target still looks like no target until US-4.7. What is retained is the view after its bounds were applied.
- **Records:** HND-263.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:01 to 21:04 UTC.

### HND-264.1 — US-4.7: a destroyed follow target counts as lost
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #264 (US-4.7) on `feat/us-4.7-lost-follow-targets`, stacked on US-4.6, in a cloud copy. The issue belongs to Elifnur Özçelik; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** srs.fr.4.28: the view stays put when the target is destroyed.
- **Result:** Done, awaiting review. 1243/1243 tests pass on Linux, 0 warnings.
- **Files changed:** engine/ecs (world_observer, world), engine/rendering (game_camera, camera_view), engine/rendering-raylib, editor and player (main.cpp).
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1243/1243 (3 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-4.4 (audio).
- **Traps:** `IWorldObserver::onReferenceCleared` is new. A system that writes "empty" into a field the Engine already emptied can't be told apart from one that doesn't write, so that camera keeps counting as lost until its target is set to an entity.
- **Records:** HND-264.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:04 to 21:07 UTC.

### HND-367.1 — US-22.6: refuse invalid polygons in the Inspector
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #367 (US-22.6) on `feat/us-22.6-field-validity`, stacked on US-4.7, in a cloud copy. The issue belongs to Zeynep Ertürk; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** the Inspector refuses values the Engine cannot use (srs.fr.22.56 to 22.58)
- **Result:** The Inspector refuses a polygon edit that Box2D would not keep and names the vertex; accepted vertices are stored counter-clockwise. The Physics Adapter uses the same rule. A body with an invalid mass can't become dynamic. The other ranges were already there from US-22.3 and US-20.1.
- **Files changed:** `engine/physics-box2d/{polygon_rule.hpp,.cpp}`, `box2d_physics_adapter.cpp`, `editor/{field_editing,inspector_panel}`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1250/1250 (7 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-9.x brings Map Bounds and US-27.5 the "Sample every N ticks" field; their ranges go in with them.
- **Traps:** A polygon vertex past the count isn't checked: set the new vertex first, then raise the count. After a drag, don't read the final value back from the field: the vertices may have changed order.
- **Records:** HND-367.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:08 to 21:10 UTC.

### HND-358.1 — US-17.6: pin the gizmo with several entities selected
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #358 (US-17.6) on `feat/us-17.6-multi-entity-gizmo`, stacked on US-22.6, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** the gizmo treats a multi-selection predictably (srs.fr.17.29)
- **Result:** Two tests drive the rules of srs.fr.17.29 through the Scene view's mouse input. The behaviour itself was already there from US-19.2, US-17.1 and US-17.2, so no engine or editor code changed.
- **Files changed:** `tests/unit/editor/scene_edit_controller_test.cpp`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1252/1252 (2 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** nothing.
- **Traps:** The Rect tool resizes the last selected entity alone (DEC-84.1), also when its parent is selected.
- **Records:** HND-358.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:10 to 21:11 UTC.

### HND-267.1 — US-5.4: read and play input recordings
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #267 (US-5.4) on `feat/us-5.4-play-input-recordings`, stacked on US-17.6, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** a recorded session replays exactly, windowed and headless (srs.fr.5.11 to 5.15)
- **Result:** `readInputRecording` reads a recording that the Engine or a person wrote and refuses an invalid one naming the line. `RecordedInputSource` plays it as the run's input source. `playbackWarnings` names a different build, scene or seed. The sandbox's `--input-recording` now works.
- **Files changed:** `engine/core/{input_playback.hpp,.cpp}`, `input_recording`, `sandbox/src/main.cpp`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1261/1261 (9 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-5.5 releases held actions at the end of the recording; US-5.8 plays Incomplete ones. The hosts (US-7.x, US-29.x) put the warnings in the run's report and pass the file's hash.
- **Traps:** The recording's `source` line needs the content hash of srs.fr.7.18; `playedRecordingSource` takes it from the host, because the report's hash belongs to US-7.4.
- **Records:** HND-267.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:12 to 21:14 UTC.
