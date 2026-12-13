#include "editor/collider_editing.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <string>
#include <utility>

#include "editor/inspector.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/world.hpp"
#include "engine/rendering/camera_view.hpp"
#include "engine/rendering/scene_order.hpp"
#include "engine/rendering/sprite_view.hpp"

namespace editor {

namespace {

using engine::Vec2;

constexpr float minimumSize = 0.001F; // srs.fr.22.56
constexpr float tiny = 1e-6F;

// A collider's shape space is scaled by the entity's scale, then rotated and moved (scene_view.cpp
// draws the outlines the same way).
Vec2 toWorld(const engine::WorldTransform& t, Vec2 local) {
    const float c = std::cos(t.rotationRadians);
    const float s = std::sin(t.rotationRadians);
    return Vec2{t.position.x + local.x * c - local.y * s, t.position.y + local.x * s + local.y * c};
}

Vec2 fromWorld(const engine::WorldTransform& t, Vec2 world) {
    const float c = std::cos(t.rotationRadians);
    const float s = std::sin(t.rotationRadians);
    const Vec2 d{world.x - t.position.x, world.y - t.position.y};
    return Vec2{d.x * c + d.y * s, -d.x * s + d.y * c};
}

struct Shape {
    engine::Entity entity;
    engine::WorldTransform transform;
};

std::optional<Shape> shapeOf(const engine::World& world, engine::EntityId id, engine::TypeId type) {
    const std::optional<engine::Entity> e = world.find(id);
    if (!e || world.component(*e, type) == nullptr || !world.isComponentEnabled(*e, type)) {
        return std::nullopt;
    }
    return Shape{*e, engine::rendering::worldTransformOf(world, *e)};
}

float divided(float value, float by) {
    return std::fabs(by) < tiny ? 0.0F : value / by;
}

} // namespace

std::vector<ColliderHandleView> colliderHandles(const engine::World& world, engine::EntityId entity,
                                                engine::TypeId type) {
    std::vector<ColliderHandleView> handles;
    const std::optional<Shape> shape = shapeOf(world, entity, type);
    if (!shape) {
        return handles;
    }
    const engine::WorldTransform& t = shape->transform;
    const Vec2 abs{std::fabs(t.scale.x), std::fabs(t.scale.y)};
    if (type == engine::typeIdOf<engine::BoxColliderComponent>()) {
        const auto& box = world.get<engine::BoxColliderComponent>(shape->entity);
        const Vec2 c{box.offsetXMeters * t.scale.x, box.offsetYMeters * t.scale.y};
        const Vec2 half{box.widthMeters * abs.x / 2.0F, box.heightMeters * abs.y / 2.0F};
        handles.push_back({ColliderHandle::Left, toWorld(t, Vec2{c.x - half.x, c.y})});
        handles.push_back({ColliderHandle::Right, toWorld(t, Vec2{c.x + half.x, c.y})});
        handles.push_back({ColliderHandle::Bottom, toWorld(t, Vec2{c.x, c.y - half.y})});
        handles.push_back({ColliderHandle::Top, toWorld(t, Vec2{c.x, c.y + half.y})});
        handles.push_back({ColliderHandle::Centre, toWorld(t, c)});
    } else if (type == engine::typeIdOf<engine::CircleColliderComponent>()) {
        const auto& circle = world.get<engine::CircleColliderComponent>(shape->entity);
        const Vec2 c{circle.offsetXMeters * t.scale.x, circle.offsetYMeters * t.scale.y};
        const float r = circle.radiusMeters * std::max(abs.x, abs.y);
        for (const Vec2 side : {Vec2{r, 0.0F}, Vec2{0.0F, r}, Vec2{-r, 0.0F}, Vec2{0.0F, -r}}) {
            handles.push_back(
                {ColliderHandle::Radius, toWorld(t, Vec2{c.x + side.x, c.y + side.y})});
        }
        handles.push_back({ColliderHandle::Centre, toWorld(t, c)});
    } else if (type == engine::typeIdOf<engine::PolygonColliderComponent>()) {
        const auto& polygon = world.get<engine::PolygonColliderComponent>(shape->entity);
        handles.push_back(
            {ColliderHandle::Centre, toWorld(t, Vec2{polygon.offsetXMeters * t.scale.x,
                                                     polygon.offsetYMeters * t.scale.y})});
    }
    return handles;
}

void moveColliderHandle(engine::World& world, engine::EntityId entity, engine::TypeId type,
                        ColliderHandle handle, engine::Vec2 worldPoint) {
    const std::optional<Shape> shape = shapeOf(world, entity, type);
    if (!shape) {
        return;
    }
    const engine::WorldTransform& t = shape->transform;
    const Vec2 abs{std::fabs(t.scale.x), std::fabs(t.scale.y)};
    const Vec2 q = fromWorld(t, worldPoint); // the point in scaled shape space

    // The offset that puts the shape's centre at `centre` (scaled shape space).
    const auto offsetFor = [&t](Vec2 centre) {
        return Vec2{divided(centre.x, t.scale.x), divided(centre.y, t.scale.y)};
    };

    if (type == engine::typeIdOf<engine::BoxColliderComponent>()) {
        auto& box = world.get<engine::BoxColliderComponent>(shape->entity);
        if (handle == ColliderHandle::Centre) {
            const Vec2 offset = offsetFor(q);
            box.offsetXMeters = offset.x;
            box.offsetYMeters = offset.y;
            return;
        }
        // The edge follows the mouse; the opposite edge stays where it is.
        const bool horizontal = handle == ColliderHandle::Left || handle == ColliderHandle::Right;
        const float scale = horizontal ? abs.x : abs.y;
        if (scale < tiny) {
            return;
        }
        const float centre =
            horizontal ? box.offsetXMeters * t.scale.x : box.offsetYMeters * t.scale.y;
        const float half = (horizontal ? box.widthMeters : box.heightMeters) * scale / 2.0F;
        const bool upper = handle == ColliderHandle::Right || handle == ColliderHandle::Top;
        const float fixed = upper ? centre - half : centre + half;
        const float minimum = minimumSize * scale;
        float moving = horizontal ? q.x : q.y;
        moving = upper ? std::max(moving, fixed + minimum) : std::min(moving, fixed - minimum);
        const float size = std::fabs(moving - fixed) / scale;
        const float newCentre = (moving + fixed) / 2.0F;
        if (horizontal) {
            box.widthMeters = size;
            box.offsetXMeters = divided(newCentre, t.scale.x);
        } else {
            box.heightMeters = size;
            box.offsetYMeters = divided(newCentre, t.scale.y);
        }
    } else if (type == engine::typeIdOf<engine::CircleColliderComponent>()) {
        auto& circle = world.get<engine::CircleColliderComponent>(shape->entity);
        if (handle == ColliderHandle::Centre) {
            const Vec2 offset = offsetFor(q);
            circle.offsetXMeters = offset.x;
            circle.offsetYMeters = offset.y;
            return;
        }
        const float scale = std::max(abs.x, abs.y);
        if (scale < tiny) {
            return;
        }
        const Vec2 c{circle.offsetXMeters * t.scale.x, circle.offsetYMeters * t.scale.y};
        circle.radiusMeters = std::max(minimumSize, std::hypot(q.x - c.x, q.y - c.y) / scale);
    } else if (type == engine::typeIdOf<engine::PolygonColliderComponent>() &&
               handle == ColliderHandle::Centre) {
        auto& polygon = world.get<engine::PolygonColliderComponent>(shape->entity);
        const Vec2 offset = offsetFor(q);
        polygon.offsetXMeters = offset.x;
        polygon.offsetYMeters = offset.y;
    }
}

bool ColliderEditController::update(const SceneEditInput& input,
                                    const engine::rendering::ViewTransform& view,
                                    engine::World& world, engine::EntityId entity,
                                    engine::TypeId type, const CommitChange& commit) {
    const bool pressed = input.leftDown && !leftWasDown_;
    leftWasDown_ = input.leftDown;

    if (drag_) {
        if (input.leftDown) {
            moveColliderHandle(
                world, entity, type, drag_->handle,
                engine::rendering::screenToWorld(input.mousePixels, input.canvasPixels, view));
            return true;
        }
        // srs.fr.22.33: the drag is one undo step, from its start to its end.
        const std::optional<engine::Entity> e = world.find(entity);
        const engine::ComponentTypeInfo* info = world.types().find(type);
        std::vector<std::byte> after;
        if (e && info != nullptr && world.component(*e, type) != nullptr) {
            const auto* raw = static_cast<const std::byte*>(world.component(*e, type));
            after.assign(raw, raw + info->size);
        }
        drag_->before.restore(world);
        const bool changed =
            !after.empty() && std::memcmp(after.data(), world.component(*e, type), info->size) != 0;
        if (changed) {
            const auto apply = [&world, entity, type, &after] {
                if (const std::optional<engine::Entity> target = world.find(entity)) {
                    if (void* raw = world.component(*target, type)) {
                        std::memcpy(raw, after.data(), after.size());
                    }
                }
            };
            const std::string name =
                headerStepName("Edit " + componentLabel(info->name) + " of", world, {entity});
            if (commit) {
                commit(name, apply);
            } else {
                apply();
            }
        }
        drag_.reset();
        return true;
    }

    // The handle under the mouse, if any.
    active_.reset();
    if (!input.hovered || input.panGesture) {
        return false;
    }
    const std::vector<ColliderHandleView> handles = colliderHandles(world, entity, type);
    const float reach = colliderHandlePixels * input.handleScale;
    for (std::size_t i = handles.size(); i-- > 0;) {
        const Vec2 at =
            engine::rendering::worldToScreen(handles[i].world, input.canvasPixels, view);
        if (std::fabs(at.x - input.mousePixels.x) <= reach &&
            std::fabs(at.y - input.mousePixels.y) <= reach) {
            active_ = i;
            break;
        }
    }
    if (pressed && active_) {
        drag_.emplace(Drag{FieldDrag(world, {entity}, type), handles[*active_].handle});
        return true;
    }
    return active_.has_value() && input.leftDown;
}

void ColliderEditController::cancel(engine::World& world) {
    if (drag_) {
        drag_->before.restore(world);
    }
    drag_.reset();
    active_.reset();
}

} // namespace editor
