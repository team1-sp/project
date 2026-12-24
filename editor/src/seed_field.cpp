#include "editor/seed_field.hpp"

#include <filesystem>
#include <fstream>
#include <system_error>

#include "engine/core/seed.hpp"
#include <nlohmann/json.hpp>

namespace editor {

namespace {

std::filesystem::path seedsFile(const ProjectPaths& paths) {
    return paths.userLocalArea() / "seeds.json";
}

const char* keyOf(SeedDialog dialog) {
    return dialog == SeedDialog::HeadlessRun ? "headlessRun" : "playtestAgent";
}

nlohmann::json readSeeds(const ProjectPaths& paths) {
    std::ifstream in(seedsFile(paths), std::ios::binary);
    if (!in) {
        return nlohmann::json::object();
    }
    nlohmann::json json = nlohmann::json::parse(in, nullptr, false);
    return json.is_object() ? json : nlohmann::json::object();
}

} // namespace

std::optional<std::string> seedProblem(std::string_view text) {
    if (engine::parseSeed(text)) {
        return std::nullopt;
    }
    return "Seed must be a whole number from 0 to " + std::to_string(engine::largestSeed);
}

std::uint32_t lastSeed(const ProjectPaths& paths, SeedDialog dialog) {
    const nlohmann::json seeds = readSeeds(paths);
    const auto found = seeds.find(keyOf(dialog));
    if (found == seeds.end() || !found->is_number_unsigned()) {
        return 0;
    }
    const auto seed = found->get<std::uint64_t>();
    return seed <= engine::largestSeed ? static_cast<std::uint32_t>(seed) : 0;
}

std::string rememberSeed(const ProjectPaths& paths, SeedDialog dialog, std::uint32_t seed) {
    std::error_code error;
    std::filesystem::create_directories(paths.userLocalArea(), error);
    if (error) {
        return "cannot create " + paths.userLocalArea().string() + ": " + error.message();
    }
    nlohmann::json seeds = readSeeds(paths);
    seeds[keyOf(dialog)] = seed;
    return writeFileAtomically(seedsFile(paths), seeds.dump(2) + "\n");
}

} // namespace editor
