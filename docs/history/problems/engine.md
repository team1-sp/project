# Problems: Engine

**Append-only.** Scope: ECS, physics and the Physics Adapter, rendering, input, gameplay, telemetry, headless runs. How to use this folder: [README.md](README.md).

---

### PRB-001 — Raylib sprite shader shows edge artefacts: texture wrap defaults to repeat
- **Date:** 2026-10-12 (recorded from the benchmark spec; originally found by the team)
- **Reported by:** team via `shader-test/test-guideline.md`; recorded by claude-code/sonnet-5.5/012r
- **Area:** Rendering
- **Status:** Solved
- **Symptom:** The shared fragment shader samples slightly outside the 0–1 texture-coordinate range. With Raylib's default texture wrap mode (repeat), the sprite's edge samples pixels from the opposite side, giving visible artefacts and making output differ from OpenGL/SFML.
- **Context:** Shader benchmark; sprite `sample-sprite.png` (820×1054 RGBA); shader `sample-shader.frag` (wave, pulsing glow, CRT scanlines).
- **Root cause:** Raylib defaults to repeat wrap; the other implementations were set to clamp-to-edge. `[VERIFIED by spec statement; not re-run by the recording agent]`
- **Solution:** Set texture wrap to clamp-to-edge on both axes (`CLAMP_TO_EDGE` / Raylib `TEXTURE_WRAP_CLAMP`) so all three implementations match.
- **How verified:** Side-by-side comparison with the OpenGL baseline (benchmark protocol).
- **Prevention:** The wrap mode is a mandatory line in the shared scene specification (`testing/benchmark-protocol.md`). Apply the same check to any new sprite/shader path in the engine's rendering layer.
- **Keywords:** raylib, texture wrap, repeat, CLAMP_TO_EDGE, sprite edge artefact, shader sampling outside 0-1, fragTexCoord
- **Related:** TASK-001, DEC-012
- **Occurrences:** —

---

### PRB-475.1 — Everything in a window is blurred on a macOS Retina display
- **Date:** 2026-12-14
- **Reported by:** Arda Sarıtaş, recorded by claude-code/opus-5.5
- **Area:** Rendering
- **Status:** Solved
- **Symptom:** text, icons and sprites in the Editor and the sandbox programs look soft on a Retina display. raylib logs the same screen and render size:

  ```
  INFO:     > Screen size:  1280 x 720
  INFO:     > Render size:  1280 x 720
  ```
- **Context:** macOS, Apple M2 Pro, built-in 3024 × 1964 display, raylib 6.2, `macos-debug`, `main` at 5d9092f.
- **Root cause:** `RaylibWindow::open()` did not set `FLAG_WINDOW_HIGHDPI`. Without it raylib turns GLFW's `GLFW_SCALE_FRAMEBUFFER` off, so macOS stretches an image rendered at the window's size in points.
- **Solution:** `SetConfigFlags(FLAG_WINDOW_HIGHDPI)` before `InitWindow()`, on macOS only. On Windows and X11 the flag makes raylib resize the window by the display's scale, while `SetWindowSize()` and the saved placement (DEC-201.4) do not take that scale into account, so it needs its own change and test there.
- **How verified:** the log shows `Render size: 2560 x 1440` for a 1280 × 720 window; by hand in the Editor: sharp text, menus, picking and dragging an entity in the Scene view, the Game view, fullscreen and back, reopening at a saved size; `camera_demo` fills its window.
- **Prevention:** none automated: it needs a window and a Retina display. Check the two sizes in raylib's log.
- **Keywords:** blurry, blurred, Retina, HiDPI, high-DPI, FLAG_WINDOW_HIGHDPI, GLFW_SCALE_FRAMEBUFFER, Render size, Screen size, macOS
- **Related:** #475, DEC-201.3, DEC-201.4, srs.fr.20.2
- **Occurrences:**
