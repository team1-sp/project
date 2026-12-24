#include "editor/entity_creation.hpp"

#include "editor/entity_navigation.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/input_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/world.hpp"

namespace editor {

namespace {

// The project's tag list in Phase 1 is Untagged, Obstacle (DEC-042).

// Sprites have no image yet (DEC-58.1), so each kind has its own colour (RGBA).
constexpr std::uint32_t greyTint = 0xB0B0B0FFu;
constexpr std::uint32_t blueTint = 0x4A90E2FFu;
constexpr std::uint32_t brownTint = 0x8B5A2BFFu;
constexpr std::uint32_t goldTint = 0xF5C542FFu;
constexpr std::uint32_t purpleTint = 0x9B59B6FFu;
constexpr std::uint32_t greenTint = 0x2ECC71FFu;

engine::SpriteComponent tinted(std::uint32_t tint) {
    engine::SpriteComponent sprite;
    sprite.tint = tint;
    return sprite;
}

engine::RigidBodyComponent body(engine::RigidBodyType type) {
    engine::RigidBodyComponent rigidBody;
    rigidBody.bodyType = type;
    return rigidBody;
}

engine::BoxColliderComponent sensorBox() {
    engine::BoxColliderComponent box;
    box.isSensor = true;
    return box;
}

engine::CircleColliderComponent sensorCircle() {
    engine::CircleColliderComponent circle;
    circle.isSensor = true;
    return circle;
}

} // namespace

const char* menuLabel(NewEntityKind kind) {
    switch (kind) {
    case NewEntityKind::Empty:
        return "Create Empty";
    case NewEntityKind::Sprite:
        return "Sprite";
    case NewEntityKind::Box:
        return "Box";
    case NewEntityKind::Circle:
        return "Circle";
    case NewEntityKind::Polygon:
        return "Polygon";
    case NewEntityKind::Camera:
        return "Camera";
    case NewEntityKind::DemoPlayer:
        return "Player";
    case NewEntityKind::DemoObstacle:
        return "Obstacle";
    case NewEntityKind::DemoCollectible:
        return "Collectible";
    case NewEntityKind::DemoUnlockable:
        return "Unlockable";
    case NewEntityKind::DemoObjective:
        return "Objective";
    }
    return "";
}

const char* defaultName(NewEntityKind kind) {
    return kind == NewEntityKind::Empty ? "Entity" : menuLabel(kind);
}

const std::vector<NewEntityKind>& twoDObjectKinds() {
    static const std::vector<NewEntityKind> kinds{NewEntityKind::Sprite, NewEntityKind::Box,
                                                  NewEntityKind::Circle, NewEntityKind::Polygon,
                                                  NewEntityKind::Camera};
    return kinds;
}

const std::vector<NewEntityKind>& demoKinds() {
    static const std::vector<NewEntityKind> kinds{
        NewEntityKind::DemoPlayer, NewEntityKind::DemoObstacle, NewEntityKind::DemoCollectible,
        NewEntityKind::DemoUnlockable, NewEntityKind::DemoObjective};
    return kinds;
}

engine::AssetId demoItem() {
    static const engine::AssetId item = engine::assetIdFromName("item:Key");
    return item;
}

Placement entityMenuPlacement(const engine::World& world, const EntityNavigation& selection,
                              engine::AssetId scene, engine::Vec2 sceneViewCentre) {
    const std::vector<engine::EntityId>& selected = selection.selectedEntities();
    if (selected.size() == 1) {
        const std::optional<engine::Entity> parent = world.find(selected.front());
        if (parent && world.get<engine::EntityInfoComponent>(*parent).sourceScene == scene) {
            return {selected.front(), {}};
        }
    }
    return {engine::noEntity, sceneViewCentre};
}

void buildNewEntity(engine::World& world, engine::EntityId id, NewEntityKind kind,
                    const Placement& placement) {
    const std::optional<engine::Entity> found = world.find(id);
    if (!found) {
        return;
    }
    const engine::Entity e = *found;
    (void)world.get<engine::NameComponent>(e).name.assign(defaultName(kind));
    if (placement.parent != engine::noEntity) {
        if (const std::optional<engine::Entity> parent = world.find(placement.parent)) {
            world.setParent(e, *parent);
        }
    }
    engine::PositionComponent position;
    position.xMeters = placement.position.x;
    position.yMeters = placement.position.y;
    world.add(e, position);

    switch (kind) {
    case NewEntityKind::Empty:
        break;
    case NewEntityKind::Sprite:
        world.add(e, tinted(engine::whiteTint));
        break;
    case NewEntityKind::Box:
        world.add(e, engine::VelocityComponent{});
        world.add(e, tinted(greyTint));
        world.add(e, engine::RigidBodyComponent{});
        world.add(e, engine::BoxColliderComponent{});
        break;
    case NewEntityKind::Circle:
        world.add(e, engine::VelocityComponent{});
        world.add(e, tinted(greyTint));
        world.add(e, engine::RigidBodyComponent{});
        world.add(e, engine::CircleColliderComponent{});
        break;
    case NewEntityKind::Polygon:
        world.add(e, engine::VelocityComponent{});
        world.add(e, tinted(greyTint));
        world.add(e, engine::RigidBodyComponent{});
        world.add(e, engine::PolygonColliderComponent{});
        break;
    case NewEntityKind::Camera:
        world.add(e, engine::CameraComponent{});
        break;
    case NewEntityKind::DemoPlayer: {
        world.add(e, engine::VelocityComponent{});
        world.add(e, tinted(blueTint));
        engine::RigidBodyComponent player = body(engine::RigidBodyType::Dynamic);
        // A top-down player: moved only by its input, never by gravity, and never tipped over.
        player.gravityScale = 0.0f;
        player.fixedRotation = true;
        world.add(e, player);
        world.add(e, engine::BoxColliderComponent{});
        world.add(e, engine::PlayerInputComponent{});
        world.add(e, engine::InventoryComponent{});
        break;
    }
    case NewEntityKind::DemoObstacle:
        world.get<engine::EntityInfoComponent>(e).tag = engine::obstacleTag;
        world.add(e, tinted(brownTint));
        world.add(e, engine::BoxColliderComponent{});
        break;
    case NewEntityKind::DemoCollectible:
        world.add(e, tinted(goldTint));
        world.add(e, sensorCircle());
        world.add(e, engine::CollectibleComponent{demoItem()});
        break;
    case NewEntityKind::DemoUnlockable: {
        world.add(e, engine::VelocityComponent{});
        world.add(e, tinted(purpleTint));
        world.add(e, body(engine::RigidBodyType::Static));
        world.add(e, engine::BoxColliderComponent{});
        engine::UnlockableComponent unlockable;
        unlockable.requiredItem = demoItem();
        world.add(e, unlockable);
        break;
    }
    case NewEntityKind::DemoObjective:
        world.add(e, tinted(greenTint));
        world.add(e, sensorBox());
        world.add(e, engine::ObjectiveComponent{});
        break;
    }
}

} // namespace editor
