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

AgentInputSource::AgentInputSource(Decide decide, std::function<void()> cancelWait)
    : decide_(std::move(decide))
    , cancelWait_(std::move(cancelWait)) {
}

void AgentInputSource::cancelWait() {
    if (cancelWait_) {
        cancelWait_();
    }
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
