#include "editor/scene_picking.hpp"

#include <cmath>
#include <unordered_map>

#include "engine/ecs/world.hpp"
#include "engine/rendering/scene_order.hpp"
#include "engine/rendering/sprite_view.hpp"

namespace editor {

using engine::Vec2;
using engine::rendering::SpriteDraw;

namespace {

// Half the displayed size of `draw` in meters, along the sprite's own axes.
Vec2 halfSize(const SpriteDraw& draw, Vec2 imagePixels) {
    const float perMeter = 2.0F * engine::rendering::pixelsPerMeter;
    return Vec2{imagePixels.x * std::fabs(draw.transform.scale.x) / perMeter,
                imagePixels.y * std::fabs(draw.transform.scale.y) / perMeter};
}

bool inside(WorldRect box, Vec2 p) {
    return p.x >= box.min.x && p.x <= box.max.x && p.y >= box.min.y && p.y <= box.max.y;
}

} // namespace

Vec2 displayedImagePixels(const SpriteDraw& draw, const ImageSizeLookup& imageSize) {
    if (imageSize) {
        if (const std::optional<Vec2> size = imageSize(draw.sprite)) {
            return *size;
        }
    }
    // The placeholder is a 1 m square (SpriteRenderer::drawSprites).
    return Vec2{engine::rendering::pixelsPerMeter, engine::rendering::pixelsPerMeter};
}

std::array<Vec2, 4> spriteCorners(const SpriteDraw& draw, Vec2 imagePixels) {
    const Vec2 half = halfSize(draw, imagePixels);
    const std::array<Vec2, 4> local{Vec2{-half.x, -half.y}, Vec2{half.x, -half.y},
                                    Vec2{half.x, half.y}, Vec2{-half.x, half.y}};
    std::array<Vec2, 4> corners{};
    for (std::size_t i = 0; i < local.size(); ++i) {
        const Vec2 turned = engine::rotate(draw.transform.rotationRadians, local[i]);
        corners[i] =
            Vec2{draw.transform.position.x + turned.x, draw.transform.position.y + turned.y};
    }
    return corners;
}

std::optional<engine::EntityId> pickSprite(const std::vector<SpriteDraw>& drawList, Vec2 worldPoint,
                                           const ImageSizeLookup& imageSize,
                                           const PickableFilter& pickable) {
    // The last drawn sprite is on top (srs.fr.4.2), so the search runs backwards.
    for (auto it = drawList.rbegin(); it != drawList.rend(); ++it) {
        if (pickable && !pickable(it->entity)) {
            continue;
        }
        const Vec2 half = halfSize(*it, displayedImagePixels(*it, imageSize));
        const Vec2 local = engine::rotate(
            -it->transform.rotationRadians,
            Vec2{worldPoint.x - it->transform.position.x, worldPoint.y - it->transform.position.y});
        if (std::fabs(local.x) <= half.x && std::fabs(local.y) <= half.y) {
            return it->entity;
        }
    }
    return std::nullopt;
}

std::vector<engine::EntityId> boxSelect(const engine::World& world,
                                        const engine::rendering::SceneOrder& sceneOrder,
                                        WorldRect box, const ImageSizeLookup& imageSize,
                                        const PickableFilter& pickable) {
    std::unordered_map<engine::EntityId, const SpriteDraw*> sprites;
    const std::vector<SpriteDraw> drawList =
        engine::rendering::buildSpriteDrawList(world, sceneOrder);
    for (const SpriteDraw& draw : drawList) {
        sprites.emplace(draw.entity, &draw);
    }

    std::vector<engine::EntityId> selected;
    engine::rendering::forEachInHierarchyOrder(
        world, sceneOrder, [&](const engine::rendering::OrderedEntity& visit) {
            if (!world.isEnabled(visit.entity)) {
                return;
            }
            const engine::EntityId id = world.idOf(visit.entity);
            if (pickable && !pickable(id)) {
                return;
            }
            bool covered = false;
            if (const auto found = sprites.find(id); found != sprites.end()) {
                covered = true;
                for (const Vec2 corner : spriteCorners(
                         *found->second, displayedImagePixels(*found->second, imageSize))) {
                    covered = covered && inside(box, corner);
                }
            } else if (visit.hasPosition) {
                covered = inside(box, visit.transform.position);
            }
            if (covered) {
                selected.push_back(id);
            }
        });
    return selected;
}

} // namespace editor
