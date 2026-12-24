#include "engine/headless/run_files.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <limits>
#include <string_view>
#include <system_error>
#include <utility>

namespace engine::headless {
namespace {

constexpr const char* counterName = "run-counter.txt";

std::string display(const std::filesystem::path& path) {
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

std::optional<std::uint64_t> wholeNumber(std::string_view text) {
    std::uint64_t number = 0;
    const char* const end = text.data() + text.size();
    const std::from_chars_result read = std::from_chars(text.data(), end, number);
    return !text.empty() && read.ec == std::errc{} && read.ptr == end ? std::optional(number)
                                                                      : std::nullopt;
}

// The highest <n> of the files run-<n>.<anything> in the folder, or 0.
std::uint64_t highestRunIn(const std::filesystem::path& folder, std::error_code& error) {
    constexpr std::string_view prefix = "run-";
    std::uint64_t highest = 0;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end;
         it.increment(error)) {
        const std::string name = display(it->path().filename());
        const std::size_t dot = name.find('.');
        if (name.starts_with(prefix) && dot != std::string::npos) {
            const std::string_view digits(name.data() + prefix.size(), dot - prefix.size());
            highest = std::max(highest, wholeNumber(digits).value_or(0));
        }
    }
    return highest;
}

} // namespace

std::optional<std::string> replaceFile(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::path temporary = path;
    temporary += ".tmp";
    std::error_code ignored;
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out << text;
        out.close();
        if (!out) {
            std::filesystem::remove(temporary, ignored);
            return "cannot write " + display(temporary);
        }
    }
    std::error_code error;
    std::filesystem::rename(temporary, path, error);
    if (error) {
        std::filesystem::remove(temporary, ignored);
        return "cannot replace " + display(path) + ": " + error.message();
    }
    return std::nullopt;
}

RunNumber allocateRunNumber(const std::filesystem::path& runsFolder) {
    std::error_code error;
    std::filesystem::create_directories(runsFolder, error);
    if (error) {
        return {0, "cannot create the Runs folder " + display(runsFolder) + ": " + error.message()};
    }
    const std::filesystem::path counter = runsFolder / counterName;
    std::uint64_t last = 0;
    if (std::filesystem::exists(counter, error)) {
        std::ifstream in(counter, std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
            text.pop_back();
        }
        const std::optional<std::uint64_t> read = wholeNumber(text);
        if (!read || *read == std::numeric_limits<std::uint64_t>::max()) {
            return {0, "the run counter " + display(counter) +
                           " is damaged: write the number of the last run into it"};
        }
        last = *read;
    } else if (!error) {
        last = highestRunIn(runsFolder, error);
    }
    if (error) {
        return {0, "cannot read the Runs folder " + display(runsFolder) + ": " + error.message()};
    }
    if (std::optional<std::string> problem =
            replaceFile(counter, std::to_string(last + 1) + "\n")) {
        return {0, std::move(problem)};
    }
    return {last + 1, std::nullopt};
}

std::filesystem::path runReportPath(const std::filesystem::path& runsFolder, std::uint64_t number) {
    return runsFolder / ("run-" + std::to_string(number) + ".json");
}

} // namespace engine::headless
