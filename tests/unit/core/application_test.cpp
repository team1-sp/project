// Game loop tests (PB-011, PB-012, US-1.1 to US-1.4, US-14.1; srs.fr.1.1 to 1.18, 7.1, 7.7, 14.2,
// 14.3). A fake
// window, simulation and renderer write to one call log, and the fake window moves a scripted
// clock, so the tests check the order of calls and the ticks per render frame without a real window
// or real time.
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "editor/console_model.hpp"
#include "editor/status_bar.hpp"
#include "engine/core/application.hpp"
#include "engine/core/frame_renderer.hpp"
#include "engine/core/input_actions.hpp"
#include "engine/core/input_map.hpp"
#include "engine/core/input_recording.hpp"
#include "engine/core/input_source.hpp"
#include "engine/core/keys.hpp"
#include "engine/core/logging.hpp"
#include "engine/core/run_error.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/core/window.hpp"
#include "even_frame_times.hpp"

namespace {

using namespace std::chrono_literals;
using std::chrono::nanoseconds;

using CallLog = std::vector<std::string>;
using FrameTimes = std::vector<nanoseconds>;

using engine::InputAction;
using engine::InputTransition;
using engine::TickPhase;

// One tick phase as the simulation saw it.
struct PhaseRecord {
    engine::Tick tick = 0;
    TickPhase phase = TickPhase::InputApplication;
    engine::InputActionState input;

    friend bool operator==(const PhaseRecord&, const PhaseRecord&) = default;
};

// Writes "tick N" to the call log when tick N starts, and keeps every phase it runs.
class FakeSimulation final : public engine::ISimulation {
public:
    explicit FakeSimulation(CallLog& log)
        : log_(log) {}

    void runPhase(TickPhase phase, const engine::TickContext& context) override {
        if (phase == TickPhase::InputApplication) {
            log_.push_back("tick " + std::to_string(context.tick));
        }
        phases.push_back({context.tick, phase, context.input});
        if (phase == TickPhase::InputApplication && onTick) {
            onTick();
        }
        if (onPhase) {
            onPhase(phase);
        }
    }

    // Called in the first phase of every tick, for tests that look at the application while a
    // tick runs.
    std::function<void()> onTick;
    // Called in every phase, after it is recorded.
    std::function<void(TickPhase)> onPhase;
    std::vector<PhaseRecord> phases;

private:
    CallLog& log_;
};

// An input source with a fixed list of transitions per tick, like a recording.
class ScriptedInputSource final : public engine::IInputSource {
public:
    explicit ScriptedInputSource(std::map<engine::Tick, std::vector<InputTransition>> script)
        : script_(std::move(script)) {}

    void takeTransitions(engine::Tick tick, std::vector<InputTransition>& transitions) override {
        const auto entry = script_.find(tick);
        if (entry != script_.end()) {
            transitions.insert(transitions.end(), entry->second.begin(), entry->second.end());
        }
    }

private:
    std::map<engine::Tick, std::vector<InputTransition>> script_;
};

class FakeFrameRenderer final : public engine::IFrameRenderer {
public:
    explicit FakeFrameRenderer(CallLog& log)
        : log_(log) {}

    void renderFrame() override {
        log_.push_back("render");
        if (onRender) {
            onRender();
        }
    }
    void releaseGraphics() override { log_.push_back("release"); }

    std::function<void()> onRender;

private:
    CallLog& log_;
};

// A window that plays a script of render frame times. Presenting frame k moves the scripted
// clock on by frameTimes[k], as if the frame had taken that long, so the loop sees that time
// at the start of frame k + 1. The user closes the window during the frame after the script,
// which makes a run frameTimes.size() + 1 render frames long.
class FakeWindow final : public engine::IWindow {
public:
    // `onCollectInput`, if set, is called with the render frame's index in collectInput();
    // `keysOf`, if set, gives the key changes of that render frame.
    FakeWindow(CallLog& log, nanoseconds& realTime, FrameTimes frameTimes,
               std::function<void(std::size_t)> onCollectInput = {},
               std::function<std::vector<engine::KeyEvent>(std::size_t)> keysOf = {})
        : log_(log)
        , realTime_(realTime)
        , frameTimes_(std::move(frameTimes))
        , onCollectInput_(std::move(onCollectInput))
        , keysOf_(std::move(keysOf)) {}

    ~FakeWindow() override { log_.push_back("close"); }

    [[nodiscard]] bool shouldClose() const override {
        return framesPresented_ > frameTimes_.size();
    }
    void collectInput() override {
        log_.push_back("input");
        if (onCollectInput_) {
            onCollectInput_(framesPresented_);
        }
        keys_ = keysOf_ ? keysOf_(framesPresented_) : std::vector<engine::KeyEvent>{};
    }
    [[nodiscard]] std::span<const engine::KeyEvent> keyEvents() const override { return keys_; }
    void beginFrame() override { log_.push_back("begin"); }
    void setTitle(const std::string& title) override { log_.push_back("title " + title); }
    bool toggleBorderlessFullscreen() override {
        log_.push_back("fullscreen");
        return true;
    }
    void presentFrame() override {
        log_.push_back("present");
        if (framesPresented_ < frameTimes_.size()) {
            realTime_ += frameTimes_[framesPresented_];
        }
        ++framesPresented_;
    }

private:
    CallLog& log_;
    nanoseconds& realTime_;
    FrameTimes frameTimes_;
    std::function<void(std::size_t)> onCollectInput_;
    std::function<std::vector<engine::KeyEvent>(std::size_t)> keysOf_;
    std::vector<engine::KeyEvent> keys_;
    std::size_t framesPresented_ = 0;
};

// The fakes, the call log and the scripted clock every test needs.
class ApplicationTest : public testing::Test {
protected:
    engine::WindowFactory windowFactory(FrameTimes frameTimes) {
        return [this, frameTimes = std::move(frameTimes)](
                   const engine::WindowConfig&) -> std::unique_ptr<engine::IWindow> {
            log_.push_back("open");
            return std::make_unique<FakeWindow>(
                log_, realTime_, frameTimes,
                [this](std::size_t frame) {
                    if (onCollectInput) {
                        onCollectInput(frame);
                    }
                },
                [this](std::size_t frame) {
                    return keysOfFrame ? keysOfFrame(frame) : std::vector<engine::KeyEvent>{};
                });
        };
    }

    engine::FrameClock::TimeSource timeSource() {
        return [this] { return realTime_; };
    }

    // Called in step 1 of every render frame with the frame's index.
    std::function<void(std::size_t)> onCollectInput;
    // The key changes the window reports in each render frame.
    std::function<std::vector<engine::KeyEvent>(std::size_t)> keysOfFrame;
    CallLog log_;
    nanoseconds realTime_{0};
    FakeSimulation simulation_{log_};
    FakeFrameRenderer renderer_{log_};
};

engine::ApplicationConfig headlessConfig(engine::Tick maxTicks) {
    engine::ApplicationConfig config;
    config.headless = true;
    config.maxTicks = maxTicks;
    return config;
}

} // namespace

// srs.fr.1.1: every render frame collects input, runs the due ticks, renders, then presents.
// 50 ms is exactly 3 ticks.
TEST_F(ApplicationTest, WindowedModeFrame_CollectsInputThenRunsDueTicksThenRendersThenPresents) {
    engine::Application app(simulation_, renderer_, windowFactory({50ms}), timeSource());
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    const int exitCode = app.run();

    EXPECT_EQ(exitCode, 0);
    EXPECT_EQ(log_, (CallLog{"open", "input", "begin", "render", "present", "input", "tick 0",
                             "tick 1", "tick 2", "begin", "render", "present"}));
}

// srs.fr.1.15: a render frame that runs no tick still renders and presents. 10 ms is 0.6 of a
// tick, so the first tick is due in the third frame.
TEST_F(ApplicationTest, FrameWithNoTickDue_StillRendersAndPresents) {
    engine::Application app(simulation_, renderer_, windowFactory({10ms, 10ms}), timeSource());
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(log_,
              (CallLog{"open", "input", "begin", "render", "present", "input", "begin", "render",
                       "present", "input", "tick 0", "begin", "render", "present"}));
}

// srs.fr.1.3, 1.4: at most 5 ticks per render frame, however long the frame before it took.
TEST_F(ApplicationTest, FiveSecondFrame_RunsFiveTicksInTheNextFrame) {
    engine::Application app(simulation_, renderer_, windowFactory({5s}), timeSource());
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(app.ticksExecuted(), 5u);
}

// PB-012: 60 ticks are 1.0 s, at any render frame rate (srs.fr.1.2, 1.6).
TEST_F(ApplicationTest, OneSecondAtSteadyFrameRates_RunsSixtyTicks) {
    for (const std::int64_t framesPerSecond : {30, 60, 144}) {
        SCOPED_TRACE(framesPerSecond);
        engine::Application app(simulation_, renderer_,
                                windowFactory(engine_tests::evenFrameTimes(1s, framesPerSecond)),
                                timeSource());
        ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

        ASSERT_EQ(app.run(), 0);

        EXPECT_EQ(app.ticksExecuted(), 60u);
        EXPECT_DOUBLE_EQ(app.simulatedSeconds(), 1.0);
    }
}

// A tick limit ends a windowed-mode run inside the render frame, which is still rendered.
TEST_F(ApplicationTest, WindowedModeWithMaxTicks_StopsAfterThatManyTicks) {
    engine::Application app(simulation_, renderer_, windowFactory({50ms, 50ms, 50ms}),
                            timeSource());
    engine::ApplicationConfig config;
    config.maxTicks = 2;
    ASSERT_TRUE(app.init(config));

    const int exitCode = app.run();

    EXPECT_EQ(exitCode, 0);
    EXPECT_EQ(log_, (CallLog{"open", "input", "begin", "render", "present", "input", "tick 0",
                             "tick 1", "begin", "render", "present"}));
}

// srs.fr.1.10: closing the window ends the run with exit code 0 and releases the window.
TEST_F(ApplicationTest, WindowClosedByUser_RunReturnsZeroAndShutdownClosesWindow) {
    engine::Application app(simulation_, renderer_, windowFactory({}), timeSource());
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    const int exitCode = app.run();
    app.shutdown();

    EXPECT_EQ(exitCode, 0);
    EXPECT_EQ(log_, (CallLog{"open", "input", "begin", "render", "present", "release", "close"}));
}

// The renderer releases what it loaded through the window right before the window closes.
TEST_F(ApplicationTest, ShutdownCalledTwice_ClosesWindowOnce) {
    engine::Application app(simulation_, renderer_, windowFactory({}), timeSource());
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    app.shutdown();
    app.shutdown();

    EXPECT_EQ(log_, (CallLog{"open", "release", "close"}));
}

TEST_F(ApplicationTest, DestroyedWithoutShutdown_ClosesWindow) {
    {
        engine::Application app(simulation_, renderer_, windowFactory({}), timeSource());
        ASSERT_TRUE(app.init(engine::ApplicationConfig{}));
    }

    EXPECT_EQ(log_, (CallLog{"open", "release", "close"}));
}

TEST_F(ApplicationTest, WindowConfigGiven_FactoryReceivesIt) {
    engine::WindowConfig received;
    engine::Application app(
        simulation_, renderer_,
        [&](const engine::WindowConfig& config) -> std::unique_ptr<engine::IWindow> {
            received = config;
            return std::make_unique<FakeWindow>(log_, realTime_, FrameTimes{});
        });
    engine::ApplicationConfig config;
    config.window.widthPixels = 1280;
    config.window.heightPixels = 720;
    config.window.title = "test window";
    config.window.targetFramesPerSecond = 144;
    config.window.fullscreen = true;

    ASSERT_TRUE(app.init(config));

    EXPECT_EQ(received.widthPixels, 1280);
    EXPECT_EQ(received.heightPixels, 720);
    EXPECT_EQ(received.title, "test window");
    EXPECT_EQ(received.targetFramesPerSecond, 144);
    EXPECT_TRUE(received.fullscreen);
}

// srs.fr.1.7, 7.1, 7.7: a headless run opens no window, renders nothing and stops at maxTicks.
// srs.fr.1.5: tick numbers start at 0 and go up by one.
TEST_F(ApplicationTest, HeadlessMode_RunsMaxTicksWithoutWindowOrRendering) {
    engine::Application app(simulation_, renderer_, windowFactory({50ms}), timeSource());
    ASSERT_TRUE(app.init(headlessConfig(3)));

    const int exitCode = app.run();
    app.shutdown();

    EXPECT_EQ(exitCode, 0);
    EXPECT_EQ(log_, (CallLog{"tick 0", "tick 1", "tick 2"}));
    EXPECT_EQ(app.ticksExecuted(), 3u);
}

TEST_F(ApplicationTest, HeadlessOnlyApplication_RunsTicks) {
    engine::Application app(simulation_);
    ASSERT_TRUE(app.init(headlessConfig(2)));

    EXPECT_EQ(app.run(), 0);
    EXPECT_EQ(log_, (CallLog{"tick 0", "tick 1"}));
}

// srs.fr.1.6: simulated time is the tick counter times 1/60 s.
TEST_F(ApplicationTest, HeadlessSixtyTicks_SimulatedTimeIsOneSecond) {
    engine::Application app(simulation_);
    ASSERT_TRUE(app.init(headlessConfig(60)));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(app.ticksExecuted(), 60u);
    EXPECT_DOUBLE_EQ(app.simulatedSeconds(), 1.0);
}

// srs.fr.1.5: the counter goes up after a tick has completed, so during tick N it reads N.
TEST_F(ApplicationTest, DuringATick_TickCounterIsThatTicksNumber) {
    engine::Application app(simulation_);
    std::vector<engine::Tick> counterDuringTick;
    simulation_.onTick = [&] { counterDuringTick.push_back(app.ticksExecuted()); };
    ASSERT_TRUE(app.init(headlessConfig(3)));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(counterDuringTick, (std::vector<engine::Tick>{0, 1, 2}));
}

// srs.fr.1.5: the counter is 0 when a run starts, also for a second run.
TEST_F(ApplicationTest, SecondRun_TickCounterStartsAtZeroAgain) {
    engine::Application app(simulation_);
    ASSERT_TRUE(app.init(headlessConfig(2)));

    ASSERT_EQ(app.run(), 0);
    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(log_, (CallLog{"tick 0", "tick 1", "tick 0", "tick 1"}));
}

TEST_F(ApplicationTest, HeadlessWithoutMaxTicks_InitFails) {
    engine::Application app(simulation_);

    EXPECT_FALSE(app.init(headlessConfig(0)));
}

TEST_F(ApplicationTest, WindowedModeWithoutWindowFactory_InitFails) {
    engine::Application app(simulation_);

    EXPECT_FALSE(app.init(engine::ApplicationConfig{}));
}

TEST_F(ApplicationTest, WindowCannotBeOpened_InitFails) {
    engine::Application app(
        simulation_, renderer_,
        [](const engine::WindowConfig&) -> std::unique_ptr<engine::IWindow> { return nullptr; });

    EXPECT_FALSE(app.init(engine::ApplicationConfig{}));
}

TEST_F(ApplicationTest, InitCalledTwice_SecondCallFails) {
    engine::Application app(simulation_);
    ASSERT_TRUE(app.init(headlessConfig(1)));

    EXPECT_FALSE(app.init(headlessConfig(1)));
}

TEST_F(ApplicationTest, RunBeforeInit_ReturnsErrorCodeAndRunsNoTick) {
    engine::Application app(simulation_);

    EXPECT_NE(app.run(), 0);
    EXPECT_TRUE(log_.empty());
}

// srs.fr.1.11: a run error ends a headless run at the failed tick's boundary with a non-zero exit
// code and the outcome Error. The failed tick is not counted as executed (srs.fr.1.5).
TEST_F(ApplicationTest, HeadlessTickThrowsRunError_RunStopsAtThatTickWithOutcomeError) {
    engine::Application app(simulation_);
    simulation_.onTick = [&] {
        if (app.ticksExecuted() == 2) {
            throw engine::RunError("invalid entity handle");
        }
    };
    ASSERT_TRUE(app.init(headlessConfig(10)));

    const int exitCode = app.run();

    EXPECT_NE(exitCode, 0);
    EXPECT_EQ(app.outcome(), engine::RunOutcome::Error);
    EXPECT_EQ(log_, (CallLog{"tick 0", "tick 1", "tick 2"}));
    EXPECT_EQ(app.ticksExecuted(), 2u);
}

// srs.fr.1.11: the log gets the error message and the number of the tick that was running.
TEST_F(ApplicationTest, RunError_LogsMessageAndTickNumber) {
    engine::Application app(simulation_);
    simulation_.onTick = [&] {
        if (app.ticksExecuted() == 7) {
            throw engine::RunError("PlayerMovement: entity 12 has no Velocity component");
        }
    };
    ASSERT_TRUE(app.init(headlessConfig(10)));

    testing::internal::CaptureStderr();
    (void)app.run();
    const std::string logged = testing::internal::GetCapturedStderr();

    EXPECT_EQ(logged, "error: tick 7: PlayerMovement: entity 12 has no Velocity component\n");
}

TEST_F(ApplicationTest, RunErrorWithStructuredSink_AddsCanonicalErrorWithoutOpeningWindow) {
    editor::EditorStatus status;
    editor::ConsoleModel console(status);
    engine::Application app(simulation_);
    simulation_.onTick = [&] {
        if (app.ticksExecuted() == 2) {
            throw engine::RunError("invalid entity handle");
        }
    };
    engine::ApplicationConfig config = headlessConfig(5);
    config.logSink = &console;
    ASSERT_TRUE(app.init(config));

    EXPECT_NE(app.run(), 0);

    ASSERT_EQ(console.entries().size(), 1u);
    EXPECT_EQ(console.entries().front().severity, engine::LogSeverity::Error);
    EXPECT_EQ(console.entries().front().message, "invalid entity handle");
    EXPECT_EQ(console.entries().front().tick, 2u);
    EXPECT_EQ(log_, (CallLog{"tick 0", "tick 1", "tick 2"}));
}

// srs.fr.1.11: in windowed mode the run also ends at the failed tick's boundary. The frame is not
// rendered or presented; shutdown() still closes the window.
TEST_F(ApplicationTest, WindowedModeTickThrowsRunError_StopsWithoutRenderingThatFrame) {
    engine::Application app(simulation_, renderer_, windowFactory({50ms, 50ms}), timeSource());
    simulation_.onTick = [&] {
        if (app.ticksExecuted() == 1) {
            throw engine::RunError("access check failed");
        }
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    const int exitCode = app.run();
    app.shutdown();

    EXPECT_NE(exitCode, 0);
    EXPECT_EQ(app.outcome(), engine::RunOutcome::Error);
    EXPECT_EQ(log_, (CallLog{"open", "input", "begin", "render", "present", "input", "tick 0",
                             "tick 1", "release", "close"}));
}

TEST_F(ApplicationTest, RunErrorInFirstRun_SecondRunStartsAgainAndCanEndNormally) {
    engine::Application app(simulation_);
    bool failNextTick = true;
    simulation_.onTick = [&] {
        if (failNextTick) {
            failNextTick = false;
            throw engine::RunError("failed once");
        }
    };
    ASSERT_TRUE(app.init(headlessConfig(2)));

    EXPECT_NE(app.run(), 0);
    EXPECT_EQ(app.run(), 0);

    EXPECT_EQ(app.outcome(), engine::RunOutcome::MaxTicks);
    EXPECT_EQ(log_, (CallLog{"tick 0", "tick 0", "tick 1"}));
}

TEST_F(ApplicationTest, BeforeRun_OutcomeIsNotRun) {
    engine::Application app(simulation_);
    ASSERT_TRUE(app.init(headlessConfig(1)));

    EXPECT_EQ(app.outcome(), engine::RunOutcome::NotRun);
}

// srs.fr.7.7: a headless run that reaches its maximum ends with the outcome Max ticks.
TEST_F(ApplicationTest, HeadlessRunReachesMaxTicks_OutcomeIsMaxTicks) {
    engine::Application app(simulation_);
    ASSERT_TRUE(app.init(headlessConfig(3)));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(app.outcome(), engine::RunOutcome::MaxTicks);
}

// srs.fr.1.10: closing the window is a normal end, with its own outcome.
TEST_F(ApplicationTest, WindowClosedByUser_OutcomeIsWindowClosed) {
    engine::Application app(simulation_, renderer_, windowFactory({50ms}), timeSource());
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(app.outcome(), engine::RunOutcome::WindowClosed);
}

TEST_F(ApplicationTest, WindowedModeWithMaxTicks_OutcomeIsMaxTicks) {
    engine::Application app(simulation_, renderer_, windowFactory({50ms, 50ms}), timeSource());
    engine::ApplicationConfig config;
    config.maxTicks = 2;
    ASSERT_TRUE(app.init(config));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(app.outcome(), engine::RunOutcome::MaxTicks);
}

// srs.fr.7.10: a stop request ends a headless run after the current tick with the outcome Stopped,
// which is a normal end. srs.fr.7.16: Stopped comes before Max ticks.
TEST_F(ApplicationTest, StopRequestedInATick_EndsTheHeadlessRunAfterThatTick) {
    for (const engine::Tick maxTicks : {10u, 3u}) {
        engine::Application app(simulation_);
        simulation_.onTick = [&] {
            if (app.ticksExecuted() == 2) {
                EXPECT_TRUE(app.requestStop());
            }
        };
        ASSERT_TRUE(app.init(headlessConfig(maxTicks)));

        EXPECT_EQ(app.run(), 0);

        EXPECT_EQ(app.outcome(), engine::RunOutcome::Stopped);
        EXPECT_EQ(app.ticksExecuted(), 3u);
    }
}

// srs.fr.7.16: Error comes before Stopped.
TEST_F(ApplicationTest, StopRequestedInATickThatFails_OutcomeIsError) {
    engine::Application app(simulation_);
    simulation_.onTick = [&] {
        app.requestStop();
        throw engine::RunError("invalid entity handle");
    };
    ASSERT_TRUE(app.init(headlessConfig(10)));
    EXPECT_NE(app.run(), 0);
    EXPECT_EQ(app.outcome(), engine::RunOutcome::Error);
}

TEST_F(ApplicationTest, StopRequestedOutsideAHeadlessRun_IsRefused_AndTheNextRunIsNotStopped) {
    engine::Application app(simulation_);
    EXPECT_FALSE(app.requestStop());
    ASSERT_TRUE(app.init(headlessConfig(2)));
    simulation_.onTick = [&] { app.requestStop(); };
    ASSERT_EQ(app.run(), 0);
    EXPECT_FALSE(app.requestStop());

    simulation_.onTick = {};
    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(app.outcome(), engine::RunOutcome::MaxTicks);
    EXPECT_EQ(app.ticksExecuted(), 2u);
}

// A source can wait for its answer, as the Playtest Agent does; Stop, asked from another thread,
// must not wait with it (srs.fr.9.52).
TEST_F(ApplicationTest, StopWhileTheInputSourceWaits_CancelsTheWait_AndTheTickDoesNotRun) {
    std::promise<void> waiting;
    std::promise<void> cancelled;
    engine::AgentInputSource source(
        [&](engine::Tick tick, std::vector<InputTransition>&) {
            if (tick == 1) {
                waiting.set_value();
                EXPECT_EQ(cancelled.get_future().wait_for(10s), std::future_status::ready);
            }
        },
        [&] { cancelled.set_value(); });
    engine::ApplicationConfig config = headlessConfig(10);
    config.inputSource = &source;
    engine::Application app(simulation_);
    ASSERT_TRUE(app.init(config));
    std::thread stopper([&] {
        waiting.get_future().wait();
        EXPECT_TRUE(app.requestStop());
    });

    EXPECT_EQ(app.run(), 0);
    stopper.join();

    EXPECT_EQ(app.outcome(), engine::RunOutcome::Stopped);
    EXPECT_EQ(log_, (CallLog{"tick 0"}));
    EXPECT_EQ(app.ticksExecuted(), 1u);
}

// srs.fr.7.8, 7.9, 7.16: the run ends at the tick that met a condition; the first in the order is
// the outcome and the others are the secondary ones.
TEST_F(ApplicationTest, EndConditionsOfATick_EndTheHeadlessRun_InTheOrderOfTheOutcomes) {
    using engine::RunOutcome;
    engine::Application app(simulation_);
    engine::ApplicationConfig config = headlessConfig(3);
    engine::RunEndConditions met;
    bool stop = false;
    config.afterHeadlessTick = [&] {
        return app.ticksExecuted() >= 2 ? met : engine::RunEndConditions{};
    };
    simulation_.onTick = [&] {
        if (stop && app.ticksExecuted() == 1) {
            app.requestStop();
        }
    };
    ASSERT_TRUE(app.init(config));

    ASSERT_EQ(app.run(), 0);
    EXPECT_EQ(app.outcome(), RunOutcome::MaxTicks);
    EXPECT_TRUE(app.secondaryOutcomes().empty());

    met.objectiveReached = true;
    ASSERT_EQ(app.run(), 0);
    EXPECT_EQ(app.outcome(), RunOutcome::ObjectiveReached);
    EXPECT_EQ(app.ticksExecuted(), 2U);

    met.failure = true;
    ASSERT_EQ(app.run(), 0);
    EXPECT_EQ(app.outcome(), RunOutcome::Failure);
    EXPECT_EQ(app.secondaryOutcomes(), std::vector{RunOutcome::ObjectiveReached});

    stop = true;
    ASSERT_EQ(app.run(), 0);
    EXPECT_EQ(app.outcome(), RunOutcome::Stopped);
    EXPECT_EQ(app.secondaryOutcomes(),
              (std::vector{RunOutcome::Failure, RunOutcome::ObjectiveReached}));
}

TEST_F(ApplicationTest, TickThatFails_KeepsItsOtherEndConditionsAndTheMessage) {
    using engine::RunOutcome;
    engine::Application app(simulation_);
    engine::ApplicationConfig config = headlessConfig(1);
    config.afterHeadlessTick = [] { return engine::RunEndConditions{false, true}; };
    simulation_.onTick = [&] {
        app.requestStop();
        throw engine::RunError("invalid entity handle");
    };
    ASSERT_TRUE(app.init(config));
    EXPECT_NE(app.run(), 0);
    EXPECT_EQ(app.outcome(), RunOutcome::Error);
    EXPECT_EQ(app.secondaryOutcomes(),
              (std::vector{RunOutcome::Stopped, RunOutcome::ObjectiveReached}));
    EXPECT_EQ(app.runError(), "invalid entity handle");
}

TEST(RunOutcomeName, EveryOutcome_HasItsReportName) {
    EXPECT_STREQ(engine::runOutcomeName(engine::RunOutcome::NotRun), "Not run");
    EXPECT_STREQ(engine::runOutcomeName(engine::RunOutcome::WindowClosed), "Window closed");
    EXPECT_STREQ(engine::runOutcomeName(engine::RunOutcome::MaxTicks), "Max ticks");
    EXPECT_STREQ(engine::runOutcomeName(engine::RunOutcome::Error), "Error");
    EXPECT_STREQ(engine::runOutcomeName(engine::RunOutcome::Stopped), "Stopped");
    EXPECT_STREQ(engine::runOutcomeName(engine::RunOutcome::Failure), "Failure");
    EXPECT_STREQ(engine::runOutcomeName(engine::RunOutcome::ObjectiveReached), "Objective reached");
}

// US-1.3 (srs.fr.1.12 to 1.15): the tick phases and the input of every tick.

namespace {

constexpr InputTransition down(InputAction action) {
    return {action, true};
}

constexpr InputTransition up(InputAction action) {
    return {action, false};
}

// The phases tick `tick` runs, in order.
std::vector<TickPhase> phasesOfTick(const std::vector<PhaseRecord>& records, engine::Tick tick) {
    std::vector<TickPhase> phases;
    for (const PhaseRecord& record : records) {
        if (record.tick == tick) {
            phases.push_back(record.phase);
        }
    }
    return phases;
}

const std::vector<TickPhase> allPhasesInOrder(engine::tickPhases.begin(), engine::tickPhases.end());

} // namespace

// srs.fr.1.12: every tick runs the seven tick phases, in their fixed order, one tick after the
// other.
TEST_F(ApplicationTest, HeadlessTick_RunsTheSevenPhasesInOrder) {
    engine::Application app(simulation_);
    ASSERT_TRUE(app.init(headlessConfig(2)));

    ASSERT_EQ(app.run(), 0);

    ASSERT_EQ(simulation_.phases.size(), 2 * engine::tickPhaseCount);
    EXPECT_EQ(phasesOfTick(simulation_.phases, 0), allPhasesInOrder);
    EXPECT_EQ(phasesOfTick(simulation_.phases, 1), allPhasesInOrder);
    EXPECT_EQ(simulation_.phases[engine::tickPhaseCount - 1].tick, 0u);
    EXPECT_EQ(simulation_.phases[engine::tickPhaseCount].tick, 1u);
}

TEST_F(ApplicationTest, WindowedModeTick_RunsTheSevenPhasesInOrder) {
    engine::Application app(simulation_, renderer_, windowFactory({50ms}), timeSource());
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    ASSERT_EQ(simulation_.phases.size(), 3 * engine::tickPhaseCount);
    for (const engine::Tick tick : {0u, 1u, 2u}) {
        EXPECT_EQ(phasesOfTick(simulation_.phases, tick), allPhasesInOrder);
    }
}

// The goal of US-1.3: with the same input source, a headless run and a windowed-mode run give the
// simulation exactly the same phases, ticks and input states, whatever the render frames do.
TEST_F(ApplicationTest, SameInputSource_HeadlessAndWindowedModeRunIdenticalPhases) {
    const std::map<engine::Tick, std::vector<InputTransition>> script = {
        {0, {down(InputAction::MoveRight)}},
        {3, {down(InputAction::Interact), up(InputAction::Interact)}},
        {4, {up(InputAction::MoveRight), down(InputAction::MoveUp)}},
        {8, {up(InputAction::MoveUp)}},
    };
    constexpr engine::Tick ticks = 10;

    ScriptedInputSource headlessInput(script);
    engine::ApplicationConfig headless = headlessConfig(ticks);
    headless.inputSource = &headlessInput;
    engine::Application headlessApp(simulation_);
    ASSERT_TRUE(headlessApp.init(headless));
    ASSERT_EQ(headlessApp.run(), 0);
    const std::vector<PhaseRecord> headlessPhases = simulation_.phases;

    // Uneven render frames: 0, 1, 3 and 5 ticks per frame.
    simulation_.phases.clear();
    ScriptedInputSource windowedInput(script);
    engine::ApplicationConfig windowed;
    windowed.maxTicks = ticks;
    windowed.inputSource = &windowedInput;
    engine::Application windowedApp(simulation_, renderer_,
                                    windowFactory({10ms, 10ms, 50ms, 5s, 5s}), timeSource());
    ASSERT_TRUE(windowedApp.init(windowed));
    ASSERT_EQ(windowedApp.run(), 0);

    EXPECT_EQ(simulation_.phases.size(), ticks * engine::tickPhaseCount);
    EXPECT_EQ(simulation_.phases, headlessPhases);
}

// srs.fr.1.14: the input state is built before phase 1 and is the same in all seven phases.
TEST_F(ApplicationTest, InputState_IsTheSameInEveryPhaseOfATick) {
    ScriptedInputSource input({{0, {down(InputAction::MoveLeft)}}});
    engine::ApplicationConfig config = headlessConfig(1);
    config.inputSource = &input;
    engine::Application app(simulation_);
    ASSERT_TRUE(app.init(config));

    ASSERT_EQ(app.run(), 0);

    ASSERT_EQ(simulation_.phases.size(), engine::tickPhaseCount);
    for (const PhaseRecord& record : simulation_.phases) {
        EXPECT_TRUE(record.input.pressed(InputAction::MoveLeft));
        EXPECT_TRUE(record.input.held(InputAction::MoveLeft));
    }
}

// srs.fr.1.14, 5.6, 5.7: pressed and released last one tick; held lasts until an up transition.
TEST_F(ApplicationTest, HeldAction_StaysHeldInTicksWithoutTransitions) {
    ScriptedInputSource input(
        {{0, {down(InputAction::MoveDown)}}, {3, {up(InputAction::MoveDown)}}});
    engine::ApplicationConfig config = headlessConfig(5);
    config.inputSource = &input;
    engine::Application app(simulation_);
    ASSERT_TRUE(app.init(config));

    ASSERT_EQ(app.run(), 0);

    std::vector<bool> pressed;
    std::vector<bool> held;
    std::vector<bool> released;
    for (const PhaseRecord& record : simulation_.phases) {
        if (record.phase == TickPhase::InputApplication) {
            pressed.push_back(record.input.pressed(InputAction::MoveDown));
            held.push_back(record.input.held(InputAction::MoveDown));
            released.push_back(record.input.released(InputAction::MoveDown));
        }
    }
    EXPECT_EQ(pressed, (std::vector<bool>{true, false, false, false, false}));
    EXPECT_EQ(held, (std::vector<bool>{true, true, true, false, false}));
    EXPECT_EQ(released, (std::vector<bool>{false, false, false, true, false}));
}

// srs.fr.1.14 with srs.fr.5.5: in windowed mode the keyboard transitions of render frames that run
// no tick stay queued, and the first tick afterwards consumes all of them, in order. 10 ms is
// 0.6 of a tick, so the first tick runs in the third frame.
TEST_F(ApplicationTest, KeyboardTransitionsOfFramesWithoutTick_GoToTheNextTick) {
    engine::Application app(simulation_, renderer_, windowFactory({10ms, 10ms, 10ms}),
                            timeSource());
    onCollectInput = [&](std::size_t frame) {
        if (frame == 0) {
            app.keyboardQueue().push(down(InputAction::Interact));
        } else if (frame == 1) {
            app.keyboardQueue().push(up(InputAction::Interact));
        }
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    // Tick 0 consumed down, up: pressed and released but not held (srs.fr.5.6).
    ASSERT_FALSE(simulation_.phases.empty());
    const engine::InputActionState& tick0 = simulation_.phases.front().input;
    EXPECT_EQ(simulation_.phases.front().tick, 0u);
    EXPECT_TRUE(tick0.pressed(InputAction::Interact));
    EXPECT_TRUE(tick0.released(InputAction::Interact));
    EXPECT_FALSE(tick0.held(InputAction::Interact));
    EXPECT_TRUE(app.keyboardQueue().empty());
}

// srs.fr.5.5: when one render frame runs several ticks, only the first consumes the keyboard
// transitions.
TEST_F(ApplicationTest, FrameWithSeveralTicks_OnlyTheFirstTickGetsTheKeyboardTransitions) {
    engine::Application app(simulation_, renderer_, windowFactory({50ms}), timeSource());
    onCollectInput = [&](std::size_t frame) {
        if (frame == 1) {
            app.keyboardQueue().push(down(InputAction::MoveUp));
        }
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    std::vector<bool> pressed;
    std::vector<bool> held;
    for (const PhaseRecord& record : simulation_.phases) {
        if (record.phase == TickPhase::InputApplication) {
            pressed.push_back(record.input.pressed(InputAction::MoveUp));
            held.push_back(record.input.held(InputAction::MoveUp));
        }
    }
    EXPECT_EQ(pressed, (std::vector<bool>{true, false, false}));
    EXPECT_EQ(held, (std::vector<bool>{true, true, true}));
}

// srs.fr.5.11: while another input source is active, the keyboard is ignored.
TEST_F(ApplicationTest, WindowedModeWithAnotherSource_IgnoresTheKeyboard) {
    ScriptedInputSource input({});
    engine::Application app(simulation_, renderer_, windowFactory({10ms, 50ms}), timeSource());
    onCollectInput = [&](std::size_t /*frame*/) {
        app.keyboardQueue().push(down(InputAction::MoveRight));
    };
    engine::ApplicationConfig config;
    config.inputSource = &input;
    ASSERT_TRUE(app.init(config));

    ASSERT_EQ(app.run(), 0);

    ASSERT_FALSE(simulation_.phases.empty());
    for (const PhaseRecord& record : simulation_.phases) {
        EXPECT_FALSE(record.input.held(InputAction::MoveRight));
    }
    EXPECT_TRUE(app.keyboardQueue().empty());
}

// srs.fr.7.3: a headless run without a source uses None, never the keyboard.
TEST_F(ApplicationTest, HeadlessWithoutSource_TicksGetNoInput) {
    engine::Application app(simulation_);
    ASSERT_TRUE(app.init(headlessConfig(2)));
    app.keyboardQueue().push(down(InputAction::MoveLeft));
    simulation_.onTick = [&] { app.keyboardQueue().push(down(InputAction::MoveLeft)); };

    ASSERT_EQ(app.run(), 0);

    for (const PhaseRecord& record : simulation_.phases) {
        EXPECT_EQ(record.input, engine::InputActionState{});
    }
}

// A second run starts with no action held.
TEST_F(ApplicationTest, SecondRun_StartsWithNoActionHeld) {
    ScriptedInputSource input({{0, {down(InputAction::MoveRight)}}});
    engine::ApplicationConfig config = headlessConfig(1);
    config.inputSource = &input;
    engine::Application app(simulation_);
    ASSERT_TRUE(app.init(config));
    ASSERT_EQ(app.run(), 0);
    ASSERT_TRUE(simulation_.phases.back().input.held(InputAction::MoveRight));

    // A source with no transitions: anything still held would have come from the first run.
    ScriptedInputSource none({});
    config.inputSource = &none;
    app.shutdown();
    ASSERT_TRUE(app.init(config));
    simulation_.phases.clear();
    ASSERT_EQ(app.run(), 0);

    EXPECT_FALSE(simulation_.phases.back().input.held(InputAction::MoveRight));
}

// srs.fr.1.11 with srs.fr.1.12: a phase that throws a run error ends the tick there; the later
// phases of that tick do not run and the tick is not counted.
TEST_F(ApplicationTest, PhaseThrowsRunError_LaterPhasesOfThatTickDoNotRun) {
    engine::Application app(simulation_);
    simulation_.onPhase = [&](TickPhase phase) {
        if (app.ticksExecuted() == 1 && phase == TickPhase::PhysicsSyncOut) {
            throw engine::RunError("PhysicsSyncOut: body of entity 3 is missing");
        }
    };
    ASSERT_TRUE(app.init(headlessConfig(5)));

    testing::internal::CaptureStderr();
    EXPECT_NE(app.run(), 0);
    const std::string logged = testing::internal::GetCapturedStderr();

    EXPECT_EQ(logged, "error: tick 1: PhysicsSyncOut: body of entity 3 is missing\n");
    EXPECT_EQ(app.ticksExecuted(), 1u);
    EXPECT_EQ(phasesOfTick(simulation_.phases, 1),
              (std::vector<TickPhase>{TickPhase::InputApplication, TickPhase::GameplayInput,
                                      TickPhase::PhysicsSyncIn, TickPhase::PhysicsStep,
                                      TickPhase::PhysicsSyncOut}));
}

// srs.fr.1.15: a render frame draws the state of the last completed tick: every tick that ran
// before it has finished all seven phases, also in frames that run no tick.
TEST_F(ApplicationTest, RenderFrame_SeesOnlyCompletedTicks) {
    engine::Application app(simulation_, renderer_, windowFactory({10ms, 50ms, 10ms}),
                            timeSource());
    std::vector<std::size_t> phasesSeenByFrame;
    renderer_.onRender = [&] {
        phasesSeenByFrame.push_back(simulation_.phases.size());
        if (!simulation_.phases.empty()) {
            EXPECT_EQ(simulation_.phases.back().phase, TickPhase::TelemetryRecording);
        }
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    // Frames run 0, 0, 3 and 1 ticks (10 ms carries over 0.6 of a tick).
    EXPECT_EQ(phasesSeenByFrame, (std::vector<std::size_t>{0, 0, 3 * engine::tickPhaseCount,
                                                           4 * engine::tickPhaseCount}));
}

// ---- Pause, resume and step (US-1.4; srs.fr.1.16 to 1.18, 17.12 to 17.14) ----

// srs.fr.1.16, 24.6: a pause asked for during a tick takes effect when that tick has completed,
// even though the render frame had more ticks to run. 80 ms is 4.8 ticks, so the second frame
// would run 4.
TEST_F(ApplicationTest, PauseRequestedDuringATick_NoFurtherTickStarts) {
    engine::Application app(simulation_, renderer_, windowFactory({80ms, 80ms, 80ms}),
                            timeSource());
    simulation_.onTick = [&] {
        if (app.ticksExecuted() == 1) {
            EXPECT_TRUE(app.requestPause());
            EXPECT_FALSE(app.isPaused());
        }
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    EXPECT_TRUE(app.isPaused());
    EXPECT_EQ(app.ticksExecuted(), 2u);
    EXPECT_EQ(log_, (CallLog{"open", "input", "begin", "render", "present", "input", "tick 0",
                             "tick 1", "begin", "render", "present", "input", "begin", "render",
                             "present", "input", "begin", "render", "present"}));
}

// srs.fr.24.6: the first Console error asks the existing Application pause API to pause at the
// boundary after its tick, dropping the remaining ticks already scheduled for the render frame.
TEST_F(ApplicationTest, ConsoleErrorPause_FirstErrorPausesAtItsTickBoundary) {
    engine::Application app(simulation_, renderer_, windowFactory({80ms, 80ms, 80ms}),
                            timeSource());
    editor::EditorStatus status;
    editor::ConsoleModel console(status, [&] { EXPECT_TRUE(app.requestPause()); });
    console.setClearOnPlay(false);
    console.setErrorPause(true);
    console.onPlayStarted();
    simulation_.onTick = [&] {
        if (app.ticksExecuted() >= 1) {
            console.write(engine::LogEntry{engine::LogSeverity::Error, "tick failed",
                                           app.ticksExecuted(), std::nullopt, std::nullopt,
                                           std::nullopt});
        }
    };
    engine::ApplicationConfig config;
    config.logSink = &console;
    ASSERT_TRUE(app.init(config));

    ASSERT_EQ(app.run(), 0);

    EXPECT_TRUE(app.isPaused());
    EXPECT_EQ(app.ticksExecuted(), 2u);
    ASSERT_EQ(console.entries().size(), 1u);
    EXPECT_EQ(console.entries().front().tick, 1u);
}

// srs.fr.1.16 to 1.18 together. The first frame leaves half a tick (25 ms is 1.5 ticks). The
// pause, asked for before the third frame's ticks, discards the 3 whole ticks due then and keeps
// the half. A second of paused time adds nothing and does not warn. After the resume, 10 ms
// (0.6 of a tick) plus the kept half make exactly one tick.
TEST_F(ApplicationTest, PauseAndResume_DiscardWholeTicksKeepTheFractionAndSimulateNoPausedTime) {
    engine::Application app(simulation_, renderer_, windowFactory({25ms, 50ms, 1s, 10ms}),
                            timeSource());
    onCollectInput = [&](std::size_t frame) {
        if (frame == 2) {
            EXPECT_TRUE(app.requestPause());
        }
        if (frame == 3) {
            EXPECT_TRUE(app.isPaused());
            EXPECT_TRUE(app.resume());
            EXPECT_FALSE(app.isPaused());
        }
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    testing::internal::CaptureStderr();
    ASSERT_EQ(app.run(), 0);
    const std::string logged = testing::internal::GetCapturedStderr();

    EXPECT_EQ(logged, "");
    EXPECT_EQ(log_, (CallLog{"open",  "input",  "begin",  "render",  "present",    // frame 0
                             "input", "tick 0", "begin",  "render",  "present",    // frame 1
                             "input", "begin",  "render", "present",               // frame 2
                             "input", "begin",  "render", "present",               // frame 3
                             "input", "tick 1", "begin",  "render",  "present"})); // frame 4
}

// srs.fr.1.17: however long the pause lasts, no paused time reaches the accumulator; without
// the pause, 5 s would have run 5 ticks a frame and warned that the simulation is slow.
TEST_F(ApplicationTest, WhilePaused_LongFramesRunNoTickAndDoNotWarn) {
    engine::Application app(simulation_, renderer_, windowFactory({5s, 5s, 5s}), timeSource());
    onCollectInput = [&](std::size_t frame) {
        if (frame == 0) {
            EXPECT_TRUE(app.requestPause());
        }
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    testing::internal::CaptureStderr();
    ASSERT_EQ(app.run(), 0);
    const std::string logged = testing::internal::GetCapturedStderr();

    EXPECT_EQ(logged, "");
    EXPECT_EQ(app.ticksExecuted(), 0u);
    EXPECT_TRUE(app.isPaused());
}

// srs.fr.1.18: the real time between the last frame measurement and the resume was paused. Here
// the resume comes during rendering, 1 s after the frame's measurement, and the frame after it
// takes 1 s plus 10 ms: only the 10 ms (0.6 of a tick) counts, so no tick is due yet.
TEST_F(ApplicationTest, ResumeDuringAFrame_PausedPartOfTheNextFrameTimeIsNotSimulated) {
    engine::Application app(simulation_, renderer_, windowFactory({10ms, 10ms, 10ms}),
                            timeSource());
    std::size_t framesRendered = 0;
    onCollectInput = [&](std::size_t frame) {
        if (frame == 0) {
            EXPECT_TRUE(app.requestPause());
        }
    };
    renderer_.onRender = [&] {
        if (framesRendered++ == 1) {
            realTime_ += 1s;
            EXPECT_TRUE(app.resume());
        }
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    // Frame 2 counts 10 ms (0.6 of a tick), frame 3 another 10 ms: one tick, in frame 3.
    EXPECT_EQ(log_, (CallLog{"open", "input", "begin", "render", "present",      // frame 0
                             "input", "begin", "render", "present",              // frame 1, resume
                             "input", "begin", "render", "present",              // frame 2
                             "input", "tick 0", "begin", "render", "present"})); // frame 3
}

// srs.fr.17.14, 1.17: Step while paused runs exactly one tick in the next render frame, renders
// it and leaves the accumulator as it is: after the resume, the half tick kept by the pause and
// 10 ms make one more tick, as without the step.
TEST_F(ApplicationTest, StepWhilePaused_RunsExactlyOneTickAndLeavesTheAccumulator) {
    engine::Application app(simulation_, renderer_, windowFactory({25ms, 1s, 1s, 1s, 10ms}),
                            timeSource());
    onCollectInput = [&](std::size_t frame) {
        if (frame == 1) {
            EXPECT_TRUE(app.requestPause());
        }
        if (frame == 2) {
            EXPECT_TRUE(app.requestStep());
        }
        if (frame == 4) {
            EXPECT_TRUE(app.resume());
        }
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(log_, (CallLog{"open",  "input",  "begin",  "render",  "present",    // 0
                             "input", "begin",  "render", "present",               // 1
                             "input", "tick 0", "begin",  "render",  "present",    // 2
                             "input", "begin",  "render", "present",               // 3
                             "input", "begin",  "render", "present",               // 4
                             "input", "tick 1", "begin",  "render",  "present"})); // 5
    EXPECT_EQ(app.ticksExecuted(), 2u);
}

// srs.fr.17.14: each Step is one tick; two steps asked for in one frame run two ticks.
TEST_F(ApplicationTest, TwoStepsInOneFrame_RunTwoTicks) {
    engine::Application app(simulation_, renderer_, windowFactory({10ms, 10ms}), timeSource());
    onCollectInput = [&](std::size_t frame) {
        if (frame == 0) {
            EXPECT_TRUE(app.requestPause());
        }
        if (frame == 1) {
            EXPECT_TRUE(app.requestStep());
            EXPECT_TRUE(app.requestStep());
        }
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(app.ticksExecuted(), 2u);
    EXPECT_TRUE(app.isPaused());
}

// Step and resume do nothing while the run is not paused; a resume before the pause takes
// effect cancels it, so the ticks run as if no pause had been asked for.
TEST_F(ApplicationTest, StepOrResumeWhileRunning_ChangeNothing) {
    engine::Application app(simulation_, renderer_, windowFactory({50ms, 50ms}), timeSource());
    onCollectInput = [&](std::size_t frame) {
        EXPECT_FALSE(app.requestStep());
        if (frame == 1) {
            EXPECT_FALSE(app.resume());
            EXPECT_TRUE(app.requestPause());
            EXPECT_TRUE(app.resume());
        }
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(app.ticksExecuted(), 6u);
    EXPECT_FALSE(app.isPaused());
}

// Pause belongs to Play mode, which is a windowed-mode run: a headless run cannot be paused, and
// outside run() nothing can.
TEST_F(ApplicationTest, HeadlessRunOrNoRun_CannotBePaused) {
    engine::Application app(simulation_);
    simulation_.onTick = [&] { EXPECT_FALSE(app.requestPause()); };
    EXPECT_FALSE(app.requestPause());
    ASSERT_TRUE(app.init(headlessConfig(3)));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(app.ticksExecuted(), 3u);
    EXPECT_FALSE(app.isPaused());
    EXPECT_FALSE(app.requestPause());
}

// A step that reaches the run's maximum number of ticks ends the run like any other tick.
TEST_F(ApplicationTest, StepReachesMaxTicks_RunEndsWithMaxTicks) {
    engine::Application app(simulation_, renderer_, windowFactory({10ms, 10ms, 10ms}),
                            timeSource());
    onCollectInput = [&](std::size_t frame) {
        if (frame == 0) {
            EXPECT_TRUE(app.requestPause());
        }
        if (frame == 1) {
            EXPECT_TRUE(app.requestStep());
        }
    };
    engine::ApplicationConfig config;
    config.maxTicks = 1;
    ASSERT_TRUE(app.init(config));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(app.outcome(), engine::RunOutcome::MaxTicks);
    EXPECT_EQ(app.ticksExecuted(), 1u);
}

// A run that ended paused does not make the next run start paused.
TEST_F(ApplicationTest, SecondRun_StartsUnpaused) {
    engine::Application app(simulation_, renderer_, windowFactory({50ms}), timeSource());
    bool pauseInFirstRun = true;
    onCollectInput = [&](std::size_t frame) {
        if (frame == 0 && pauseInFirstRun) {
            EXPECT_TRUE(app.requestPause());
        }
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));
    ASSERT_EQ(app.run(), 0);
    ASSERT_EQ(app.ticksExecuted(), 0u);
    app.shutdown();

    pauseInFirstRun = false;
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));
    ASSERT_EQ(app.run(), 0);

    EXPECT_FALSE(app.isPaused());
    EXPECT_EQ(app.ticksExecuted(), 3u);
}

// US-14.1, srs.fr.14.3: a close the application does not confirm is dropped and the run goes on;
// the window is asked again at the next close request. The fake window asks to close in every
// frame after its script, so two refusals add two render frames.
TEST_F(ApplicationTest, CloseNotConfirmed_KeepsRunningUntilConfirmed) {
    engine::Application app(simulation_, renderer_, windowFactory({10ms}), timeSource());
    engine::ApplicationConfig config;
    int confirmCalls = 0;
    config.confirmClose = [&confirmCalls] { return ++confirmCalls == 3; };
    ASSERT_TRUE(app.init(config));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(confirmCalls, 3);
    EXPECT_EQ(app.outcome(), engine::RunOutcome::WindowClosed);
    EXPECT_EQ(log_, (CallLog{"open", "input", "begin", "render", "present", "input", "begin",
                             "render", "present", "input", "begin", "render", "present", "input",
                             "begin", "render", "present"}));
}

// US-14.1, srs.fr.15.15: requestClose() ends the run after the current render frame without
// asking confirmClose, which the caller has already applied.
TEST_F(ApplicationTest, RequestCloseDuringFrame_EndsRunAfterThatFrame) {
    engine::Application app(simulation_, renderer_, windowFactory({10ms, 10ms, 10ms}),
                            timeSource());
    engine::ApplicationConfig config;
    bool confirmAsked = false;
    config.confirmClose = [&confirmAsked] {
        confirmAsked = true;
        return true;
    };
    renderer_.onRender = [&app] { EXPECT_TRUE(app.requestClose()); };
    ASSERT_TRUE(app.init(config));

    ASSERT_EQ(app.run(), 0);

    EXPECT_FALSE(confirmAsked);
    EXPECT_EQ(app.outcome(), engine::RunOutcome::WindowClosed);
    EXPECT_EQ(log_, (CallLog{"open", "input", "begin", "render", "present"}));
}

// requestClose() acts only during a windowed-mode run.
TEST_F(ApplicationTest, RequestCloseOutsideWindowedRun_ChangesNothing) {
    engine::Application app(simulation_, renderer_, windowFactory({10ms}), timeSource());
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));
    EXPECT_FALSE(app.requestClose());

    ASSERT_EQ(app.run(), 0);

    // The earlier call did not end the run early: both frames ran.
    EXPECT_EQ(log_, (CallLog{"open", "input", "begin", "render", "present", "input", "begin",
                             "render", "present"}));
    EXPECT_FALSE(app.requestClose());
}

// US-14.1, srs.fr.14.2: the title reaches the window once it is open.
TEST_F(ApplicationTest, SetWindowTitle_ReachesOpenWindowOnly) {
    engine::Application app(simulation_, renderer_, windowFactory({}), timeSource());
    EXPECT_FALSE(app.setWindowTitle("before init"));
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    EXPECT_TRUE(app.setWindowTitle("Aegis Editor 0.1"));

    EXPECT_EQ(log_, (CallLog{"open", "title Aegis Editor 0.1"}));
}

// US-14.7, srs.fr.14.43: F11 reaches the open window, each press one switch.
TEST_F(ApplicationTest, ToggleBorderlessFullscreen_ReachesOpenWindowOnly) {
    engine::Application app(simulation_, renderer_, windowFactory({}), timeSource());
    EXPECT_FALSE(app.toggleBorderlessFullscreen());
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    EXPECT_TRUE(app.toggleBorderlessFullscreen());
    EXPECT_TRUE(app.toggleBorderlessFullscreen());

    EXPECT_EQ(log_, (CallLog{"open", "fullscreen", "fullscreen"}));
}

// DEC-201.4: the Editor reads the open window's state; without a window there is none.
TEST_F(ApplicationTest, WindowState_ComesFromTheOpenWindowOnly) {
    engine::Application app(simulation_, renderer_, windowFactory({}), timeSource());
    EXPECT_FALSE(app.windowState().has_value());
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    // The test window cannot tell.
    EXPECT_FALSE(app.windowState().has_value());
}

// A window that cannot switch, such as a test window, reports it.
TEST(ApplicationWindow, ToggleBorderlessFullscreen_DefaultWindowCannotSwitch) {
    class PlainWindow final : public engine::IWindow {
    public:
        [[nodiscard]] bool shouldClose() const override { return true; }
        void collectInput() override {}
        void beginFrame() override {}
        void presentFrame() override {}
        void setTitle(const std::string&) override {}
    };
    PlainWindow window;

    EXPECT_FALSE(window.toggleBorderlessFullscreen());
}

namespace {

// Pressed, held and released of `action` at each tick, from the InputApplication records.
struct ActionTrace {
    std::vector<bool> pressed;
    std::vector<bool> held;
    std::vector<bool> released;
};

ActionTrace traceOf(const std::vector<PhaseRecord>& phases, InputAction action) {
    ActionTrace trace;
    for (const PhaseRecord& record : phases) {
        if (record.phase == TickPhase::InputApplication) {
            trace.pressed.push_back(record.input.pressed(action));
            trace.held.push_back(record.input.held(action));
            trace.released.push_back(record.input.released(action));
        }
    }
    return trace;
}

std::string readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

} // namespace

// srs.fr.5.1, 5.25, 5.28: the keys of each render frame become input actions with the run's Input
// Map and reach the next tick. W and Up Arrow both move up; the action stays held while either is
// held. Frames of 20 ms run one tick each from the second frame on.
TEST_F(ApplicationTest, KeysOfARenderFrame_ReachTheNextTickAsInputActions) {
    engine::Application app(simulation_, renderer_, windowFactory({20ms, 20ms, 20ms}),
                            timeSource());
    keysOfFrame = [](std::size_t frame) -> std::vector<engine::KeyEvent> {
        if (frame == 0) {
            return {{engine::Key::W, true}};
        }
        if (frame == 1) {
            return {{engine::Key::Up, true}, {engine::Key::W, false}};
        }
        if (frame == 2) {
            return {{engine::Key::Up, false}};
        }
        return {};
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    const ActionTrace up = traceOf(simulation_.phases, InputAction::MoveUp);
    EXPECT_EQ(up.pressed, (std::vector<bool>{true, false, false}));
    EXPECT_EQ(up.held, (std::vector<bool>{true, false, false}));
    EXPECT_EQ(up.released, (std::vector<bool>{false, true, false}));
}

// srs.fr.5.5, 5.6: a key tapped within one render frame reaches exactly one tick, also when the
// frame that saw it runs none; down, up, down leaves the action held. 10 ms is 0.6 of a tick.
TEST_F(ApplicationTest, KeysTappedWithinAFrame_ReachExactlyOneTick) {
    engine::Application app(simulation_, renderer_, windowFactory({10ms, 10ms, 10ms, 20ms}),
                            timeSource());
    keysOfFrame = [](std::size_t frame) -> std::vector<engine::KeyEvent> {
        if (frame == 0) {
            return {{engine::Key::E, true},
                    {engine::Key::E, false},
                    {engine::Key::W, true},
                    {engine::Key::W, false},
                    {engine::Key::W, true}};
        }
        return {};
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    const ActionTrace tapped = traceOf(simulation_.phases, InputAction::Interact);
    EXPECT_EQ(tapped.pressed, (std::vector<bool>{true, false, false}));
    EXPECT_EQ(tapped.released, (std::vector<bool>{true, false, false}));
    EXPECT_EQ(tapped.held, (std::vector<bool>{false, false, false}));
    const ActionTrace kept = traceOf(simulation_.phases, InputAction::MoveUp);
    EXPECT_EQ(kept.pressed, (std::vector<bool>{true, false, false}));
    EXPECT_EQ(kept.released, (std::vector<bool>{true, false, false}));
    EXPECT_EQ(kept.held, (std::vector<bool>{true, true, true}));
}

// srs.fr.5.1, 5.22: keys are translated with the Input Map the host chose.
TEST_F(ApplicationTest, KeysUseTheInputMapOfTheRun) {
    engine::Application app(simulation_, renderer_, windowFactory({20ms}), timeSource());
    keysOfFrame = [](std::size_t frame) -> std::vector<engine::KeyEvent> {
        if (frame == 0) {
            return {{engine::Key::Space, true}, {engine::Key::E, true}};
        }
        return {};
    };
    engine::ApplicationConfig config;
    config.inputMap = engine::InputMap{};
    config.inputMap.bind(InputAction::Interact, engine::Key::Space);
    ASSERT_TRUE(app.init(config));

    ASSERT_EQ(app.run(), 0);

    ASSERT_FALSE(simulation_.phases.empty());
    EXPECT_TRUE(simulation_.phases.front().input.pressed(InputAction::Interact));
    EXPECT_EQ(traceOf(simulation_.phases, InputAction::Interact).pressed,
              (std::vector<bool>{true}));
}

// srs.fr.20.8: a key change the host refuses does not reach the Input Map, so the game does not
// see it. Here presses are refused in the first frame and accepted from the second, so only E
// pressed in the second frame becomes Interact.
TEST_F(ApplicationTest, KeyChangesTheHostRefuses_DoNotReachTheTicks) {
    engine::Application app(simulation_, renderer_, windowFactory({20ms, 20ms}), timeSource());
    keysOfFrame = [](std::size_t frame) -> std::vector<engine::KeyEvent> {
        if (frame == 0) {
            return {{engine::Key::W, true}};
        }
        if (frame == 1) {
            return {{engine::Key::W, false}, {engine::Key::E, true}};
        }
        return {};
    };
    std::size_t frame = 0;
    onCollectInput = [&frame](std::size_t index) { frame = index; };
    engine::ApplicationConfig config;
    config.acceptKey = [&frame](const engine::KeyEvent&) { return frame >= 1; };
    ASSERT_TRUE(app.init(config));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(traceOf(simulation_.phases, InputAction::MoveUp).pressed,
              (std::vector<bool>{false, false}));
    EXPECT_EQ(traceOf(simulation_.phases, InputAction::MoveUp).released,
              (std::vector<bool>{false, false}));
    EXPECT_EQ(traceOf(simulation_.phases, InputAction::Interact).pressed,
              (std::vector<bool>{true, false}));
}

// srs.fr.5.8, 5.9: the window loses focus with W held, and gets it back while W is still down.
// Frame 0 runs no tick, so tick n takes the keys of frame n + 1.
TEST_F(ApplicationTest, WindowFocusLostAndReturned_HeldActionEndsWithoutARelease) {
    engine::Application app(simulation_, renderer_, windowFactory({20ms, 20ms, 20ms, 20ms}),
                            timeSource());
    using engine::KeyEventKind;
    keysOfFrame = [](std::size_t frame) -> std::vector<engine::KeyEvent> {
        switch (frame) {
        case 0:
            return {{engine::Key::W, true}};
        case 2: // the window library reports the held key as up right after the loss
            return {{engine::Key::A, false, KeyEventKind::FocusLost}, {engine::Key::W, false}};
        case 3:
            return {{engine::Key::W, true},
                    {engine::Key::A, false, KeyEventKind::FocusReturned},
                    {engine::Key::W, true}}; // key repeat
        case 4:
            return {{engine::Key::W, false}, {engine::Key::W, true}};
        default:
            return {};
        }
    };
    ASSERT_TRUE(app.init(engine::ApplicationConfig{}));

    ASSERT_EQ(app.run(), 0);

    const ActionTrace up = traceOf(simulation_.phases, InputAction::MoveUp);
    EXPECT_EQ(up.pressed, (std::vector<bool>{true, false, false, true}));
    EXPECT_EQ(up.held, (std::vector<bool>{true, false, false, true}));
    EXPECT_EQ(up.released, (std::vector<bool>{false, false, false, false}));
}

// srs.fr.5.8 with srs.fr.20.8: the host takes the keyboard, by a key it refuses or without one.
TEST_F(ApplicationTest, HostTakesTheKeyboard_HeldActionEndsWithoutARelease) {
    for (const bool byKey : {false, true}) {
        simulation_.phases.clear();
        engine::Application app(simulation_, renderer_, windowFactory({20ms, 20ms, 20ms}),
                                timeSource());
        bool captured = true;
        keysOfFrame = [byKey](std::size_t frame) -> std::vector<engine::KeyEvent> {
            if (frame == 0) {
                return {{engine::Key::W, true}};
            }
            if (frame == 2 && byKey) {
                return {{engine::Key::Escape, true}};
            }
            return {};
        };
        onCollectInput = [&captured, byKey](std::size_t frame) {
            if (frame == 2 && !byKey) {
                captured = false;
            }
        };
        engine::ApplicationConfig config;
        config.acceptKey = [&captured](const engine::KeyEvent& event) {
            captured = captured && event.key != engine::Key::Escape;
            return captured;
        };
        config.hasKeyboard = [&captured] { return captured; };
        ASSERT_TRUE(app.init(config));

        ASSERT_EQ(app.run(), 0);

        const ActionTrace up = traceOf(simulation_.phases, InputAction::MoveUp);
        EXPECT_EQ(up.held, (std::vector<bool>{true, false, false})) << byKey;
        EXPECT_EQ(up.released, (std::vector<bool>{false, false, false})) << byKey;
        app.shutdown();
    }
}

// srs.fr.5.3: the Playtest Agent's actions come through the same action interface as the
// keyboard's and give the ticks the same input action states.
TEST_F(ApplicationTest, AgentActions_GiveTheSameStatesAsTheSameTransitionsFromAnotherSource) {
    engine::AgentInputSource agent([](engine::Tick tick, std::vector<InputTransition>& out) {
        if (tick == 0) {
            out.push_back(down(InputAction::MoveLeft));
        } else if (tick == 2) {
            out.push_back(up(InputAction::MoveLeft));
        }
    });
    ScriptedInputSource scripted(
        {{0, {down(InputAction::MoveLeft)}}, {2, {up(InputAction::MoveLeft)}}});
    CallLog otherLog;
    FakeSimulation other(otherLog);
    engine::ApplicationConfig agentConfig = headlessConfig(4);
    agentConfig.inputSource = &agent;
    engine::ApplicationConfig scriptedConfig = headlessConfig(4);
    scriptedConfig.inputSource = &scripted;
    engine::Application withAgent(simulation_);
    engine::Application withScript(other);
    ASSERT_TRUE(withAgent.init(agentConfig));
    ASSERT_TRUE(withScript.init(scriptedConfig));

    ASSERT_EQ(withAgent.run(), 0);
    ASSERT_EQ(withScript.run(), 0);

    EXPECT_EQ(simulation_.phases, other.phases);
    EXPECT_EQ(traceOf(simulation_.phases, InputAction::MoveLeft).held,
              (std::vector<bool>{true, true, false, false}));
}

// srs.fr.5.4, 5.18: the game loop records the transitions of every completed tick and completes
// the recording at a normal end.
TEST_F(ApplicationTest, InputRecorder_RecordsTheRunAndCompletesItAtANormalEnd) {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "aegis-application-recording.input";
    engine::InputRecorder recorder;
    ASSERT_FALSE(
        recorder.open(path, engine::InputRecordingHeader{"b", "Scenes/Test.scene", 7, "agent"})
            .has_value());
    engine::AgentInputSource agent([](engine::Tick tick, std::vector<InputTransition>& out) {
        if (tick == 1) {
            out.push_back(down(InputAction::Interact));
        } else if (tick == 3) {
            out.push_back(up(InputAction::Interact));
        }
    });
    engine::ApplicationConfig config = headlessConfig(5);
    config.inputSource = &agent;
    config.inputRecorder = &recorder;
    engine::Application app(simulation_);
    ASSERT_TRUE(app.init(config));

    ASSERT_EQ(app.run(), 0);

    const std::string text = readFile(path);
    EXPECT_NE(text.find("source agent\nlength 5 "), std::string::npos);
    EXPECT_NE(text.find("complete yes\nentries\n1 +Interact\n3 -Interact\nexecuted 5\n"),
              std::string::npos);
    std::filesystem::remove(path);
}

// srs.fr.5.19: a run that ends with an error leaves its recording incomplete, with the ticks that
// completed.
TEST_F(ApplicationTest, InputRecorder_RunErrorLeavesTheRecordingIncomplete) {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "aegis-application-recording-error.input";
    engine::InputRecorder recorder;
    ASSERT_FALSE(recorder.open(path, engine::InputRecordingHeader{}).has_value());
    engine::ApplicationConfig config = headlessConfig(10);
    config.inputRecorder = &recorder;
    engine::Application app(simulation_);
    simulation_.onTick = [&] {
        if (app.ticksExecuted() == 2) {
            throw engine::RunError("invalid entity handle");
        }
    };
    ASSERT_TRUE(app.init(config));

    ASSERT_NE(app.run(), 0);

    const std::string text = readFile(path);
    EXPECT_NE(text.find("complete no \nentries\nexecuted 2\n"), std::string::npos);
    EXPECT_FALSE(recorder.isOpen());
    std::filesystem::remove(path);
}

// srs.fr.1.19: after N executed ticks the last tick number is N - 1; while tick n runs, the last
// completed one is n - 1.
TEST_F(ApplicationTest, LastCompletedTick_IsOneLessThanTheTicksExecuted) {
    engine::Application app(simulation_);
    std::vector<std::optional<engine::Tick>> duringTicks;
    simulation_.onTick = [&] { duringTicks.push_back(app.lastCompletedTick()); };
    ASSERT_TRUE(app.init(headlessConfig(3)));

    ASSERT_EQ(app.run(), 0);

    EXPECT_EQ(duringTicks, (std::vector<std::optional<engine::Tick>>{std::nullopt, 0, 1}));
    EXPECT_EQ(app.ticksExecuted(), 3u);
    EXPECT_EQ(app.lastCompletedTick(), std::optional<engine::Tick>(2));
}

// srs.fr.1.20: a run that ends before tick 0 completes executed 0 ticks and has no last tick.
TEST_F(ApplicationTest, LastCompletedTick_RunErrorInTickZero_IsNothing) {
    engine::Application app(simulation_);
    simulation_.onTick = [] { throw engine::RunError("invalid entity handle"); };
    ASSERT_TRUE(app.init(headlessConfig(3)));

    ASSERT_NE(app.run(), 0);

    EXPECT_EQ(app.ticksExecuted(), 0u);
    EXPECT_EQ(app.lastCompletedTick(), std::nullopt);
}
