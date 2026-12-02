#include "editor/process_launcher.hpp"

#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <thread>

#include <spawn.h>
#include <sys/wait.h>

extern char** environ;
#endif

namespace editor {

bool SystemProcessLauncher::start(const std::filesystem::path& executable) {
#ifdef _WIN32
    std::wstring commandLine = L"\"" + executable.wstring() + L"\"";
    const std::wstring folder = executable.parent_path().wstring();
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    PROCESS_INFORMATION process{};
    if (CreateProcessW(executable.c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr,
                       folder.empty() ? nullptr : folder.c_str(), &startup, &process) == 0) {
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
#else
    std::string path = executable.string();
    pid_t process = 0;
    char* arguments[] = {path.data(), nullptr};
    if (posix_spawn(&process, path.c_str(), nullptr, nullptr, arguments, environ) != 0) {
        return false;
    }
    // Reap the game when it ends, without blocking the UI thread.
    std::thread([process] {
        int status = 0;
        (void)waitpid(process, &status, 0);
    }).detach();
    return true;
#endif
}

} // namespace editor
