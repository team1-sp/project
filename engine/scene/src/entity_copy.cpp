#include "engine/scene/entity_copy.hpp"

#include <cstddef>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/missing_component.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace engine {

namespace {

// `root` and its descendants, depth first: each parent before its children, children in sibling
// order, so linking them in this order rebuilds the sibling order.
void appendSubtree(const World& world, Entity root, std::vector<Entity>& out) {
    std::vector<Entity> pending{root};
    while (!pending.empty()) {
        const Entity e = pending.back();
        pending.pop_back();
        out.push_back(e);
        std::vector<Entity> children;
        for (EntityId child = world.get<HierarchyComponent>(e).firstChild; child != noEntity;
             child = world.get<HierarchyComponent>(*world.find(child)).nextSibling) {
            children.push_back(*world.find(child));
        }
        pending.insert(pending.end(), children.rbegin(), children.rend());
    }
}

AssetId sceneOf(const World& world, Entity e) {
    return world.get<EntityInfoComponent>(e).sourceScene;
}

// The given entities none of whose ancestors is given too, each once, in the order given.
std::vector<Entity> rootsOf(const World& world, std::span<const Entity> entities) {
    std::set<EntityId> given;
    for (const Entity e : entities) {
        given.insert(world.idOf(e)); // a stale handle throws RunError
    }
    std::vector<Entity> roots;
    std::set<EntityId> taken;
    for (const Entity e : entities) {
        bool underGiven = false;
        for (EntityId up = world.get<HierarchyComponent>(e).parent; up != noEntity && !underGiven;
             up = world.get<HierarchyComponent>(*world.find(up)).parent) {
            underGiven = given.contains(up);
        }
        if (!underGiven && taken.insert(world.idOf(e)).second) {
            roots.push_back(e);
        }
    }
    return roots;
}

} // namespace

CopyResult copyEntities(World& world, std::span<const Entity> entities,
                        const CopyOptions& options) {
    CopyResult result;
    const World& view = world;
    std::vector<Entity> originals;
    std::vector<std::size_t> rootAt; // where each root is in `originals`
    for (const Entity root : rootsOf(view, entities)) {
        rootAt.push_back(originals.size());
        appendSubtree(view, root, originals);
    }

    // Every new ID first, so a refused one leaves the World as it was.
    std::vector<EntityId> newIds;
    for (std::size_t i = 0; i < originals.size(); ++i) {
        if (options.editorIds == nullptr) {
            newIds.push_back(world.allocateRuntimeId());
            continue;
        }
        EditorIdResult issued;
        do {
            issued = options.editorIds->next();
            if (issued.problem) {
                result.problem = "the copies need " + std::to_string(originals.size()) +
                                 " new entity IDs, but one could not be issued: " + *issued.problem;
                return result;
            }
        } while (view.find(issued.id));
        newIds.push_back(issued.id);
    }
    std::map<EntityId, EntityId> copyOf;
    for (std::size_t i = 0; i < originals.size(); ++i) {
        copyOf[view.idOf(originals[i])] = newIds[i];
        result.ids.push_back(EntityIdChange{view.idOf(originals[i]), newIds[i]});
    }

    // The copies with their names, flags, tag, layer, scene and components.
    const TypeRegistry& types = world.types();
    std::vector<Entity> copies;
    for (std::size_t i = 0; i < originals.size(); ++i) {
        const Entity original = originals[i];
        const Entity copy = world.createEntity(newIds[i]);
        copies.push_back(copy);
        world.get<NameComponent>(copy) = view.get<NameComponent>(original);
        EntityInfoComponent info = view.get<EntityInfoComponent>(original);
        if (options.scene != noAsset) {
            info.sourceScene = options.scene;
        }
        world.get<EntityInfoComponent>(copy) = info;
        const std::vector<TypeId> order = view.componentOrder(original);
        for (const TypeId typeId : order) {
            const ComponentTypeInfo& type = *types.find(typeId);
            // The original's component is read after the add: both are in the same pool, which
            // the add may move.
            void* to = world.addComponent(copy, type.id);
            std::memcpy(to, view.component(original, type.id), type.size);
            if (!view.isComponentEnabled(original, type.id)) {
                world.setComponentEnabled(copy, type.id, false);
            }
        }
        world.setComponentOrder(copy, order);
        for (const MissingComponent& missing : view.missingComponents(original)) {
            world.addMissingComponent(copy, missing);
        }
        if (!view.isEnabled(original)) {
            world.setEnabled(copy, false);
        }
    }

    // Parents: a copied child under its parent's copy; a copied root under its original's parent
    // when that parent is in the copy's scene.
    for (std::size_t i = 0; i < originals.size(); ++i) {
        const EntityId parent = view.get<HierarchyComponent>(originals[i]).parent;
        if (parent == noEntity) {
            continue;
        }
        if (const auto copied = copyOf.find(parent); copied != copyOf.end()) {
            world.setParent(copies[i], *view.find(copied->second));
        } else if (sceneOf(view, *view.find(parent)) == sceneOf(view, copies[i])) {
            world.setParent(copies[i], *view.find(parent));
        }
    }

    // References (srs.fr.2.67): to the copy of a copied entity; to an entity outside the set only
    // when it is in the copy's scene.
    for (const Entity copy : copies) {
        const AssetId copyScene = sceneOf(view, copy);
        for (const EntityReferenceField& field : types.entityReferences()) {
            void* raw = world.component(copy, types.components()[field.typeIndex].id);
            if (raw == nullptr) {
                continue;
            }
            std::byte* reference = static_cast<std::byte*>(raw) + field.offset;
            EntityId target = noEntity;
            std::memcpy(&target, reference, sizeof target);
            if (target == noEntity) {
                continue;
            }
            EntityId resolved = noEntity;
            if (const auto copied = copyOf.find(target); copied != copyOf.end()) {
                resolved = copied->second;
            } else if (const std::optional<Entity> found = view.find(target);
                       found && sceneOf(view, *found) == copyScene) {
                resolved = target;
            }
            std::memcpy(reference, &resolved, sizeof resolved);
        }
    }

    for (const std::size_t at : rootAt) {
        result.roots.push_back(copies[at]);
    }
    return result;
}

} // namespace engine
