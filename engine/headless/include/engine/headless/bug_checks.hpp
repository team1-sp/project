#pragma once

#include <cstdint>
#include <set>
#include <utility>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/map_bounds.hpp"
#include "engine/core/tick.hpp"

namespace engine {
class World;
} // namespace engine

namespace engine::headless {

// What the Engine looks for by itself in a headless run (srs.fr.9.4, 9.7).
enum class BugClass : std::uint8_t {
    MissingCollider, // an entity that needs a collider has none (srs.fr.9.18)
    OutOfBounds,     // the player is outside the map (srs.fr.9.20)
};

// "Missing collider", "Out of bounds".
[[nodiscard]] const char* bugClassName(BugClass bugClass);

// One occurrence of a bug: the first tick in which it was seen in the run (srs.fr.9.8, 9.20).
struct DetectedBug {
    BugClass bugClass = BugClass::MissingCollider;
    Tick tick = 0;
    std::vector<EntityId> entities;

    friend bool operator==(const DetectedBug&, const DetectedBug&) = default;
};

struct BugChecks {
    bool missingCollider = true;
    bool outOfBounds = true;
    // The map of the run, read when it starts: what at least one rectangle covers (srs.fr.9.19).
    // Without any, there is no out-of-bounds check (srs.fr.9.21).
    std::vector<MapBounds> mapBounds;

    // The classes that are looked for.
    [[nodiscard]] std::vector<BugClass> classes() const;
};

// Looks at the World between ticks; it changes nothing. The World's registry must have the standard
// component types.
class BugDetector {
public:
    BugDetector(const World& world, BugChecks checks);

    // Checks the state as it is now, in or after tick `tick`. Returns whether it found a bug that
    // the run did not have before.
    bool check(Tick tick);

    // In the order of detection.
    [[nodiscard]] const std::vector<DetectedBug>& bugs() const { return bugs_; }

private:
    void record(BugClass bugClass, EntityId entity, Tick tick);

    const World& world_;
    BugChecks checks_;
    std::vector<DetectedBug> bugs_;
    std::set<std::pair<BugClass, EntityId>> known_;
};

} // namespace engine::headless
