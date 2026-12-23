// One collision event per entity pair, however many colliders touch (US-3.13; srs.fr.3.53, 3.54).
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "engine/physics/physics_types.hpp"
#include "engine/physics_box2d/box2d_physics_adapter.hpp"

namespace {

using engine::EntityId;
using engine::Vec2;
using engine::physics::BodyDesc;
using engine::physics::BodyId;
using engine::physics::BodyType;
using engine::physics::colliderPairBit;
using engine::physics::CollisionEvent;
using engine::physics::ContactPhase;
using engine::physics::ShapeDesc;
using engine::physics::ShapeId;
using engine::physics_box2d::Box2DPhysicsAdapter;

constexpr EntityId coin{1};
constexpr EntityId player{2};

// A box collider of `kind`, `size` m wide and high, at `offset` on its body.
ShapeDesc square(std::uint8_t kind, float size, Vec2 offset = {}, bool sensor = false) {
    ShapeDesc desc;
    desc.colliderKind = kind;
    desc.boxSizeMeters = Vec2{size, size};
    desc.offsetMeters = offset;
    desc.isSensor = sensor;
    return desc;
}

// A static coin at the origin and a player that moves to the right at 6 m/s (0.1 m a step)
// without gravity, from x = -3.
struct CoinAndPlayer {
    CoinAndPlayer() {
        coinBody = physics.createBody(coin, BodyDesc{});
        BodyDesc moving;
        moving.type = BodyType::Dynamic;
        moving.gravityScale = 0.0f;
        moving.positionMeters = Vec2{-3.0f, 0.0f};
        playerBody = physics.createBody(player, moving);
        physics.setLinearVelocity(playerBody, Vec2{6.0f, 0.0f});
    }

    std::vector<CollisionEvent> eventsDuring(int steps) {
        std::vector<CollisionEvent> events;
        for (int i = 0; i < steps; ++i) {
            physics.step(1.0f / 60.0f);
            const auto now = physics.collisionEvents();
            events.insert(events.end(), now.begin(), now.end());
        }
        return events;
    }

    Box2DPhysicsAdapter physics;
    BodyId coinBody{};
    BodyId playerBody{};
};

} // namespace

// The colliders enter and leave the coin one after the other: only the first Begin and the last
// End are the pair's own, each naming the collider pair that made it.
TEST(CollisionPairs, SeveralCollidersThroughASensor_BeginAndEndOnce) {
    CoinAndPlayer scene;
    scene.physics.addShape(scene.coinBody, square(0, 1.0f, {}, true));
    scene.physics.addShape(scene.playerBody, square(0, 0.5f, {0.6f, 0.0f})); // in front
    scene.physics.addShape(scene.playerBody, square(1, 0.5f));
    scene.physics.addShape(scene.playerBody, square(2, 0.5f, {-0.6f, 0.0f})); // behind
    const std::vector<CollisionEvent> events = scene.eventsDuring(90);

    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].phase, ContactPhase::Begin);
    EXPECT_EQ(events[0].entityA, coin);
    EXPECT_EQ(events[0].entityB, player);
    EXPECT_TRUE(events[0].sensor);
    EXPECT_EQ(events[0].colliderPairs, colliderPairBit(0, 0));
    EXPECT_EQ(events[1].phase, ContactPhase::End);
    EXPECT_EQ(events[1].colliderPairs, colliderPairBit(0, 2));
}

// srs.fr.3.53: contacts and sensor overlaps of one entity pair are counted separately.
TEST(CollisionPairs, ContactAndSensorOfOnePair_BeginSeparately) {
    CoinAndPlayer scene;
    scene.physics.addShape(scene.coinBody, square(0, 1.0f));
    scene.physics.addShape(scene.coinBody, square(1, 3.0f, {}, true)); // a wider sensor around it
    scene.physics.addShape(scene.playerBody, square(0, 0.5f));
    const std::vector<CollisionEvent> events = scene.eventsDuring(60);

    ASSERT_GE(events.size(), 2u);
    EXPECT_TRUE(events[0].sensor);
    EXPECT_EQ(events[0].phase, ContactPhase::Begin);
    EXPECT_EQ(events[0].colliderPairs, colliderPairBit(1, 0));
    EXPECT_FALSE(events[1].sensor);
    EXPECT_EQ(events[1].phase, ContactPhase::Begin);
    EXPECT_EQ(events[1].colliderPairs, colliderPairBit(0, 0));
}

// Touching again after a real end is a new Begin.
TEST(CollisionPairs, LeavingAndComingBack_BeginsAgain) {
    CoinAndPlayer scene;
    scene.physics.addShape(scene.coinBody, square(0, 1.0f, {}, true));
    scene.physics.addShape(scene.playerBody, square(0, 0.5f));
    ASSERT_EQ(scene.eventsDuring(60).size(), 2u);
    scene.physics.setLinearVelocity(scene.playerBody, Vec2{-6.0f, 0.0f});
    const std::vector<CollisionEvent> back = scene.eventsDuring(60);

    ASSERT_EQ(back.size(), 2u);
    EXPECT_EQ(back[0].phase, ContactPhase::Begin);
    EXPECT_EQ(back[1].phase, ContactPhase::End);
}

// Destroying or disabling a body takes its pairs away before the step: no End event.
TEST(CollisionPairs, PairTheAdapterRemovesItself_PublishesNoEnd) {
    for (const bool destroy : {true, false}) {
        CoinAndPlayer scene;
        scene.physics.addShape(scene.coinBody, square(0, 1.0f, {}, true));
        scene.physics.addShape(scene.playerBody, square(0, 0.5f));
        ASSERT_EQ(scene.eventsDuring(30).size(), 1u); // inside the coin
        if (destroy) {
            scene.physics.destroyBody(scene.coinBody);
        } else {
            scene.physics.setBodyEnabled(scene.coinBody, false);
        }
        EXPECT_TRUE(scene.eventsDuring(60).empty());
    }
}

// --- US-3.15: raw notifications only update the touching sets (srs.fr.3.56) ---

// The player rests inside the coin's two sensors; the shape that changes is recreated.
TEST(RecreatedShapes, StillTouchingThroughAnotherCollider_PublishNothing) {
    CoinAndPlayer scene;
    scene.physics.addShape(scene.coinBody, square(0, 1.0f, {}, true));
    ShapeId changing = scene.physics.addShape(scene.coinBody, square(1, 1.0f, {}, true));
    scene.physics.addShape(scene.playerBody, square(0, 0.5f));
    ASSERT_EQ(scene.eventsDuring(30).size(), 1u);
    scene.physics.setLinearVelocity(scene.playerBody, Vec2{});

    for (int i = 0; i < 3; ++i) {
        scene.physics.removeShape(changing);
        changing = scene.physics.addShape(scene.coinBody, square(1, 1.2f, {}, true));
        EXPECT_TRUE(scene.eventsDuring(5).empty()) << i;
    }
    // Both pairs are held again, so the End names both.
    scene.physics.setLinearVelocity(scene.playerBody, Vec2{60.0f, 0.0f});
    const std::vector<CollisionEvent> events = scene.eventsDuring(10);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].phase, ContactPhase::End);
    EXPECT_EQ(events[0].colliderPairs, colliderPairBit(0, 0) | colliderPairBit(1, 0));
}

// A shape recreated on another layer (refiltered): its pairs go without an End, and none come
// back when the new layer does not collide; the pair through the other collider stays.
TEST(RecreatedShapes, OnALayerThatDoesNotCollide_LeaveOnlyTheOtherPair) {
    engine::physics_box2d::Box2DPhysicsConfig config;
    config.gravityMetersPerSecondSquared = Vec2{};
    config.layerCollisions[5] = 0; // layer 5 touches nothing
    Box2DPhysicsAdapter physics{config};
    const BodyId coinBody = physics.createBody(coin, BodyDesc{});
    const ShapeId first = physics.addShape(coinBody, square(0, 1.0f, {}, true));
    const ShapeId second = physics.addShape(coinBody, square(1, 1.0f, {}, true));
    BodyDesc moving;
    moving.type = BodyType::Dynamic;
    physics.addShape(physics.createBody(player, moving), square(0, 0.5f));
    physics.step(1.0f / 60.0f);
    ASSERT_EQ(physics.collisionEvents().size(), 1u);

    ShapeDesc apart = square(1, 1.0f, {}, true);
    apart.layer = 5;
    physics.removeShape(second);
    physics.addShape(coinBody, apart);
    for (int i = 0; i < 5; ++i) {
        physics.step(1.0f / 60.0f);
        EXPECT_TRUE(physics.collisionEvents().empty());
    }
    physics.removeShape(first); // the last pair: removed by the adapter, so no End either
    apart.colliderKind = 0;
    physics.addShape(coinBody, apart);
    for (int i = 0; i < 5; ++i) {
        physics.step(1.0f / 60.0f);
        EXPECT_TRUE(physics.collisionEvents().empty());
    }
}

// The only touching shape is recreated while the two stay together, then they really part.
TEST(RecreatedShapes, TheOnlyTouchingOne_EndsOnceWhenTheyPart) {
    CoinAndPlayer scene;
    const ShapeId only = scene.physics.addShape(scene.coinBody, square(0, 1.0f, {}, true));
    scene.physics.addShape(scene.playerBody, square(0, 0.5f));
    ASSERT_EQ(scene.eventsDuring(30).size(), 1u);
    scene.physics.removeShape(only);
    scene.physics.addShape(scene.coinBody, square(0, 1.1f, {}, true));
    const std::vector<CollisionEvent> events = scene.eventsDuring(60);

    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].phase, ContactPhase::End);
}
