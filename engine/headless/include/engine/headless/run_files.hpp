#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace engine::headless {

struct RunNumber {
    std::uint64_t number = 0;           // from 1; 0 when there is a problem
    std::optional<std::string> problem; // why no run can start
};

// Takes the next run number from the counter in the project's Runs folder and saves the counter
// before it returns, so the number is never given again, even after its run is deleted
// (srs.fr.7.12). Creates the folder when it is missing. Without a counter it goes on after the
// highest run file. A counter it cannot read is a problem, never a new start at 1.
//
// One process at a time: two that start a run in the same moment could get the same number.
[[nodiscard]] RunNumber allocateRunNumber(const std::filesystem::path& runsFolder);

// "run-<n>.json": the test report of run `number`, next to its input recording
// (inputRecordingPath()).
[[nodiscard]] std::filesystem::path runReportPath(const std::filesystem::path& runsFolder,
                                                  std::uint64_t number);

// Writes a text file by way of a temporary one, so that a failure leaves the old file. Returns the
// problem when it cannot.
[[nodiscard]] std::optional<std::string> replaceFile(const std::filesystem::path& path,
                                                     const std::string& text);

} // namespace engine::headless
