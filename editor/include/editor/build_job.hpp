#pragma once

#include <atomic>
#include <cstddef>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "editor/game_build.hpp"

namespace editor {

// Where a build is (US-28.2).
enum class BuildState { Idle, Running, Succeeded, Failed, Cancelled };

// What the build progress dialog (F-12) shows: a copy taken under the job's lock.
struct BuildStatus {
    BuildState state = BuildState::Idle;
    // 0 to 1 (srs.fr.28.10).
    float progress = 0.0F;
    // The build log, oldest line first (srs.fr.28.10).
    std::vector<std::string> log;
    // The finished build's result; empty while it runs.
    GameBuildResult result;
    // Cancel was clicked and the build has not stopped yet.
    bool cancelling = false;
    // It runs and cancel() still stops it: Cancel was not clicked yet and the build is not
    // changing the output folder (srs.fr.35.14).
    bool cancellable = false;
};

// Runs one build at a time on a thread of its own, so the Editor keeps drawing while it runs
// (srs.fr.28.10), and lets the dialog cancel it (srs.fr.28.11). Window-free.
class BuildJob {
public:
    using Work = std::function<GameBuildResult(IBuildProgress&)>;

    BuildJob() = default;
    // Cancels a running build and waits for it.
    ~BuildJob();
    BuildJob(const BuildJob&) = delete;
    BuildJob& operator=(const BuildJob&) = delete;

    // Starts `work` on the job's thread. Returns false, changing nothing, while a build runs.
    bool start(Work work);
    // Asks the running build to stop at its next step. Nothing once it can no longer be cancelled.
    void cancel();
    [[nodiscard]] bool isRunning() const;
    [[nodiscard]] BuildStatus status() const;
    // The result of a build that finished since the last call, once.
    [[nodiscard]] std::optional<GameBuildResult> takeFinished();
    // Waits until the running build ends; for tests.
    void wait();

private:
    class Progress;

    mutable std::mutex mutex_;
    BuildStatus status_;
    std::optional<GameBuildResult> finished_;
    std::atomic<bool> cancel_{false};
    std::thread thread_;
};

} // namespace editor
