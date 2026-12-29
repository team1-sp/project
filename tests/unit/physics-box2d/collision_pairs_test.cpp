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
