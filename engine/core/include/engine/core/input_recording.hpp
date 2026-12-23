#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>

#include "engine/core/input_actions.hpp"
#include "engine/core/tick.hpp"

namespace engine {

// The version of the input recording format this build writes
// (docs/design/input-recording-format.md).
inline constexpr int inputRecordingFormatVersion = 1;

// A recording is flushed to disk with a marker at least this often (srs.fr.5.18).
inline constexpr Tick inputRecordingFlushTicks = 60;

// What the header of an input recording names besides its length and completion flag
// (srs.fr.5.12). Each value is one line of text; line breaks are written as spaces.
struct InputRecordingHeader {
    std::string build; // the Aegis build; empty: the engine version
    std::string scene; // the scene the run started with
    std::uint64_t seed = 0;
    // "keyboard", "none", "agent", "hand-written", or "recording <file name> <content hash>".
    std::string source = "keyboard";
};

// The build a recording with this header names: `header.build`, or the engine version when empty.
[[nodiscard]] std::string buildNameOf(const InputRecordingHeader& header);

// The path of run `runNumber`'s input recording in the project's Runs folder: "run-<n>.input"
// (srs.fr.5.4, 7.12).
[[nodiscard]] std::filesystem::path inputRecordingPath(const std::filesystem::path& runsFolder,
                                                       std::uint64_t runNumber);

// Writes the input recording of one run (srs.fr.5.4) in the documented text format (srs.fr.5.12)
// and by the rules of srs.fr.5.18: the header with the completion flag off when the run starts,
// one entry for each tick that consumed transitions, written to disk with a marker of the ticks
// executed at least every 60 ticks, and on a normal end the length with the completion flag on.
// A run without a normal end keeps the flag off (srs.fr.5.19). When writing fails, the recorder
// stops writing and reports the problem once (srs.fr.5.21). The run's host opens it with the
// run's number and passes it to Application (ApplicationConfig::inputRecorder).
class InputRecorder {
public:
    InputRecorder() = default;
    InputRecorder(const InputRecorder&) = delete;
    InputRecorder& operator=(const InputRecorder&) = delete;

    // Creates or replaces the file and writes the header. Returns the problem when it cannot.
    [[nodiscard]] std::optional<std::string> open(const std::filesystem::path& path,
                                                  const InputRecordingHeader& header);
    [[nodiscard]] bool isOpen() const { return out_.is_open(); }
    [[nodiscard]] const std::filesystem::path& path() const { return path_; }

    // Tick `tick` has completed after consuming `transitions`, in order. A tick without
    // transitions has no entry (srs.fr.5.12).
    void tickCompleted(Tick tick, std::span<const InputTransition> transitions);
    // The run has ended after `ticksExecuted` ticks: writes what is left with a marker and, on a
    // normal end (the run finished or was stopped, Play mode stopped or the window closed), the
    // length and the completion flag on. Closes the file.
    void end(Tick ticksExecuted, bool normalEnd);

    // The first write failure, once; writing stopped there (srs.fr.5.21).
    [[nodiscard]] std::optional<std::string> takeProblem();

private:
    // Writes the entries since the last marker and a marker of `ticksExecuted`.
    void commit(Tick ticksExecuted);
    void fail(Tick ticksExecuted);

    std::ofstream out_;
    std::filesystem::path path_;
    std::streamoff lengthAt_ = 0;   // where the length's digits start in the file
    std::streamoff completeAt_ = 0; // where the completion flag starts
    std::string entries_;           // written at the next marker
    std::optional<Tick> lastMarker_;
    std::optional<std::string> problem_;
};

} // namespace engine
