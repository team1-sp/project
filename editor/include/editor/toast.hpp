#pragma once

// Toasts (F-13, US-35.3): short messages in the corner of the main window, without a window.

#include <chrono>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace editor {

enum class ToastKind { Info, Error };

// The link in a toast, such as Open Folder (srs.fr.35.12).
struct ToastAction {
    std::string label;
    std::function<void()> run;
};

struct Toast {
    ToastKind kind = ToastKind::Info;
    std::string text;
    // Further lines, such as the items that were not saved (srs.fr.15.23).
    std::vector<std::string> details;
    std::optional<ToastAction> action{};

    // The same message; what the action does can't be compared, only its label.
    friend bool operator==(const Toast& a, const Toast& b) {
        const auto label = [](const Toast& t) {
            return t.action ? t.action->label : std::string();
        };
        return a.kind == b.kind && a.text == b.text && a.details == b.details &&
               label(a) == label(b);
    }
};

// Toasts waiting to be shown. The view takes them each frame and gives them to its ToastBoard.
class ToastQueue {
public:
    void push(Toast toast) { pending_.push_back(std::move(toast)); }
    [[nodiscard]] std::vector<Toast> takePending() {
        std::vector<Toast> taken;
        taken.swap(pending_);
        return taken;
    }

private:
    std::vector<Toast> pending_;
};

// The toasts on the screen, oldest first.
class ToastBoard {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::seconds infoTime{5}; // srs.fr.35.10

    // Shows `toast` from `now` on. An equal toast that is still shown makes way for it, so an error
    // that happens again and again doesn't fill the window.
    void show(Toast toast, Clock::time_point now);
    // srs.fr.35.10: takes away the information toasts whose time is over. Errors stay.
    void hideExpired(Clock::time_point now);
    [[nodiscard]] const std::vector<Toast>& toasts() const { return toasts_; }
    // srs.fr.35.11: a click on the ✕ of toasts()[index].
    void close(std::size_t index);
    // srs.fr.35.12: a click on its action link: closes the toast and carries out the action.
    void runAction(std::size_t index);

private:
    std::vector<Toast> toasts_;
    std::vector<Clock::time_point> shownAt_; // one for each toast
};

} // namespace editor
