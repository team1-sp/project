#pragma once

// The project-script API (US-2.7, srs.fr.2.37, 2.38; design/project-scripts.md). A project's
// Scripts/ folder is built into one library, the scripts library, that the Editor loads when the
// project opens and again after every rebuild, and that a built game loads at start. Each script
// file registers its component types, system groups and gameplay systems with a
// ScriptRegistration:
//
//     static const engine::scripting::ScriptRegistration edgePatrol{
//         [](engine::scripting::ScriptRegistrar& r) {
//             r.types().component<EdgePatrolComponent>().describe("...").field(...);
//             r.group("Patrol", engine::TickPhase::GameplayRules, "...");
//             r.system<EdgePatrolSystem>();
//         }};
//
// The library and the program that loads it must come from the same compiler, the same build
// configuration and the same engine sources: buildSignature() says which, and a library whose
// signature differs is refused (design/project-scripts.md §4).

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/core/tick_phase.hpp"
#include "engine/core/version_config.hpp"
#include "engine/ecs/system.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/type_registry.hpp"

// Marks the scripts library's two entry points as exported (sdk/script_entry.cpp).
#if defined(_WIN32)
#define AEGIS_SCRIPT_EXPORT extern "C" __declspec(dllexport)
#else
#define AEGIS_SCRIPT_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace engine::scripting {

// Raised when the entry points or the classes below change in a way an older library cannot
// follow.
inline constexpr int scriptApiVersion = 1;

// The entry points' names, looked up after loading.
inline constexpr const char* signatureSymbol = "aegis_script_signature";
inline constexpr const char* registerSymbol = "aegis_register_scripts";

// What must match between the scripts library and the program that loads it: the API version,
// the engine version, the compiler and its version, and the build configuration's checks that
// change the layout of standard library types (MSVC's debug iterators, libstdc++'s debug mode).
inline std::string buildSignature() {
    std::string signature = "aegis-scripts api " + std::to_string(scriptApiVersion) + "; engine " +
                            std::to_string(build::versionMajor) + "." +
                            std::to_string(build::versionMinor) + "." +
                            std::to_string(build::versionPatch);
#if defined(_MSC_VER) && !defined(__clang__)
    signature += "; msvc " + std::to_string(_MSC_FULL_VER);
#elif defined(__clang__)
    signature += "; clang " __clang_version__;
#elif defined(__GNUC__)
    signature += "; gcc " __VERSION__;
#endif
#if defined(_ITERATOR_DEBUG_LEVEL)
    signature += "; iterator debug level " + std::to_string(_ITERATOR_DEBUG_LEVEL);
#endif
#if defined(_DEBUG)
    signature += "; debug runtime";
#endif
#if defined(_GLIBCXX_DEBUG)
    signature += "; libstdc++ debug";
#endif
#if defined(_LIBCPP_VERSION)
    signature += "; libc++ " + std::to_string(_LIBCPP_VERSION);
#endif
    return signature;
}

// A system group the scripts define for their gameplay systems (srs.fr.6.1).
struct ScriptGroup {
    std::string name;
    TickPhase phase = TickPhase::GameplayRules;
    std::string purpose;
};

// What the script files register while the library loads (srs.fr.2.37, 2.38). Component types
// go straight into the registry, next to the engine's standard types; groups and systems are
// kept and added to every World that uses the registry, as gameplay systems (srs.fr.6.1).
// TypeRegistry::finalize() and SystemScheduler::addGameplay() refuse a type or system without a
// description (srs.fr.2.39) or with a name that is taken (srs.fr.2.40).
class ScriptRegistrar {
public:
    explicit ScriptRegistrar(TypeRegistry& types)
        : types_(types) {}

    // Component, event and enum types (TypeRegistry::component(), event(), enumeration()).
    [[nodiscard]] TypeRegistry& types() { return types_; }

    // A system group for gameplay systems, in the GameplayInput or GameplayRules phase.
    void group(std::string_view name, TickPhase phase, std::string_view purpose) {
        groups_.push_back(ScriptGroup{std::string(name), phase, std::string(purpose)});
    }

    // A gameplay system; it names its group in describe().
    template <typename S>
    void system() {
        systems_.emplace_back([] { return std::unique_ptr<ISystem>(std::make_unique<S>()); });
    }

    // Set by the entry point when a registration threw; the load is refused with it.
    void fail(std::string problem) { problem_ = std::move(problem); }

    [[nodiscard]] const std::vector<ScriptGroup>& groups() const { return groups_; }
    [[nodiscard]] const std::vector<SystemFactory>& systems() const { return systems_; }
    [[nodiscard]] const std::string& problem() const { return problem_; }

private:
    TypeRegistry& types_;
    std::vector<ScriptGroup> groups_;
    std::vector<SystemFactory> systems_;
    std::string problem_;
};

using RegisterScripts = void (*)(ScriptRegistrar&);

// One script file's registration. Its constructor runs when the library loads and only records
// the function; the library's entry point calls the recorded functions in file order.
class ScriptRegistration {
public:
    explicit ScriptRegistration(RegisterScripts registerScripts) {
        all().push_back(registerScripts);
    }

    // The registrations of this library. Each library has its own list: the scripts library is
    // built with hidden symbols, so nothing of it is shared with the program that loads it.
    static std::vector<RegisterScripts>& all() {
        static std::vector<RegisterScripts> registrations;
        return registrations;
    }
};

} // namespace engine::scripting
