#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/core/input_actions.hpp"
#include "engine/core/input_recording.hpp"
#include "engine/core/input_source.hpp"
#include "engine/core/tick.hpp"

namespace engine {

// What one tick of a recorded run consumed (srs.fr.5.12): transitions and focus-lost markers, in
// order.
struct InputRecordingEntry {
    Tick tick = 0;
    std::vector<InputTransition> transitions;

    friend bool operator==(const InputRecordingEntry&, const InputRecordingEntry&) = default;
};

// An input recording read from its file (docs/design/input-recording-format.md), ready to play.
struct InputRecording {
    InputRecordingHeader header;
    Tick length = 0;
    // In ascending tick order, all below `length`.
    std::vector<InputRecordingEntry> entries;
    // The recorded run had no normal end (srs.fr.5.19): `entries` and `length` are the committed
    // prefix, and `ignoredEntries` were written after its last marker (srs.fr.5.27).
    bool incomplete = false;
    std::size_t ignoredEntries = 0;
};

// The recording, or why it was refused.
struct InputRecordingResult {
    std::optional<InputRecording> recording;
    std::string problem;
};

// Reads the text of a recording, written by the Engine or by hand (srs.fr.5.15). Refuses, naming
// the line, one that isn't in the documented format, names an unknown action, has tick numbers that
// do not increase, has an entry at or after its length, or has an up transition for an action that
// is not held at that point.
//
// An Incomplete recording is recovered (srs.fr.5.27): only the entries before its last complete
// marker, with ticks below that marker's ticks executed, are kept and checked, and its length is
// that number, or 0 without a marker. The file is not changed.
[[nodiscard]] InputRecordingResult parseInputRecording(std::string_view text);
// The same for a file; the problem then starts with the file's path.
[[nodiscard]] InputRecordingResult readInputRecording(const std::filesystem::path& path);

// srs.fr.5.14: one warning for each of the build, scene and seed that differs between the recording
// and the run that plays it, and one for an Incomplete recording with the number of entries ignored
// (srs.fr.5.20). The run goes on, and its report carries them.
[[nodiscard]] std::vector<std::string> playbackWarnings(const InputRecording& recording,
                                                        const InputRecordingHeader& run);

// srs.fr.5.12: the `source` of a run that plays a recording: "recording <file name> <content
// hash>". The host gives the hash its report stores for the file (srs.fr.7.18).
[[nodiscard]] std::string playedRecordingSource(const std::filesystem::path& played,
                                                std::string_view contentHash);

// Plays a recording as the run's input source (srs.fr.5.11, 5.13): each tick gets the ordered list
// of its entry, and a tick without an entry gets nothing, so held actions stay held. The answer
// depends on the tick number alone, so windowed and headless runs read a recording identically.
// The tick equal to the recording's length releases every action still held, and later ticks get
// nothing (srs.fr.5.16, 5.17).
class RecordedInputSource final : public IInputSource {
public:
    explicit RecordedInputSource(InputRecording recording);

    void takeTransitions(Tick tick, std::vector<InputTransition>& transitions) override;

    [[nodiscard]] const InputRecording& recording() const { return recording_; }
    // The tick at which the recording ended in this run, for the run's report (srs.fr.5.16);
    // nothing while the run has not come that far.
    [[nodiscard]] std::optional<Tick> endedAt() const { return endedAt_; }

private:
    InputRecording recording_;
    // Up transitions for the actions held after the last entry, in action order.
    std::vector<InputTransition> releases_;
    std::optional<Tick> endedAt_;
};

} // namespace engine
