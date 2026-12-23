// Reading and playing input recordings (US-5.4; srs.fr.5.11 to 5.15;
// docs/design/input-recording-format.md).
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/application.hpp"
#include "engine/core/input_playback.hpp"
#include "engine/core/simulation.hpp"
#include "engine/core/tick_phase.hpp"

namespace {

using engine::InputAction;
using engine::InputRecordingHeader;
using engine::InputRecordingResult;
using engine::InputTransition;
using engine::parseInputRecording;
using engine::RecordedInputSource;
using engine::Tick;

// A hand-written recording of 10 ticks; its entries start at line 9.
std::string recordingWith(const std::string& entries) {
    return "aegis-input-recording 1\nbuild 0.1.0\nscene Scenes/A.scene\nseed 42\n"
           "source hand-written\nlength 10\ncomplete yes\nentries\n" +
           entries;
}

// The same without a normal end, as the Engine leaves it: length 0 and complete no.
std::string incompleteWith(const std::string& entries) {
    std::string text = recordingWith(entries);
    text.replace(text.find("length 10\ncomplete yes"), 22, "length 0 \ncomplete no ");
    return text;
}

InputTransition down(InputAction action) {
    return {action, true};
}
InputTransition up(InputAction action) {
    return {action, false};
}

// Gives each tick the list scripted for it.
class ScriptedInput final : public engine::IInputSource {
public:
    std::vector<std::pair<Tick, std::vector<InputTransition>>> script;
    void takeTransitions(Tick tick, std::vector<InputTransition>& transitions) override {
        for (const auto& [at, list] : script) {
            if (at == tick) {
                transitions.insert(transitions.end(), list.begin(), list.end());
            }
        }
    }
};

// Keeps the input action state of every tick.
class InputLog final : public engine::ISimulation {
public:
    std::vector<engine::InputActionState> states;
    void runPhase(engine::TickPhase phase, const engine::TickContext& context) override {
        if (phase == engine::TickPhase::InputApplication) {
            states.push_back(context.input);
        }
    }
};

std::vector<engine::InputActionState> headlessRun(engine::IInputSource& source, Tick ticks,
                                                  engine::InputRecorder* recorder = nullptr) {
    InputLog log;
    engine::Application app(log);
    engine::ApplicationConfig config;
    config.headless = true;
    config.maxTicks = ticks;
    config.inputSource = &source;
    config.inputRecorder = recorder;
    EXPECT_TRUE(app.init(config));
    EXPECT_EQ(app.run(), 0);
    return log.states;
}

} // namespace

// srs.fr.5.13: a run that plays another run's recording has the same input in every tick.
TEST(InputPlayback, ARecordedRunReplaysExactly) {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "aegis-input-playback-replay.input";
    ScriptedInput script;
    script.script = {{0, {down(InputAction::MoveLeft)}},
                     {3, {down(InputAction::Interact), up(InputAction::Interact)}},
                     {70, {InputTransition::focusLostMarker()}},
                     {71, {down(InputAction::MoveUp)}}};
    engine::InputRecorder recorder;
    ASSERT_FALSE(recorder.open(path, InputRecordingHeader{"b", "s", 1, "keyboard"}).has_value());
    const std::vector<engine::InputActionState> recorded = headlessRun(script, 100, &recorder);

    InputRecordingResult read = engine::readInputRecording(path);
    std::filesystem::remove(path);
    ASSERT_TRUE(read.recording.has_value()) << read.problem;
    EXPECT_EQ(read.recording->length, 100U);
    RecordedInputSource source(std::move(*read.recording));
    EXPECT_EQ(headlessRun(source, 100), recorded);
    EXPECT_EQ(headlessRun(source, 100), recorded); // the source can play again
}

// srs.fr.5.16: the tick equal to the length releases what is still held, the playing run's own
// recording stores that as its entry, and no input follows.
TEST(InputPlayback, EndOfTheRecording_ReleasesHeldActions) {
    InputRecordingResult read =
        parseInputRecording(recordingWith("2 +Interact +MoveUp +MoveLeft\n4 -MoveLeft\n"));
    ASSERT_TRUE(read.recording.has_value()) << read.problem;
    RecordedInputSource source(std::move(*read.recording));
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "aegis-input-playback-end.input";
    engine::InputRecorder recorder;
    ASSERT_FALSE(recorder.open(path, InputRecordingHeader{}).has_value());

    const std::vector<engine::InputActionState> states = headlessRun(source, 15, &recorder);

    ASSERT_EQ(states.size(), 15U);
    EXPECT_TRUE(states[9].held(InputAction::MoveUp));
    EXPECT_TRUE(states[10].released(InputAction::MoveUp));
    EXPECT_TRUE(states[10].released(InputAction::Interact));
    EXPECT_FALSE(states[10].released(InputAction::MoveLeft)); // released in tick 4
    EXPECT_FALSE(states[10].held(InputAction::MoveUp));
    EXPECT_EQ(states[11], engine::InputActionState{});
    EXPECT_EQ(source.endedAt(), Tick{10});

    const InputRecordingResult own = engine::readInputRecording(path);
    std::filesystem::remove(path);
    ASSERT_TRUE(own.recording.has_value()) << own.problem;
    EXPECT_EQ(
        own.recording->entries.back(),
        (engine::InputRecordingEntry{10, {up(InputAction::MoveUp), up(InputAction::Interact)}}));

    (void)headlessRun(source, 10); // the run stops before the recording ends
    EXPECT_FALSE(source.endedAt().has_value());
}

// srs.fr.5.17: a recording without entries gives nothing for its length and then ends.
TEST(InputPlayback, EmptyRecording_GivesNoInputAndEnds) {
    InputRecordingResult read = parseInputRecording(recordingWith(""));
    ASSERT_TRUE(read.recording.has_value()) << read.problem;
    RecordedInputSource source(std::move(*read.recording));
    for (const engine::InputActionState& state : headlessRun(source, 12)) {
        EXPECT_EQ(state, engine::InputActionState{});
    }
    EXPECT_EQ(source.endedAt(), Tick{10});
}

// srs.fr.5.15: the header and several transitions of one action in one tick, as a person writes
// them: without padding or markers, with Windows line ends.
TEST(InputPlayback, HandWrittenRecording_IsRead) {
    std::string text = recordingWith("2 +MoveUp\n\n5 -MoveUp +Interact -Interact +Interact");
    for (std::size_t at = 0; (at = text.find('\n', at)) != std::string::npos; at += 2) {
        text.insert(at, 1, '\r');
    }
    const InputRecordingResult read = parseInputRecording(text);
    ASSERT_TRUE(read.recording.has_value()) << read.problem;
    EXPECT_EQ(read.recording->header.build, "0.1.0");
    EXPECT_EQ(read.recording->header.scene, "Scenes/A.scene");
    EXPECT_EQ(read.recording->header.seed, 42U);
    EXPECT_EQ(read.recording->header.source, "hand-written");
    ASSERT_EQ(read.recording->entries.size(), 2U);
    EXPECT_EQ(read.recording->entries[1].tick, 5U);
    EXPECT_EQ(
        read.recording->entries[1].transitions,
        (std::vector<InputTransition>{up(InputAction::MoveUp), down(InputAction::Interact),
                                      up(InputAction::Interact), down(InputAction::Interact)}));
}

// srs.fr.5.12: a run with the source None has no entries.
TEST(InputPlayback, RecordingWithoutEntries_IsRead) {
    const InputRecordingResult read = parseInputRecording(recordingWith("executed 10\n"));
    ASSERT_TRUE(read.recording.has_value()) << read.problem;
    EXPECT_TRUE(read.recording->entries.empty());
}

// srs.fr.5.15: each rule names the line that breaks it.
TEST(InputPlayback, InvalidEntry_IsRefusedNamingTheLine) {
    const auto problemOf = [](const std::string& entries) {
        const InputRecordingResult read = parseInputRecording(recordingWith(entries));
        EXPECT_FALSE(read.recording.has_value()) << entries;
        return read.problem;
    };
    EXPECT_EQ(problemOf("1 +Jump\n"), "line 9: unknown action \"Jump\"");
    EXPECT_EQ(problemOf("3 +MoveUp\n3 -MoveUp\n"),
              "line 10: tick 3 comes after tick 3; the tick numbers must increase");
    EXPECT_EQ(problemOf("10 +MoveUp\n"), "line 9: tick 10 is not below the length 10");
    EXPECT_EQ(problemOf("1 -MoveUp\n"), "line 9: MoveUp goes up but is not held at this point");
    EXPECT_EQ(problemOf("1 +MoveUp focus-lost\n2 -MoveUp\n"),
              "line 10: MoveUp goes up but is not held at this point");
    EXPECT_EQ(problemOf("1 +MoveUp -MoveUp -MoveUp\n"),
              "line 9: MoveUp goes up but is not held at this point");
    EXPECT_EQ(problemOf("1\n"), "line 9: tick 1 has no transitions");
    EXPECT_EQ(problemOf("1 MoveUp\n"),
              "line 9: expected +<action>, -<action> or focus-lost instead of \"MoveUp\"");
    EXPECT_EQ(problemOf("-1 +MoveUp\n"), "line 9: expected a tick number instead of \"-1\"");
    EXPECT_EQ(problemOf("executed many\n"), "line 9: \"executed\" needs a number of ticks");
}

TEST(InputPlayback, InvalidHeader_IsRefused) {
    EXPECT_EQ(parseInputRecording("").problem,
              "the header ends before its line \"aegis-input-recording\"");
    EXPECT_EQ(parseInputRecording("aegis-input-recording 2\n").problem,
              "line 1: format version 2 is not supported");
    EXPECT_EQ(parseInputRecording("aegis-input-recording 1\nscene A\n").problem,
              "line 2: expected the header line \"build\"");
    EXPECT_EQ(engine::readInputRecording("no-such-file.input").problem,
              "no-such-file.input: cannot open the input recording");
}

// srs.fr.5.27: the run was interrupted after its last marker, in the middle of a line. What comes
// after the marker is ignored and not checked, and the marker gives the length.
TEST(InputPlayback, IncompleteRecording_IsRecoveredUpToItsLastMarker) {
    const InputRecordingResult read = parseInputRecording(
        incompleteWith("3 +MoveUp\nexecuted 60\n61 -MoveUp\n62 +Interact\nexecuted 120\n"
                       "130 +MoveUp\n125 -Jump\n140 +Move"));
    ASSERT_TRUE(read.recording.has_value()) << read.problem;
    EXPECT_TRUE(read.recording->incomplete);
    EXPECT_EQ(read.recording->length, 120U);
    EXPECT_EQ(read.recording->entries.size(), 3U);
    EXPECT_EQ(read.recording->ignoredEntries, 2U);
    EXPECT_EQ(engine::playbackWarnings(*read.recording, read.recording->header),
              (std::vector<std::string>{"The input recording is Incomplete: it plays up to tick "
                                        "120, and 2 entries after its last marker are ignored"}));

    // srs.fr.5.20: it plays up to that length, where the held Interact is released.
    RecordedInputSource source(*read.recording);
    EXPECT_TRUE(headlessRun(source, 121).back().released(InputAction::Interact));
}

// srs.fr.5.27: a marker without its line end was only partly written, here "executed 120".
TEST(InputPlayback, IncompleteRecording_IgnoresAPartlyWrittenMarker) {
    const InputRecordingResult read =
        parseInputRecording(incompleteWith("3 +MoveUp\nexecuted 60\n61 -MoveUp\nexecuted 12"));
    ASSERT_TRUE(read.recording.has_value()) << read.problem;
    EXPECT_EQ(read.recording->length, 60U);
    EXPECT_EQ(read.recording->entries.size(), 1U);
    EXPECT_EQ(read.recording->ignoredEntries, 1U);
}

TEST(InputPlayback, IncompleteRecordingWithoutAMarker_HasLengthZero) {
    const InputRecordingResult read = parseInputRecording(incompleteWith("3 +MoveUp\n"));
    ASSERT_TRUE(read.recording.has_value()) << read.problem;
    EXPECT_EQ(read.recording->length, 0U);
    EXPECT_TRUE(read.recording->entries.empty());
    EXPECT_EQ(read.recording->ignoredEntries, 1U);
}

// srs.fr.5.15, 5.27: the checks still hold for the committed prefix; an entry at or after the
// marker's ticks executed isn't part of it.
TEST(InputPlayback, IncompleteRecording_IsCheckedUpToItsLastMarker) {
    EXPECT_EQ(parseInputRecording(incompleteWith("3 -MoveUp\nexecuted 60\n")).problem,
              "line 9: MoveUp goes up but is not held at this point");
    const InputRecordingResult read =
        parseInputRecording(incompleteWith("3 +MoveUp\n60 -Jump\nexecuted 60\n"));
    ASSERT_TRUE(read.recording.has_value()) << read.problem;
    EXPECT_EQ(read.recording->entries.size(), 1U);
}

// srs.fr.5.18, 5.27: what the Engine leaves behind when its process stops, and the file stays as
// it is.
TEST(InputPlayback, RecordingOfAnInterruptedRun_IsRecoveredWithoutChangingTheFile) {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "aegis-input-playback-interrupted.input";
    engine::InputRecorder recorder;
    ASSERT_FALSE(recorder.open(path, InputRecordingHeader{}).has_value());
    for (Tick tick = 0; tick < 100; ++tick) {
        const std::vector<InputTransition> pressed{down(InputAction::MoveUp)};
        recorder.tickCompleted(tick, tick % 40 == 0 ? pressed : std::vector<InputTransition>{});
    }
    const auto sizeBefore = std::filesystem::file_size(path);

    const InputRecordingResult read = engine::readInputRecording(path); // no end() yet

    EXPECT_EQ(std::filesystem::file_size(path), sizeBefore);
    recorder.end(100, false);
    std::filesystem::remove(path);
    ASSERT_TRUE(read.recording.has_value()) << read.problem;
    EXPECT_TRUE(read.recording->incomplete);
    EXPECT_EQ(read.recording->length, 60U);
    EXPECT_EQ(read.recording->entries.size(), 2U); // ticks 0 and 40
}

// srs.fr.5.14: one warning for each difference; the recording still plays.
TEST(InputPlayback, OtherBuildSceneOrSeed_GivesWarnings) {
    engine::InputRecording recorded;
    recorded.header = {"0.1.0", "Scenes/A.scene", 42, "keyboard"};
    EXPECT_TRUE(engine::playbackWarnings(recorded, recorded.header).empty());
    const std::vector<std::string> warnings =
        engine::playbackWarnings(recorded, {"0.2.0", "Scenes/B.scene", 7, "none"});
    ASSERT_EQ(warnings.size(), 3U);
    EXPECT_EQ(warnings[1], "The input recording was made with the scene \"Scenes/A.scene\", but "
                           "this run uses \"Scenes/B.scene\": the results may differ");
}

// srs.fr.5.12: how the playing run's own recording names the played file.
TEST(InputPlayback, PlayedRecordingSource_HoldsTheFileNameAndHash) {
    EXPECT_EQ(engine::playedRecordingSource("Runs/run-7.input", "sha256:ab"),
              "recording run-7.input sha256:ab");
}
