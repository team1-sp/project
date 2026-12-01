#include "editor/hierarchy_panel.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <functional>
#include <system_error>
#include <utility>

#include "editor/entity_navigation.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/component_pool.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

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
};

Query parseQuery(std::string_view search) {
    Query query;
    if (search.empty()) {
        return query;
    }
    if (search.starts_with("t:")) {
        query.kind = Query::Kind::Component;
        query.text = componentKey(search.substr(2));
        return query;
    }
    if (search.starts_with("id:")) {
        query.kind = Query::Kind::Id;
        const std::string_view digits = trimmed(search.substr(3));
        std::uint64_t value = 0;
        const char* const end = digits.data() + digits.size();
        const std::from_chars_result parsed = std::from_chars(digits.data(), end, value);
        if (!digits.empty() && parsed.ec == std::errc{} && parsed.ptr == end) {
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
    std::vector<engine::Entity> roots;
    // Every entity has EntityInfo, and its pool is sorted by ID (D-3).
    const engine::ComponentPool<engine::EntityInfoComponent>& infos =
        world.pool<engine::EntityInfoComponent>();
    for (std::size_t pos = 0; pos < infos.size(); ++pos) {
        const engine::Entity e = infos.entityAt(pos);
        if (world.get<engine::HierarchyComponent>(e).parent == engine::noEntity) {
            roots.push_back(e);
        }
    }
    return roots;
}

bool hasComponentNamed(const engine::World& world, engine::Entity e, const std::string& key) {
    bool found = false;
    world.forEachComponent(e, [&](const engine::ComponentTypeInfo& info, const void*) {
        found = found || componentKey(info.name) == key;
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
    return row;
}

} // namespace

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
    const Query query = parseQuery(search_);
    view.searching = query.kind != Query::Kind::None;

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

} // namespace editor
