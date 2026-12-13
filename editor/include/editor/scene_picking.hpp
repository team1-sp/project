#pragma once

#include <array>
#include <functional>
#include <optional>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/rendering/sprite_draw_list.hpp"

namespace engine {
class World;
}

namespace engine::rendering {
struct SceneOrder;
}

namespace editor {

// The size in pixels of a sprite asset's image as the Scene view draws it, or nothing while it is
// unknown or cannot be loaded; such a sprite is drawn, and picked, as a 1 m square (DEC-58.1).
using ImageSizeLookup = std::function<std::optional<engine::Vec2>(engine::AssetId)>;

// Whether a click or a selection box in the Scene view may select `entity`: false for entities
// hidden with the Hierarchy's eye toggle (srs.fr.18.12) or locked with its lock icon
// (srs.fr.18.13). US-18.3 (#359) adds those icons; until then every entity is pickable
// (DEC-92.1).
using PickableFilter = std::function<bool(engine::EntityId)>;

// A rectangle in world meters, min below and to the left of max.
struct WorldRect {
    engine::Vec2 min{};
    engine::Vec2 max{};
};

// The four corners, in world meters, of the sprite `draw` as the Scene view displays it: an image
// of `imagePixels` at 32 pixels per meter times the absolute world scale, rotated with the entity
// and centred on its position, the same placement as rendering::toScreen().
[[nodiscard]] std::array<engine::Vec2, 4> spriteCorners(const engine::rendering::SpriteDraw& draw,
                                                        engine::Vec2 imagePixels);

// The image size `draw` is displayed with: the lookup's, or the 1 m placeholder's.
[[nodiscard]] engine::Vec2 displayedImagePixels(const engine::rendering::SpriteDraw& draw,
                                                const ImageSizeLookup& imageSize);

// srs.fr.19.7, 19.8: the entity whose displayed sprite lies under `worldPoint`; when several do,
// the one drawn last among the pickable ones (`drawList` is in draw order, srs.fr.4.2). Nothing
// when no pickable sprite is hit.
[[nodiscard]] std::optional<engine::EntityId>
pickSprite(const std::vector<engine::rendering::SpriteDraw>& drawList, engine::Vec2 worldPoint,
           const ImageSizeLookup& imageSize, const PickableFilter& pickable);

// srs.fr.19.9: the pickable entities a selection box covers, in Hierarchy order: an entity with a
// displayed sprite when its whole sprite lies inside `box`, any other enabled entity with a
// Position when its world position does. Disabled entities are not shown and are left out.
[[nodiscard]] std::vector<engine::EntityId>
boxSelect(const engine::World& world, const engine::rendering::SceneOrder& sceneOrder,
          WorldRect box, const ImageSizeLookup& imageSize, const PickableFilter& pickable);

} // namespace editor
