#include "engine/core/input_playback.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace engine {

namespace {

// Hands out the text line by line, without line ends, and counts them.
class Lines {
public:
    explicit Lines(std::string_view text)
        : rest_(text) {}

    [[nodiscard]] std::optional<std::string_view> next() {
        if (rest_.empty()) {
            return std::nullopt;
        }
        ++number_;
        const std::size_t end = rest_.find('\n');
        std::string_view line = rest_.substr(0, end);
        rest_ = end == std::string_view::npos ? std::string_view{} : rest_.substr(end + 1);
        // An editor on Windows can save a hand-written recording with \r\n.
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        return line;
    }
    [[nodiscard]] std::size_t number() const { return number_; }
    // The text of the lines not handed out yet; keepOnly() drops what follows its first `size`
    // characters.
    [[nodiscard]] std::string_view rest() const { return rest_; }
    void keepOnly(std::size_t size) { rest_ = rest_.substr(0, size); }

private:
    std::string_view rest_;
    std::size_t number_ = 0;
};

// Takes the next word of `line`; empty when there is none.
std::string_view takeWord(std::string_view& line) {
    line.remove_prefix(std::min(line.find_first_not_of(' '), line.size()));
    const std::string_view word = line.substr(0, line.find(' '));
    line.remove_prefix(word.size());
    return word;
}

std::optional<std::uint64_t> wholeNumber(std::string_view text) {
    std::uint64_t value = 0;
    const char* const end = text.data() + text.size();
    const std::from_chars_result parsed = std::from_chars(text.data(), end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        return std::nullopt;
    }
    return value;
}

std::string_view withoutTrailingSpaces(std::string_view text) {
    return text.substr(0, text.find_last_not_of(' ') + 1);
}

std::optional<InputAction> actionNamed(std::string_view name) {
    for (std::size_t i = 0; i < inputActionCount; ++i) {
        const auto action = static_cast<InputAction>(i);
        if (name == inputActionName(action)) {
            return action;
        }
    }
    return std::nullopt;
}

// The number of a marker line "executed <n>"; nothing when `line` is no such line.
std::optional<Tick> markerOf(std::string_view line) {
    if (takeWord(line) != "executed") {
        return std::nullopt;
    }
    const std::optional<std::uint64_t> executed = wholeNumber(takeWord(line));
    return takeWord(line).empty() ? executed : std::nullopt;
}

std::string inQuotes(std::string_view text) {
    return "\"" + std::string(text) + "\"";
}

class Parser {
public:
    explicit Parser(std::string_view text)
        : lines_(text) {}

    InputRecordingResult parse() {
        InputRecording recording;
        if (!readHeader(recording)) {
            return {std::nullopt, std::move(problem_)};
        }
        if (recording.incomplete) {
            keepCommittedPrefix(recording);
        }
        if (readEntries(recording)) {
            return {std::move(recording), {}};
        }
        return {std::nullopt, std::move(problem_)};
    }

private:
    bool fail(const std::string& reason) {
        problem_ = "line " + std::to_string(lines_.number()) + ": " + reason;
        return false;
    }

    // The value of the header line `key`, which must come next.
    bool readValue(std::string_view key, std::string_view& value) {
        const std::optional<std::string_view> line = lines_.next();
        if (!line) {
            problem_ = "the header ends before its line " + inQuotes(key);
            return false;
        }
        if (!line->starts_with(key) || (line->size() > key.size() && line->at(key.size()) != ' ')) {
            return fail("expected the header line " + inQuotes(key));
        }
        value = line->substr(std::min(key.size() + 1, line->size()));
        return true;
    }

    bool readNumber(std::string_view key, std::uint64_t& number) {
        std::string_view value;
        if (!readValue(key, value)) {
            return false;
        }
        const std::optional<std::uint64_t> read = wholeNumber(withoutTrailingSpaces(value));
        if (!read) {
            return fail(inQuotes(key) + " needs a whole number");
        }
        number = *read;
        return true;
    }

    bool readHeader(InputRecording& recording) {
        std::uint64_t version = 0;
        if (!readNumber("aegis-input-recording", version)) {
            return false;
        }
        if (version != static_cast<std::uint64_t>(inputRecordingFormatVersion)) {
            return fail("format version " + std::to_string(version) + " is not supported");
        }
        std::string_view value;
        if (!readValue("build", value)) {
            return false;
        }
        recording.header.build = value;
        if (!readValue("scene", value)) {
            return false;
        }
        recording.header.scene = value;
        if (!readNumber("seed", recording.header.seed) || !readValue("source", value)) {
            return false;
        }
        recording.header.source = value;
        if (!readNumber("length", recording.length) || !readValue("complete", value)) {
            return false;
        }
        const std::string_view complete = withoutTrailingSpaces(value);
        if (complete != "yes" && complete != "no") {
            return fail("\"complete\" needs yes or no");
        }
        recording.incomplete = complete == "no";
        return readValue("entries", value);
    }

    // srs.fr.5.27: what an interrupted run had committed ends with its last marker. A last line
    // without its line end was only partly written and counts neither as a marker nor as an entry.
    void keepCommittedPrefix(InputRecording& recording) {
        const std::string_view text = lines_.rest();
        std::size_t committed = 0;
        recording.length = 0;
        for (std::size_t at = 0, end = 0; (end = text.find('\n', at)) != std::string_view::npos;
             at = end + 1) {
            std::string_view line = text.substr(at, end - at);
            if (line.ends_with('\r')) {
                line.remove_suffix(1);
            }
            if (const std::optional<Tick> executed = markerOf(line)) {
                recording.length = *executed;
                recording.ignoredEntries = 0;
                committed = end + 1;
            } else if (!takeWord(line).empty()) {
                ++recording.ignoredEntries;
            }
        }
        lines_.keepOnly(committed);
    }

    bool readEntries(InputRecording& recording) {
        while (const std::optional<std::string_view> line = lines_.next()) {
            std::string_view rest = *line;
            const std::string_view first = takeWord(rest);
            if (first.empty()) {
                continue; // a blank line
            }
            if (first == "executed") {
                if (!markerOf(*line)) {
                    return fail("\"executed\" needs a number of ticks");
                }
                continue;
            }
            if (!readEntry(first, rest, recording)) {
                return false;
            }
        }
        return true;
    }

    bool readEntry(std::string_view tickText, std::string_view rest, InputRecording& recording) {
        const std::optional<std::uint64_t> tick = wholeNumber(tickText);
        if (!tick) {
            return fail("expected a tick number instead of " + inQuotes(tickText));
        }
        if (recording.incomplete && *tick >= recording.length) {
            return true; // srs.fr.5.27: not in the committed prefix
        }
        if (!recording.entries.empty() && *tick <= recording.entries.back().tick) {
            return fail("tick " + std::to_string(*tick) + " comes after tick " +
                        std::to_string(recording.entries.back().tick) +
                        "; the tick numbers must increase");
        }
        if (*tick >= recording.length) {
            return fail("tick " + std::to_string(*tick) + " is not below the length " +
                        std::to_string(recording.length));
        }
        InputRecordingEntry entry{*tick, {}};
        for (std::string_view word = takeWord(rest); !word.empty(); word = takeWord(rest)) {
            if (!readTransition(word, entry.transitions)) {
                return false;
            }
        }
        if (entry.transitions.empty()) {
            return fail("tick " + std::to_string(*tick) + " has no transitions");
        }
        recording.entries.push_back(std::move(entry));
        return true;
    }

    bool readTransition(std::string_view word, std::vector<InputTransition>& transitions) {
        if (word == "focus-lost") {
            transitions.push_back(InputTransition::focusLostMarker());
            held_.fill(false);
            return true;
        }
        const bool down = word.front() == '+';
        if (!down && word.front() != '-') {
            return fail("expected +<action>, -<action> or focus-lost instead of " + inQuotes(word));
        }
        const std::optional<InputAction> action = actionNamed(word.substr(1));
        if (!action) {
            return fail("unknown action " + inQuotes(word.substr(1)));
        }
        bool& held = held_.at(static_cast<std::size_t>(*action));
        if (!down && !held) {
            return fail(std::string(inputActionName(*action)) +
                        " goes up but is not held at this point");
        }
        held = down;
        transitions.push_back(InputTransition{*action, down});
        return true;
    }

    Lines lines_;
    std::string problem_;
    // The actions held after the transitions read so far (srs.fr.5.15).
    std::array<bool, inputActionCount> held_{};
};

std::string utf8(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

} // namespace

InputRecordingResult parseInputRecording(std::string_view text) {
    return Parser(text).parse();
}

InputRecordingResult readInputRecording(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::error_code ignored;
    if (!in || std::filesystem::is_directory(path, ignored)) {
        return {std::nullopt, utf8(path) + ": cannot open the input recording"};
    }
    const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (in.bad()) {
        return {std::nullopt, utf8(path) + ": cannot read the input recording"};
    }
    InputRecordingResult result = parseInputRecording(text);
    if (!result.recording) {
        result.problem = utf8(path) + ": " + result.problem;
    }
    return result;
}

std::vector<std::string> playbackWarnings(const InputRecording& recording,
                                          const InputRecordingHeader& run) {
    const InputRecordingHeader& recorded = recording.header;
    std::vector<std::string> warnings;
    const auto compare = [&warnings](const char* what, const std::string& recordedValue,
                                     const std::string& runValue) {
        if (recordedValue != runValue) {
            warnings.push_back("The input recording was made with the " + std::string(what) + " " +
                               inQuotes(recordedValue) + ", but this run uses " +
                               inQuotes(runValue) + ": the results may differ");
        }
    };
    compare("build", recorded.build, buildNameOf(run));
    compare("scene", recorded.scene, run.scene);
    compare("seed", std::to_string(recorded.seed), std::to_string(run.seed));
    if (recording.incomplete) {
        warnings.push_back("The input recording is Incomplete: it plays up to tick " +
                           std::to_string(recording.length) + ", and " +
                           std::to_string(recording.ignoredEntries) +
                           " entries after its last marker are ignored");
    }
    return warnings;
}

std::string playedRecordingSource(const std::filesystem::path& played,
                                  std::string_view contentHash) {
    return "recording " + utf8(played.filename()) + " " + std::string(contentHash);
}

RecordedInputSource::RecordedInputSource(InputRecording recording)
    : recording_(std::move(recording)) {
    InputActionState state;
    for (const InputRecordingEntry& entry : recording_.entries) {
        state.applyTick(entry.transitions);
    }
    for (std::size_t i = 0; i < inputActionCount; ++i) {
        const auto action = static_cast<InputAction>(i);
        if (state.held(action)) {
            releases_.push_back(InputTransition{action, false});
        }
    }
}

void RecordedInputSource::takeTransitions(Tick tick, std::vector<InputTransition>& transitions) {
    if (tick < recording_.length) {
        endedAt_.reset(); // also when a new run plays the recording again
    } else if (tick == recording_.length) {
        endedAt_ = tick;
        transitions.insert(transitions.end(), releases_.begin(), releases_.end());
        return;
    }
    const auto entry = std::lower_bound(
        recording_.entries.begin(), recording_.entries.end(), tick,
        [](const InputRecordingEntry& candidate, Tick wanted) { return candidate.tick < wanted; });
    if (entry != recording_.entries.end() && entry->tick == tick) {
        transitions.insert(transitions.end(), entry->transitions.begin(), entry->transitions.end());
    }
}

} // namespace engine
