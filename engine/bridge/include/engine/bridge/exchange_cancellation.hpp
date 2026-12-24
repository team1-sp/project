#pragma once

#include <functional>
#include <mutex>
#include <utility>

namespace engine::bridge {

// Lets another thread end a run's pending playtest exchange (srs.fr.9.52). It stays cancelled, so a
// Stop that comes just before an exchange starts is not lost: use one for each run.
class ExchangeCancellation {
public:
    // Safe from any thread, at any time and more than once.
    void cancel() {
        const std::scoped_lock lock(mutex_);
        if (!std::exchange(cancelled_, true) && cancelCall_) {
            cancelCall_();
        }
    }
    [[nodiscard]] bool isCancelled() const {
        const std::scoped_lock lock(mutex_);
        return cancelled_;
    }

    // The call an AgentBridge is waiting for, one at a time. `cancelCall` runs at most once: on the
    // cancelling thread or, when the run is cancelled already, here. It must return at once, must
    // not use this object, and never runs after the destructor.
    class Pending {
    public:
        Pending(ExchangeCancellation& owner, std::function<void()> cancelCall)
            : owner_(owner) {
            const std::scoped_lock lock(owner_.mutex_);
            if (owner_.cancelled_) {
                cancelCall();
            } else {
                owner_.cancelCall_ = std::move(cancelCall);
            }
        }
        ~Pending() {
            const std::scoped_lock lock(owner_.mutex_);
            owner_.cancelCall_ = nullptr;
        }
        Pending(const Pending&) = delete;
        Pending& operator=(const Pending&) = delete;
        Pending(Pending&&) = delete;
        Pending& operator=(Pending&&) = delete;

    private:
        ExchangeCancellation& owner_;
    };

private:
    mutable std::mutex mutex_;
    bool cancelled_ = false;
    std::function<void()> cancelCall_;
};

} // namespace engine::bridge
