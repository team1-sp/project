#include "EdgePatrol.h"

#include "engine/core/tick_phase.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/scripting/script_api.hpp"

void EdgePatrolSystem::describe(engine::SystemDescription& d) const {
    d.name("EdgePatrol")
        .purpose("Moves EdgePatrol entities between the left and right screen edges.")
        .group("Patrol")
        .reads<engine::CameraComponent>()
        .writes<engine::PositionComponent, EdgePatrolComponent>();
}

void EdgePatrolSystem::update(engine::SystemContext& ctx) {
    // The screen's centre and zoom: the Camera entity's, or the origin at zoom 1 without one.
    float centreX = 0.0f;
    float zoom = 1.0f;
    ctx.each<const engine::CameraComponent, const engine::PositionComponent>(
        [&](const engine::CameraComponent& camera, const engine::PositionComponent& position) {
            centreX = position.xMeters;
            zoom = camera.zoom > 0.0f ? camera.zoom : 1.0f;
        });
    const auto step = static_cast<float>(engine::SystemContext::fixedDeltaSeconds());
    ctx.each<engine::PositionComponent, EdgePatrolComponent>(
        [&](engine::PositionComponent& position, EdgePatrolComponent& patrol) {
            const float halfWidth = patrol.halfViewWidthMeters / zoom - patrol.marginMeters;
            const float left = centreX - halfWidth;
            const float right = centreX + halfWidth;
            position.xMeters += patrol.direction * patrol.speedMetersPerSecond * step;
            if (position.xMeters >= right) {
                position.xMeters = right;
                patrol.direction = -1.0f;
            } else if (position.xMeters <= left) {
                position.xMeters = left;
                patrol.direction = 1.0f;
            }
        });
}

// Registers the component, its group and its system when the scripts library loads.
static const engine::scripting::ScriptRegistration edgePatrol{
    [](engine::scripting::ScriptRegistrar& r) {
        r.types()
            .component<EdgePatrolComponent>()
            .describe("Moves the entity left and right between the screen edges.")
            .field("speed", &EdgePatrolComponent::speedMetersPerSecond,
                   engine::Unit::MetersPerSecond, "How fast the entity moves")
            .field("direction", &EdgePatrolComponent::direction, engine::Unit::None,
                   "1 moves right, -1 moves left")
            .field("halfViewWidth", &EdgePatrolComponent::halfViewWidthMeters, engine::Unit::Meters,
                   "Half the width the camera shows at zoom 1")
            .field("margin", &EdgePatrolComponent::marginMeters, engine::Unit::Meters,
                   "How far inside the edge the entity turns");
        r.group("Patrol", engine::TickPhase::GameplayRules,
                "The sample's patrol movement (US-2.7).");
        r.system<EdgePatrolSystem>();
    }};
