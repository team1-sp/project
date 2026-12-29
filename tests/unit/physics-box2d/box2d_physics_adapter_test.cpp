#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/logging.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"

namespace {

using engine::EntityId;
using engine::Vec2;
using engine::physics_box2d::Box2DPhysicsAdapter;
using namespace engine::physics;

constexpr float dt = 1.0f / 60.0f;
constexpr EntityId ground{1};
constexpr EntityId crate{2};

class LogCollector final : public engine::ILogSink {
public:
    void write(engine::LogEntry entry) override { entries.push_back(std::move(entry)); }
    std::vector<engine::LogEntry> entries;
};

ShapeDesc box(float width, float height) {
    ShapeDesc desc;
    desc.boxSizeMeters = Vec2{width, height};
    return desc;
}

ShapeDesc polygon(std::initializer_list<Vec2> vertices) {
    ShapeDesc desc;
    desc.type = ShapeType::Polygon;
    for (const Vec2 vertex : vertices) {
        desc.polygonVerticesMeters[desc.polygonVertexCount++] = vertex;
    }
    return desc;
}

BodyDesc dynamicAt(Vec2 position, float massKilograms = 1.0f) {
    BodyDesc desc;
    desc.type = BodyType::Dynamic;
    desc.positionMeters = position;
    desc.massKilograms = massKilograms;
    return desc;
}

void stepFor(Box2DPhysicsAdapter& physics, int steps) {
    for (int i = 0; i < steps; ++i) {
        physics.step(dt);
    }
}

// A 20 m wide static floor whose top is at y = 0, and a 1 m crate dropped from `heightMeters`.
struct FloorAndCrate {
    explicit FloorAndCrate(float heightMeters, BodyDesc crateDesc = dynamicAt({}),
                           ShapeDesc crateShape = box(1.0f, 1.0f)) {
        BodyDesc floorDesc;
        floorDesc.positionMeters = Vec2{0.0f, -0.5f};
        floor = physics.createBody(ground, floorDesc);
        physics.addShape(floor, box(20.0f, 1.0f));
        crateDesc.positionMeters = Vec2{0.0f, heightMeters};
        body = physics.createBody(crate, crateDesc);
        physics.addShape(body, crateShape);
    }
    Box2DPhysicsAdapter physics;
    BodyId floor{};
    BodyId body{};
};

} // namespace

TEST(Box2DPhysicsAdapter, CreateBody_FindBodyReturnsIt) {
    Box2DPhysicsAdapter physics;
    const BodyId body = physics.createBody(crate, BodyDesc{});

    EXPECT_NE(body, noBody);
    EXPECT_EQ(physics.findBody(crate), body);
}

TEST(Box2DPhysicsAdapter, SecondBodyForSameEntity_LogsErrorAndReturnsNoBody) {
    LogCollector log;
    Box2DPhysicsAdapter physics({}, &log);
    physics.createBody(crate, BodyDesc{});

    EXPECT_EQ(physics.createBody(crate, BodyDesc{}), noBody);
    ASSERT_EQ(log.entries.size(), 1u);
    EXPECT_EQ(log.entries[0].severity, engine::LogSeverity::Error);
}

TEST(Box2DPhysicsAdapter, DestroyBody_FindBodyReturnsNothingAndLaterUseLogsError) {
    LogCollector log;
    Box2DPhysicsAdapter physics({}, &log);
    const BodyId body = physics.createBody(crate, BodyDesc{});
    physics.addShape(body, box(1.0f, 1.0f));
    physics.destroyBody(body);

    EXPECT_EQ(physics.findBody(crate), std::nullopt);
    physics.setLinearVelocity(body, Vec2{1.0f, 0.0f});
    EXPECT_EQ(log.entries.size(), 1u);
}

TEST(Box2DPhysicsAdapter, DynamicBox_LandsOnStaticFloor) {
    FloorAndCrate scene(5.0f);
    stepFor(scene.physics, 180);

    EXPECT_NEAR(scene.physics.bodyState(scene.body).positionMeters.y, 0.5f, 0.02f);
    EXPECT_EQ(scene.physics.bodyState(scene.floor).positionMeters, (Vec2{0.0f, -0.5f}));
}

TEST(Box2DPhysicsAdapter, KinematicBody_MovesAtItsVelocityAndIgnoresGravity) {
    BodyDesc platform;
    platform.type = BodyType::Kinematic;
    FloorAndCrate scene(5.0f, platform);
    scene.physics.setLinearVelocity(scene.body, Vec2{1.0f, 0.0f});
    stepFor(scene.physics, 60);

    EXPECT_NEAR(scene.physics.bodyState(scene.body).positionMeters.x, 1.0f, 0.001f);
    EXPECT_FLOAT_EQ(scene.physics.bodyState(scene.body).positionMeters.y, 5.0f);
}

TEST(Box2DPhysicsAdapter, DynamicBody_KeepsRigidBodyMassWhenShapesChange) {
    Box2DPhysicsAdapter physics;
    const BodyId body = physics.createBody(crate, dynamicAt({}, 3.0f));
    EXPECT_FLOAT_EQ(physics.bodyMassKilograms(body), 3.0f); // no shapes yet

    physics.addShape(body, box(2.0f, 2.0f)); // Box2D alone would give 4 kg
    EXPECT_FLOAT_EQ(physics.bodyMassKilograms(body), 3.0f);

    ShapeDesc head;
    head.type = ShapeType::Circle;
    head.offsetMeters = Vec2{0.0f, 1.5f};
    const ShapeId headShape = physics.addShape(body, head);
    EXPECT_FLOAT_EQ(physics.bodyMassKilograms(body), 3.0f);

    physics.removeShape(headShape);
    EXPECT_FLOAT_EQ(physics.bodyMassKilograms(body), 3.0f);
}

// srs.fr.3.46: Box2D's centre and inertia, scaled to the RigidBody mass.
TEST(Box2DPhysicsAdapter, MassData_FollowsTheShapesAndTheRigidBodyMass) {
    Box2DPhysicsAdapter physics;
    const BodyId body = physics.createBody(crate, dynamicAt({}, 6.0f));
    ShapeDesc shape = box(2.0f, 1.0f);
    shape.offsetMeters = Vec2{3.0f, 0.0f};
    const ShapeId id = physics.addShape(body, shape);
    EXPECT_FLOAT_EQ(physics.bodyMassKilograms(body), 6.0f);
    EXPECT_NEAR(physics.bodyCentreOfMassMeters(body).x, 3.0f, 1e-5f);
    EXPECT_NEAR(physics.bodyInertiaKilogramMetersSquared(body), 6.0f * (4.0f + 1.0f) / 12.0f,
                1e-3f);

    shape.boxSizeMeters = Vec2{4.0f, 4.0f};
    physics.updateShape(id, shape);
    EXPECT_FLOAT_EQ(physics.bodyMassKilograms(body), 6.0f);
    EXPECT_NEAR(physics.bodyInertiaKilogramMetersSquared(body), 6.0f * 32.0f / 12.0f, 1e-2f);
}

// srs.fr.3.46: shapes too small for a mass give the inertia of a box around them all.
TEST(Box2DPhysicsAdapter, MassDataOfTinyShapes_IsThatOfABoxAroundThem) {
    Box2DPhysicsAdapter physics;
    const BodyId body = physics.createBody(crate, dynamicAt({}, 3.0f));
    EXPECT_EQ(physics.bodyInertiaKilogramMetersSquared(body), 0.0f); // no shapes

    ShapeDesc speck = box(0.0001f, 0.0001f);
    speck.offsetMeters = Vec2{-2.0f, 0.0f};
    physics.addShape(body, speck);
    ShapeDesc dot; // big enough for Box2D, but too far out for its inertia
    dot.type = ShapeType::Circle;
    dot.circleRadiusMeters = 0.001f;
    dot.offsetMeters = Vec2{2.0f, 0.0f};
    const ShapeId far = physics.addShape(body, dot);
    EXPECT_FLOAT_EQ(physics.bodyMassKilograms(body), 3.0f);
    EXPECT_EQ(physics.bodyCentreOfMassMeters(body), (Vec2{0.0f, 0.0f}));
    EXPECT_NEAR(physics.bodyInertiaKilogramMetersSquared(body), 3.0f * 16.0f / 12.0f, 1e-2f);

    dot.circleRadiusMeters = 1.0f; // now it has a mass of its own
    physics.updateShape(far, dot);
    EXPECT_NEAR(physics.bodyCentreOfMassMeters(body).x, 2.0f, 1e-3f);
    EXPECT_NEAR(physics.bodyInertiaKilogramMetersSquared(body), 3.0f * 0.5f, 1e-2f);
}

TEST(Box2DPhysicsAdapter, FixedRotation_HasNoInertia) {
    Box2DPhysicsAdapter physics;
    BodyDesc desc = dynamicAt({}, 3.0f);
    desc.fixedRotation = true;
    const BodyId body = physics.createBody(crate, desc);
    const ShapeId tiny = physics.addShape(body, box(0.0001f, 0.0001f));
    EXPECT_EQ(physics.bodyInertiaKilogramMetersSquared(body), 0.0f);
    physics.updateShape(tiny, box(1.0f, 1.0f));
    EXPECT_EQ(physics.bodyInertiaKilogramMetersSquared(body), 0.0f);
}

TEST(Box2DPhysicsAdapter, ConvexPolygon_IsAddedAndCollides) {
    FloorAndCrate scene(5.0f, dynamicAt({}),
                        polygon({{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}}));
    stepFor(scene.physics, 180);

    EXPECT_NEAR(scene.physics.bodyState(scene.body).positionMeters.y, 0.5f, 0.02f);
}

TEST(Box2DPhysicsAdapter, ConcaveOrTooLargePolygon_IsRefusedWithAnError) {
    LogCollector log;
    Box2DPhysicsAdapter physics({}, &log);
    const BodyId body = physics.createBody(crate, BodyDesc{});

    // An arrow head: (0, 0.2) lies inside the hull of the other points.
    EXPECT_EQ(physics.addShape(body, polygon({{-1, 0}, {0, 1}, {1, 0}, {0, 0.2f}})), noShape);
    ShapeDesc tooMany = polygon({{0, 0}, {1, 0}, {1, 1}});
    tooMany.polygonVertexCount = maxPolygonVertices + 1;
    EXPECT_EQ(physics.addShape(body, tooMany), noShape);
    EXPECT_EQ(log.entries.size(), 2u);
}

TEST(Box2DPhysicsAdapter, BoxOffset_MovesTheShapeAwayFromTheBody) {
    Box2DPhysicsAdapter physics;
    const BodyId body = physics.createBody(crate, BodyDesc{});
    ShapeDesc shifted = box(1.0f, 1.0f);
    shifted.offsetMeters = Vec2{3.0f, 0.0f};
    physics.addShape(body, shifted);

    const std::optional<RaycastHit> hit = physics.raycast({-10.0f, 0.0f}, {1.0f, 0.0f}, 20.0f);
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->entity, crate);
    EXPECT_NEAR(hit->pointMeters.x, 2.5f, 0.01f);
}

TEST(Box2DPhysicsAdapter, Restitution_MakesTheCrateBounce) {
    ShapeDesc bouncy = box(1.0f, 1.0f);
    bouncy.restitution = 1.0f;
    FloorAndCrate scene(3.0f, dynamicAt({}), bouncy);

    float highestAfterLanding = 0.0f;
    bool landed = false;
    for (int i = 0; i < 120; ++i) {
        scene.physics.step(dt);
        const float y = scene.physics.bodyState(scene.body).positionMeters.y;
        landed = landed || y < 0.6f;
        if (landed) {
            highestAfterLanding = std::max(highestAfterLanding, y);
        }
    }
    EXPECT_GT(highestAfterLanding, 2.0f);
}

TEST(Box2DPhysicsAdapter, SensorFloor_DoesNotStopTheCrate) {
    Box2DPhysicsAdapter physics;
    BodyDesc floorDesc;
    floorDesc.positionMeters = Vec2{0.0f, -0.5f};
    ShapeDesc sensor = box(20.0f, 1.0f);
    sensor.isSensor = true;
    physics.addShape(physics.createBody(ground, floorDesc), sensor);
    const BodyId body = physics.createBody(crate, dynamicAt({0.0f, 2.0f}));
    physics.addShape(body, box(1.0f, 1.0f));
    stepFor(physics, 120);

    EXPECT_LT(physics.bodyState(body).positionMeters.y, -2.0f);
}

TEST(Box2DPhysicsAdapter, GravityScaleZero_BodyFloats) {
    BodyDesc floating = dynamicAt({});
    floating.gravityScale = 0.0f;
    FloorAndCrate scene(5.0f, floating);
    stepFor(scene.physics, 60);

    EXPECT_FLOAT_EQ(scene.physics.bodyState(scene.body).positionMeters.y, 5.0f);
}

TEST(Box2DPhysicsAdapter, FixedRotation_TiltedCrateDoesNotTurnOnLanding) {
    BodyDesc tilted = dynamicAt({});
    tilted.angleRadians = 0.3f;
    tilted.fixedRotation = true;
    FloorAndCrate scene(3.0f, tilted);
    stepFor(scene.physics, 120);

    // b2Rot_GetAngle is an approximation (about 0.002 rad off); a turning crate lands flat (0).
    EXPECT_NEAR(scene.physics.bodyState(scene.body).angleRadians, 0.3f, 0.01f);
}

TEST(Box2DPhysicsAdapter, Landing_ReportsOneBeginEventWithBothEntities) {
    FloorAndCrate scene(2.0f);
    std::vector<CollisionEvent> begins;
    for (int i = 0; i < 120; ++i) {
        scene.physics.step(dt);
        for (const CollisionEvent& event : scene.physics.collisionEvents()) {
            if (event.phase == ContactPhase::Begin) {
                begins.push_back(event);
            }
        }
    }
    ASSERT_EQ(begins.size(), 1u);
    EXPECT_EQ(begins[0].entityA, ground); // the lower id first
    EXPECT_EQ(begins[0].entityB, crate);
}

TEST(Box2DPhysicsAdapter, TwoRuns_GiveIdenticalTrajectories) {
    BodyDesc tilted = dynamicAt({});
    tilted.angleRadians = 0.3f;
    FloorAndCrate first(5.0f, tilted);
    FloorAndCrate second(5.0f, tilted);
    for (int i = 0; i < 180; ++i) {
        first.physics.step(dt);
        second.physics.step(dt);
        ASSERT_EQ(first.physics.bodyState(first.body).positionMeters,
                  second.physics.bodyState(second.body).positionMeters)
            << "step " << i;
    }
}

// --- US-3.3: collision events with collider pairs (srs.fr.3.15, 3.16, 3.53, 3.56, 3.62) ---

namespace {

ShapeDesc kind(ShapeDesc desc, std::uint8_t colliderKind) {
    desc.colliderKind = colliderKind;
    return desc;
}

std::vector<CollisionEvent> eventsDuring(Box2DPhysicsAdapter& physics, int steps) {
    std::vector<CollisionEvent> all;
    for (int i = 0; i < steps; ++i) {
        physics.step(dt);
        all.insert(all.end(), physics.collisionEvents().begin(), physics.collisionEvents().end());
    }
    return all;
}

} // namespace

TEST(Box2DPhysicsAdapter, TwoCollidersLanding_OneBeginEventNamingBothPairs) {
    // The crate has a box (kind 0) and a polygon (kind 2) with the same bottom edge.
    FloorAndCrate scene(1.0f);
    scene.physics.addShape(scene.body,
                           kind(polygon({{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.0f, 0.5f}}), 2));
    const std::vector<CollisionEvent> events = eventsDuring(scene.physics, 90);

    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].phase, ContactPhase::Begin);
    EXPECT_FALSE(events[0].sensor);
    EXPECT_EQ(events[0].colliderPairs, colliderPairBit(0, 0) | colliderPairBit(0, 2));
}

TEST(Box2DPhysicsAdapter, RemovingTouchingColliders_PublishesNoEndEvent) {
    FloorAndCrate scene(1.0f);
    const ShapeId second = scene.physics.addShape(scene.body, kind(box(1.0f, 1.0f), 1));
    eventsDuring(scene.physics, 90); // landed, touching through both colliders

    scene.physics.removeShape(second); // still touching through the other one
    EXPECT_TRUE(eventsDuring(scene.physics, 5).empty());
    scene.physics.destroyBody(scene.body); // the adapter removes the last pairs itself
    EXPECT_TRUE(eventsDuring(scene.physics, 5).empty());
}

TEST(Box2DPhysicsAdapter, CrateFallingThroughSensor_BeginsAndEndsASensorOverlap) {
    Box2DPhysicsAdapter physics;
    BodyDesc zoneDesc;
    ShapeDesc zone = box(20.0f, 1.0f);
    zone.isSensor = true;
    physics.addShape(physics.createBody(ground, zoneDesc), zone);
    const BodyId body = physics.createBody(crate, dynamicAt({0.0f, 2.0f}));
    physics.addShape(body, box(1.0f, 1.0f));
    const std::vector<CollisionEvent> events = eventsDuring(physics, 120);

    ASSERT_EQ(events.size(), 2u);
    EXPECT_TRUE(events[0].sensor);
    EXPECT_EQ(events[0].phase, ContactPhase::Begin);
    EXPECT_EQ(events[0].entityA, ground);
    EXPECT_EQ(events[1].phase, ContactPhase::End);
    EXPECT_LT(physics.bodyState(body).positionMeters.y, -2.0f); // the sensor pushed nothing
}

// --- US-2.26: disabled bodies (srs.fr.2.117, 3.29, 3.32) ---

TEST(Box2DPhysicsAdapter, DisabledBody_StandsStillAndGoesOnWithItsVelocityWhenEnabled) {
    Box2DPhysicsAdapter physics;
    BodyDesc desc = dynamicAt({0.0f, 5.0f}, 2.5f);
    desc.gravityScale = 0.0f;
    const BodyId body = physics.createBody(crate, desc);
    physics.addShape(body, box(1.0f, 1.0f));
    physics.setLinearVelocity(body, Vec2{3.0f, 0.0f});
    physics.setBodyEnabled(body, false);
    physics.setBodyEnabled(body, false); // a repeated call changes nothing
    stepFor(physics, 60);
    EXPECT_EQ(physics.bodyState(body).positionMeters, (Vec2{0.0f, 5.0f}));
    EXPECT_EQ(physics.bodyState(body).linearVelocityMetersPerSecond, (Vec2{3.0f, 0.0f}));

    physics.setBodyEnabled(body, true);
    stepFor(physics, 60);
    EXPECT_NEAR(physics.bodyState(body).positionMeters.x, 3.0f, 1e-3f);
    EXPECT_FLOAT_EQ(physics.bodyMassKilograms(body), 2.5f);
}

TEST(Box2DPhysicsAdapter, DisabledBody_TakesPositionAndVelocityChanges) {
    Box2DPhysicsAdapter physics;
    BodyDesc desc = dynamicAt({0.0f, 0.0f});
    desc.gravityScale = 0.0f;
    const BodyId body = physics.createBody(crate, desc);
    physics.addShape(body, box(1.0f, 1.0f));
    physics.setBodyEnabled(body, false);
    physics.setTransform(body, Vec2{7.0f, 1.0f}, 0.0f);
    physics.setLinearVelocity(body, Vec2{0.0f, 2.0f});
    EXPECT_EQ(physics.bodyState(body).positionMeters, (Vec2{7.0f, 1.0f}));

    physics.setBodyEnabled(body, true);
    EXPECT_EQ(physics.bodyState(body).linearVelocityMetersPerSecond, (Vec2{0.0f, 2.0f}));
}

TEST(Box2DPhysicsAdapter, DisablingATouchedFloor_PublishesNoEndAndLetsTheCrateFall) {
    FloorAndCrate scene(1.0f);
    ASSERT_EQ(eventsDuring(scene.physics, 90).size(), 1u); // landed

    scene.physics.setBodyEnabled(scene.floor, false);
    EXPECT_TRUE(eventsDuring(scene.physics, 60).empty());
    EXPECT_LT(scene.physics.bodyState(scene.body).positionMeters.y, 0.0f);
    EXPECT_EQ(scene.physics.raycast({5.0f, 5.0f}, {0.0f, -1.0f}, 20.0f), std::nullopt);
}

TEST(Box2DPhysicsAdapter, DisablingABodyInASensor_PublishesNoEnd) {
    Box2DPhysicsAdapter physics;
    ShapeDesc zone = box(20.0f, 20.0f);
    zone.isSensor = true;
    const BodyId sensor = physics.createBody(ground, BodyDesc{});
    physics.addShape(sensor, zone);
    const BodyId body = physics.createBody(crate, dynamicAt({0.0f, 2.0f}));
    physics.addShape(body, box(1.0f, 1.0f));
    ASSERT_EQ(eventsDuring(physics, 5).size(), 1u);

    physics.setBodyEnabled(body, false);
    EXPECT_TRUE(eventsDuring(physics, 5).empty());
    physics.setBodyEnabled(body, true);
    ASSERT_EQ(eventsDuring(physics, 5).size(), 1u); // touching again after a break
    physics.setBodyEnabled(sensor, false);
    EXPECT_TRUE(eventsDuring(physics, 5).empty());
}

TEST(Box2DPhysicsAdapter, SetBodyEnabledOnADestroyedBody_LogsAnError) {
    LogCollector log;
    Box2DPhysicsAdapter physics({}, &log);
    const BodyId body = physics.createBody(crate, BodyDesc{});
    physics.destroyBody(body);
    physics.setBodyEnabled(body, false);
    EXPECT_EQ(log.entries.size(), 1u);
}

// --- US-3.3: raycasts (srs.fr.3.17) ---

namespace {

// A static 1 m box of `entity` at `x` on the x axis, on `layer`.
void wallAt(Box2DPhysicsAdapter& physics, EntityId entity, float x, std::uint8_t layer = 0,
            bool sensor = false) {
    BodyDesc desc;
    desc.positionMeters = Vec2{x, 0.0f};
    ShapeDesc shape = box(1.0f, 1.0f);
    shape.layer = layer;
    shape.isSensor = sensor;
    physics.addShape(physics.createBody(entity, desc), shape);
}

} // namespace

TEST(Box2DPhysicsAdapter, Raycast_ReturnsTheNearestHitWithItsDistance) {
    Box2DPhysicsAdapter physics;
    wallAt(physics, EntityId{7}, 10.0f);
    wallAt(physics, EntityId{8}, 5.0f);
    const auto hit = physics.raycast({0.0f, 0.0f}, {2.0f, 0.0f}, 20.0f);

    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->entity, EntityId{8});
    EXPECT_NEAR(hit->distanceMeters, 4.5f, 1e-4f);
    EXPECT_EQ(physics.raycast({0.0f, 0.0f}, {1.0f, 0.0f}, 4.0f), std::nullopt); // too short
}

TEST(Box2DPhysicsAdapter, Raycast_EqualDistancesGoToTheLowerEntity) {
    Box2DPhysicsAdapter physics;
    wallAt(physics, EntityId{9}, 5.0f);
    wallAt(physics, EntityId{4}, 5.0f); // the same place
    const auto hit = physics.raycast({0.0f, 0.0f}, {1.0f, 0.0f}, 20.0f);

    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->entity, EntityId{4});
}

TEST(Box2DPhysicsAdapter, Raycast_StartInsideAColliderIsAHitAtDistanceZero) {
    Box2DPhysicsAdapter physics;
    wallAt(physics, EntityId{3}, 5.0f);
    const auto hit = physics.raycast({5.2f, 0.1f}, {1.0f, 0.0f}, 20.0f);

    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->entity, EntityId{3});
    EXPECT_EQ(hit->distanceMeters, 0.0f);
    EXPECT_EQ(hit->pointMeters, (Vec2{5.2f, 0.1f}));
}

TEST(Box2DPhysicsAdapter, Raycast_OnlyTheGivenLayersAndNoSensorsUnlessAsked) {
    Box2DPhysicsAdapter physics;
    wallAt(physics, EntityId{2}, 3.0f, 0, true); // a sensor, nearest
    wallAt(physics, EntityId{3}, 6.0f, 4);       // layer 4
    wallAt(physics, EntityId{4}, 9.0f, 1);       // layer 1

    EXPECT_EQ(physics.raycast({0, 0}, {1, 0}, 20.0f)->entity, EntityId{3});
    EXPECT_EQ(physics.raycast({0, 0}, {1, 0}, 20.0f, allLayers, true)->entity, EntityId{2});
    EXPECT_EQ(physics.raycast({0, 0}, {1, 0}, 20.0f, LayerMask{1} << 1)->entity, EntityId{4});
}

TEST(Box2DPhysicsAdapter, Raycast_ZeroDirectionOrBadDistance_LogsAnErrorAndHitsNothing) {
    LogCollector log;
    Box2DPhysicsAdapter physics({}, &log);
    wallAt(physics, EntityId{3}, 5.0f);

    EXPECT_EQ(physics.raycast({0, 0}, {0, 0}, 10.0f), std::nullopt);
    EXPECT_EQ(physics.raycast({0, 0}, {1, 0}, std::nanf("")), std::nullopt);
    EXPECT_EQ(physics.raycast({0, 0}, {1, 0}, 0.0f), std::nullopt);
    EXPECT_EQ(log.entries.size(), 3u);
}

// --- US-3.4: layer collision matrix, sub-steps, shape changes (srs.fr.3.23 to 3.25) ---

TEST(Box2DPhysicsAdapter, LayersThatDoNotCollide_PassThroughWithoutEvents) {
    engine::physics_box2d::Box2DPhysicsConfig config;
    config.layerCollisions[2] &= ~(LayerMask{1} << 5); // layer 2 and layer 5 never touch
    Box2DPhysicsAdapter physics(config);
    BodyDesc floorDesc;
    floorDesc.positionMeters = Vec2{0.0f, -0.5f};
    ShapeDesc floorShape = box(20.0f, 1.0f);
    floorShape.layer = 5;
    physics.addShape(physics.createBody(ground, floorDesc), floorShape);
    const BodyId body = physics.createBody(crate, dynamicAt({0.0f, 2.0f}));
    ShapeDesc crateShape = box(1.0f, 1.0f);
    crateShape.layer = 2;
    physics.addShape(body, crateShape);

    EXPECT_TRUE(eventsDuring(physics, 120).empty());
    EXPECT_LT(physics.bodyState(body).positionMeters.y, -2.0f);
}

TEST(Box2DPhysicsAdapter, SubStepCountOutsideOneToEight_LogsAnError) {
    LogCollector log;
    engine::physics_box2d::Box2DPhysicsConfig config;
    config.subStepCount = 9;
    Box2DPhysicsAdapter physics(config, &log);

    EXPECT_EQ(log.entries.size(), 1u);
}

TEST(Box2DPhysicsAdapter, UpdateShape_ResizesInPlaceButCannotChangeTheType) {
    LogCollector log;
    Box2DPhysicsAdapter physics({}, &log);
    const BodyId body = physics.createBody(crate, BodyDesc{});
    const ShapeId shape = physics.addShape(body, box(1.0f, 1.0f));
    physics.updateShape(shape, box(4.0f, 1.0f));

    EXPECT_NEAR(physics.raycast({-10, 0}, {1, 0}, 20.0f)->distanceMeters, 8.0f, 1e-4f);
    ShapeDesc circle;
    circle.type = ShapeType::Circle;
    physics.updateShape(shape, circle);
    EXPECT_EQ(log.entries.size(), 1u);
}

TEST(Box2DPhysicsAdapter, RecreatingTheOnlyTouchingShape_PublishesNoEvent) {
    FloorAndCrate scene(1.0f);
    eventsDuring(scene.physics, 90); // resting on the floor
    const BodyId floor = scene.floor;
    ShapeDesc bigger = box(30.0f, 1.0f);
    // Remove the floor's shape and add a new one in the same synchronization-in.
    scene.physics.destroyBody(floor);
    BodyDesc floorDesc;
    floorDesc.positionMeters = Vec2{0.0f, -0.5f};
    scene.physics.addShape(scene.physics.createBody(ground, floorDesc), bigger);

    EXPECT_TRUE(eventsDuring(scene.physics, 30).empty());
}
