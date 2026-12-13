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
// shellapi.h needs windows.h first.
#include <shellapi.h>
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

namespace {

#ifndef _WIN32
// Hands `target`, a folder or a URL, to the desktop's opener without waiting for it.
bool openWithDesktop(std::string target) {
#ifdef __APPLE__
    std::string command = "open";
#else
    std::string command = "xdg-open";
#endif
    pid_t process = 0;
    char* arguments[] = {command.data(), target.data(), nullptr};
    if (posix_spawnp(&process, command.c_str(), nullptr, nullptr, arguments, environ) != 0) {
        return false;
    }
    std::thread([process] {
        int status = 0;
        (void)waitpid(process, &status, 0);
    }).detach();
    return true;
}
#endif

} // namespace

bool SystemProcessLauncher::openFolder(const std::filesystem::path& folder) {
#ifdef _WIN32
    const HINSTANCE result =
        ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    // ShellExecuteW returns a value above 32 on success.
    return reinterpret_cast<INT_PTR>(result) > 32;
#else
    return openWithDesktop(folder.string());
#endif
}

bool SystemProcessLauncher::openUrl(const std::string& url) {
#ifdef _WIN32
    const HINSTANCE result =
        ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(result) > 32;
#else
    return openWithDesktop(url);
#endif
}

} // namespace editor
