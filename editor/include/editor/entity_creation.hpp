#pragma once

#include <optional>
#include <string>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/asset_id.hpp"

namespace engine {
class World;
}

namespace editor {

class EntityNavigation;

// The entities the Entity menu creates (D-04, US-21.1): Create Empty, the 2D Object items and the
// Demo items (srs.fr.21.1 to 21.7). The Hierarchy's + button shows the same items (srs.fr.18.17).
enum class NewEntityKind {
    Empty,
    Sprite,
    Box,
    Circle,
    Polygon,
    Camera,
    DemoPlayer,
    DemoObstacle,
    DemoCollectible,
    DemoUnlockable,
    DemoObjective,
};

// The menu label ("Create Empty", "Box", "Player") and the new entity's name ("Entity", "Box",
// "Player").
[[nodiscard]] const char* menuLabel(NewEntityKind kind);
[[nodiscard]] const char* defaultName(NewEntityKind kind);
[[nodiscard]] const std::vector<NewEntityKind>& twoDObjectKinds();
[[nodiscard]] const std::vector<NewEntityKind>& demoKinds();

// The item a demo Collectible carries and a demo Unlockable requires, so the two work together.
[[nodiscard]] engine::AssetId demoItem();

// Where a new entity goes (srs.fr.21.13): under `parent` (noEntity for the scene root) at the
// local position `position`.
struct Placement {
    engine::EntityId parent = engine::noEntity;
    engine::Vec2 position{};

    friend bool operator==(const Placement&, const Placement&) = default;
};

// srs.fr.21.13 for the Entity menu, its shortcuts and the Hierarchy's + button: a child of the
// selected entity at local position zero when exactly one entity is selected and it belongs to the
// active scene `scene`; otherwise at the scene root at the centre of the Scene view.
[[nodiscard]] Placement entityMenuPlacement(const engine::World& world,
                                            const EntityNavigation& selection,
                                            engine::AssetId scene, engine::Vec2 sceneViewCentre);

// Gives the entity `id` (just created, with its built-in components) the name and components of
// `kind` and puts it at `placement`:
//   Empty      Position
//   Sprite     Position, Sprite
//   Box        Position, Velocity, Sprite, RigidBody, BoxCollider
//   Circle     Position, Velocity, Sprite, RigidBody, CircleCollider
//   Polygon    Position, Velocity, Sprite, RigidBody, PolygonCollider
//   Camera     Position, Camera
//   Player     Position, Velocity, Sprite, RigidBody (dynamic, no gravity, fixed rotation),
//              BoxCollider, PlayerInput (Inventory joins it with US-12.2)
//   Obstacle   Position, Sprite, BoxCollider, no RigidBody (srs.fr.12.14); tag Obstacle
//   Collectible Position, Sprite, CircleCollider (sensor), Collectible (the demo item)
//   Unlockable Position, Sprite, RigidBody (static), BoxCollider, Unlockable (needs the demo item)
//   Objective  Position, Sprite, BoxCollider (sensor), Objective
// A collider gets Velocity with its RigidBody, which srs.fr.3.36 requires. Sprites have no image
// yet, so each kind has its own tint and the renderer draws a 1 m square (DEC-58.1). The World's
// types must include the Editor's (makeEditorTypes).
void buildNewEntity(engine::World& world, engine::EntityId id, NewEntityKind kind,
                    const Placement& placement);

} // namespace editor
