#pragma once

#include <filesystem>
#include <memory>
#include <string>

namespace engine::scripting {

// A shared library loaded with LoadLibraryW or dlopen and unloaded by the destructor.
class DynamicLibrary {
public:
    DynamicLibrary(const DynamicLibrary&) = delete;
    DynamicLibrary& operator=(const DynamicLibrary&) = delete;
    ~DynamicLibrary();

    // The library, or null with the operating system's reason in `problem`.
    [[nodiscard]] static std::unique_ptr<DynamicLibrary> open(const std::filesystem::path& path,
                                                              std::string& problem);
    // The address of the exported symbol `name`, or null.
    [[nodiscard]] void* symbol(const char* name) const;

private:
    explicit DynamicLibrary(void* handle)
        : handle_(handle) {}

    void* handle_ = nullptr;
};

} // namespace engine::scripting
