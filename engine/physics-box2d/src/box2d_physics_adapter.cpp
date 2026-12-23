#include "engine/physics_box2d/box2d_physics_adapter.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <box2d/box2d.h>

#include "engine/physics_box2d/polygon_rule.hpp"

namespace engine::physics_box2d {

using physics::BodyDesc;
using physics::BodyId;
using physics::BodyState;
using physics::BodyType;
using physics::CollisionEvent;
using physics::ContactPhase;
using physics::LayerMask;
using physics::RaycastHit;
using physics::ShapeDesc;
using physics::ShapeId;
using physics::ShapeType;

namespace {

b2Vec2 toB2(Vec2 v) {
    return b2Vec2{v.x, v.y};
}

Vec2 fromB2(b2Vec2 v) {
    return Vec2{v.x, v.y};
}

// Box2D's own b2MakeRot and b2Rot_GetAngle are approximations, up to about 0.002 rad off. A body
// that takes its angle from the ECS and gives it back every tick would turn away with them.
b2Rot rotationOf(float angleRadians) {
    return b2Rot{std::cos(angleRadians), std::sin(angleRadians)};
}

float angleOf(b2Rot rotation) {
    return std::atan2(rotation.s, rotation.c);
}

b2BodyType toB2(BodyType type) {
    switch (type) {
    case BodyType::Static:
        return b2_staticBody;
    case BodyType::Kinematic:
        return b2_kinematicBody;
    case BodyType::Dynamic:
        return b2_dynamicBody;
    }
    return b2_staticBody;
}

// Box2D's own ids fit in our 64-bit handles, and a valid id is never 0 (noBody, noShape).
BodyId toBodyId(b2BodyId id) {
    return BodyId{b2StoreBodyId(id)};
}

b2BodyId toB2(BodyId id) {
    return b2LoadBodyId(static_cast<std::uint64_t>(id));
}

ShapeId toShapeId(b2ShapeId id) {
    return ShapeId{b2StoreShapeId(id)};
}

b2ShapeId toB2(ShapeId id) {
    return b2LoadShapeId(static_cast<std::uint64_t>(id));
}

} // namespace

struct Box2DPhysicsAdapter::World {
    struct Body {
        EntityId entity;
        BodyType type;
        float massKilograms;
        // Box2D drops the velocity of a disabled body, so it is kept here until the body is
        // enabled again (srs.fr.3.29).
        struct Velocity {
            b2Vec2 linear;
            float angular;
        };
        std::optional<Velocity> whileDisabled;
    };

    b2WorldId id{};
    int subStepCount = 4;
    std::array<LayerMask, 32> layerCollisions{}; // srs.fr.3.24, made symmetric
    ILogSink* log = nullptr;
    std::map<EntityId, BodyId> bodyOfEntity;
    std::map<BodyId, Body> bodies;
    std::map<ShapeId, BodyId> shapes;
    std::vector<CollisionEvent> events;

    // srs.fr.3.53, 3.54, 3.62: a collider is its entity and its kind. Shapes destroyed since the
    // last step stay here until that step's notifications are processed, so a late notification
    // can still be associated (srs.fr.3.62).
    struct Collider {
        EntityId entity;
        std::uint8_t kind;
        ShapeType type;
        bool sensor;
        std::uint8_t layer;
    };
    std::map<ShapeId, Collider> colliders;
    std::vector<ShapeId> destroyedShapes;

    // The touching collider pairs (kind on the lower entity, kind on the higher one) of each
    // entity pair, separately for contacts and sensor overlaps (srs.fr.3.53, 3.62).
    using PairKey = std::tuple<EntityId, EntityId, bool>; // lower, higher, sensor
    using ColliderPair = std::pair<std::uint8_t, std::uint8_t>;
    std::map<PairKey, std::set<ColliderPair>> touching;
    // The entity pairs whose last published event was a Begin (srs.fr.3.53). A set the adapter
    // emptied itself leaves its pair here, so re-added pairs publish nothing (srs.fr.3.32, 3.56).
    std::set<PairKey> published;

    // srs.fr.3.56: a shape the adapter removes or disables takes its pairs with it, with no End
    // event.
    void forgetPairs(ShapeId shape) {
        const auto it = colliders.find(shape);
        if (it == colliders.end()) {
            return;
        }
        const Collider removed = it->second;
        for (auto pair = touching.begin(); pair != touching.end();) {
            const auto& [low, high, sensor] = pair->first;
            std::erase_if(pair->second, [&](const ColliderPair& p) {
                return (low == removed.entity && p.first == removed.kind) ||
                       (high == removed.entity && p.second == removed.kind);
            });
            pair = pair->second.empty() ? touching.erase(pair) : std::next(pair);
        }
    }

    // srs.fr.3.61: a shape on another layer loses the pairs the layer doesn't allow, in the same
    // way.
    void forgetPairsNotAllowed(ShapeId shape) {
        const Collider moved = colliders.at(shape);
        const auto isAllowed = [&](EntityId entity, std::uint8_t kind) {
            return std::any_of(shapes.begin(), shapes.end(), [&](const auto& other) {
                const Collider& collider = colliders.at(other.first);
                return collider.entity == entity && collider.kind == kind &&
                       (layerCollisions[moved.layer] >> collider.layer & 1u) != 0;
            });
        };
        for (auto pair = touching.begin(); pair != touching.end();) {
            const auto low = std::get<0>(pair->first);
            const auto high = std::get<1>(pair->first);
            std::erase_if(pair->second, [&](const ColliderPair& p) {
                return (low == moved.entity && p.first == moved.kind &&
                        !isAllowed(high, p.second)) ||
                       (high == moved.entity && p.second == moved.kind && !isAllowed(low, p.first));
            });
            pair = pair->second.empty() ? touching.erase(pair) : std::next(pair);
        }
    }

    // The same as forgetPairs() for a shape that is destroyed.
    void forgetShape(ShapeId shape) {
        forgetPairs(shape);
        destroyedShapes.push_back(shape);
    }

    std::optional<Collider> colliderOf(b2ShapeId shape) const {
        const auto it = colliders.find(toShapeId(shape));
        if (it == colliders.end()) {
            return std::nullopt; // srs.fr.3.62: a notification without a collider is ignored
        }
        return it->second;
    }

    void error(const std::string& message) const {
        if (log != nullptr) {
            log->write(LogEntry{LogSeverity::Error, "Physics Adapter: " + message, {}, {}, {}, {}});
        }
    }

    // Box2D accepts only finite values of 0 or more for these; anything else counts as 0.
    float notNegative(float value, const char* what) const {
        if (value >= 0.0f && std::isfinite(value)) {
            return value;
        }
        error(std::string(what) + " must be a finite number of 0 or more; using 0");
        return 0.0f;
    }

    float finiteGravityScale(float value) const {
        if (std::isfinite(value)) {
            return value;
        }
        error("the gravity scale must be a finite number; using 1");
        return 1.0f;
    }

    // The mass of `desc`, or 1 kg for one a dynamic body cannot have.
    float validMass(const BodyDesc& desc, BodyType type, const char* operation) const {
        if (type == BodyType::Dynamic &&
            !(desc.massKilograms > 0.0f && std::isfinite(desc.massKilograms))) {
            error(std::string(operation) + ": a dynamic body needs a mass above 0; using 1 kg");
            return 1.0f;
        }
        return desc.massKilograms;
    }

    // The category bit is the layer (raycasts filter on it, srs.fr.3.17); the mask is the layers
    // it may touch (srs.fr.3.24).
    b2Filter filterOf(std::uint8_t layer) const {
        b2Filter filter = b2DefaultFilter();
        filter.categoryBits = std::uint64_t{1} << layer;
        filter.maskBits = layerCollisions[layer];
        return filter;
    }

    const Body* find(BodyId body, const char* operation) const {
        const auto it = bodies.find(body);
        if (it == bodies.end()) {
            error(std::string(operation) + " was given a body that does not exist");
            return nullptr;
        }
        return &it->second;
    }

    // The rotational inertia of a solid box of `massKilograms` that just holds the body's shapes,
    // in the body's own axes; 0 without shapes or with fixed rotation.
    float inertiaOfBoxAround(BodyId body, float massKilograms) const {
        const b2BodyId b2Body = toB2(body);
        const int count = b2Body_GetShapeCount(b2Body);
        if (count == 0 || b2Body_IsFixedRotation(b2Body)) {
            return 0.0f;
        }
        std::vector<b2ShapeId> b2Shapes(static_cast<std::size_t>(count));
        b2Body_GetShapes(b2Body, b2Shapes.data(), count);
        std::optional<b2AABB> around;
        for (const b2ShapeId shape : b2Shapes) {
            b2AABB bounds{};
            if (b2Shape_GetType(shape) == b2_circleShape) {
                const b2Circle circle = b2Shape_GetCircle(shape);
                bounds = b2ComputeCircleAABB(&circle, b2Transform_identity);
            } else {
                const b2Polygon polygon = b2Shape_GetPolygon(shape);
                bounds = b2ComputePolygonAABB(&polygon, b2Transform_identity);
            }
            around = around ? b2AABB_Union(*around, bounds) : bounds;
        }
        const b2Vec2 size = b2Sub(around->upperBound, around->lowerBound);
        return massKilograms * (size.x * size.x + size.y * size.y) / 12.0f;
    }

    // srs.fr.3.46: Box2D computes the mass data from the shapes, then the RigidBody mass
    // replaces the mass and scales the rotational inertia by the same ratio; the centre of mass
    // stays where the shapes put it. Shapes too small to have a mass (densityOf()) give a centre
    // at the body origin and the rotational inertia of a solid box around them.
    void applyMass(BodyId body) const {
        const Body& record = bodies.at(body);
        if (record.type != BodyType::Dynamic) {
            return;
        }
        const b2BodyId b2Body = toB2(body);
        b2Body_ApplyMassFromShapes(b2Body);
        b2MassData mass = b2Body_GetMassData(b2Body);
        if (mass.mass > 0.0f) {
            mass.rotationalInertia *= record.massKilograms / mass.mass;
        } else {
            mass.center = b2Vec2{0.0f, 0.0f};
            mass.rotationalInertia = inertiaOfBoxAround(body, record.massKilograms);
        }
        mass.mass = record.massKilograms;
        b2Body_SetMassData(b2Body, mass);
    }
};

Box2DPhysicsAdapter::Box2DPhysicsAdapter(Box2DPhysicsConfig config, ILogSink* log)
    : world_(std::make_unique<World>()) {
    world_->log = log;
    world_->subStepCount = config.subStepCount;
    if (config.subStepCount < 1 || config.subStepCount > 8) {
        world_->error("the sub-step count must be 1 to 8; using 4"); // srs.fr.27.8
        world_->subStepCount = 4;
    }
    // srs.fr.2.56, 3.24: two layers collide only when the matrix allows the pair both ways.
    for (std::size_t a = 0; a < 32; ++a) {
        for (std::size_t b = 0; b < 32; ++b) {
            const bool both = (config.layerCollisions[a] >> b & 1u) != 0 &&
                              (config.layerCollisions[b] >> a & 1u) != 0;
            if (both) {
                world_->layerCollisions[a] |= LayerMask{1} << b;
            }
        }
    }
    b2WorldDef def = b2DefaultWorldDef();
    def.gravity = toB2(config.gravityMetersPerSecondSquared);
    world_->id = b2CreateWorld(&def);
}

Box2DPhysicsAdapter::~Box2DPhysicsAdapter() {
    // Destroying the world destroys every body and shape in it.
    b2DestroyWorld(world_->id);
}

BodyId Box2DPhysicsAdapter::createBody(EntityId entity, const BodyDesc& desc) {
    if (entity == noEntity) {
        world_->error("createBody was given no entity");
        return physics::noBody;
    }
    if (world_->bodyOfEntity.contains(entity)) {
        world_->error("createBody: entity " + std::to_string(static_cast<std::uint64_t>(entity)) +
                      " already has a body");
        return physics::noBody;
    }
    const float mass = world_->validMass(desc, desc.type, "createBody");

    b2BodyDef def = b2DefaultBodyDef();
    def.type = toB2(desc.type);
    def.position = toB2(desc.positionMeters);
    def.rotation = rotationOf(desc.angleRadians);
    def.gravityScale = world_->finiteGravityScale(desc.gravityScale);
    def.linearDamping = world_->notNegative(desc.linearDamping, "the linear damping");
    def.fixedRotation = desc.fixedRotation;
    const BodyId body = toBodyId(b2CreateBody(world_->id, &def));

    world_->bodyOfEntity.emplace(entity, body);
    world_->bodies.emplace(body, World::Body{entity, desc.type, mass, std::nullopt});
    world_->applyMass(body);
    return body;
}

void Box2DPhysicsAdapter::destroyBody(BodyId body) {
    const World::Body* record = world_->find(body, "destroyBody");
    if (record == nullptr) {
        return;
    }
    for (const auto& [shape, owner] : world_->shapes) {
        if (owner == body) {
            world_->forgetShape(shape);
        }
    }
    b2DestroyBody(toB2(body)); // also destroys its shapes
    std::erase_if(world_->shapes, [body](const auto& entry) { return entry.second == body; });
    world_->bodyOfEntity.erase(record->entity);
    world_->bodies.erase(body);
}

std::optional<BodyId> Box2DPhysicsAdapter::findBody(EntityId entity) const {
    const auto it = world_->bodyOfEntity.find(entity);
    if (it == world_->bodyOfEntity.end()) {
        return std::nullopt;
    }
    return it->second;
}

void Box2DPhysicsAdapter::setBodyType(BodyId body, BodyType type) {
    if (world_->find(body, "setBodyType") == nullptr) {
        return;
    }
    world_->bodies.at(body).type = type;
    b2Body_SetType(toB2(body), toB2(type));
    world_->applyMass(body);
}

void Box2DPhysicsAdapter::setBodyProperties(BodyId body, const BodyDesc& desc) {
    if (world_->find(body, "setBodyProperties") == nullptr) {
        return;
    }
    World::Body& record = world_->bodies.at(body);
    record.massKilograms = world_->validMass(desc, record.type, "setBodyProperties");
    const b2BodyId b2Body = toB2(body);
    b2Body_SetGravityScale(b2Body, world_->finiteGravityScale(desc.gravityScale));
    b2Body_SetLinearDamping(b2Body, world_->notNegative(desc.linearDamping, "the linear damping"));
    b2Body_SetFixedRotation(b2Body, desc.fixedRotation);
    if (desc.fixedRotation && record.whileDisabled) {
        record.whileDisabled->angular = 0.0f;
    }
    if (!record.whileDisabled) {
        b2Body_SetAwake(b2Body, true); // a sleeping body would not feel the new gravity
    }
    world_->applyMass(body);
}

void Box2DPhysicsAdapter::setBodyEnabled(BodyId body, bool enabled) {
    if (world_->find(body, "setBodyEnabled") == nullptr) {
        return;
    }
    std::optional<World::Body::Velocity>& kept = world_->bodies.at(body).whileDisabled;
    if (enabled != kept.has_value()) {
        return; // already so
    }
    const b2BodyId b2Body = toB2(body);
    if (enabled) {
        b2Body_Enable(b2Body);
        b2Body_SetLinearVelocity(b2Body, kept->linear);
        b2Body_SetAngularVelocity(b2Body, kept->angular);
        kept.reset();
        world_->applyMass(body); // srs.fr.3.57
        return;
    }
    kept =
        World::Body::Velocity{b2Body_GetLinearVelocity(b2Body), b2Body_GetAngularVelocity(b2Body)};
    for (const auto& [shape, owner] : world_->shapes) {
        if (owner == body) {
            world_->forgetPairs(shape);
        }
    }
    b2Body_Disable(b2Body);
}

namespace {

// A shape's geometry in Box2D's terms: a polygon (boxes too) or a circle.
struct Geometry {
    bool circle = false;
    b2Polygon polygon{};
    b2Circle round{};
};

// Builds the geometry of a ShapeDesc, or explains why it is invalid.
std::optional<Geometry> geometryOf(const ShapeDesc& desc, std::string& problem) {
    Geometry geometry;
    switch (desc.type) {
    case ShapeType::Box: {
        const Vec2 size = desc.boxSizeMeters;
        if (!(size.x > 0.0f && size.y > 0.0f)) {
            problem = "a box needs a width and height above 0";
            return std::nullopt;
        }
        geometry.polygon =
            b2MakeOffsetBox(size.x / 2.0f, size.y / 2.0f, toB2(desc.offsetMeters), b2MakeRot(0.0f));
        return geometry;
    }
    case ShapeType::Circle:
        if (!(desc.circleRadiusMeters > 0.0f)) {
            problem = "a circle needs a radius above 0";
            return std::nullopt;
        }
        geometry.circle = true;
        geometry.round = b2Circle{toB2(desc.offsetMeters), desc.circleRadiusMeters};
        return geometry;
    case ShapeType::Polygon: {
        const int count = desc.polygonVertexCount;
        if (count < 3 || count > physics::maxPolygonVertices) {
            problem = "a polygon needs 3 to 8 vertices";
            return std::nullopt;
        }
        std::vector<Vec2> vertices;
        std::vector<b2Vec2> points;
        for (int i = 0; i < count; ++i) {
            const Vec2 vertex = desc.polygonVerticesMeters[static_cast<std::size_t>(i)];
            vertices.push_back(
                Vec2{vertex.x + desc.offsetMeters.x, vertex.y + desc.offsetMeters.y});
            points.push_back(toB2(vertices.back()));
        }
        if (const PolygonCheck check = checkPolygon(vertices); !check.accepted()) {
            problem = check.vertex ? "polygon vertex " + std::to_string(*check.vertex + 1) + " " +
                                         check.problem
                                   : check.problem;
            return std::nullopt;
        }
        const b2Hull hull = b2ComputeHull(points.data(), count);
        geometry.polygon = b2MakePolygon(&hull, 0.0f);
        return geometry;
    }
    }
    problem = "unknown shape type";
    return std::nullopt;
}

} // namespace

namespace {

// The density that lets Box2D compute a shape's part of the mass data: 1, as applyMass() replaces
// the mass (srs.fr.3.46), or 0 for a shape that is too small for it. Box2D asserts that the area
// is above FLT_EPSILON, and it subtracts the inertia of the offset from the whole, which leaves
// nothing (or less) for a tiny shape far from the body origin.
float densityOf(const Geometry& geometry) {
    b2MassData mass{};
    if (geometry.circle) {
        mass = b2ComputeCircleMass(&geometry.round, 1.0f);
    } else {
        const b2Polygon& p = geometry.polygon;
        float area = 0.0f;
        for (int i = 1; i < p.count - 1; ++i) {
            area += 0.5f * b2Cross(b2Sub(p.vertices[i], p.vertices[0]),
                                   b2Sub(p.vertices[i + 1], p.vertices[0]));
        }
        if (!(area > 2.0f * FLT_EPSILON)) {
            return 0.0f;
        }
        mass = b2ComputePolygonMass(&p, 1.0f);
    }
    constexpr float smallestShare = 1e-5f;
    const float own = mass.rotationalInertia - mass.mass * b2Dot(mass.center, mass.center);
    return own > smallestShare * mass.rotationalInertia ? 1.0f : 0.0f;
}

} // namespace

ShapeId Box2DPhysicsAdapter::addShape(BodyId body, const ShapeDesc& desc) {
    if (world_->find(body, "addShape") == nullptr) {
        return physics::noShape;
    }
    if (desc.colliderKind >= physics::maxColliderKinds || desc.layer > 31) {
        world_->error("addShape: the collider kind must be below 5 and the layer 0 to 31");
        return physics::noShape;
    }
    std::string problem;
    const std::optional<Geometry> geometry = geometryOf(desc, problem);
    if (!geometry) {
        world_->error("addShape: " + problem);
        return physics::noShape;
    }

    b2ShapeDef def = b2DefaultShapeDef();
    def.density = densityOf(*geometry);
    def.material.friction = world_->notNegative(desc.friction, "the friction");
    def.material.restitution = world_->notNegative(desc.restitution, "the restitution");
    def.isSensor = desc.isSensor;
    // Off by default in v3.1.1 (research/box2d.md E-026); on for every shape (srs.fr.3.15-3.16).
    def.enableContactEvents = true;
    def.enableSensorEvents = true;
    def.updateBodyMass = false; // applyMass runs once below
    def.filter = world_->filterOf(desc.layer);

    const b2BodyId b2Body = toB2(body);
    const b2ShapeId shape = geometry->circle
                                ? b2CreateCircleShape(b2Body, &def, &geometry->round)
                                : b2CreatePolygonShape(b2Body, &def, &geometry->polygon);
    const ShapeId id = toShapeId(shape);
    world_->shapes.emplace(id, body);
    world_->colliders.insert_or_assign(id, World::Collider{world_->bodies.at(body).entity,
                                                           desc.colliderKind, desc.type,
                                                           desc.isSensor, desc.layer});
    world_->applyMass(body); // srs.fr.3.33
    return id;
}

void Box2DPhysicsAdapter::updateShape(ShapeId shape, const ShapeDesc& desc) {
    const auto it = world_->colliders.find(shape);
    if (it == world_->colliders.end() || !world_->shapes.contains(shape)) {
        world_->error("updateShape was given a shape that does not exist");
        return;
    }
    if (it->second.type != desc.type || it->second.sensor != desc.isSensor) {
        world_->error("updateShape cannot change the shape type or is-sensor value; remove the "
                      "shape and add a new one");
        return;
    }
    std::string problem;
    const std::optional<Geometry> geometry = geometryOf(desc, problem);
    if (!geometry) {
        world_->error("updateShape: " + problem);
        return;
    }
    const b2ShapeId b2Shape = toB2(shape);
    if (geometry->circle) {
        b2Shape_SetCircle(b2Shape, &geometry->round);
    } else {
        b2Shape_SetPolygon(b2Shape, &geometry->polygon);
    }
    b2Shape_SetDensity(b2Shape, densityOf(*geometry), false);
    setShapeMaterial(shape, desc.friction, desc.restitution);
    world_->applyMass(world_->shapes.at(shape)); // srs.fr.3.33
}

void Box2DPhysicsAdapter::setShapeMaterial(ShapeId shape, float friction, float restitution) {
    if (!world_->shapes.contains(shape)) {
        world_->error("setShapeMaterial was given a shape that does not exist");
        return;
    }
    // Box2D reads both again for every contact in every step.
    b2Shape_SetFriction(toB2(shape), world_->notNegative(friction, "the friction"));
    b2Shape_SetRestitution(toB2(shape), world_->notNegative(restitution, "the restitution"));
}

void Box2DPhysicsAdapter::setShapeLayer(ShapeId shape, std::uint8_t layer) {
    if (!world_->shapes.contains(shape) || layer > 31) {
        world_->error("setShapeLayer needs a shape that exists and a layer from 0 to 31");
        return;
    }
    world_->colliders.at(shape).layer = layer;
    b2Shape_SetFilter(toB2(shape), world_->filterOf(layer)); // its contacts start again
    world_->forgetPairsNotAllowed(shape);
}

void Box2DPhysicsAdapter::removeShape(ShapeId shape) {
    const auto it = world_->shapes.find(shape);
    if (it == world_->shapes.end()) {
        world_->error("removeShape was given a shape that does not exist");
        return;
    }
    const BodyId body = it->second;
    world_->forgetShape(shape);
    b2DestroyShape(toB2(shape), false);
    world_->shapes.erase(it);
    world_->applyMass(body); // srs.fr.3.33
}

void Box2DPhysicsAdapter::setTransform(BodyId body, Vec2 positionMeters, float angleRadians) {
    if (world_->find(body, "setTransform") != nullptr) {
        // Box2D wakes nothing here: a sleeping body would hang in the air, moved or left behind.
        const b2BodyId moved = toB2(body);
        std::vector<b2ContactData> contacts(
            static_cast<std::size_t>(b2Body_GetContactCapacity(moved)));
        contacts.resize(static_cast<std::size_t>(
            b2Body_GetContactData(moved, contacts.data(), static_cast<int>(contacts.size()))));
        for (const b2ContactData& contact : contacts) {
            b2Body_SetAwake(b2Shape_GetBody(contact.shapeIdA), true);
            b2Body_SetAwake(b2Shape_GetBody(contact.shapeIdB), true);
        }
        b2Body_SetTransform(moved, toB2(positionMeters), rotationOf(angleRadians));
        b2Body_SetAwake(moved, true);
    }
}

void Box2DPhysicsAdapter::setLinearVelocity(BodyId body, Vec2 velocityMetersPerSecond) {
    if (world_->find(body, "setLinearVelocity") == nullptr) {
        return;
    }
    if (auto& kept = world_->bodies.at(body).whileDisabled) {
        kept->linear = toB2(velocityMetersPerSecond);
        return;
    }
    b2Body_SetLinearVelocity(toB2(body), toB2(velocityMetersPerSecond));
}

void Box2DPhysicsAdapter::applyForce(BodyId body, Vec2 forceNewtons) {
    if (world_->find(body, "applyForce") != nullptr) {
        b2Body_ApplyForceToCenter(toB2(body), toB2(forceNewtons), true);
    }
}

void Box2DPhysicsAdapter::applyImpulse(BodyId body, Vec2 impulseNewtonSeconds) {
    if (world_->find(body, "applyImpulse") != nullptr) {
        b2Body_ApplyLinearImpulseToCenter(toB2(body), toB2(impulseNewtonSeconds), true);
    }
}

void Box2DPhysicsAdapter::step(float dtSeconds) {
    world_->events.clear();
    if (!(dtSeconds > 0.0f && std::isfinite(dtSeconds))) {
        world_->error("step needs a time step above 0");
        return;
    }
    b2World_Step(world_->id, dtSeconds, world_->subStepCount);

    // srs.fr.3.62: Box2D's notifications are raw input to the touching sets, ends before begins,
    // each in sorted collider-pair order; they are only valid until the next step.
    struct Raw {
        EntityId low;
        std::uint8_t lowKind;
        EntityId high;
        std::uint8_t highKind;
        bool sensor;
        auto key() const { return std::tie(low, lowKind, high, highKind, sensor); }
    };
    const auto raw = [this](b2ShapeId a, b2ShapeId b, bool sensor) -> std::optional<Raw> {
        const auto colliderA = world_->colliderOf(a);
        const auto colliderB = world_->colliderOf(b);
        if (!colliderA || !colliderB || colliderA->entity == colliderB->entity) {
            return std::nullopt;
        }
        const auto [low, high] = colliderA->entity < colliderB->entity
                                     ? std::pair{*colliderA, *colliderB}
                                     : std::pair{*colliderB, *colliderA};
        return Raw{low.entity, low.kind, high.entity, high.kind, sensor};
    };
    std::vector<Raw> ends;
    std::vector<Raw> begins;
    const auto collect = [&](std::vector<Raw>& into, b2ShapeId a, b2ShapeId b, bool sensor) {
        if (const std::optional<Raw> r = raw(a, b, sensor)) {
            into.push_back(*r);
        }
    };
    const b2ContactEvents contacts = b2World_GetContactEvents(world_->id);
    for (int i = 0; i < contacts.endCount; ++i) {
        collect(ends, contacts.endEvents[i].shapeIdA, contacts.endEvents[i].shapeIdB, false);
    }
    for (int i = 0; i < contacts.beginCount; ++i) {
        collect(begins, contacts.beginEvents[i].shapeIdA, contacts.beginEvents[i].shapeIdB, false);
    }
    const b2SensorEvents sensors = b2World_GetSensorEvents(world_->id);
    for (int i = 0; i < sensors.endCount; ++i) {
        collect(ends, sensors.endEvents[i].sensorShapeId, sensors.endEvents[i].visitorShapeId,
                true);
    }
    for (int i = 0; i < sensors.beginCount; ++i) {
        collect(begins, sensors.beginEvents[i].sensorShapeId, sensors.beginEvents[i].visitorShapeId,
                true);
    }
    const auto byKey = [](const Raw& x, const Raw& y) { return x.key() < y.key(); };
    std::sort(ends.begin(), ends.end(), byKey);
    std::sort(begins.begin(), begins.end(), byKey);

    // srs.fr.3.53: compare each changed entity pair's set before and after the notifications.
    std::map<World::PairKey, std::set<World::ColliderPair>> before;
    const auto apply = [&](const Raw& r, bool add) {
        const World::PairKey key{r.low, r.high, r.sensor};
        std::set<World::ColliderPair>& pairs = world_->touching[key];
        before.try_emplace(key, pairs);
        if (add) {
            pairs.insert({r.lowKind, r.highKind});
        } else {
            pairs.erase({r.lowKind, r.highKind});
        }
    };
    for (const Raw& r : ends) {
        apply(r, false);
    }
    for (const Raw& r : begins) {
        apply(r, true);
    }
    const auto mask = [](const std::set<World::ColliderPair>& pairs) {
        std::uint32_t bits = 0;
        for (const auto& [kindA, kindB] : pairs) {
            bits |= physics::colliderPairBit(kindA, kindB);
        }
        return bits;
    };
    // An event goes out when the pair's touching state differs from what was last published.
    // Only Box2D's own end notifications can end a pair publicly: a pair the adapter emptied by
    // removing or recreating shapes (srs.fr.3.56) is dropped from `published` silently.
    for (const auto& [key, was] : before) { // in (lower, higher, sensor) order
        const auto& [low, high, sensor] = key;
        const auto it = world_->touching.find(key);
        const bool isTouching = it != world_->touching.end() && !it->second.empty();
        const bool wasPublished = world_->published.contains(key);
        if (isTouching && !wasPublished) {
            world_->events.push_back(
                CollisionEvent{low, high, ContactPhase::Begin, sensor, mask(it->second)});
            world_->published.insert(key);
        } else if (!isTouching && wasPublished) {
            if (!was.empty()) { // Box2D ended the last pairs in this step
                world_->events.push_back(
                    CollisionEvent{low, high, ContactPhase::End, sensor, mask(was)});
            }
            world_->published.erase(key);
        }
        if (it != world_->touching.end() && it->second.empty()) {
            world_->touching.erase(it);
        }
    }
    std::erase_if(world_->published,
                  [this](const World::PairKey& key) { return !world_->touching.contains(key); });

    for (const ShapeId shape : world_->destroyedShapes) {
        world_->colliders.erase(shape);
    }
    world_->destroyedShapes.clear();
}

BodyState Box2DPhysicsAdapter::bodyState(BodyId body) const {
    const World::Body* record = world_->find(body, "bodyState");
    if (record == nullptr) {
        return BodyState{};
    }
    const b2BodyId b2Body = toB2(body);
    if (record->whileDisabled) {
        return BodyState{fromB2(b2Body_GetPosition(b2Body)), angleOf(b2Body_GetRotation(b2Body)),
                         fromB2(record->whileDisabled->linear), record->whileDisabled->angular};
    }
    return BodyState{fromB2(b2Body_GetPosition(b2Body)), angleOf(b2Body_GetRotation(b2Body)),
                     fromB2(b2Body_GetLinearVelocity(b2Body)), b2Body_GetAngularVelocity(b2Body)};
}

std::span<const CollisionEvent> Box2DPhysicsAdapter::collisionEvents() const {
    return world_->events;
}

std::optional<RaycastHit> Box2DPhysicsAdapter::raycast(Vec2 originMeters, Vec2 direction,
                                                       float maxDistanceMeters, LayerMask layers,
                                                       bool includeSensors) const {
    const float length = std::hypot(direction.x, direction.y);
    if (!(length > 0.0f && std::isfinite(length)) ||
        !(maxDistanceMeters > 0.0f && std::isfinite(maxDistanceMeters))) {
        world_->error("raycast needs a direction and a maximum distance that is a finite number "
                      "above 0");
        return std::nullopt;
    }
    b2QueryFilter filter = b2DefaultQueryFilter();
    filter.maskBits = layers; // a shape's category bit is its layer

    struct Search {
        const World* world;
        bool includeSensors;
        b2Vec2 origin;
        float maxDistance;
        std::optional<RaycastHit> best;

        void consider(b2ShapeId shape, RaycastHit hit) {
            const std::optional<World::Collider> collider = world->colliderOf(shape);
            if (!collider || (!includeSensors && b2Shape_IsSensor(shape))) {
                return;
            }
            hit.entity = collider->entity;
            if (!best || hit.distanceMeters < best->distanceMeters ||
                (hit.distanceMeters == best->distanceMeters && hit.entity < best->entity)) {
                best = hit;
            }
        }
    } search{world_.get(), includeSensors, toB2(originMeters), maxDistanceMeters, std::nullopt};

    // A start inside a collider is a hit at distance 0 at the start (srs.fr.3.17).
    constexpr float tiny = 1e-4f;
    const b2AABB around{b2Vec2{originMeters.x - tiny, originMeters.y - tiny},
                        b2Vec2{originMeters.x + tiny, originMeters.y + tiny}};
    b2World_OverlapAABB(
        world_->id, around, filter,
        [](b2ShapeId shape, void* context) {
            auto& s = *static_cast<Search*>(context);
            if (b2Shape_TestPoint(shape, s.origin)) {
                s.consider(shape, RaycastHit{noEntity, fromB2(s.origin), Vec2{}, 0.0f});
            }
            return true;
        },
        &search);
    if (search.best) {
        return search.best;
    }

    const b2Vec2 translation{direction.x / length * maxDistanceMeters,
                             direction.y / length * maxDistanceMeters};
    b2World_CastRay(
        world_->id, toB2(originMeters), translation, filter,
        [](b2ShapeId shape, b2Vec2 point, b2Vec2 normal, float fraction, void* context) {
            auto& s = *static_cast<Search*>(context);
            s.consider(shape, RaycastHit{noEntity, fromB2(point), fromB2(normal),
                                         fraction * s.maxDistance});
            return 1.0f; // keep going: every hit is compared, for the tie rule
        },
        &search);
    return search.best;
}

float Box2DPhysicsAdapter::bodyMassKilograms(BodyId body) const {
    if (world_->find(body, "bodyMassKilograms") == nullptr) {
        return 0.0f;
    }
    return b2Body_GetMass(toB2(body));
}

float Box2DPhysicsAdapter::bodyInertiaKilogramMetersSquared(BodyId body) const {
    if (world_->find(body, "bodyInertiaKilogramMetersSquared") == nullptr) {
        return 0.0f;
    }
    return b2Body_GetRotationalInertia(toB2(body));
}

Vec2 Box2DPhysicsAdapter::bodyCentreOfMassMeters(BodyId body) const {
    if (world_->find(body, "bodyCentreOfMassMeters") == nullptr) {
        return Vec2{};
    }
    return fromB2(b2Body_GetLocalCenterOfMass(toB2(body)));
}

} // namespace engine::physics_box2d
