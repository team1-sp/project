// The generated scripts build (US-2.7, DEC-200.3): the SDK file, the CMakeLists.txt and the
// commands the Editor runs.
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

#include "editor/project_paths.hpp"
#include "editor/scripts_build.hpp"

namespace {

std::filesystem::path testFolder(const char* name) {
    const std::filesystem::path folder =
        std::filesystem::temp_directory_path() / "aegis-scripts-build-tests" / name;
    std::error_code error;
    std::filesystem::remove_all(folder, error);
    std::filesystem::create_directories(folder);
    return folder;
}

editor::ScriptsSdk sdk(const std::string& generator) {
    editor::ScriptsSdk result;
    result.cmake = "/usr/bin/cmake";
    result.generator = generator;
    result.cxxCompiler = "/usr/bin/c++";
    result.makeProgram = "/usr/bin/ninja";
    result.config = "Debug";
    result.sdkCmake = "/build/aegis-script-sdk/aegis-script-sdk.cmake";
    return result;
}

TEST(ScriptsBuildTest, Layout_KeepsSourcesInScriptsAndOutputUnderDotAegis) {
    const editor::ProjectPaths paths("/projects/Game");
    const editor::ScriptsLayout layout = editor::scriptsLayout(paths);
    EXPECT_EQ(layout.sources, std::filesystem::path("/projects/Game/Scripts"));
    EXPECT_EQ(layout.folder, std::filesystem::path("/projects/Game/.aegis/scripts"));
    EXPECT_EQ(layout.library.parent_path(),
              std::filesystem::path("/projects/Game/.aegis/scripts/bin"));
    EXPECT_EQ(layout.library.stem(), std::filesystem::path("aegis_scripts"));
}

TEST(ScriptsBuildTest, ReadSdk_ReadsEveryMember) {
    const std::filesystem::path folder = testFolder("read-sdk");
    std::ofstream(folder / "sdk.json") << R"({"cmake": "C:/CMake/bin/cmake.exe",
        "generator": "Visual Studio 17 2022", "platform": "x64", "toolset": "",
        "instance": "C:/VS", "cxxCompiler": "cl.exe", "makeProgram": "", "config": "Debug",
        "sdkCmake": "C:/build/sdk.cmake", "libraries": ["C:/build/ecs.lib", "C:/build/core.lib"]})";
    const editor::ScriptsSdkResult read = editor::readScriptsSdk(folder / "sdk.json");
    ASSERT_TRUE(read.sdk) << read.problem;
    EXPECT_EQ(read.sdk->cmake, "C:/CMake/bin/cmake.exe");
    EXPECT_EQ(read.sdk->generator, "Visual Studio 17 2022");
    EXPECT_EQ(read.sdk->platform, "x64");
    EXPECT_EQ(read.sdk->instance, "C:/VS");
    EXPECT_EQ(read.sdk->config, "Debug");
    ASSERT_EQ(read.sdk->libraries.size(), 2u);
}

TEST(ScriptsBuildTest, ReadSdk_ExplainsAMissingOrBrokenFile) {
    const std::filesystem::path folder = testFolder("broken-sdk");
    EXPECT_NE(editor::readScriptsSdk(folder / "none.json").problem.find("not found"),
              std::string::npos);
    std::ofstream(folder / "bad.json") << "{";
    EXPECT_NE(editor::readScriptsSdk(folder / "bad.json").problem.find("not valid JSON"),
              std::string::npos);
    std::ofstream(folder / "empty.json") << "{}";
    EXPECT_FALSE(editor::readScriptsSdk(folder / "empty.json").sdk);
}

TEST(ScriptsBuildTest, CMakeLists_BuildsAHiddenModuleFromTheScripts) {
    const editor::ScriptsLayout layout = editor::scriptsLayout(editor::ProjectPaths("/p/Game"));
    const std::string text = editor::scriptsCMakeLists(sdk("Ninja"), layout);
    EXPECT_NE(text.find("include(\"/build/aegis-script-sdk/aegis-script-sdk.cmake\")"),
              std::string::npos);
    EXPECT_NE(text.find("\"/p/Game/Scripts/*.cpp\""), std::string::npos);
    EXPECT_NE(text.find("add_library(aegis_scripts MODULE"), std::string::npos);
    EXPECT_NE(text.find("CMAKE_CXX_VISIBILITY_PRESET hidden"), std::string::npos);
    EXPECT_NE(text.find("${AEGIS_SCRIPT_SDK_ENTRY_SOURCE}"), std::string::npos);
    EXPECT_NE(text.find("\"$<1:/p/Game/.aegis/scripts/bin>\""), std::string::npos);
}

TEST(ScriptsBuildTest, Commands_SingleConfigGeneratorGetsCompilerAndBuildType) {
    const editor::ScriptsLayout layout = editor::scriptsLayout(editor::ProjectPaths("/p/Game"));
    const std::vector<std::string> configure =
        editor::scriptsConfigureCommand(sdk("Ninja"), layout);
    EXPECT_EQ(configure.front(), "/usr/bin/cmake");
    EXPECT_NE(std::find(configure.begin(), configure.end(), "-DCMAKE_BUILD_TYPE=Debug"),
              configure.end());
    EXPECT_NE(std::find(configure.begin(), configure.end(), "-DCMAKE_CXX_COMPILER=/usr/bin/c++"),
              configure.end());
    const std::vector<std::string> build = editor::scriptsBuildCommand(sdk("Ninja"), layout);
    EXPECT_EQ(build,
              (std::vector<std::string>{"/usr/bin/cmake", "--build", layout.buildTree.string()}));
}

TEST(ScriptsBuildTest, Commands_VisualStudioChoosesTheConfigurationAtBuildTime) {
    editor::ScriptsSdk vs = sdk("Visual Studio 17 2022");
    vs.platform = "x64";
    vs.instance = "C:/VS";
    const editor::ScriptsLayout layout = editor::scriptsLayout(editor::ProjectPaths("/p/Game"));
    const std::vector<std::string> configure = editor::scriptsConfigureCommand(vs, layout);
    EXPECT_NE(std::find(configure.begin(), configure.end(), "-A"), configure.end());
    EXPECT_NE(std::find(configure.begin(), configure.end(), "-DCMAKE_GENERATOR_INSTANCE=C:/VS"),
              configure.end());
    EXPECT_EQ(std::find(configure.begin(), configure.end(), "-DCMAKE_BUILD_TYPE=Debug"),
              configure.end());
    const std::vector<std::string> build = editor::scriptsBuildCommand(vs, layout);
    EXPECT_EQ(build.back(), "Debug");
    EXPECT_EQ(build[build.size() - 2], "--config");
}

TEST(ScriptsBuildTest, Snapshot_SeesOnlyScriptSourcesAndTheirChanges) {
    const std::filesystem::path folder = testFolder("snapshot");
    EXPECT_TRUE(editor::snapshotScripts(folder / "missing").empty());
    std::filesystem::create_directories(folder / "Enemies");
    std::ofstream(folder / "Enemies" / "Patrol.h") << "// header\n";
    std::ofstream(folder / "notes.txt") << "not a script\n";
    const editor::ScriptsSnapshot headersOnly = editor::snapshotScripts(folder);
    EXPECT_EQ(headersOnly.size(), 1u);
    EXPECT_FALSE(editor::hasCompiledSources(headersOnly));
    std::ofstream(folder / "Enemies" / "Patrol.cpp") << "// source\n";
    const editor::ScriptsSnapshot withSource = editor::snapshotScripts(folder);
    EXPECT_TRUE(editor::hasCompiledSources(withSource));
    EXPECT_NE(withSource, headersOnly);
}

TEST(ScriptsBuildTest, ErrorLines_PickTheCompilerErrors) {
    const std::vector<std::string> lines = editor::buildErrorLines(
        "Building CXX object\r\nPatrol.cpp:3:5: error: 'x' was not declared\n"
        "Build succeeded. 0 Error(s)\nC:\\p\\Patrol.cpp(3): error C2065: 'x'\n");
    EXPECT_EQ(lines, (std::vector<std::string>{"Patrol.cpp:3:5: error: 'x' was not declared",
                                               "C:\\p\\Patrol.cpp(3): error C2065: 'x'"}));
}

} // namespace
