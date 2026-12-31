#include "editor/hierarchy_panel.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <functional>
#include <system_error>
#include <utility>

#include "editor/entity_navigation.hpp"
#include "editor/entity_problems.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/component_pool.hpp"
#include "engine/ecs/render_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/ecs/world_transform.hpp"
#include "engine/rendering/camera_view.hpp"

namespace editor {

namespace {

char lowerAscii(char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

// Lower case without spaces, for comparing component names.
std::string componentKey(std::string_view text) {
    std::string key;
    for (const char c : text) {
        if (c != ' ') {
            key.push_back(lowerAscii(c));
        }
    }
    return key;
}

std::string_view trimmed(std::string_view text) {
    while (!text.empty() && text.front() == ' ') {
        text.remove_prefix(1);
    }
    while (!text.empty() && text.back() == ' ') {
        text.remove_suffix(1);
    }
    return text;
}

// What the search box asks for.
struct Query {
    enum class Kind { None, Text, Component, Id } kind = Kind::None;
    std::string text;                   // Text: the typed text; Component: its key
    std::optional<engine::EntityId> id; // Id: the number, or nothing when it is not one
    std::string hint;                   // what to type next when only `t:` or `id:` is typed
};

Query parseQuery(std::string_view search) {
    Query query;
    if (search.empty()) {
        return query;
    }
    // A bare `t:` or `id:` filters nothing yet: the full tree stays, with a hint.
    if (search.starts_with("t:")) {
        query.text = componentKey(search.substr(2));
        if (query.text.empty()) {
            query.hint = "Type a component name, such as t:sprite";
            return query;
        }
        query.kind = Query::Kind::Component;
        return query;
    }
    if (search.starts_with("id:")) {
        const std::string_view digits = trimmed(search.substr(3));
        if (digits.empty()) {
            query.hint = "Type an entity ID, such as id:2";
            return query;
        }
        query.kind = Query::Kind::Id;
        std::uint64_t value = 0;
        const char* const end = digits.data() + digits.size();
        const std::from_chars_result parsed = std::from_chars(digits.data(), end, value);
        if (parsed.ec == std::errc{} && parsed.ptr == end) {
            query.id = engine::EntityId{value};
        }
        return query;
    }
    query.kind = Query::Kind::Text;
    query.text = std::string(search);
    return query;
}

std::vector<engine::Entity> childrenOf(const engine::World& world, engine::Entity e) {
    std::vector<engine::Entity> children;
    for (engine::EntityId child = world.get<engine::HierarchyComponent>(e).firstChild;
         child != engine::noEntity;) {
        const std::optional<engine::Entity> found = world.find(child);
        if (!found) {
            break;
        }
        children.push_back(*found);
        child = world.get<engine::HierarchyComponent>(*found).nextSibling;
    }
    return children;
}

std::vector<engine::Entity> rootsOf(const engine::World& world) {
    return world.roots(); // in root order (DEC-89.1)
}

bool hasComponentNamed(const engine::World& world, engine::Entity e, const std::string& key) {
    bool found = false;
    world.forEachComponent(e, [&](const engine::ComponentTypeInfo& info, const void*) {
        // Part of the name is enough, so t:box finds Box Collider.
        found = found || componentKey(info.name).find(key) != std::string::npos;
    });
    return found;
}

HierarchyRow rowOf(const engine::World& world, engine::Entity e, int depth) {
    HierarchyRow row;
    row.id = world.idOf(e);
    row.name = std::string(world.get<engine::NameComponent>(e).name.view());
    row.depth = depth;
    row.enabled = world.isEnabled(e);
    row.hasChildren = world.get<engine::HierarchyComponent>(e).childCount > 0;
    row.approximated = engine::isShapeApproximated(world, e);
    row.problems = entityProblems(world, e);
    return row;
}

} // namespace

engine::EntityId cameraTarget(const engine::World& world,
                              const engine::rendering::SceneOrder& sceneOrder) {
    const std::optional<engine::Entity> camera =
        engine::rendering::findActiveCamera(world, sceneOrder);
    return camera ? world.get<engine::CameraComponent>(*camera).followTarget : engine::noEntity;
}

std::vector<TextRange> findMatches(std::string_view name, std::string_view text) {
    std::vector<TextRange> matches;
    if (text.empty() || text.size() > name.size()) {
        return matches;
    }
    for (std::size_t pos = 0; pos + text.size() <= name.size();) {
        bool same = true;
        for (std::size_t i = 0; i < text.size() && same; ++i) {
            same = lowerAscii(name[pos + i]) == lowerAscii(text[i]);
        }
        if (same) {
            matches.push_back(TextRange{pos, text.size()});
            pos += text.size();
        } else {
            ++pos;
        }
    }
    return matches;
}

void HierarchyPanelModel::toggleFold(const engine::World& world, engine::EntityId id,
                                     bool allDescendants) {
    const std::optional<engine::Entity> e = world.find(id);
    if (!e) {
        return;
    }
    const bool expand = !isExpanded(id);
    const auto apply = [this, expand](engine::EntityId target) {
        if (expand) {
            collapsed_.erase(target);
        } else {
            collapsed_.insert(target);
        }
    };
    apply(id);
    if (!allDescendants) {
        return;
    }
    std::vector<engine::Entity> pending = childrenOf(world, *e);
    while (!pending.empty()) {
        const engine::Entity next = pending.back();
        pending.pop_back();
        apply(world.idOf(next));
        for (const engine::Entity child : childrenOf(world, next)) {
            pending.push_back(child);
        }
    }
}

void HierarchyPanelModel::reveal(const engine::World& world, engine::EntityId id) {
    std::optional<engine::Entity> e = world.find(id);
    while (e) {
        const engine::EntityId parent = world.get<engine::HierarchyComponent>(*e).parent;
        if (parent == engine::noEntity) {
            break;
        }
        collapsed_.erase(parent);
        e = world.find(parent);
    }
}

engine::EntityId HierarchyPanelModel::followSelection(const engine::World& world,
                                                      engine::EntityId primary) {
    if (locked_ || primary == followed_) {
        return engine::noEntity;
    }
    followed_ = primary;
    if (primary != engine::noEntity) {
        reveal(world, primary);
    }
    return primary;
}

void HierarchyPanelModel::click(const HierarchyView& view, engine::EntityId id, RowClick modifiers,
                                EntityNavigation& selection) {
    const auto indexOf = [&view](engine::EntityId target) -> std::optional<std::size_t> {
        for (std::size_t i = 0; i < view.rows.size(); ++i) {
            if (view.rows[i].id == target) {
                return i;
            }
        }
        return std::nullopt;
    };
    if (modifiers.shift) {
        const std::optional<std::size_t> from = indexOf(anchor_);
        const std::optional<std::size_t> to = indexOf(id);
        if (from && to) {
            // From the last clicked row to this one, so this one is the primary. The anchor
            // stays, so the next Shift+click extends from the same row.
            std::vector<engine::EntityId> range;
            const bool down = *from <= *to;
            for (std::size_t i = *from;; down ? ++i : --i) {
                range.push_back(view.rows[i].id);
                if (i == *to) {
                    break;
                }
            }
            selection.selectEntities(std::move(range));
            return;
        }
    }
    anchor_ = id;
    if (modifiers.ctrl) {
        selection.toggleEntity(id);
    } else {
        selection.navigateTo(id);
    }
}

HierarchyView HierarchyPanelModel::build(const engine::World& world,
                                         std::string_view sceneName) const {
    HierarchyView view;
    view.sceneName = std::string(sceneName);
    view.sceneIsEmpty = rootsOf(world).empty();
    const Query query = parseQuery(search_);
    view.searching = query.kind != Query::Kind::None;
    view.hint = query.hint;

    // t: and id: give a flat list of the entities that qualify (srs.fr.18.4, 18.5).
    if (query.kind == Query::Kind::Component || query.kind == Query::Kind::Id) {
        const std::function<void(engine::Entity)> visit = [&](engine::Entity e) {
            const bool qualifies = query.kind == Query::Kind::Component
                                       ? hasComponentNamed(world, e, query.text)
                                       : query.id && world.idOf(e) == *query.id;
            if (qualifies) {
                HierarchyRow row = rowOf(world, e, 0);
                row.hasChildren = false;
                view.rows.push_back(std::move(row));
            }
            for (const engine::Entity child : childrenOf(world, e)) {
                visit(child);
            }
        };
        for (const engine::Entity root : rootsOf(world)) {
            visit(root);
        }
        return view;
    }

    // The tree, or for a text search the matching rows and their parents (srs.fr.18.3). Returns
    // whether the subtree of `e` holds a match, so its parents know to stay.
    const std::function<bool(engine::Entity, int)> visit = [&](engine::Entity e,
                                                               int depth) -> bool {
        HierarchyRow row = rowOf(world, e, depth);
        row.expanded = view.searching || isExpanded(row.id);
        if (view.searching) {
            row.highlights = findMatches(row.name, query.text);
        }
        const bool matches = !view.searching || !row.highlights.empty();
        const std::size_t at = view.rows.size();
        view.rows.push_back(std::move(row));
        bool descendantMatches = false;
        const bool showChildren = view.rows[at].expanded;
        const std::size_t afterRow = view.rows.size();
        for (const engine::Entity child : childrenOf(world, e)) {
            descendantMatches = visit(child, depth + 1) || descendantMatches;
        }
        if (!showChildren) {
            view.rows.resize(afterRow);
        }
        if (!matches && !descendantMatches) {
            view.rows.resize(at);
            return false;
        }
        return true;
    };
    for (const engine::Entity root : rootsOf(world)) {
        (void)visit(root, 0);
    }
    return view;
}

bool renameEntity(engine::World& world, engine::EntityId id, std::string_view name) {
    const std::optional<engine::Entity> e = world.find(id);
    if (!e || name.empty()) {
        return false;
    }
    engine::NameComponent& component = world.get<engine::NameComponent>(*e);
    if (component.name.view() == name) {
        return false;
    }
    return component.name.assign(name);
}

void HierarchyPanelModel::selectAll(const HierarchyView& view, EntityNavigation& selection) {
    std::vector<engine::EntityId> ids;
    ids.reserve(view.rows.size());
    for (const HierarchyRow& row : view.rows) {
        ids.push_back(row.id);
    }
    selection.selectEntities(std::move(ids));
}

void HierarchyPanelModel::collapseAll(const engine::World& world) {
    const engine::ComponentPool<engine::HierarchyComponent>& links =
        world.pool<engine::HierarchyComponent>();
    for (std::size_t pos = 0; pos < links.size(); ++pos) {
        if (world.get<engine::HierarchyComponent>(links.entityAt(pos)).childCount > 0) {
            collapsed_.insert(links.idAt(pos));
        }
    }
}

DropPlace dropPlaceAt(float fraction) {
    if (fraction < 0.25F) {
        return DropPlace::Above;
    }
    if (fraction > 0.75F) {
        return DropPlace::Below;
    }
    return DropPlace::Onto;
}

DropTarget resolveDrop(const engine::World& world, const HierarchyRow& row, DropPlace place,
                       bool searching) {
    if (place == DropPlace::Below && row.hasChildren && row.expanded && !searching) {
        if (const std::optional<engine::Entity> e = world.find(row.id)) {
            return {world.get<engine::HierarchyComponent>(*e).firstChild, DropPlace::Above};
        }
    }
    return {row.id, place};
}

std::optional<std::string> dropProblem(const engine::World& world, engine::EntityId dragged,
                                       engine::EntityId target, DropPlace place) {
    const std::optional<engine::Entity> moved = world.find(dragged);
    const std::optional<engine::Entity> row = world.find(target);
    if (!moved || !row) {
        return std::string("the entity no longer exists");
    }
    // Onto a row, the row becomes the parent; above or below it, the row's parent does.
    engine::EntityId parent = target;
    if (place != DropPlace::Onto) {
        if (dragged == target) {
            return std::string("an entity cannot be placed beside itself");
        }
        parent = world.get<engine::HierarchyComponent>(*row).parent;
    }
    for (engine::EntityId ancestor = parent; ancestor != engine::noEntity;
         ancestor = world.get<engine::HierarchyComponent>(*world.find(ancestor)).parent) {
        if (ancestor == dragged) {
            return std::string("an entity cannot be moved into itself or one of its children");
        }
    }
    return std::nullopt;
}

bool dropKeepsScale(const engine::World& world, engine::EntityId dragged, engine::EntityId target,
                    DropPlace place) {
    const std::optional<engine::Entity> moved = world.find(dragged);
    if (!moved) {
        return true;
    }
    engine::EntityId parent = target;
    if (const std::optional<engine::Entity> row = world.find(target);
        row && place != DropPlace::Onto) {
        parent = world.get<engine::HierarchyComponent>(*row).parent;
    }
    if (parent == world.get<engine::HierarchyComponent>(*moved).parent) {
        return true; // only a new place among its siblings
    }
    return engine::canKeepScaleUnder(world, *moved,
                                     world.find(parent).value_or(engine::nullEntity));
}

bool dropEntity(engine::World& world, engine::EntityId dragged, engine::EntityId target,
                DropPlace place) {
    if (dropProblem(world, dragged, target, place) ||
        !dropKeepsScale(world, dragged, target, place)) {
        return false;
    }
    const engine::Entity moved = *world.find(dragged);
    const engine::Entity row = *world.find(target);
    if (place == DropPlace::Onto) {
        world.reparent(moved, row);
        return true;
    }
    const engine::EntityId parentId = world.get<engine::HierarchyComponent>(row).parent;
    const engine::Entity parent =
        parentId == engine::noEntity ? engine::nullEntity : *world.find(parentId);
    engine::Entity before = row;
    if (place == DropPlace::Below) {
        // Below the row is before the sibling after it, leaving out the dragged entity itself.
        const std::vector<engine::Entity> siblings =
            parent == engine::nullEntity ? world.roots() : childrenOf(world, parent);
        auto next = std::find(siblings.begin(), siblings.end(), row) + 1;
        if (next != siblings.end() && *next == moved) {
            ++next;
        }
        before = next == siblings.end() ? engine::nullEntity : *next;
    }
    world.reparent(moved, parent, before);
    return true;
}

bool dropAtRoot(engine::World& world, engine::EntityId dragged) {
    const std::optional<engine::Entity> moved = world.find(dragged);
    if (!moved || world.get<engine::HierarchyComponent>(*moved).parent == engine::noEntity ||
        !dropKeepsScale(world, dragged, engine::noEntity, DropPlace::Onto)) {
        return false;
    }
    world.reparent(*moved, engine::nullEntity);
    return true;
}

} // namespace editor
