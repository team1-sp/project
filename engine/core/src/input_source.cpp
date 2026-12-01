#include "engine/core/input_source.hpp"

#include <utility>

namespace engine {

void NoInputSource::takeTransitions(Tick /*tick*/, std::vector<InputTransition>& /*transitions*/) {
}

void KeyboardQueue::push(InputTransition transition) {
    queued_.push_back(transition);
}

void KeyboardQueue::clear() {
    queued_.clear();
}

bool KeyboardQueue::empty() const {
    return queued_.empty();
}

AgentInputSource::AgentInputSource(Decide decide)
    : decide_(std::move(decide)) {
}

void AgentInputSource::takeTransitions(Tick tick, std::vector<InputTransition>& transitions) {
    if (decide_) {
        decide_(tick, transitions);
    }
}

void KeyboardQueue::takeTransitions(Tick /*tick*/, std::vector<InputTransition>& transitions) {
    transitions.insert(transitions.end(), queued_.begin(), queued_.end());
    queued_.clear();
}

} // namespace engine
