#pragma once

#include <functional>
#include <string>
#include <vector>

#include "engine/core/frame_renderer.hpp"

namespace engine::rendering_raylib {

// Draws a few lines of text in a dark box in the top-left corner each render frame, over whatever
// was drawn before it. A development build of a game shows its stats overlay with it
// (srs.fr.28.5, DEC-109.1). It clears nothing, so it runs after the frame's other renderers.
class TextOverlayRenderer final : public IFrameRenderer {
public:
    // Called once per render frame for the lines to draw.
    using LineSource = std::function<std::vector<std::string>()>;

    explicit TextOverlayRenderer(LineSource lines);

    void renderFrame() override;

private:
    LineSource lines_;
};

} // namespace engine::rendering_raylib
