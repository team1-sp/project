#include "engine/core/input_recording.hpp"

#include <algorithm>
#include <utility>

#include "engine/core/version.hpp"

namespace engine {

namespace {

// The length is written as decimal digits padded with spaces to this width, so the normal end
// can write it in place: a Tick has at most 20 digits.
constexpr std::size_t lengthWidth = 20;

std::string padded(std::string digits) {
    digits.resize(std::max(digits.size(), lengthWidth), ' ');
    return digits;
}

std::string oneLine(std::string text) {
    std::replace(text.begin(), text.end(), '\n', ' ');
    std::replace(text.begin(), text.end(), '\r', ' ');
    return text;
}

std::string versionText() {
    const Version version = engineVersion();
    return std::to_string(version.major) + "." + std::to_string(version.minor) + "." +
           std::to_string(version.patch);
}

std::string display(const std::filesystem::path& path) {
    const std::u8string utf8 = path.u8string();
    return std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size());
}

} // namespace

std::string buildNameOf(const InputRecordingHeader& header) {
    return header.build.empty() ? versionText() : header.build;
}

std::filesystem::path inputRecordingPath(const std::filesystem::path& runsFolder,
                                         std::uint64_t runNumber) {
    return runsFolder / ("run-" + std::to_string(runNumber) + ".input");
}

std::optional<std::string> InputRecorder::open(const std::filesystem::path& path,
                                               const InputRecordingHeader& header) {
    if (out_.is_open()) {
        out_.close();
    }
    out_.clear();
    path_ = path;
    entries_.clear();
    lastMarker_.reset();
    problem_.reset();
    out_.open(path, std::ios::binary | std::ios::trunc);
    if (!out_) {
        return "cannot create the input recording " + display(path);
    }
    std::string text =
        "aegis-input-recording " + std::to_string(inputRecordingFormatVersion) + "\n";
    text += "build " + oneLine(buildNameOf(header)) + "\n";
    text += "scene " + oneLine(header.scene) + "\n";
    text += "seed " + std::to_string(header.seed) + "\n";
    text += "source " + oneLine(header.source) + "\n";
    text += "length ";
    lengthAt_ = static_cast<std::streamoff>(text.size());
    text += padded("0") + "\n";
    text += "complete ";
    completeAt_ = static_cast<std::streamoff>(text.size());
    text += "no \n";
    text += "entries\n";
    out_ << text;
    out_.flush();
    if (!out_) {
        out_.close();
        return "cannot write the input recording " + display(path);
    }
    return std::nullopt;
}

void InputRecorder::tickCompleted(Tick tick, std::span<const InputTransition> transitions) {
    if (!out_.is_open()) {
        return;
    }
    if (!transitions.empty()) {
        entries_ += std::to_string(tick);
        for (const InputTransition& transition : transitions) {
            if (transition.focusLost) {
                entries_ += " focus-lost";
                continue;
            }
            entries_ += transition.down ? " +" : " -";
            entries_ += inputActionName(transition.action);
        }
        entries_ += '\n';
    }
    const Tick executed = tick + 1;
    if (executed % inputRecordingFlushTicks == 0) {
        commit(executed);
    }
}

void InputRecorder::end(Tick ticksExecuted, bool normalEnd) {
    if (!out_.is_open()) {
        return;
    }
    if (!entries_.empty() || lastMarker_ != ticksExecuted) {
        commit(ticksExecuted);
    }
    if (out_.is_open() && normalEnd) {
        out_.seekp(lengthAt_);
        out_ << padded(std::to_string(ticksExecuted));
        out_.seekp(completeAt_);
        out_ << "yes";
        out_.flush();
        if (!out_) {
            fail(ticksExecuted);
        }
    }
    if (out_.is_open()) {
        out_.close();
    }
}

std::optional<std::string> InputRecorder::takeProblem() {
    std::optional<std::string> problem = std::move(problem_);
    problem_.reset();
    return problem;
}

void InputRecorder::commit(Tick ticksExecuted) {
    out_ << entries_ << "executed " << ticksExecuted << '\n';
    entries_.clear();
    lastMarker_ = ticksExecuted;
    out_.flush();
    if (!out_) {
        fail(ticksExecuted);
    }
}

void InputRecorder::fail(Tick ticksExecuted) {
    problem_ = "input recording " + display(path_) + ": writing failed after " +
               std::to_string(ticksExecuted) + " ticks; the recording is incomplete";
    out_.close();
}

} // namespace engine
