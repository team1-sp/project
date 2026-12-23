#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "editor/project_paths.hpp"

namespace editor {

// Where an open project keeps its scripts and what the Editor builds from them (US-2.7,
// design/project-scripts.md §2):
//   <root>/Scripts/                    the project's script sources (.h and .cpp files)
//   <root>/.aegis/scripts/             written by the Editor, never edited by hand
//       CMakeLists.txt                 the generated build of the scripts library
//       build/                         its CMake build tree
//       bin/aegis_scripts.dll|.so      the built scripts library
//       loaded/                        the copies the Editor loads (Windows locks a loaded file)
//       last-build.log                 the full output of the last build
struct ScriptsLayout {
    std::filesystem::path sources;
    std::filesystem::path folder;
    std::filesystem::path buildTree;
    std::filesystem::path library;
    std::filesystem::path loadedFolder;
    std::filesystem::path buildLog;
};

[[nodiscard]] ScriptsLayout scriptsLayout(const ProjectPaths& paths);

// The scripts SDK of the build tree the Editor was built in (DEC-200.3): the CMake program,
// generator and compiler that built the engine, its configuration, and the CMake file with the
// engine's include folders and libraries. engine/scripting/CMakeLists.txt writes it as
// aegis-script-sdk.json.
struct ScriptsSdk {
    std::string cmake;
    std::string generator;
    std::string platform;
    std::string toolset;
    std::string instance;
    std::string cxxCompiler;
    std::string makeProgram;
    std::string config;
    std::filesystem::path sdkCmake;
    // The engine libraries the scripts link; a scripts library older than one of them is stale.
    std::vector<std::filesystem::path> libraries;
};

struct ScriptsSdkResult {
    std::optional<ScriptsSdk> sdk;
    std::string problem;
};

[[nodiscard]] ScriptsSdkResult readScriptsSdk(const std::filesystem::path& file);

// Whether the generator builds several configurations in one build tree (Visual Studio, Xcode,
// Ninja Multi-Config), so the configuration is chosen at build time.
[[nodiscard]] bool isMultiConfigGenerator(const std::string& generator);

// The generated CMakeLists.txt of the scripts library: every .cpp, .cc and .cxx file under
// Scripts/ plus the SDK's entry points, built as a module library with hidden symbols, linked
// against the engine libraries of the SDK, into the layout's library file.
[[nodiscard]] std::string scriptsCMakeLists(const ScriptsSdk& sdk, const ScriptsLayout& layout);

// The configure command (run when the build tree has no CMakeCache.txt) and the build command.
[[nodiscard]] std::vector<std::string> scriptsConfigureCommand(const ScriptsSdk& sdk,
                                                               const ScriptsLayout& layout);
[[nodiscard]] std::vector<std::string> scriptsBuildCommand(const ScriptsSdk& sdk,
                                                           const ScriptsLayout& layout);

// The script sources under `folder` with their last write times and sizes, to notice a saved
// file (DEC-200.2). Only .h, .hpp, .hh, .inl, .cpp, .cc and .cxx files count. Empty when the
// folder is missing.
using ScriptsSnapshot = std::map<std::filesystem::path, std::pair<long long, std::uintmax_t>>;
[[nodiscard]] ScriptsSnapshot snapshotScripts(const std::filesystem::path& folder);
// Whether the snapshot holds a source file the build compiles (.cpp, .cc, .cxx).
[[nodiscard]] bool hasCompiledSources(const ScriptsSnapshot& snapshot);

// The lines of a build's output that name an error, for the Console; the whole output goes to
// the layout's build log.
[[nodiscard]] std::vector<std::string> buildErrorLines(const std::string& output);

// What running a command gave: its exit code and everything it wrote to its standard output and
// error output.
struct CommandResult {
    int exitCode = -1;
    std::string output;
};

// Runs a program and waits for it (the scripts build). Tests use a fake.
class ICommandRunner {
public:
    virtual ~ICommandRunner() = default;
    // `command` is the program followed by its arguments; no shell features are needed.
    [[nodiscard]] virtual CommandResult run(const std::vector<std::string>& command) = 0;
};

// The operating system's command runner (popen, _wpopen on Windows), quoting each argument.
class SystemCommandRunner final : public ICommandRunner {
public:
    [[nodiscard]] CommandResult run(const std::vector<std::string>& command) override;
};

} // namespace editor
