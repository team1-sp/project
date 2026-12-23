// One collision event per entity pair, however many colliders touch (US-3.13; srs.fr.3.53, 3.54).
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <tuple>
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

// --- US-3.19: the touching sets never drift (srs.fr.3.62) ---

// Both shapes of a touching pair are replaced in the same tick, again and again: the late end
// notifications of the old shapes must not remove the pair the new shapes add.
TEST(TouchingSets, BothShapesReplacedEveryTick_KeepThePair) {
    CoinAndPlayer scene;
    ShapeId coinShape = scene.physics.addShape(scene.coinBody, square(0, 1.0f, {}, true));
    ShapeId playerShape = scene.physics.addShape(scene.playerBody, square(0, 0.5f));
    ASSERT_EQ(scene.eventsDuring(30).size(), 1u);
    scene.physics.setLinearVelocity(scene.playerBody, Vec2{});
    for (int i = 0; i < 20; ++i) {
        scene.physics.removeShape(coinShape);
        scene.physics.removeShape(playerShape);
        coinShape = scene.physics.addShape(scene.coinBody, square(0, 1.0f, {}, true));
        playerShape = scene.physics.addShape(scene.playerBody, square(0, 0.5f));
        EXPECT_TRUE(scene.eventsDuring(1).empty()) << i;
    }
    scene.physics.setLinearVelocity(scene.playerBody, Vec2{60.0f, 0.0f});
    EXPECT_EQ(scene.eventsDuring(10).size(), 1u); // one End
}

// Bodies move at random while their shapes and bodies come and go. Whatever Box2D reports, an
// entity pair must begin and end in turn: no End without a Begin, and a second Begin only after
// the adapter itself took a pair of these entities away, which publishes no End (srs.fr.3.56).
// Two runs give the same events.
TEST(TouchingSets, RandomChanges_BeginAndEndInTurnTheSameEveryRun) {
    const auto run = [](unsigned seed) {
        std::mt19937 random(seed); // its sequence is fixed by the standard, unlike distributions
        const auto pick = [&random](unsigned count) {
            return static_cast<std::size_t>(random() % count);
        };
        const auto meters = [&random] { // from -2 to 2
            return static_cast<float>(random() % 4001) / 1000.0f - 2.0f;
        };
        engine::physics_box2d::Box2DPhysicsConfig config;
        config.gravityMetersPerSecondSquared = Vec2{};
        Box2DPhysicsAdapter physics{config};
        struct Item {
            BodyId body{};
            std::array<std::optional<ShapeId>, 3> shapes;
            bool enabled = true;
        };
        constexpr unsigned count = 6;
        std::array<Item, count> items;
        std::vector<bool> changed(count + 1); // the adapter removed pairs of this entity
        for (std::size_t i = 0; i < count; ++i) {
            BodyDesc desc;
            desc.type = i % 3 == 0 ? BodyType::Static : BodyType::Dynamic;
            desc.positionMeters = Vec2{meters(), meters()};
            items[i].body = physics.createBody(EntityId{i + 1}, desc);
        }
        using Key = std::tuple<EntityId, EntityId, bool>;
        std::map<Key, bool> begun;
        std::map<Key, bool> removed;
        std::vector<CollisionEvent> all;
        for (int tick = 0; tick < 600; ++tick) {
            for (std::size_t change = pick(4); change > 0; --change) {
                const std::size_t i = pick(count);
                Item& item = items[i];
                std::optional<ShapeId>& shape = item.shapes[pick(3)];
                const auto kind = static_cast<std::uint8_t>(&shape - item.shapes.data());
                switch (pick(4)) {
                case 0:
                    if (shape) {
                        physics.removeShape(*shape);
                        shape.reset();
                        changed[i + 1] = true;
                    }
                    [[fallthrough]]; // removed and added again in one tick: recreated
                case 1:
                    if (!shape) {
                        shape = physics.addShape(item.body, square(kind, 0.8f, {}, kind == 2));
                    }
                    break;
                case 2:
                    item.enabled = !item.enabled;
                    physics.setBodyEnabled(item.body, item.enabled);
                    changed[i + 1] = true;
                    break;
                default:
                    physics.setTransform(item.body, Vec2{meters(), meters()}, 0.0f);
                    break;
                }
            }
            for (auto& [key, was] : removed) {
                was = was || changed[static_cast<std::size_t>(std::get<0>(key))] ||
                      changed[static_cast<std::size_t>(std::get<1>(key))];
            }
            changed.assign(count + 1, false);
            physics.step(1.0f / 60.0f);
            for (const CollisionEvent& event : physics.collisionEvents()) {
                const Key key{event.entityA, event.entityB, event.sensor};
                const bool begin = event.phase == ContactPhase::Begin;
                EXPECT_LT(event.entityA, event.entityB);
                EXPECT_NE(event.colliderPairs, 0u);
                if (begin) {
                    EXPECT_TRUE(!begun[key] || removed[key]) << "a second Begin, tick " << tick;
                } else {
                    EXPECT_TRUE(begun[key]) << "an End without a Begin, tick " << tick;
                }
                begun[key] = begin;
                removed[key] = false;
                all.push_back(event);
            }
        }
        return all;
    };
    for (const unsigned seed : {1u, 2u, 3u, 4u}) {
        const std::vector<CollisionEvent> first = run(seed);
        const std::vector<CollisionEvent> second = run(seed);
        EXPECT_GT(first.size(), 50u);
        ASSERT_EQ(first.size(), second.size());
        for (std::size_t i = 0; i < first.size(); ++i) {
            EXPECT_EQ(first[i].entityA, second[i].entityA);
            EXPECT_EQ(first[i].entityB, second[i].entityB);
            EXPECT_EQ(first[i].phase, second[i].phase);
            EXPECT_EQ(first[i].colliderPairs, second[i].colliderPairs);
        }
    }
}

// srs.fr.3.61: a refiltered shape loses the pairs its new layer doesn't allow, without an End;
// those it still allows stay, and those it allows again begin by themselves.
TEST(RefilteredShapes, KeepAllowedPairsAndLoseTheOthersSilently) {
    engine::physics_box2d::Box2DPhysicsConfig config;
    config.gravityMetersPerSecondSquared = Vec2{};
    config.layerCollisions[5] = 1u << 2; // layer 5 touches only layer 2
    Box2DPhysicsAdapter physics{config};
    const auto eventsOf = [&physics](int steps) {
        std::vector<CollisionEvent> events;
        for (int i = 0; i < steps; ++i) {
            physics.step(1.0f / 60.0f);
            const auto now = physics.collisionEvents();
            events.insert(events.end(), now.begin(), now.end());
        }
        return events;
    };
    constexpr EntityId other{3};
    const ShapeId sensor =
        physics.addShape(physics.createBody(coin, BodyDesc{}), square(0, 1.0f, {}, true));
    BodyDesc moving;
    moving.type = BodyType::Dynamic;
    moving.positionMeters = Vec2{-0.4f, 0.0f};
    physics.addShape(physics.createBody(player, moving), square(0, 0.5f)); // layer 0
    moving.positionMeters = Vec2{0.4f, 0.0f};
    ShapeDesc onLayer2 = square(0, 0.5f);
    onLayer2.layer = 2;
    const BodyId otherBody = physics.createBody(other, moving);
    physics.addShape(otherBody, onLayer2);
    ASSERT_EQ(eventsOf(2).size(), 2u);

    physics.setShapeLayer(sensor, 5);
    EXPECT_TRUE(eventsOf(5).empty());
    physics.setTransform(otherBody, Vec2{9.0f, 0.0f}, 0.0f); // the pair it kept really ends
    const std::vector<CollisionEvent> ended = eventsOf(5);
    ASSERT_EQ(ended.size(), 1u);
    EXPECT_EQ(ended[0].phase, ContactPhase::End);
    EXPECT_EQ(ended[0].entityB, other);

    physics.setShapeLayer(sensor, 0); // the player never left
    const std::vector<CollisionEvent> back = eventsOf(5);
    ASSERT_EQ(back.size(), 1u);
    EXPECT_EQ(back[0].phase, ContactPhase::Begin);
    EXPECT_EQ(back[0].entityB, player);
}

TEST(RefilteredShapes, ContactPairThatStaysAllowed_PublishesNothing) {
    CoinAndPlayer scene;
    const ShapeId coinShape = scene.physics.addShape(scene.coinBody, square(0, 1.0f));
    scene.physics.setTransform(scene.playerBody, Vec2{-0.74f, 0.0f}, 0.0f);
    scene.physics.addShape(scene.playerBody, square(0, 0.5f));
    scene.physics.setLinearVelocity(scene.playerBody, Vec2{0.1f, 0.0f}); // pressed against it
    ASSERT_EQ(scene.eventsDuring(3).size(), 1u);
    for (std::uint8_t layer = 1; layer < 6; ++layer) {
        scene.physics.setShapeLayer(coinShape, layer);
        EXPECT_TRUE(scene.eventsDuring(3).empty()) << int{layer};
    }
}
