// The active camera and its view transform (US-4.2; srs.fr.4.6 to 4.8, 4.12, 4.15, 4.25).
#include <cstdint>
#include <optional>

#include <gtest/gtest.h>

#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/camera_view.hpp"
#include "engine/rendering/game_camera.hpp"
#include "engine/rendering/sprite_view.hpp"

namespace {

using engine::CameraComponent;
using engine::Entity;
using engine::EntityId;
using engine::PositionComponent;
using engine::Vec2;
using engine::World;
using engine::rendering::CameraFollow;
using engine::rendering::cameraView;
using engine::rendering::clampToBounds;
using engine::rendering::findActiveCamera;
using engine::rendering::SceneOrder;
using engine::rendering::ViewTransform;

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = [] {
        engine::TypeRegistry r;
        engine::registerCoreComponents(r);
        engine::registerRenderComponents(r);
        r.finalize();
        return r;
    }();
    return registry;
}

// 800 x 640 pixels show 25 m x 20 m at zoom 1 (32 px/m).
const Vec2 viewport{800.0f, 640.0f};

Entity at(World& world, std::uint64_t id, Vec2 position) {
    const Entity e = world.createEntity(EntityId{id});
    world.add(e, PositionComponent{position.x, position.y, 0.0f, 1.0f, 1.0f});
    return e;
}

Entity camera(World& world, std::uint64_t id, Vec2 position, CameraComponent settings = {}) {
    const Entity e = at(world, id, position);
    world.add(e, settings);
    return e;
}

std::uint64_t idOf(const World& world, std::optional<Entity> e) {
    return e ? static_cast<std::uint64_t>(world.idOf(*e)) : 0;
}

} // namespace

// srs.fr.4.12: the first enabled Camera on an enabled entity in Hierarchy order; a disabled
// entity or a disabled Camera component is skipped, so the next one takes over (srs.fr.4.14).
TEST(CameraView, FindActiveCamera_DisabledCameras_PicksFirstEnabledInHierarchyOrder) {
    World world{types()};
    const Entity first = camera(world, 1, Vec2{});
    const Entity second = camera(world, 2, Vec2{});
    const Entity parent = at(world, 3, Vec2{});
    world.setParent(camera(world, 9, Vec2{}), parent);

    EXPECT_EQ(idOf(world, findActiveCamera(world, SceneOrder{})), 1U);
    world.setEnabled(first, false);
    EXPECT_EQ(idOf(world, findActiveCamera(world, SceneOrder{})), 2U);
    world.setComponentEnabled<CameraComponent>(second, false);
    EXPECT_EQ(idOf(world, findActiveCamera(world, SceneOrder{})), 9U);
}

// srs.fr.4.12: the active scene is searched before the persistent entities and other scenes.
TEST(CameraView, FindActiveCamera_SeveralScenes_PrefersActiveThenPersistentThenLoadOrder) {
    World world{types()};
    const engine::AssetId active = engine::assetIdFromName("Active.scene");
    const engine::AssetId other = engine::assetIdFromName("Other.scene");
    const Entity inOther = camera(world, 1, Vec2{});
    world.get<engine::EntityInfoComponent>(inOther).sourceScene = other;
    const Entity persistent = camera(world, 2, Vec2{});
    world.get<engine::EntityInfoComponent>(persistent).sourceScene = other;
    const Entity inActive = camera(world, 3, Vec2{});
    world.get<engine::EntityInfoComponent>(inActive).sourceScene = active;
    const SceneOrder order{{active, other}, {EntityId{2}}};

    EXPECT_EQ(idOf(world, findActiveCamera(world, order)), 3U);
    world.setEnabled(inActive, false);
    EXPECT_EQ(idOf(world, findActiveCamera(world, order)), 2U);
    world.setEnabled(persistent, false);
    EXPECT_EQ(idOf(world, findActiveCamera(world, order)), 1U);
}

// srs.fr.4.15: no eligible camera gives the default view at (0, 0) and zoom 1.
TEST(CameraView, GameCamera_NoCamera_GivesDefaultView) {
    World world{types()};
    at(world, 1, Vec2{5.0f, 5.0f});

    const engine::rendering::ActiveView view =
        engine::rendering::GameCamera{}.frame(world, SceneOrder{}, viewport, CameraFollow::On);

    EXPECT_FALSE(view.camera.has_value());
    EXPECT_EQ(view.view, ViewTransform{});
}

// srs.fr.4.25: the view starts at the camera's world position (through its parents) with its
// zoom; a zoom that is not above 0 counts as 1.
TEST(CameraView, CameraView_ChildCamera_StartsAtItsWorldPositionWithItsZoom) {
    World world{types()};
    const Entity parent = at(world, 1, Vec2{10.0f, 2.0f});
    const Entity cam = camera(world, 2, Vec2{1.0f, 1.0f}, CameraComponent{3.0f});
    world.setParent(cam, parent);

    const ViewTransform view = cameraView(world, cam, viewport, CameraFollow::On);
    EXPECT_FLOAT_EQ(view.centerMeters.x, 11.0f);
    EXPECT_FLOAT_EQ(view.centerMeters.y, 3.0f);
    EXPECT_FLOAT_EQ(view.zoom, 3.0f);

    world.get<CameraComponent>(cam).zoom = 0.0f;
    EXPECT_FLOAT_EQ(cameraView(world, cam, viewport, CameraFollow::On).zoom, 1.0f);
}

// srs.fr.4.7, 4.26: with follow on, the view is at the target's world position; with follow off
// (the Game view in Edit mode) it stays at the camera's authored position.
TEST(CameraView, CameraView_FollowTarget_FollowsOnlyWhenFollowIsOn) {
    World world{types()};
    const Entity player = at(world, 1, Vec2{7.0f, -4.0f});
    CameraComponent settings;
    settings.followTarget = world.idOf(player);
    const Entity cam = camera(world, 2, Vec2{1.0f, 1.0f}, settings);

    EXPECT_EQ(cameraView(world, cam, viewport, CameraFollow::On).centerMeters, (Vec2{7.0f, -4.0f}));
    EXPECT_EQ(cameraView(world, cam, viewport, CameraFollow::Off).centerMeters, (Vec2{1.0f, 1.0f}));
}

// A follow target that is disabled or no longer exists leaves the view at the camera's position
// (srs.fr.4.16 adds the retained position later, US-4.6/4.7).
TEST(CameraView, CameraView_LostFollowTarget_StaysAtCameraPosition) {
    World world{types()};
    const Entity player = at(world, 1, Vec2{7.0f, -4.0f});
    CameraComponent settings;
    settings.followTarget = world.idOf(player);
    const Entity cam = camera(world, 2, Vec2{1.0f, 1.0f}, settings);
    world.setEnabled(player, false);

    EXPECT_EQ(cameraView(world, cam, viewport, CameraFollow::On).centerMeters, (Vec2{1.0f, 1.0f}));

    world.get<CameraComponent>(cam).followTarget = EntityId{99};
    EXPECT_EQ(cameraView(world, cam, viewport, CameraFollow::On).centerMeters, (Vec2{1.0f, 1.0f}));
}

// srs.fr.4.8: bounds keep the visible area inside them; along an axis where the visible area is
// larger than the bounds, the view is centred on the bounds.
TEST(CameraView, ClampToBounds_VisibleAreaInsideOrLarger_ClampsOrCentres) {
    const Vec2 visible{10.0f, 8.0f};
    // Inside: unchanged.
    EXPECT_EQ(clampToBounds(Vec2{0.0f, 0.0f}, visible, Vec2{-50.0f, -50.0f}, Vec2{50.0f, 50.0f}),
              (Vec2{0.0f, 0.0f}));
    // Past the right and top edges: pulled back by half the visible size.
    EXPECT_EQ(clampToBounds(Vec2{49.0f, 49.0f}, visible, Vec2{-50.0f, -50.0f}, Vec2{50.0f, 50.0f}),
              (Vec2{45.0f, 46.0f}));
    // Bounds narrower than the visible width but taller than its height.
    EXPECT_EQ(clampToBounds(Vec2{3.0f, -20.0f}, visible, Vec2{0.0f, -10.0f}, Vec2{6.0f, 10.0f}),
              (Vec2{3.0f, -6.0f}));
    EXPECT_EQ(clampToBounds(Vec2{-9.0f, 0.0f}, visible, Vec2{0.0f, -10.0f}, Vec2{6.0f, 10.0f}).x,
              3.0f);
}

// srs.fr.4.7, then 4.8: follow first, then bounds, with the visible size from the zoom.
TEST(CameraView, CameraView_FollowAndBounds_ClampsTheFollowedPosition) {
    World world{types()};
    const Entity player = at(world, 1, Vec2{100.0f, 0.0f});
    CameraComponent settings;
    settings.zoom = 2.0f; // 800 x 640 px show 12.5 m x 10 m
    settings.followTarget = world.idOf(player);
    settings.hasBounds = true;
    settings.boundsMin = Vec2{0.0f, 0.0f};
    settings.boundsMax = Vec2{50.0f, 20.0f};
    const Entity cam = camera(world, 2, Vec2{}, settings);

    const ViewTransform view = cameraView(world, cam, viewport, CameraFollow::On);
    EXPECT_FLOAT_EQ(view.centerMeters.x, 50.0f - 6.25f);
    EXPECT_FLOAT_EQ(view.centerMeters.y, 5.0f);
}

// srs.fr.4.6: a sprite is drawn through the view: the view's centre is the screen's centre and the
// zoom magnifies positions and sizes.
TEST(CameraView, ToScreen_ThroughView_CentresOnViewAndMagnifies) {
    engine::rendering::SpriteDraw draw;
    draw.transform.position = Vec2{12.0f, 5.0f};
    const ViewTransform view{Vec2{10.0f, 5.0f}, 2.0f};

    const engine::rendering::ScreenSprite s =
        engine::rendering::toScreen(draw, Vec2{32.0f, 32.0f}, viewport, view);

    EXPECT_FLOAT_EQ(s.centerPixels.x, 400.0f + 2.0f * 32.0f * 2.0f);
    EXPECT_FLOAT_EQ(s.centerPixels.y, 320.0f);
    EXPECT_FLOAT_EQ(s.sizePixels.x, 64.0f);
    const Vec2 back = engine::rendering::screenToWorld(s.centerPixels, viewport, view);
    EXPECT_FLOAT_EQ(back.x, 12.0f);
    EXPECT_FLOAT_EQ(back.y, 5.0f);
}
