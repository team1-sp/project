#pragma once

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/frame_clock.hpp"
#include "engine/core/input_actions.hpp"
#include "engine/core/input_map.hpp"
#include "engine/core/input_source.hpp"
#include "engine/core/tick.hpp"
#include "engine/core/window.hpp"

namespace engine {

class FixedTimestep;
class IFrameRenderer;
class InputRecorder;
class ILogSink;
class ISimulation;

// Why a run ended (srs.fr.1.10, 1.11, 7.7, 7.10). The names of the headless outcomes are those of
// srs.fr.7.16.
enum class RunOutcome {
    // run() has not been called since init(), or init() did not succeed.
    NotRun,
    // Windowed mode: the user closed the window (srs.fr.1.10).
    WindowClosed,
    // The tick counter reached the run's maximum number of ticks (srs.fr.7.7).
    MaxTicks,
    // A tick threw engine::RunError (srs.fr.1.11).
    Error,
    // Headless mode: requestStop() ended the run (srs.fr.7.10).
    Stopped,
    // Headless mode: a bug was detected or an error logged, and the run stops on that
    // (srs.fr.7.9).
    Failure,
    // Headless mode: the player reached an Objective, and the run stops on that (srs.fr.7.8).
    ObjectiveReached,
};

// The outcome's name as reports and logs write it: "Not run", "Window closed", "Max ticks",
// "Error", "Stopped", "Failure", "Objective reached".
[[nodiscard]] const char* runOutcomeName(RunOutcome outcome);

// End conditions that only the host of a headless run can know (srs.fr.7.8, 7.9).
struct RunEndConditions {
    bool failure = false;
    bool objectiveReached = false;
};

// Settings of one run.
struct ApplicationConfig {
    // Headless mode opens no window and runs ticks back to back (srs.fr.1.7, 7.1, 7.4).
    bool headless = false;
    // The run ends once this many ticks have been executed (srs.fr.7.7). 0 means no limit, which
    // only windowed mode accepts: a headless run has no window to close.
    Tick maxTicks = 0;
    // Used in windowed mode only.
    WindowConfig window;
    // The run's input source (srs.fr.5.11): a recording or the agent. Not owned; it must outlive
    // the run. nullptr selects the default: the keyboard queue in windowed mode, None in headless
    // mode, which has no keyboard (srs.fr.7.3). While another source is given, the keyboard is
    // ignored.
    IInputSource* inputSource = nullptr;
    // Windowed mode: the Input Map that turns the keys of each render frame into input actions
    // (srs.fr.5.1). The host passes the one srs.fr.5.22 chooses: the Input Map asset of the
    // player's Player Input when set, the project's Input Map otherwise.
    InputMap inputMap = InputMap::defaults();
    // Windowed mode: asked for each key change of a render frame before the Input Map sees it.
    // It answers whether the keyboard is the game's from this change on. The Editor uses it to
    // give the keyboard to the game only while the Game view has captured it (srs.fr.20.8). The
    // first refusal takes the keyboard from the game (srs.fr.5.8); an accepted change gives it
    // back, and keys that went down before stay ignored until they go up (srs.fr.5.9). Empty: the
    // keyboard is the game's whenever the window has focus.
    std::function<bool(const KeyEvent&)> acceptKey;
    // With acceptKey: asked once a render frame, because a host can take the keyboard without a
    // key change, as when Play mode stops. False takes it from the game. Empty: never.
    std::function<bool()> hasKeyboard;
    // Where the run's input recording is written (srs.fr.5.4): the host opens it with the run's
    // number for every Play mode session and every headless run of the Playtest Agent. The game
    // loop records each completed tick's transitions and ends the recording when the run ends.
    // Not owned; it must outlive the run. nullptr: no recording.
    InputRecorder* inputRecorder = nullptr;
    // Headless mode: asked after each tick, also one that failed, which end conditions it met.
    // Empty: none.
    std::function<RunEndConditions()> afterHeadlessTick;
    // Windowed mode: asked each time the user asks to close the window (srs.fr.1.10). It returns
    // true to close the window and end the run, or false to keep running; the Editor applies its
    // unsaved-changes check here (srs.fr.14.3). Empty: the window always closes.
    std::function<bool()> confirmClose;
    // Optional structured logging destination. Not owned; it must outlive init() and run().
    // Without one, Application preserves the command-line stderr output used by headless runs.
    ILogSink* logSink = nullptr;
};

// Owns the application window and runs the game loop (srs.fr.1.1 to 1.18).
// Use: construct, init(), run(), shutdown(). The simulation and the frame renderer are not
// owned and must outlive the Application.
//
// Windowed mode runs render frames in the order of srs.fr.1.1: each one collects the keyboard
// input, runs the ticks that are due, at most 5, then renders and presents the state the last
// completed tick left. While paused, a render frame runs only the steps asked for and adds no
// real time to the accumulator (srs.fr.1.16 to 1.18). Headless mode runs one tick after the
// other without a clock. Both modes run every tick through the same function, runOneTick(),
// which builds the tick's input action state and runs the seven tick phases of srs.fr.1.12 in
// order (srs.fr.1.13, 1.14).
class Application {
public:
    // An application that can only run headless: it cannot reach a window or a renderer (R-6).
    explicit Application(ISimulation& simulation);
    // An application for windowed mode. A headless run of it never calls `createWindow` or
    // `frameRenderer`, so the graphics framework is not initialised (R-4). `realTime` replaces
    // the steady clock that measures render frames; tests use it to script time.
    Application(ISimulation& simulation, IFrameRenderer& frameRenderer, WindowFactory createWindow,
                FrameClock::TimeSource realTime = {});
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    // Checks the settings and, in windowed mode, opens the window. Returns false, after writing
    // the reason to the standard error output, when the run cannot start.
    [[nodiscard]] bool init(const ApplicationConfig& config);

    // Runs the game loop until the user closes the window, `maxTicks` is reached, a tick throws
    // engine::RunError, or requestStop() or afterHeadlessTick ends a headless run. The render frame
    // in which the window is closed is finished first. Returns the process exit code: 0 after a
    // normal end (srs.fr.1.10); non-zero when init() has not succeeded or the run ended with a run
    // error (srs.fr.1.11).
    //
    // A RunError ends the run at the boundary of the tick that threw it: the loop writes the
    // error message and that tick's number to the standard error output, runs no further tick
    // and renders no further frame. The failed tick does not count as executed. Any other
    // exception is a bug and is not caught.
    [[nodiscard]] int run();

    // Closes the window and releases everything init() created. Calling it again does nothing;
    // the destructor calls it too.
    void shutdown();

    // Pause, resume and step (srs.fr.1.16 to 1.18, 17.12 to 17.14). They act only on a running
    // windowed-mode run, in which Play mode's Pause and Step and Error Pause call them, from the
    // render frame's input collection or from inside a tick; they return false and change nothing
    // in headless mode or outside run(). A new run starts unpaused.
    //
    // Asks the game loop to pause at the next tick boundary (srs.fr.1.16): asked from inside a
    // tick, the pause takes effect when that tick has completed, even when the render frame had
    // more ticks to run. Then no further tick starts, the whole ticks of real time not simulated
    // yet are discarded and the part of a tick left over is kept. Render frames go on and keep
    // showing the last completed tick. Returns true when the run is paused or will pause.
    bool requestPause();
    // Ends a pause, or cancels a pause request that has not taken effect yet (srs.fr.1.18). Real
    // time is measured again from this moment and the kept part of a tick carries on, so no
    // paused time is simulated and the pause causes no "Simulation is running slower than real
    // time" warning. Returns false when the run was neither paused nor about to pause.
    bool resume();
    // While paused, asks for one more tick (srs.fr.17.14): the next render frame runs it, without
    // reading or changing the real-time accumulator (srs.fr.1.17), and renders its result. Each
    // call is one tick. Returns false, asking for nothing, when the run is not paused.
    bool requestStep();
    // True from the tick boundary at which a pause took effect until resume().
    [[nodiscard]] bool isPaused() const;

    // Ends a headless run after the current tick with the outcome Stopped, a normal end
    // (srs.fr.7.10). A tick still waiting for its input does not run: the wait is cancelled
    // (srs.fr.9.52). Unlike the other requests it may come from any thread, because a headless run
    // keeps its own busy. Returns false, changing nothing, while no headless run is going.
    bool requestStop();

    // Ends a windowed-mode run after the current render frame, as closing the window does, without
    // asking confirmClose: the caller has made its checks (File > Exit, srs.fr.15.15). The
    // outcome is WindowClosed. Returns false, changing nothing, outside a windowed-mode run.
    bool requestClose();
    // Changes the title of the application window (srs.fr.14.2). Returns false when no window is
    // open: in headless mode or before init().
    bool setWindowTitle(const std::string& title);
    // Switches the application window between borderless fullscreen and the state it had before
    // (srs.fr.14.43, IWindow::toggleBorderlessFullscreen). The run, its ticks and its input go on
    // unchanged. Returns false when no window is open or the window cannot do it.
    bool toggleBorderlessFullscreen();
    // The application window's size, position and state (IWindow::state()); nullopt when no
    // window is open or the window cannot tell.
    [[nodiscard]] std::optional<WindowState> windowState() const;

    // The tick counter (srs.fr.1.5): 0 when a run starts, one more after every completed tick.
    // While a tick runs, this is that tick's number.
    [[nodiscard]] Tick ticksExecuted() const;
    // The number of the last completed tick (srs.fr.1.19); nothing before tick 0 has completed,
    // also when the run ended that early (srs.fr.1.20).
    [[nodiscard]] std::optional<Tick> lastCompletedTick() const;
    // Simulated time of the run: the tick counter times 1/60 s (srs.fr.1.6).
    [[nodiscard]] double simulatedSeconds() const;
    // Why the last run ended; NotRun before the first run.
    [[nodiscard]] RunOutcome outcome() const;
    // The other end conditions the last tick of a headless run met, in the order of srs.fr.7.16.
    [[nodiscard]] const std::vector<RunOutcome>& secondaryOutcomes() const;
    // The message of the RunError that ended the last run; empty without one.
    [[nodiscard]] const std::string& runError() const;

    // The keyboard queue of windowed mode (srs.fr.5.5). Keyboard input collection, step 1 of a
    // render frame, turns the window's key changes into action transitions with the run's Input
    // Map and pushes them here (srs.fr.5.1); the next tick takes them all.
    [[nodiscard]] KeyboardQueue& keyboardQueue();

private:
    void runHeadless();
    void runWindowed();
    // Ends a headless run when its last tick met an end condition; `failed`: it threw.
    [[nodiscard]] bool endHeadlessRun(bool failed);
    // Runs one tick: builds its input action state from the run's input source, then runs the
    // tick phases in order. Returns false when the run ended instead: the tick threw RunError,
    // which is logged, or a stop was requested while it waited for its input.
    [[nodiscard]] bool runOneTick();
    [[nodiscard]] IInputSource& inputSource();
    [[nodiscard]] bool reachedMaxTicks() const;
    // Step (2) of a running and of a paused render frame.
    [[nodiscard]] bool runDueTicks(FixedTimestep& timestep, std::chrono::nanoseconds frameTime);
    [[nodiscard]] bool runRequestedSteps();
    // Step (1) of a render frame: the window's key changes as action transitions in the queue.
    void collectKeyboard();
    // Writes a failure of the input recording to the log once, with the last completed tick
    // (srs.fr.5.21).
    void reportRecordingProblem();
    // Makes a pending pause request take effect at this tick boundary.
    void enterPause();

    ISimulation& simulation_;
    IFrameRenderer* frameRenderer_ = nullptr;
    WindowFactory createWindow_;
    FrameClock frameClock_;
    ApplicationConfig config_;
    std::unique_ptr<IWindow> window_;
    KeyboardQueue keyboardQueue_;
    NoInputSource noInput_;
    KeyTranslator keyTranslator_;
    bool windowFocused_ = true;
    // Reused by every render frame's keyboard collection.
    std::vector<InputTransition> frameTransitions_;
    // The input action state of the running or last completed tick; held actions carry over
    // from tick to tick (srs.fr.5.7).
    InputActionState inputState_;
    // Reused by every tick, so a tick allocates nothing once it has grown.
    std::vector<InputTransition> tickTransitions_;
    Tick ticksExecuted_ = 0;
    RunOutcome outcome_ = RunOutcome::NotRun;
    std::vector<RunOutcome> secondaryOutcomes_;
    std::string runError_;
    bool initialised_ = false;
    // True while run() runs the windowed-mode loop: only then can it pause.
    bool runningWindowed_ = false;
    bool closeRequested_ = false;
    // True while run() runs the headless loop: only then can it be stopped. The mutex keeps the
    // input source alive while requestStop() uses it: run() does not return in between.
    std::mutex stopMutex_;
    bool runningHeadless_ = false; // guarded by stopMutex_
    std::atomic<bool> stopRequested_ = false;
    bool pauseRequested_ = false;
    bool paused_ = false;
    // Steps asked for while paused and not run yet.
    int stepsRequested_ = 0;
    // The real time between the last frame measurement and resume(): it was paused, so it is
    // taken off the next frame time before the accumulator gets it (srs.fr.1.18).
    std::chrono::nanoseconds pausedSinceFrameStart_{};
};

} // namespace engine
