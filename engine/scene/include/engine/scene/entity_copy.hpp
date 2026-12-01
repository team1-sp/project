#pragma once

#include <optional>
#include <span>
#include <string>
#include <vector>

#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/scene/editor_ids.hpp"

namespace engine {

class World;

// Where copies go and how they get their IDs.
struct CopyOptions {
    // The scene the copies belong to; noAsset keeps each original's scene (Duplicate).
    AssetId scene = noAsset;
    // Edit mode: the copies get Editor IDs from this allocator (srs.fr.2.62). Without one
    // (runtime), they get runtime IDs (srs.fr.2.63).
    EditorIdAllocator* editorIds = nullptr;
};

struct CopyResult {
    std::optional<std::string> problem; // set when nothing was created
    std::vector<Entity> roots;          // the copies of the copied roots, in the order given
    std::vector<EntityIdChange> ids;    // original -> copy, for every copied entity
};

// Copies entities with their descendants, as Copy and Paste or Duplicate do (srs.fr.2.66): each
// copy gets a new ID and the name, enabled flag, tag, layer, components, field values, component
// enabled flags and kept placeholders of its original. A reference between copied entities points
// to the copy; a reference to an entity outside the copied set is kept when that entity is in the
// copy's scene, and emptied otherwise. A copied root becomes the last child of its original's
// parent when that parent is in the copy's scene, and a root otherwise. An entity given together
// with one of its ancestors is copied once, with the ancestor. When an Editor ID cannot be issued,
// nothing is created and the result says why. Not for systems, which record structural changes in
// a CommandBuffer, and not while a query runs. Instantiating prefabs comes with the prefab
// stories (EP-36).
CopyResult copyEntities(World& world, std::span<const Entity> entities,
                        const CopyOptions& options = {});

} // namespace engine
