# Handoff Log

**Append-only. Newest entry at the bottom.** Never edit earlier entries; add a correcting entry instead. The one exception is the one-time effort backfill: adding the **Effort:** line to an earlier entry ([../playbooks/record-effort.md](../playbooks/record-effort.md), DEC-204.1). Template: [../templates/handoff.md](../templates/handoff.md). Read the last ~5 entries at session start. This file keeps only the newest entries: older ones are moved, unchanged, to [../../history/handoff-archive/](../../history/handoff-archive/) by `tools/rotate_handoffs.py` (DEC-152.1), which you run when `tools/check_ids.py` says the file holds more than 15 entries.

---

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

### HND-268.1 — US-5.5: release held actions when a played recording ends
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #268 (US-5.5) on `feat/us-5.5-recording-end`, stacked on US-5.4, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** recordings have a clear end and survive interruptions (srs.fr.5.16 to 5.21)
- **Result:** A played recording ends at its length: that tick releases every held action, the playing run's own recording stores it, and later ticks get no input. `RecordedInputSource::endedAt()` gives the tick for the run's report. Writing the header, the 60-tick flush and the write failure were already there from US-5.1.
- **Files changed:** `engine/core/{input_playback.hpp,.cpp}`, `sandbox/src/main.cpp`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1263/1263 (2 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-5.8 recovers Incomplete recordings. The Editor's label "Incomplete" and the toast "Input recording failed at tick N" need the Editor to record Play mode and list its recordings (US-29.3, US-7.2's run numbers).
- **Traps:** The release happens in the tick equal to the length, so a run that stops exactly at the length never releases; that is what srs.fr.5.16 says.
- **Records:** HND-268.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:14 to 21:15 UTC.

### HND-271.1 — US-5.8: recover interrupted input recordings
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #271 (US-5.8) on `feat/us-5.8-recover-recordings`, stacked on US-5.5, in a cloud copy. The issue belongs to Arda Karabulut; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** an interrupted recording plays up to the point it was safely written (srs.fr.5.27, 5.20)
- **Result:** A recording whose run had no normal end is read up to its last complete marker. The marker gives the length, only that part is checked, and the file isn't changed. A warning states how many entries were ignored.
- **Files changed:** `engine/core/{input_playback.hpp,.cpp}`, `sandbox/src/main.cpp`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1268/1268 (5 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** the label Incomplete in the Editor's run list comes with US-29.3.
- **Traps:** A last line without its line end is never trusted: "executed 12" can be the start of "executed 120".
- **Records:** HND-271.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:15 to 21:16 UTC.

### HND-359.1 — US-18.3: add the Hierarchy's eye, lock, badge and camera icons
- **Date:** 2026-12-23
- **Agent:** claude-code/opus-5.6/teammate-stories-stack
- **Work:** #359 (US-18.3) on `feat/us-18.3-hierarchy-row-icons`, stacked on US-5.8, in a cloud copy. The issue belongs to Elifnur Özçelik; Işık Dönger asked for teammates' fully defined stories to be built (2026-12-23).
- **Goal:** control what the Scene view shows and notice problems from the tree (srs.fr.18.12 to 18.16)
- **Result:** A row's eye icon hides its entity in the Scene view and its lock icon keeps the Scene view from selecting it. A red badge names what is wrong with the entity, and a click on it shows the same lines at the top of the Inspector. The active camera's follow target has a camera icon.
- **Files changed:** `editor/{scene_view_marks,entity_problems,hierarchy_panel,main_window_view,scene_view}`, `engine/rendering-raylib/{sprite,scene_view}_renderer`
- **Verified (Linux, GCC 13, raylib on, `ENGINE_WARNINGS_AS_ERRORS=ON`):** builds with no warnings; `ctest` 1273/1273 (5 new); clang-format 19.1.7, check_ids, check_requirements, check_md_links, check_includes, check_boot pass.
- **Not verified:** Windows and macOS (CI).
- **Repo state:** committed and pushed.
- **Next:** US-36.5 adds Missing entity references to `entityProblems()` (srs.fr.36.75), which don't exist as a state yet.
- **Traps:** A row is one ImGui item over its whole width with AllowOverlap, so its icon buttons are drawn after the drag target and the context menu, which use the row as the last item.
- **Records:** HND-359.1; no decision entry, the requirements fix the behaviour.
- **Effort:** agent 0.1 h; total 0.1 h; human 0.0 h (total − agent; no question was open); tokens not available (cloud session, no transcript for session_effort.py); estimated from the thread's timestamps, 2026-12-23T21:16 to 21:23 UTC.
