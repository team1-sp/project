#pragma once

#include <memory>

#include "engine/rendering/camera_view.hpp"
#include "engine/rendering_raylib/sprite_renderer.hpp"

namespace engine::rendering_raylib {

// Draws the World into an offscreen image of any size and shows that image in a Dear ImGui window:
// the Editor's Game view (US-20.1, srs.fr.20.1 to 20.4). It draws with a SpriteRenderer, so the
// Game view shows exactly what a run's window shows (US-4.1, US-4.2). raylib stays inside this
// target (R-4); the Editor uses only these functions and imgui.h.
//
// Use it from the Dear ImGui frame of an ImGuiRenderer: render() draws the image before Dear
// ImGui draws its own lists, and drawImage() adds it to the current window's draw list. The
// image is created on first use and released in releaseGraphics(), which must run before the
// window closes.
class GameViewRenderer {
public:
    GameViewRenderer(const World& world, const rendering::ISpriteAssets& assets,
                     const rendering::SceneOrder& sceneOrder, ILogSink* log = nullptr,
                     SpriteRendererOptions options = {});
    ~GameViewRenderer();
    GameViewRenderer(const GameViewRenderer&) = delete;
    GameViewRenderer& operator=(const GameViewRenderer&) = delete;

    // Lets the game's camera tell a follow target that was destroyed from none (srs.fr.4.28);
    // `world` is the World it draws. Call once.
    void observe(World& world);

    // Draws the World into an image of `widthPixels` × `heightPixels` (each at least 1) through
    // the active camera, following its target or not (srs.fr.4.26). The image is recreated when
    // the size changes. Returns the sprites drawn, the Stats overlay's draw calls (srs.fr.20.7).
    int render(int widthPixels, int heightPixels, rendering::CameraFollow follow);

    // Adds the last rendered image to the current Dear ImGui window's draw list, stretched over
    // the screen rectangle from (x0, y0) to (x1, y1) and clipped to the window's clip rectangle.
    // Nothing is drawn before the first render().
    void drawImage(float x0, float y0, float x1, float y1) const;

    void releaseGraphics();

private:
    struct Target; // raylib types stay in the .cpp file

    SpriteRenderer sprites_;
    std::unique_ptr<Target> target_;
};

// What the Stats overlay needs to know about the window's display (srs.fr.20.7).
struct DisplayInfo {
    // The refresh rate of the monitor the main window is on; 0 when the driver does not tell.
    int monitorRefreshHertz = 0;
    // True when the window was opened with VSync. raylib cannot confirm that the driver honours
    // the request, so this reports the request.
    bool vsync = false;
};

// Asks the open window's display; all zero without a window.
[[nodiscard]] DisplayInfo displayInfo();

} // namespace engine::rendering_raylib
