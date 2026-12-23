#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/ecs/type_registry.hpp"
#include "engine/scripting/script_api.hpp"

namespace engine {
class SystemScheduler;
}

namespace engine::scripting {

// The file name of a project's scripts library on this platform: aegis_scripts.dll on Windows,
// aegis_scripts.so elsewhere (a CMake MODULE library).
[[nodiscard]] const char* scriptsLibraryFileName();

class DynamicLibrary;

// The component types and gameplay systems of one World setup (US-2.7): the engine's standard
// component types plus, when a scripts library is loaded, the types, groups and systems its
// scripts register (srs.fr.2.37, 2.38). It owns the loaded library and keeps it loaded while it
// lives, so the registry's pools and the systems' code stay valid: destroy every World that uses
// types() first (World::reset() or its destructor).
class GameTypes {
public:
    GameTypes(const GameTypes&) = delete;
    GameTypes& operator=(const GameTypes&) = delete;
    ~GameTypes();

    // The standard types only: no project scripts.
    [[nodiscard]] static std::unique_ptr<GameTypes> standard();

    // The result of a load: the types, or why the library was refused. A refused load changes
    // nothing and leaves no library loaded.
    struct LoadResult {
        std::unique_ptr<GameTypes> types;
        std::string problem;
    };

    // Loads the scripts library `library` and registers its scripts next to the standard types.
    // Refused when the file cannot be loaded, lacks the entry points, was built with another
    // compiler, configuration or engine (buildSignature()), a registration threw, finalize()
    // refuses a type (srs.fr.2.39, 2.40) or a system or group is refused (addGameplay()).
    [[nodiscard]] static LoadResult load(const std::filesystem::path& library);

    [[nodiscard]] const TypeRegistry& types() const { return *types_; }
    // Defines the scripts' groups and adds their systems to `systems`, as gameplay systems
    // (srs.fr.6.1). Call it for every World, after its engine systems.
    void addSystems(SystemScheduler& systems) const;

    // The library this was loaded from; empty for standard().
    [[nodiscard]] const std::filesystem::path& libraryPath() const { return libraryPath_; }
    // The names of the component types and systems the scripts registered, for the log.
    [[nodiscard]] const std::vector<std::string>& scriptComponents() const {
        return scriptComponents_;
    }
    [[nodiscard]] std::size_t scriptSystemCount() const { return systems_.size(); }

private:
    GameTypes();

    // Declared first, so it is destroyed last: everything below may hold its code.
    std::unique_ptr<DynamicLibrary> library_;
    std::filesystem::path libraryPath_;
    std::unique_ptr<TypeRegistry> types_;
    std::vector<ScriptGroup> groups_;
    std::vector<SystemFactory> systems_;
    std::vector<std::string> scriptComponents_;
};

} // namespace engine::scripting
