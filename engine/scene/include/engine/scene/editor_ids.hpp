#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "engine/core/entity_id.hpp"

namespace engine {

// The highest Editor-range entity ID: Editor IDs are 1 to 2^32 - 1, runtime IDs start at 2^32
// (srs.fr.2.104).
inline constexpr EntityId lastEditorEntityId{static_cast<std::uint64_t>(firstRuntimeEntityId) - 1};

// An entity that got a new ID: on a scene load whose ID was in use (srs.fr.2.64), or as a copy
// (srs.fr.2.66).
struct EntityIdChange {
    EntityId from = noEntity;
    EntityId to = noEntity;

    friend bool operator==(const EntityIdChange&, const EntityIdChange&) = default;
};

// A new Editor ID, or why none was issued.
struct EditorIdResult {
    EntityId id = noEntity; // noEntity when refused
    std::optional<std::string> problem;
};

// The project's allocation watermark for Editor entity IDs (srs.fr.2.62): the highest ID the
// project has issued. Each new ID is one higher, and the new watermark is saved before the ID is
// given out, so an ID is never issued twice, also when the content that used it is discarded. The
// watermark never decreases. The caller decides where it is kept: the Editor passes a function
// that saves it durably in the project's metadata.
class EditorIdAllocator {
public:
    // Saves the watermark durably; false when that failed.
    using SaveWatermark = std::function<bool(EntityId watermark)>;

    // `watermark` is the saved value, noEntity for a new project. Without `save` the watermark
    // lives only in memory (tools and tests).
    explicit EditorIdAllocator(EntityId watermark = noEntity, SaveWatermark save = {});

    // Raises the watermark to at least `id`, such as the highest ID of each scene file when the
    // project opens or a scene loads (srs.fr.2.62). Never lowers it. A runtime-range ID is refused
    // with a RunError.
    void raiseTo(EntityId id);

    // The next Editor ID. Refused, without issuing an ID or changing the watermark, when no Editor
    // ID remains or saving the new watermark fails; the result says why.
    [[nodiscard]] EditorIdResult next();

    [[nodiscard]] EntityId watermark() const { return watermark_; }

private:
    EntityId watermark_;
    SaveWatermark save_;
};

} // namespace engine
