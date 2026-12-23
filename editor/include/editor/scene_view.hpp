#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "editor/scene_view_camera.hpp"
#include "engine/core/vec2.hpp"
#include "engine/rendering/camera_view.hpp"
#include "engine/rendering/world_line.hpp"

namespace engine {
class World;
}

namespace engine::rendering {
struct SceneOrder;
}

namespace editor {

// One render frame's mouse and keyboard state over the Scene view's canvas (US-19.1), in the
// canvas's physical pixels: x to the right, y down, from its top-left corner.
struct SceneViewInput {
    engine::Vec2 canvasPixels{};
    engine::Vec2 mousePixels{};
    // The mouse is over the canvas and nothing covers it.
    bool hovered = false;
    bool leftDown = false;
    bool middleDown = false;
    bool altDown = false;
    // Mouse wheel notches this frame; positive turns away from the user and zooms in.
    float wheel = 0.0F;
    // The Hand tool is the active tool (srs.fr.17.1). US-17.1 sets it from the toolbar; until then
    // the Editor passes false (DEC-91.1).
    bool handTool = false;
};

// Pan, zoom and the overlay texts of the Scene view (US-19.1, srs.fr.19.2 to 19.6), without a
// window: the panel passes each frame's input and draws what the model gives back. The view is
// the SceneViewCamera, which the Hierarchy also moves (srs.fr.18.11); the model only changes it.
class SceneViewModel {
public:
    static constexpr float minZoom = 0.1F;  // 10 %
    static constexpr float maxZoom = 10.0F; // 1000 %
    // Each wheel notch multiplies or divides the zoom by this.
    static constexpr float wheelZoomStep = 1.2F;

    // `camera` must outlive the model.
    explicit SceneViewModel(SceneViewCamera& camera)
        : camera_(camera) {}

    // srs.fr.19.2 to 19.4, 19.6. A pan starts when, over the canvas, the middle button goes down,
    // or the left button goes down with Alt held or the Hand tool active; it follows the mouse
    // until that button is released, also outside the canvas. The wheel zooms over the canvas
    // only, keeping the world point under the cursor in place.
    void update(const SceneViewInput& input);

    [[nodiscard]] bool panning() const { return pan_.has_value(); }
    // srs.fr.19.5: back to 100 %, keeping the centre.
    void resetZoom() { camera_.setZoom(1.0F); }
    // srs.fr.19.4: the zoom as a whole percentage, such as "100 %".
    [[nodiscard]] std::string zoomLabel() const;
    // srs.fr.19.6: the world point under the mouse, while it is over the canvas.
    [[nodiscard]] std::optional<engine::Vec2> cursorWorld() const { return cursor_; }

    [[nodiscard]] engine::rendering::ViewTransform view() const {
        return {camera_.center(), camera_.zoom()};
    }

private:
    enum class PanButton { Left, Middle };
    struct Pan {
        PanButton button;
        engine::Vec2 lastMouse;
    };

    SceneViewCamera& camera_;
    std::optional<Pan> pan_;
    std::optional<engine::Vec2> cursor_;
    bool leftWasDown_ = false;
    bool middleWasDown_ = false;
};

// srs.fr.19.6: "X 1.25  Y -3.00", meters with two decimals.
[[nodiscard]] std::string cursorLabel(engine::Vec2 worldMeters);

// Which entities a helper is drawn for.
using EntityFilter = std::function<bool(engine::EntityId)>;

// The helper colours of srs.fr.19.1 (RGBA, red in the highest byte).
namespace sceneViewColor {
inline constexpr std::uint32_t grid = 0x80808050u;
inline constexpr std::uint32_t axis = 0xB0B0B0A0u;
inline constexpr std::uint32_t collider = 0x40E040FFu;
inline constexpr std::uint32_t cameraBounds = 0xE0E040FFu;
inline constexpr std::uint32_t velocity = 0x40C0FFFFu;
} // namespace sceneViewColor

// srs.fr.19.1: the grid lines that cross a canvas of `canvasPixels` seen through `view`, one per
// `stepMeters` (srs.fr.19.13); where they would lie closer than minGridSpacingPixels apart, only
// every 2nd, then 5th, 10th, 20th, 50th, 100th and so on is kept. The lines through the world
// origin use the axis colour. 20 px thins the grid from below 62.5 % zoom (a meter is 32 px at 100
// %).
inline constexpr float minGridSpacingPixels = 20.0F;
[[nodiscard]] std::vector<engine::rendering::WorldLine>
gridLines(const engine::rendering::ViewTransform& view, engine::Vec2 canvasPixels,
          float stepMeters = 1.0F);

// srs.fr.19.1: the outline of every box, circle and polygon collider of an enabled entity, where
// the Physics Adapter puts the shape (srs.fr.3.40): sizes and the radius follow the absolute world
// scale (a circle the larger axis), offsets and polygon vertices the signed scale, then the
// entity's world rotation and position. Disabled colliders and polygons with fewer than 3
// vertices are left out, and so are entities `shown` refuses (srs.fr.18.12); empty shows all. A
// circle is drawn with 32 segments.
[[nodiscard]] std::vector<engine::rendering::WorldLine>
colliderOutlines(const engine::World& world, const engine::rendering::SceneOrder& sceneOrder,
                 const EntityFilter& shown = {});

// srs.fr.19.1: the bounds rectangle (srs.fr.4.8) of every enabled Camera on an enabled entity that
// has bounds and that `shown` accepts.
[[nodiscard]] std::vector<engine::rendering::WorldLine>
cameraBoundsOutlines(const engine::World& world, const engine::rendering::SceneOrder& sceneOrder,
                     const EntityFilter& shown = {});

} // namespace editor
