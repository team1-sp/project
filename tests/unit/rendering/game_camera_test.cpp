// The camera of a run's view, frame by frame (US-4.3, US-4.5 to US-4.7; srs.fr.4.12 to
// 4.17, 4.25 to 4.28).
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/entity_id.hpp"
#include "engine/core/logging.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/camera_view.hpp"
#include "engine/rendering/game_camera.hpp"
#include "engine/rendering/scene_order.hpp"

namespace {

using engine::CameraComponent;
using engine::Entity;
using engine::EntityId;
using engine::LogSeverity;
using engine::Vec2;
using engine::World;
using engine::rendering::CameraFollow;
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

class Log final : public engine::ILogSink {
public:
    void write(engine::LogEntry entry) override { entries.push_back(std::move(entry)); }
    std::vector<engine::LogEntry> entries;
};

class GameCameraTest : public testing::Test {
protected:
    void SetUp() override { camera_.observe(world_); }

    Entity create(std::uint64_t id, const char* name, Vec2 position) {
        const Entity e = world_.createEntity(EntityId{id});
        EXPECT_TRUE(world_.get<engine::NameComponent>(e).name.assign(name));
        world_.add(e, engine::PositionComponent{position.x, position.y, 0.0f, 1.0f, 1.0f});
        return e;
    }
    Entity camera(std::uint64_t id, const char* name, Vec2 position,
                  EntityId target = engine::noEntity) {
        const Entity e = create(id, name, position);
        CameraComponent settings;
        settings.followTarget = target;
        world_.add(e, settings);
        return e;
    }
    engine::rendering::ActiveView frame(CameraFollow follow = CameraFollow::On) {
        return camera_.frame(world_, {}, Vec2{800.0f, 640.0f}, follow);
    }

    World world_{types()};
    Log log_;
    engine::rendering::GameCamera camera_{&log_};
};

// srs.fr.4.13: one Info message per run names the cameras that are not used.
TEST_F(GameCameraTest, SeveralCameras_AreReportedOncePerRun) {
    world_.beginRun();
    const Entity main = camera(1, "Main", {});
    camera(2, "Side", {});
    camera(3, "Map", {});

    EXPECT_EQ(frame().camera, main);
    (void)frame();

    ASSERT_EQ(log_.entries.size(), 1u);
    EXPECT_EQ(log_.entries[0].severity, LogSeverity::Info);
    EXPECT_NE(log_.entries[0].message.find("not used: \"Side\", \"Map\""), std::string::npos)
        << log_.entries[0].message;

    world_.beginRun();
    (void)frame();
    EXPECT_EQ(log_.entries.size(), 2u);
}

// srs.fr.4.14: the next render frame uses the next camera; back again when it is enabled.
TEST_F(GameCameraTest, ActiveCameraDisabledOrDestroyed_NextFrameUsesTheNextOne) {
    const Entity main = camera(1, "Main", Vec2{1.0f, 0.0f});
    const Entity side = camera(2, "Side", Vec2{2.0f, 0.0f});
    EXPECT_EQ(frame().camera, main);

    world_.setComponentEnabled<CameraComponent>(main, false);
    EXPECT_EQ(frame().camera, side);
    EXPECT_EQ(frame().view.centerMeters, (Vec2{2.0f, 0.0f}));
    world_.setComponentEnabled<CameraComponent>(main, true);
    EXPECT_EQ(frame().camera, main);

    world_.destroyEntity(main);
    EXPECT_EQ(frame().camera, side);
}

// srs.fr.4.15: the default view, and one warning per run.
TEST_F(GameCameraTest, NoCamera_WarnsOncePerRunAndShowsTheDefaultView) {
    world_.beginRun();
    EXPECT_EQ(frame().view, ViewTransform{});
    (void)frame();
    ASSERT_EQ(log_.entries.size(), 1u);
    EXPECT_EQ(log_.entries[0].severity, LogSeverity::Warning);
    EXPECT_EQ(log_.entries[0].message, "No active camera");

    world_.beginRun();
    (void)frame();
    EXPECT_EQ(log_.entries.size(), 2u);
}

// srs.fr.4.16: a disabled target is lost: one warning per run names the camera; follow resumes
// when the target is back.
TEST_F(GameCameraTest, LostFollowTarget_WarnsOnceAndFollowResumes) {
    world_.beginRun();
    const Entity player = create(1, "Player", Vec2{7.0f, 3.0f});
    camera(2, "Main", Vec2{1.0f, 1.0f}, EntityId{1});
    EXPECT_EQ(frame().view.centerMeters, (Vec2{7.0f, 3.0f}));
    EXPECT_TRUE(log_.entries.empty());

    world_.setEnabled(player, false);
    (void)frame();
    (void)frame();
    ASSERT_EQ(log_.entries.size(), 1u);
    EXPECT_EQ(log_.entries[0].severity, LogSeverity::Warning);
    EXPECT_NE(log_.entries[0].message.find("\"Main\""), std::string::npos);
    EXPECT_EQ(log_.entries[0].entity, EntityId{2});

    world_.setEnabled(player, true);
    EXPECT_EQ(frame().view.centerMeters, (Vec2{7.0f, 3.0f}));
    world_.setEnabled(player, false);
    (void)frame();
    EXPECT_EQ(log_.entries.size(), 1u);
}

// srs.fr.4.16: a target that was never set is not lost.
TEST_F(GameCameraTest, NoFollowTarget_ShowsTheAuthoredPositionWithoutAWarning) {
    camera(1, "Main", Vec2{1.0f, 1.0f});
    EXPECT_EQ(frame().view.centerMeters, (Vec2{1.0f, 1.0f}));
    EXPECT_TRUE(log_.entries.empty());
}

// The Game view in Edit mode is not a run: it logs nothing, and the next run still reports.
TEST_F(GameCameraTest, EditMode_LogsNothing) {
    (void)frame(CameraFollow::Off);
    camera(1, "Main", {}, EntityId{99});
    camera(2, "Side", {});
    (void)frame(CameraFollow::Off);
    EXPECT_TRUE(log_.entries.empty());
    (void)frame(CameraFollow::On);
    EXPECT_EQ(log_.entries.size(), 2u);
}

// srs.fr.4.25: a run follows first and then keeps the view inside the bounds. srs.fr.4.26: Edit
// mode keeps the authored position inside the bounds and doesn't follow.
TEST_F(GameCameraTest, FollowThenBounds_InARunAndBoundsOnlyInEditMode) {
    create(1, "Player", Vec2{100.0f, 5.0f});
    const Entity main = camera(2, "Main", Vec2{-100.0f, 0.0f}, EntityId{1});
    CameraComponent& settings = world_.get<CameraComponent>(main);
    settings.zoom = 2.0f; // 800 x 640 pixels show 12.5 m x 10 m
    settings.hasBounds = true;
    settings.boundsMin = Vec2{-50.0f, -50.0f};
    settings.boundsMax = Vec2{50.0f, 50.0f};

    EXPECT_EQ(frame(CameraFollow::On).view, (ViewTransform{Vec2{43.75f, 5.0f}, 2.0f}));
    EXPECT_EQ(frame(CameraFollow::Off).view, (ViewTransform{Vec2{-43.75f, 0.0f}, 2.0f}));
}

// srs.fr.4.17, 4.25: the view lives outside the ECS: the camera's own components never change.
TEST_F(GameCameraTest, Follow_LeavesTheCameraEntityAsItWas) {
    create(1, "Player", Vec2{7.0f, 3.0f});
    const Entity main = camera(2, "Main", Vec2{1.0f, 1.0f}, EntityId{1});
    EXPECT_EQ(frame().view.centerMeters, (Vec2{7.0f, 3.0f}));

    const engine::PositionComponent& position = world_.get<engine::PositionComponent>(main);
    EXPECT_EQ((Vec2{position.xMeters, position.yMeters}), (Vec2{1.0f, 1.0f}));
    EXPECT_EQ(world_.get<CameraComponent>(main).followTarget, EntityId{1});
}

// srs.fr.4.16, 4.27: the view stays where it last followed, also when the target moves on while it
// is disabled; follow resumes from there.
TEST_F(GameCameraTest, LostFollowTarget_ViewStaysAtTheLastFollowedPosition) {
    world_.beginRun();
    const Entity player = create(1, "Player", Vec2{7.0f, 3.0f});
    camera(2, "Main", Vec2{1.0f, 1.0f}, EntityId{1});
    (void)frame();
    world_.setEnabled(player, false);
    world_.get<engine::PositionComponent>(player).xMeters = 20.0f;

    EXPECT_EQ(frame().view.centerMeters, (Vec2{7.0f, 3.0f}));
    EXPECT_EQ(frame().view.centerMeters, (Vec2{7.0f, 3.0f}));
    world_.setEnabled(player, true);
    EXPECT_EQ(frame().view.centerMeters, (Vec2{20.0f, 3.0f}));
}

// srs.fr.4.16: a camera that has not followed in this run stays at its authored position.
// srs.fr.4.27: the position is per camera and is forgotten when the next run starts.
TEST_F(GameCameraTest, RetainedPosition_IsPerCameraAndPerRun) {
    world_.beginRun();
    const Entity player = create(1, "Player", Vec2{7.0f, 3.0f});
    const Entity main = camera(2, "Main", Vec2{1.0f, 1.0f}, EntityId{1});
    camera(3, "Side", Vec2{2.0f, 2.0f}, EntityId{1});
    (void)frame();
    world_.setEnabled(player, false);

    world_.setComponentEnabled<CameraComponent>(main, false);
    EXPECT_EQ(frame().view.centerMeters, (Vec2{2.0f, 2.0f}));
    world_.setComponentEnabled<CameraComponent>(main, true);
    EXPECT_EQ(frame().view.centerMeters, (Vec2{7.0f, 3.0f}));
    EXPECT_EQ(frame(CameraFollow::Off).view.centerMeters, (Vec2{1.0f, 1.0f})); // Edit mode

    world_.beginRun();
    EXPECT_EQ(frame().view.centerMeters, (Vec2{1.0f, 1.0f}));
}

// srs.fr.4.27: the view position is retained, so a view held back by its bounds doesn't move.
TEST_F(GameCameraTest, RetainedPosition_IsTheViewInsideTheBounds) {
    world_.beginRun();
    const Entity player = create(1, "Player", Vec2{100.0f, 0.0f});
    const Entity main = camera(2, "Main", {}, EntityId{1});
    CameraComponent& settings = world_.get<CameraComponent>(main);
    settings.hasBounds = true;
    settings.boundsMin = Vec2{-50.0f, -50.0f};
    settings.boundsMax = Vec2{50.0f, 50.0f};
    EXPECT_EQ(frame().view.centerMeters, (Vec2{37.5f, 0.0f}));

    world_.setEnabled(player, false);
    settings.hasBounds = false;
    EXPECT_EQ(frame().view.centerMeters, (Vec2{37.5f, 0.0f}));
}

// srs.fr.4.28: the Engine empties the reference to a destroyed target, but the camera's target is
// lost, not unset: the view stays and one warning names the camera.
TEST_F(GameCameraTest, DestroyedFollowTarget_CountsAsLost) {
    world_.beginRun();
    const Entity player = create(1, "Player", Vec2{7.0f, 3.0f});
    const Entity main = camera(2, "Main", Vec2{1.0f, 1.0f}, EntityId{1});
    (void)frame();

    world_.destroyEntity(player);
    ASSERT_EQ(world_.get<CameraComponent>(main).followTarget, engine::noEntity);

    EXPECT_EQ(frame().view.centerMeters, (Vec2{7.0f, 3.0f}));
    EXPECT_EQ(frame().view.centerMeters, (Vec2{7.0f, 3.0f}));
    ASSERT_EQ(log_.entries.size(), 1u);
    EXPECT_NE(log_.entries[0].message.find("\"Main\""), std::string::npos);
}

TEST_F(GameCameraTest, DestroyedFollowTarget_SetAgain_Follows) {
    world_.beginRun();
    const Entity player = create(1, "Player", Vec2{7.0f, 3.0f});
    const Entity main = camera(2, "Main", Vec2{1.0f, 1.0f}, EntityId{1});
    create(3, "Other", Vec2{-4.0f, 0.0f});
    (void)frame();
    world_.destroyEntity(player);
    (void)frame();

    world_.get<CameraComponent>(main).followTarget = EntityId{3};
    EXPECT_EQ(frame().view.centerMeters, (Vec2{-4.0f, 0.0f}));
    // Set to empty by a system or the user: no target, so the authored position (srs.fr.4.16).
    world_.get<CameraComponent>(main).followTarget = engine::noEntity;
    EXPECT_EQ(frame().view.centerMeters, (Vec2{1.0f, 1.0f}));
    EXPECT_EQ(log_.entries.size(), 1u);
}

// The target goes before the first frame of the run: the camera hasn't followed yet.
TEST_F(GameCameraTest, TargetDestroyedBeforeTheFirstFrame_WarnsAtTheAuthoredPosition) {
    const Entity player = create(1, "Player", Vec2{7.0f, 3.0f});
    camera(2, "Main", Vec2{1.0f, 1.0f}, EntityId{1});
    (void)frame();
    world_.beginRun();
    world_.destroyEntity(player);

    EXPECT_EQ(frame().view.centerMeters, (Vec2{1.0f, 1.0f}));
    EXPECT_EQ(log_.entries.size(), 1u);

    world_.beginRun();
    (void)frame();
    EXPECT_EQ(log_.entries.size(), 1u); // the new run's camera has no target
}

} // namespace
