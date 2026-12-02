#include "engine/scene/editor_ids.hpp"

#include <utility>

#include "engine/core/run_error.hpp"

namespace engine {

EditorIdAllocator::EditorIdAllocator(EntityId watermark, SaveWatermark save)
    : watermark_(watermark)
    , save_(std::move(save)) {
    if (watermark > lastEditorEntityId) {
        throw RunError("EditorIdAllocator: the watermark " +
                       std::to_string(static_cast<std::uint64_t>(watermark)) +
                       " is in the runtime range");
    }
}

void EditorIdAllocator::raiseTo(EntityId id) {
    if (id > lastEditorEntityId) {
        throw RunError(
            "EditorIdAllocator::raiseTo: " + std::to_string(static_cast<std::uint64_t>(id)) +
            " is in the runtime range, not an Editor ID");
    }
    if (id > watermark_) {
        watermark_ = id;
    }
}

EditorIdResult EditorIdAllocator::next() {
    if (watermark_ >= lastEditorEntityId) {
        return {noEntity, "no Editor entity ID remains: all IDs up to 2^32 - 1 have been issued"};
    }
    const EntityId candidate{static_cast<std::uint64_t>(watermark_) + 1};
    if (save_ && !save_(candidate)) {
        return {noEntity, "the new entity ID watermark could not be saved"};
    }
    watermark_ = candidate;
    return {candidate, std::nullopt};
}

} // namespace engine
