#pragma once

#include <functional>
#include <vector>

#include "engine/core/input_actions.hpp"
#include "engine/core/tick.hpp"

namespace engine {

// Where a tick's input actions come from (srs.fr.5.11). Each tick takes its input from exactly
// one source: None, the keyboard (windowed mode only), an input recording or the Playtest Agent.
// The game loop asks the run's source once per tick, in the input application phase, and builds
// the tick's InputActionState from the answer (srs.fr.1.14). RecordedInputSource
// (input_playback.hpp) plays a recording; KeyboardQueue, NoInputSource and AgentInputSource are
// here.
class IInputSource {
public:
    virtual ~IInputSource() = default;

    // Appends to `transitions`, in the order they occurred, the transitions tick `tick`
    // consumes. Each transition goes to exactly one tick. An implementation must give the same
    // answer for the same tick in windowed and headless mode and must not read real time (R-6).
    virtual void takeTransitions(Tick tick, std::vector<InputTransition>& transitions) = 0;

    // The run is being stopped (Application::requestStop()): a source that waits for its answer
    // ends the wait, now and in any later call of this run, and the tick does not run. Called on
    // the stopping thread, also while takeTransitions() runs; it must return at once.
    virtual void cancelWait() {}
};

// The source None: no actions in any tick (srs.fr.5.11). The default of a headless run, which has
// no keyboard (srs.fr.7.3).
class NoInputSource final : public IInputSource {
public:
    void takeTransitions(Tick tick, std::vector<InputTransition>& transitions) override;
};

// The keyboard queue of windowed mode (srs.fr.5.5): step 1 of every render frame pushes the frame's
// keyboard transitions in the order they occurred, and the first tick that runs afterwards takes
// the whole list. When a render frame runs no tick the list stays queued for the next tick, so no
// transition is lost or given to two ticks.
class KeyboardQueue final : public IInputSource {
public:
    void push(InputTransition transition);
    // Drops every queued transition: when a run starts, and while another source is active
    // (srs.fr.5.11).
    void clear();
    [[nodiscard]] bool empty() const;

    void takeTransitions(Tick tick, std::vector<InputTransition>& transitions) override;

private:
    std::vector<InputTransition> queued_;
};

// The Automated Playtest Agent's input (srs.fr.5.3, 5.11): when a tick asks, the agent gives the
// tick's transitions as the same ordered InputTransition list the keyboard queue gives, and the
// tick applies them by the same rules (srs.fr.5.6), in windowed and headless mode alike. The
// agent's side, which asks the Python service over the AgentBridge (DEC-038), provides the
// function.
class AgentInputSource final : public IInputSource {
public:
    // Appends tick `tick`'s transitions, in order. It must not read real time (R-6).
    using Decide = std::function<void(Tick tick, std::vector<InputTransition>& transitions)>;

    // `cancelWait` is called as IInputSource::cancelWait(); empty for an agent that never waits.
    explicit AgentInputSource(Decide decide, std::function<void()> cancelWait = {});

    void takeTransitions(Tick tick, std::vector<InputTransition>& transitions) override;
    void cancelWait() override;

private:
    Decide decide_;
    std::function<void()> cancelWait_;
};

} // namespace engine
