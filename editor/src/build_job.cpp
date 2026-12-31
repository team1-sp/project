#include "editor/build_job.hpp"

#include <utility>

namespace editor {

// Hands the build's reports to the job, under its lock.
class BuildJob::Progress final : public IBuildProgress {
public:
    explicit Progress(BuildJob& job)
        : job_(job) {}

    void log(std::string line) override {
        const std::lock_guard<std::mutex> lock(job_.mutex_);
        job_.status_.log.push_back(std::move(line));
    }
    void progress(std::size_t done, std::size_t total) override {
        const std::lock_guard<std::mutex> lock(job_.mutex_);
        job_.status_.progress =
            total == 0 ? 0.0F : static_cast<float>(done) / static_cast<float>(total);
    }
    [[nodiscard]] bool cancelRequested() const override { return job_.cancel_.load(); }
    [[nodiscard]] bool endCancelling() override {
        const std::lock_guard<std::mutex> lock(job_.mutex_);
        job_.status_.cancellable = false;
        return !job_.cancel_;
    }

private:
    BuildJob& job_;
};

BuildJob::~BuildJob() {
    cancel();
    if (thread_.joinable()) {
        thread_.join();
    }
}

bool BuildJob::start(Work work) {
    if (isRunning()) {
        return false;
    }
    if (thread_.joinable()) {
        thread_.join();
    }
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        status_ = BuildStatus{};
        status_.state = BuildState::Running;
        status_.cancellable = true;
        finished_.reset();
    }
    cancel_ = false;
    thread_ = std::thread([this, work = std::move(work)] {
        Progress progress(*this);
        GameBuildResult result = work(progress);
        const std::lock_guard<std::mutex> lock(mutex_);
        status_.state = result.succeeded   ? BuildState::Succeeded
                        : result.cancelled ? BuildState::Cancelled
                                           : BuildState::Failed;
        if (result.succeeded) {
            status_.progress = 1.0F;
        }
        status_.cancelling = false;
        status_.cancellable = false;
        status_.result = result;
        finished_ = std::move(result);
    });
    return true;
}

void BuildJob::cancel() {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (status_.cancellable) {
        cancel_ = true;
        status_.cancelling = true;
        status_.cancellable = false;
    }
}

bool BuildJob::isRunning() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return status_.state == BuildState::Running;
}

BuildStatus BuildJob::status() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}

std::optional<GameBuildResult> BuildJob::takeFinished() {
    const std::lock_guard<std::mutex> lock(mutex_);
    std::optional<GameBuildResult> taken;
    taken.swap(finished_);
    return taken;
}

void BuildJob::wait() {
    if (thread_.joinable()) {
        thread_.join();
    }
}

} // namespace editor
