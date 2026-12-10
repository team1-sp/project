#pragma once

// A sample project script (US-2.7): a component and a gameplay system that move an entity
// between the left and right edges of the screen, turning around at each edge.

#include <string_view>

#include "engine/ecs/system.hpp"

// Moves the entity left and right across the main camera's view.
struct EdgePatrolComponent {
    static constexpr std::string_view typeName = "EdgePatrol";
    float speedMetersPerSecond = 4.0f;
    // 1 moves right, -1 moves left; the system turns it around at an edge.
    float direction = 1.0f;
    // Half the width the camera shows at zoom 1: a 1280-pixel-wide view at 32 pixels per meter.
    float halfViewWidthMeters = 20.0f;
    // How far inside the edge the entity turns, so it stays fully on screen.
    float marginMeters = 0.5f;
};

// Moves every EdgePatrol entity by its speed each tick and turns it around at the screen edges,
// which come from the Camera entity's position and zoom.
class EdgePatrolSystem final : public engine::ISystem {
public:
    void describe(engine::SystemDescription& d) const override;
    void update(engine::SystemContext& ctx) override;
};
