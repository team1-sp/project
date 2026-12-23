#include "editor/toast.hpp"

#include <algorithm>

namespace editor {

void ToastBoard::show(Toast toast, Clock::time_point now) {
    const auto same = std::find(toasts_.begin(), toasts_.end(), toast);
    if (same != toasts_.end()) {
        close(static_cast<std::size_t>(same - toasts_.begin()));
    }
    toasts_.push_back(std::move(toast));
    shownAt_.push_back(now);
}

void ToastBoard::hideExpired(Clock::time_point now) {
    for (std::size_t i = toasts_.size(); i-- > 0;) {
        if (toasts_[i].kind == ToastKind::Info && now - shownAt_[i] >= infoTime) {
            close(i);
        }
    }
}

void ToastBoard::close(std::size_t index) {
    if (index < toasts_.size()) {
        toasts_.erase(toasts_.begin() + static_cast<std::ptrdiff_t>(index));
        shownAt_.erase(shownAt_.begin() + static_cast<std::ptrdiff_t>(index));
    }
}

void ToastBoard::runAction(std::size_t index) {
    if (index >= toasts_.size() || !toasts_[index].action) {
        return;
    }
    // Closed first: the action may show another toast.
    const ToastAction action = *toasts_[index].action;
    close(index);
    if (action.run) {
        action.run();
    }
}

} // namespace editor
