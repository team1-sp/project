// The Scene view's pan, zoom, overlay and helper lines (US-19.1; srs.fr.19.1 to 19.6).
#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include <gtest/gtest.h>

#include "editor/scene_view.hpp"
#include "editor/scene_view_camera.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"
#include "engine/rendering/sprite_view.hpp"

namespace {

using editor::SceneViewCamera;
using editor::SceneViewInput;
using editor::SceneViewModel;
using engine::Vec2;
using engine::World;
using engine::rendering::SceneOrder;
using engine::rendering::WorldLine;

constexpr Vec2 canvas{800.0F, 600.0F};
constexpr Vec2 middleOfCanvas{400.0F, 300.0F};

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = [] {
        engine::TypeRegistry r;
        engine::registerCoreComponents(r);
        engine::registerPhysicsComponents(r);
        engine::registerRenderComponents(r);
        r.finalize();
        return r;
    }();
    return registry;
}

SceneViewInput over(Vec2 mouse) {
    SceneViewInput input;
    input.canvasPixels = canvas;
    input.mousePixels = mouse;
    input.hovered = true;
    return input;
}

// Presses `button`, moves the mouse from `from` to `to` and releases, over the canvas.
template <typename SetButton>
void drag(SceneViewModel& model, Vec2 from, Vec2 to, SetButton setButton) {
    SceneViewInput input = over(from);
    model.update(input); // the button is still up
    setButton(input, true);
    model.update(input);
    input.mousePixels = to;
    model.update(input);
    setButton(input, false);
    model.update(input);
}

void expectNear(Vec2 actual, Vec2 expected) {
    EXPECT_NEAR(actual.x, expected.x, 1e-4F);
    EXPECT_NEAR(actual.y, expected.y, 1e-4F);
}

bool hasLine(const std::vector<WorldLine>& lines, Vec2 from, Vec2 to) {
    const auto near = [](Vec2 a, Vec2 b) {
        return std::fabs(a.x - b.x) < 1e-4F && std::fabs(a.y - b.y) < 1e-4F;
    };
    return std::any_of(lines.begin(), lines.end(), [&](const WorldLine& line) {
        return near(line.fromMeters, from) && near(line.toMeters, to);
    });
}

} // namespace

// srs.fr.19.2: a middle drag of 32 px right and 64 px down at zoom 1 moves the view 1 m left and
// 2 m up, so the world follows the mouse.
TEST(SceneViewModel, MiddleDrag_Pans) {
    SceneViewCamera camera;
    SceneViewModel model(camera);
    drag(model, middleOfCanvas, Vec2{432.0F, 364.0F},
         [](SceneViewInput& in, bool down) { in.middleDown = down; });
    expectNear(camera.center(), Vec2{-1.0F, 2.0F});
    EXPECT_FALSE(model.panning());
}

// srs.fr.19.2: Alt with the left button pans too, at the current zoom.
TEST(SceneViewModel, AltLeftDrag_Pans) {
    SceneViewCamera camera;
    camera.setZoom(2.0F);
    SceneViewModel model(camera);
    drag(model, middleOfCanvas, Vec2{464.0F, 300.0F}, [](SceneViewInput& in, bool down) {
        in.leftDown = down;
        in.altDown = true;
    });
    expectNear(camera.center(), Vec2{-1.0F, 0.0F});
}

// srs.fr.19.3: with the Hand tool active the left button pans; without it or Alt it does not.
TEST(SceneViewModel, LeftDrag_PansOnlyWithTheHandTool) {
    SceneViewCamera camera;
    SceneViewModel model(camera);
    drag(model, middleOfCanvas, Vec2{432.0F, 300.0F},
         [](SceneViewInput& in, bool down) { in.leftDown = down; });
    expectNear(camera.center(), Vec2{0.0F, 0.0F});

    drag(model, middleOfCanvas, Vec2{432.0F, 300.0F}, [](SceneViewInput& in, bool down) {
        in.leftDown = down;
        in.handTool = true;
    });
    expectNear(camera.center(), Vec2{-1.0F, 0.0F});
}

// A pan starts only over the canvas, and one that started there follows the mouse outside it.
TEST(SceneViewModel, Pan_StartsOverTheCanvasAndFollowsOutsideIt) {
    SceneViewCamera camera;
    SceneViewModel model(camera);
    SceneViewInput input = over(middleOfCanvas);
    input.hovered = false;
    model.update(input);
    input.middleDown = true;
    model.update(input);
    EXPECT_FALSE(model.panning());

    // Held down before reaching the canvas: no pan either.
    input.hovered = true;
    model.update(input);
    EXPECT_FALSE(model.panning());

    input.middleDown = false;
    model.update(input);
    input.middleDown = true;
    model.update(input);
    EXPECT_TRUE(model.panning());
    input.hovered = false;
    input.mousePixels = Vec2{-200.0F, 300.0F}; // 600 px left, outside the canvas
    model.update(input);
    expectNear(camera.center(), Vec2{600.0F / 32.0F, 0.0F});
}

// srs.fr.19.4: the wheel zooms about the cursor, which keeps the same world point under it.
TEST(SceneViewModel, Wheel_ZoomsAboutTheCursor) {
    SceneViewCamera camera;
    camera.setCenter(Vec2{3.0F, -1.0F});
    SceneViewModel model(camera);
    const Vec2 mouse{600.0F, 150.0F};
    const Vec2 before = engine::rendering::screenToWorld(mouse, canvas, model.view());

    SceneViewInput input = over(mouse);
    input.wheel = 1.0F;
    model.update(input);
    EXPECT_FLOAT_EQ(camera.zoom(), SceneViewModel::wheelZoomStep);
    expectNear(engine::rendering::screenToWorld(mouse, canvas, model.view()), before);
    EXPECT_EQ(model.zoomLabel(), "120 %");

    input.wheel = -2.0F;
    model.update(input);
    EXPECT_NEAR(camera.zoom(), 1.0F / SceneViewModel::wheelZoomStep, 1e-5F);
    expectNear(engine::rendering::screenToWorld(mouse, canvas, model.view()), before);
}

// srs.fr.19.4: the zoom stays from 10 % to 1000 %, and the wheel does nothing off the canvas.
TEST(SceneViewModel, Wheel_StaysWithinTheLimitsAndOnTheCanvas) {
    SceneViewCamera camera;
    SceneViewModel model(camera);
    SceneViewInput input = over(middleOfCanvas);
    input.wheel = 100.0F;
    model.update(input);
    EXPECT_FLOAT_EQ(camera.zoom(), SceneViewModel::maxZoom);
    EXPECT_EQ(model.zoomLabel(), "1000 %");
    input.wheel = -100.0F;
    model.update(input);
    EXPECT_FLOAT_EQ(camera.zoom(), SceneViewModel::minZoom);
    EXPECT_EQ(model.zoomLabel(), "10 %");

    input.hovered = false;
    input.wheel = 1.0F;
    model.update(input);
    EXPECT_FLOAT_EQ(camera.zoom(), SceneViewModel::minZoom);
}

// srs.fr.19.5: the reset goes back to 100 % and keeps the centre.
TEST(SceneViewModel, ResetZoom_KeepsTheCentre) {
    SceneViewCamera camera;
    camera.setCenter(Vec2{5.0F, 7.0F});
    camera.setZoom(3.5F);
    SceneViewModel model(camera);
    model.resetZoom();
    EXPECT_FLOAT_EQ(camera.zoom(), 1.0F);
    expectNear(camera.center(), Vec2{5.0F, 7.0F});
    EXPECT_EQ(model.zoomLabel(), "100 %");
}

// srs.fr.19.6: the world point under the mouse, only while it is over the canvas.
TEST(SceneViewModel, Cursor_GivesTheWorldPointUnderTheMouse) {
    SceneViewCamera camera;
    camera.setCenter(Vec2{10.0F, 0.0F});
    SceneViewModel model(camera);
    model.update(over(Vec2{432.0F, 236.0F}));
    ASSERT_TRUE(model.cursorWorld().has_value());
    expectNear(*model.cursorWorld(), Vec2{11.0F, 2.0F});
    EXPECT_EQ(editor::cursorLabel(*model.cursorWorld()), "X 11.00  Y 2.00");
    EXPECT_EQ(editor::cursorLabel(Vec2{-0.001F, -3.256F}), "X 0.00  Y -3.26");

    SceneViewInput away = over(Vec2{432.0F, 236.0F});
    away.hovered = false;
    model.update(away);
    EXPECT_FALSE(model.cursorWorld().has_value());
}

// srs.fr.19.1: one line per meter over the visible area, the origin lines in the axis colour.
TEST(SceneViewGrid, OneLinePerMeterAcrossTheCanvas) {
    // 64 px by 32 px at zoom 1 shows x from -1 to 1 and y from -0.5 to 0.5.
    const std::vector<WorldLine> lines = editor::gridLines({}, Vec2{64.0F, 32.0F});
    ASSERT_EQ(lines.size(), 4U); // x = -1, 0, 1 and y = 0
    EXPECT_TRUE(hasLine(lines, Vec2{-1.0F, -0.5F}, Vec2{-1.0F, 0.5F}));
    EXPECT_TRUE(hasLine(lines, Vec2{-1.0F, 0.0F}, Vec2{1.0F, 0.0F}));
    const auto axes = std::count_if(lines.begin(), lines.end(), [](const WorldLine& l) {
        return l.rgba == editor::sceneViewColor::axis;
    });
    EXPECT_EQ(axes, 2);
}

// srs.fr.19.1: zoomed out, the lines thin out in steps of 1, 2 and 5 times a power of ten.
TEST(SceneViewGrid, ThinsOutToEverySecondMeterAtHalfZoom) {
    // At 50 % a meter is 16 px, below the 20 px minimum, so the step becomes 2 m (32 px).
    const std::vector<WorldLine> lines = editor::gridLines({Vec2{}, 0.5F}, Vec2{160.0F, 16.0F});
    // 160 px is 10 m wide: x = -4, -2, 0, 2, 4, and y = 0 only.
    EXPECT_EQ(lines.size(), 6U);
    EXPECT_TRUE(hasLine(lines, Vec2{-4.0F, -0.5F}, Vec2{-4.0F, 0.5F}));
    EXPECT_FALSE(hasLine(lines, Vec2{-3.0F, -0.5F}, Vec2{-3.0F, 0.5F}));
}

TEST(SceneViewGrid, ThinsOutToEveryFifthMeterAtQuarterZoom) {
    // At 25 % 2 m is 16 px, still below 20 px, so the step becomes 5 m (40 px).
    const std::vector<WorldLine> lines = editor::gridLines({Vec2{}, 0.25F}, Vec2{160.0F, 16.0F});
    // 160 px is 20 m wide: x = -10, -5, 0, 5, 10, and y = 0 only.
    EXPECT_EQ(lines.size(), 6U);
    EXPECT_TRUE(hasLine(lines, Vec2{-10.0F, -1.0F}, Vec2{-10.0F, 1.0F}));
}

TEST(SceneViewGrid, ThinsOutWhenZoomedOut) {
    // At 10 % a meter is 3.2 px and 5 m is 16 px, below the 20 px minimum, so the step is 10 m.
    const std::vector<WorldLine> lines = editor::gridLines({Vec2{}, 0.1F}, Vec2{320.0F, 32.0F});
    // 320 px is 100 m wide: x from -50 to 50 in steps of 10, and y = 0 only.
    EXPECT_EQ(lines.size(), 12U);
    EXPECT_TRUE(hasLine(lines, Vec2{-50.0F, -5.0F}, Vec2{-50.0F, 5.0F}));
    EXPECT_TRUE(editor::gridLines({}, Vec2{}).empty());
}

// srs.fr.19.13: the grid follows the step field, and thins out from that step.
TEST(SceneViewGrid, FollowsTheGridStep) {
    // 64 px is 2 m wide at zoom 1; 2 m steps leave x = 0 only, 0.625 m steps x = -0.625 to 0.625.
    EXPECT_EQ(editor::gridLines({}, Vec2{64.0F, 32.0F}, 2.0F).size(), 2U);
    const std::vector<WorldLine> lines = editor::gridLines({}, Vec2{64.0F, 32.0F}, 0.625F);
    EXPECT_EQ(lines.size(), 4U);
    EXPECT_TRUE(hasLine(lines, Vec2{0.625F, -0.5F}, Vec2{0.625F, 0.5F}));
    // 0.25 m is 8 px, below 20 px; twice that still is, so every 5th line is left.
    EXPECT_TRUE(hasLine(editor::gridLines({}, Vec2{160.0F, 32.0F}, 0.25F), Vec2{1.25F, -0.5F},
                        Vec2{1.25F, 0.5F}));
    // The smallest and largest steps don't flood the canvas.
    EXPECT_LT(editor::gridLines({}, canvas, 1e-40F).size(), 100U);
    EXPECT_EQ(editor::gridLines({}, canvas, 3e38F).size(), 2U);
}

// srs.fr.19.1, srs.fr.3.40: a box's offset follows the signed scale and its size the absolute
// scale, then the entity's rotation and position.
TEST(SceneViewColliders, BoxFollowsTheWorldTransform) {
    World world{types()};
    const engine::Entity e = world.createEntity(engine::EntityId{1});
    world.add(
        e, engine::PositionComponent{10.0F, 0.0F, std::numbers::pi_v<float> / 2.0F, -2.0F, 1.0F});
    world.add(e, engine::BoxColliderComponent{1.0F, 1.0F, 1.0F, 0.0F});

    const std::vector<WorldLine> lines = editor::colliderOutlines(world, SceneOrder{});
    ASSERT_EQ(lines.size(), 4U);
    // Local centre (-2, 0), half size (1, 0.5); turned 90° it is (0, -2) from (10, 0).
    expectNear(lines[0].fromMeters, Vec2{10.5F, -3.0F}); // local (-3, -0.5)
    expectNear(lines[0].toMeters, Vec2{10.5F, -1.0F});   // local (-1, -0.5)
    EXPECT_EQ(lines[0].rgba, editor::sceneViewColor::collider);
    expectNear(lines[3].toMeters, lines[0].fromMeters); // the outline is closed
}

// srs.fr.19.1, srs.fr.3.40: a circle takes the larger absolute scale; a polygon its first
// `vertexCount` vertices with the signed scale.
TEST(SceneViewColliders, CircleAndPolygon) {
    World world{types()};
    const engine::Entity e = world.createEntity(engine::EntityId{1});
    world.add(e, engine::PositionComponent{0.0F, 0.0F, 0.0F, 1.0F, -3.0F});
    world.add(e, engine::CircleColliderComponent{0.5F});
    engine::PolygonColliderComponent triangle;
    triangle.vertexCount = 3;
    triangle.vertex0 = Vec2{0.0F, 0.0F};
    triangle.vertex1 = Vec2{1.0F, 0.0F};
    triangle.vertex2 = Vec2{0.0F, 1.0F};
    world.add(e, triangle);

    const std::vector<WorldLine> lines = editor::colliderOutlines(world, SceneOrder{});
    ASSERT_EQ(lines.size(), 32U + 3U);
    for (std::size_t i = 0; i < 32; ++i) {
        const Vec2 p = lines[i].fromMeters;
        EXPECT_NEAR(std::hypot(p.x, p.y), 1.5F, 1e-4F);
    }
    EXPECT_TRUE(hasLine(lines, Vec2{1.0F, 0.0F}, Vec2{0.0F, -3.0F}));
}

// Colliders of a disabled entity are not drawn; neither are polygons with too few vertices.
TEST(SceneViewColliders, LeavesOutDisabledAndInvalidShapes) {
    World world{types()};
    const engine::Entity off = world.createEntity(engine::EntityId{1});
    world.add(off, engine::PositionComponent{});
    world.add(off, engine::BoxColliderComponent{});
    world.setEnabled(off, false);
    const engine::Entity line = world.createEntity(engine::EntityId{2});
    world.add(line, engine::PositionComponent{});
    engine::PolygonColliderComponent two;
    two.vertexCount = 2;
    world.add(line, two);

    EXPECT_TRUE(editor::colliderOutlines(world, SceneOrder{}).empty());
}

// srs.fr.19.1: the bounds of each enabled Camera that has bounds.
TEST(SceneViewCameraBounds, OutlinesCamerasWithBounds) {
    World world{types()};
    const engine::Entity bounded = world.createEntity(engine::EntityId{1});
    world.add(bounded, engine::PositionComponent{});
    engine::CameraComponent camera;
    camera.hasBounds = true;
    camera.boundsMin = Vec2{-4.0F, -2.0F};
    camera.boundsMax = Vec2{4.0F, 2.0F};
    world.add(bounded, camera);
    const engine::Entity free = world.createEntity(engine::EntityId{2});
    world.add(free, engine::PositionComponent{});
    world.add(free, engine::CameraComponent{});

    const std::vector<WorldLine> lines = editor::cameraBoundsOutlines(world, SceneOrder{});
    ASSERT_EQ(lines.size(), 4U);
    EXPECT_TRUE(hasLine(lines, Vec2{-4.0F, -2.0F}, Vec2{4.0F, -2.0F}));
    EXPECT_TRUE(hasLine(lines, Vec2{4.0F, 2.0F}, Vec2{-4.0F, 2.0F}));
    EXPECT_EQ(lines[0].rgba, editor::sceneViewColor::cameraBounds);

    // srs.fr.18.12: a hidden entity's helpers are left out too.
    const editor::EntityFilter hidden = [](engine::EntityId id) {
        return id != engine::EntityId{1};
    };
    EXPECT_TRUE(editor::cameraBoundsOutlines(world, SceneOrder{}, hidden).empty());
    world.add(bounded, engine::BoxColliderComponent{});
    EXPECT_EQ(editor::colliderOutlines(world, SceneOrder{}).size(), 4U);
    EXPECT_TRUE(editor::colliderOutlines(world, SceneOrder{}, hidden).empty());

    world.setEnabled(bounded, false);
    EXPECT_TRUE(editor::cameraBoundsOutlines(world, SceneOrder{}).empty());
}
