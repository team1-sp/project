// Writing input recordings (US-5.1; srs.fr.5.4, 5.12, 5.18, 5.19;
// docs/design/input-recording-format.md).
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/input_actions.hpp"
#include "engine/core/input_recording.hpp"
#include "engine/core/tick.hpp"

using engine::InputAction;
using engine::InputRecorder;
using engine::InputRecordingHeader;
using engine::InputTransition;

namespace {

std::string readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::string lengthLine(const std::string& digits) {
    return "length " + digits + std::string(20 - digits.size(), ' ') + "\n";
}

class InputRecordingTest : public testing::Test {
protected:
    void SetUp() override {
        path_ =
            std::filesystem::temp_directory_path() /
            ("aegis-input-recording-" +
             std::string(testing::UnitTest::GetInstance()->current_test_info()->name()) + ".input");
        std::filesystem::remove(path_);
    }
    void TearDown() override { std::filesystem::remove(path_); }

    // Runs ticks 0 .. ticks - 1; `entries` maps a tick to the transitions it consumed.
    void runTicks(
        InputRecorder& recorder, engine::Tick from, engine::Tick to,
        const std::vector<std::pair<engine::Tick, std::vector<InputTransition>>>& entries = {}) {
        for (engine::Tick tick = from; tick < to; ++tick) {
            std::vector<InputTransition> transitions;
            for (const auto& [at, list] : entries) {
                if (at == tick) {
                    transitions = list;
                }
            }
            recorder.tickCompleted(tick, transitions);
        }
    }

    std::filesystem::path path_;
};

const InputRecordingHeader header{"0.1.0+test", "Scenes/Test.scene", 42, "keyboard"};

} // namespace

// srs.fr.5.4, 7.12: a recording is named with its run's number.
TEST(InputRecordingPath, IsNamedWithTheRunNumber) {
    EXPECT_EQ(engine::inputRecordingPath("Runs", 42),
              std::filesystem::path("Runs") / "run-42.input");
}

// srs.fr.5.12, 5.18: the header with the completion flag off; one entry per tick that consumed
// transitions, in order; a marker of the ticks executed every 60 ticks; on a normal end the length
// and the completion flag on.
TEST_F(InputRecordingTest, NormalEnd_WritesTheDocumentedFormat) {
    InputRecorder recorder;
    ASSERT_FALSE(recorder.open(path_, header).has_value());
    runTicks(recorder, 0, 65,
             {{3, {{InputAction::MoveUp, true}}},
              {61,
               {{InputAction::MoveUp, false},
                {InputAction::Interact, true},
                {InputAction::Interact, false}}}});

    recorder.end(65, true);

    EXPECT_EQ(readFile(path_), "aegis-input-recording 1\n"
                               "build 0.1.0+test\n"
                               "scene Scenes/Test.scene\n"
                               "seed 42\n"
                               "source keyboard\n" +
                                   lengthLine("65") +
                                   "complete yes\n"
                                   "entries\n"
                                   "3 +MoveUp\n"
                                   "executed 60\n"
                                   "61 -MoveUp +Interact -Interact\n"
                                   "executed 65\n");
    EXPECT_FALSE(recorder.isOpen());
}

// srs.fr.5.10: a focus-lost marker stands in its tick's entry, at its place among the transitions.
TEST_F(InputRecordingTest, FocusLostMarker_IsWrittenInItsPlace) {
    InputRecorder recorder;
    ASSERT_FALSE(recorder.open(path_, header).has_value());
    runTicks(recorder, 0, 3,
             {{0, {{InputAction::MoveUp, true}}},
              {1, {engine::InputTransition::focusLostMarker()}},
              {2, {{InputAction::Interact, true}, engine::InputTransition::focusLostMarker()}}});

    recorder.end(3, true);

    EXPECT_NE(readFile(path_).find("0 +MoveUp\n1 focus-lost\n2 +Interact focus-lost\nexecuted 3\n"),
              std::string::npos);
}

// srs.fr.5.18: entries reach the disk with a marker at least every 60 ticks, while the run goes
// on and the completion flag is still off.
TEST_F(InputRecordingTest, EverySixtyTicks_EntriesReachTheDiskWithAMarker) {
    InputRecorder recorder;
    ASSERT_FALSE(recorder.open(path_, header).has_value());
    runTicks(recorder, 0, 60, {{10, {{InputAction::MoveLeft, true}}}});

    const std::string text = readFile(path_);

    EXPECT_NE(text.find("complete no \n"), std::string::npos);
    EXPECT_NE(text.find("entries\n10 +MoveLeft\nexecuted 60\n"), std::string::npos);
    recorder.end(60, true);
    EXPECT_NE(readFile(path_).find("entries\n10 +MoveLeft\nexecuted 60\n"), std::string::npos);
}

// srs.fr.5.19: a run without a normal end keeps the completion flag off; what it wrote ends with
// a marker.
TEST_F(InputRecordingTest, RunWithoutANormalEnd_StaysIncomplete) {
    InputRecorder recorder;
    ASSERT_FALSE(recorder.open(path_, header).has_value());
    runTicks(recorder, 0, 3, {{1, {{InputAction::MoveDown, true}}}});

    recorder.end(3, false);

    const std::string text = readFile(path_);
    EXPECT_NE(text.find(lengthLine("0") + "complete no \n"), std::string::npos);
    EXPECT_NE(text.find("entries\n1 +MoveDown\nexecuted 3\n"), std::string::npos);
}

// srs.fr.5.12: a session with the source None has no entries.
TEST_F(InputRecordingTest, SourceNone_HasNoEntries) {
    InputRecorder recorder;
    ASSERT_FALSE(recorder.open(path_, InputRecordingHeader{"b", "Scenes/Test.scene", 0, "none"})
                     .has_value());
    runTicks(recorder, 0, 5);

    recorder.end(5, true);

    const std::string text = readFile(path_);
    EXPECT_NE(text.find("source none\n"), std::string::npos);
    EXPECT_EQ(text.substr(text.find("entries\n")), "entries\nexecuted 5\n");
}

// Header values are single lines; a file that cannot be created is reported.
TEST_F(InputRecordingTest, HeaderLineBreaksAndUnwritablePath) {
    InputRecorder recorder;
    ASSERT_FALSE(
        recorder.open(path_, InputRecordingHeader{"b", "Two\nLines", 0, "agent"}).has_value());
    recorder.end(0, true);
    EXPECT_NE(readFile(path_).find("scene Two Lines\n"), std::string::npos);

    InputRecorder unwritable;
    const auto problem =
        unwritable.open(path_.parent_path() / "no-such-folder-aegis" / "run-1.input", header);
    ASSERT_TRUE(problem.has_value());
    EXPECT_NE(problem->find("run-1.input"), std::string::npos);
    EXPECT_FALSE(unwritable.isOpen());
}
