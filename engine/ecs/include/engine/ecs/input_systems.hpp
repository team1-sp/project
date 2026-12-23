#pragma once

#include "engine/ecs/system.hpp"

namespace engine {

class SystemScheduler;

// The engine's input systems (design/ecs-design.md §3). They are engine systems, registered with
// SystemScheduler::add(), not gameplay systems (srs.fr.6.1).

// Phase InputApplication: copies the tick's input action state and movement vector into the
// InputState component (srs.fr.1.14, 5.23). In the first tick it creates the runtime entity that
// holds it, which exists from the end of that phase on.
class InputApplicationSystem final : public ISystem {
public:
    void describe(SystemDescription& d) const override;
    void update(SystemContext& ctx) override;
};

// Phase GameplayInput: sets the Velocity of every enabled entity with an enabled Player Input to
// the movement vector times its speed (srs.fr.6.6). The write is a pending write, so for a dynamic
// body it replaces the velocity the last physics step left (srs.fr.3.22).
class PlayerMovementSystem final : public ISystem {
public:
    void describe(SystemDescription& d) const override;
    void update(SystemContext& ctx) override;
};

// Adds InputApplication and PlayerMovement to a World whose registry has the input and core
// components (registerInputComponents, registerCoreComponents).
void addInputSystems(SystemScheduler& systems);

} // namespace engine
