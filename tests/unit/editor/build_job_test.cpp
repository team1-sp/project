// A build on a thread of its own, with progress, log and cancel (US-28.2; srs.fr.28.10, 28.11).
#include <atomic>
#include <chrono>
#include <thread>

#include <gtest/gtest.h>

#include "editor/build_job.hpp"

namespace {

using editor::BuildJob;
using editor::BuildState;
using editor::GameBuildResult;
using editor::IBuildProgress;

TEST(BuildJobTest, Start_RunsTheWorkAndReportsItsLogAndProgress) {
    BuildJob job;
    ASSERT_TRUE(job.start([](IBuildProgress& progress) {
        progress.log("one");
        progress.progress(1, 4);
        GameBuildResult result;
        result.succeeded = true;
        return result;
    }));
    job.wait();

    const editor::BuildStatus status = job.status();
    EXPECT_EQ(status.state, BuildState::Succeeded);
    EXPECT_FLOAT_EQ(status.progress, 1.0F);
    EXPECT_EQ(status.log, (std::vector<std::string>{"one"}));
    ASSERT_TRUE(job.takeFinished());
    EXPECT_FALSE(job.takeFinished()); // once
}

TEST(BuildJobTest, Cancel_StopsAWorkThatChecksForIt) {
    BuildJob job;
    std::atomic<bool> started{false};
    ASSERT_TRUE(job.start([&started](IBuildProgress& progress) {
        started = true;
        GameBuildResult result;
        while (!progress.cancelRequested()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        result.cancelled = true;
        return result;
    }));
    while (!started) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    EXPECT_TRUE(job.isRunning());
    EXPECT_FALSE(job.start([](IBuildProgress&) { return GameBuildResult{}; })); // one at a time

    job.cancel();
    EXPECT_TRUE(job.status().cancelling || !job.isRunning());
    job.wait();

    EXPECT_EQ(job.status().state, BuildState::Cancelled);
    EXPECT_FALSE(job.status().cancelling);
}

// srs.fr.35.14: past the point of no return a Cancel changes nothing, also not what is shown.
TEST(BuildJobTest, Cancel_AfterTheBuildEndedCancelling_DoesNothing) {
    BuildJob job;
    std::atomic<bool> publishing{false};
    std::atomic<bool> finish{false};
    ASSERT_TRUE(job.start([&publishing, &finish](IBuildProgress& progress) {
        GameBuildResult result;
        result.succeeded = progress.endCancelling();
        publishing = true;
        while (!finish) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        result.succeeded = result.succeeded && !progress.cancelRequested();
        return result;
    }));
    while (!publishing) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    EXPECT_FALSE(job.status().cancellable);
    job.cancel();
    EXPECT_FALSE(job.status().cancelling);
    finish = true;
    job.wait();

    EXPECT_EQ(job.status().state, BuildState::Succeeded);
}

TEST(BuildJobTest, EndCancelling_AfterACancel_TellsTheBuildToStop) {
    BuildJob job;
    std::atomic<bool> mayPublish{true};
    ASSERT_TRUE(job.start([&mayPublish](IBuildProgress& progress) {
        while (!progress.cancelRequested()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        mayPublish = progress.endCancelling();
        GameBuildResult result;
        result.cancelled = true;
        return result;
    }));
    EXPECT_TRUE(job.status().cancellable);

    job.cancel();
    EXPECT_FALSE(job.status().cancellable);
    job.wait();

    EXPECT_FALSE(mayPublish);
    EXPECT_EQ(job.status().state, BuildState::Cancelled);
}

TEST(BuildJobTest, FailedWork_IsFailedWithItsErrors) {
    BuildJob job;
    ASSERT_TRUE(job.start([](IBuildProgress&) {
        GameBuildResult result;
        result.errors = {"a", "b"};
        return result;
    }));
    job.wait();
    EXPECT_EQ(job.status().state, BuildState::Failed);
    EXPECT_EQ(job.status().result.errors.size(), 2U);
}

TEST(BuildJobTest, Destructor_CancelsARunningBuild) {
    std::atomic<bool> stopped{false};
    {
        BuildJob job;
        ASSERT_TRUE(job.start([&stopped](IBuildProgress& progress) {
            while (!progress.cancelRequested()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            stopped = true;
            return GameBuildResult{};
        }));
    }
    EXPECT_TRUE(stopped);
}

} // namespace
