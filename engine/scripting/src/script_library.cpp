#include "engine/scripting/script_library.hpp"

#include <exception>
#include <utility>

#include "dynamic_library.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"
#include "engine/game/standard_types.hpp"

namespace engine::scripting {

namespace {

using SignatureFunction = const char* (*)();
using RegisterFunction = void (*)(ScriptRegistrar*);

} // namespace

const char* scriptsLibraryFileName() {
#ifdef _WIN32
    return "aegis_scripts.dll";
#else
    return "aegis_scripts.so";
#endif
}

GameTypes::GameTypes() = default;

GameTypes::~GameTypes() {
    // Everything that may hold the library's code goes before the library itself.
    systems_.clear();
    groups_.clear();
    types_.reset();
}

std::unique_ptr<GameTypes> GameTypes::standard() {
    std::unique_ptr<GameTypes> game(new GameTypes());
    game->types_ = std::make_unique<TypeRegistry>();
    registerStandardComponents(*game->types_);
    game->types_->finalize();
    return game;
}

GameTypes::LoadResult GameTypes::load(const std::filesystem::path& library) {
    LoadResult result;
    const std::string name = library.filename().string();
    std::string problem;
    std::unique_ptr<DynamicLibrary> loaded = DynamicLibrary::open(library, problem);
    if (!loaded) {
        result.problem = "Cannot load " + name + ": " + problem;
        return result;
    }
    const auto signature = reinterpret_cast<SignatureFunction>(loaded->symbol(signatureSymbol));
    const auto registerScripts = reinterpret_cast<RegisterFunction>(loaded->symbol(registerSymbol));
    if (signature == nullptr || registerScripts == nullptr) {
        result.problem = name + " is not an Aegis scripts library: it has no " +
                         std::string(signature == nullptr ? signatureSymbol : registerSymbol);
        return result;
    }
    const std::string expected = buildSignature();
    const std::string actual = signature();
    if (actual != expected) {
        result.problem = name + " was built for another engine build (" + actual +
                         "); this one needs " + expected + ". Rebuild the scripts.";
        return result;
    }

    std::unique_ptr<GameTypes> game(new GameTypes());
    game->library_ = std::move(loaded);
    game->libraryPath_ = library;
    game->types_ = std::make_unique<TypeRegistry>();
    registerStandardComponents(*game->types_);
    const std::size_t standardCount = game->types_->components().size();
    ScriptRegistrar registrar(*game->types_);
    registerScripts(&registrar);
    if (!registrar.problem().empty()) {
        result.problem = "A script registration failed: " + registrar.problem();
        return result;
    }
    try {
        game->types_->finalize();
    } catch (const std::exception& error) {
        // srs.fr.2.39, 2.40: the type and the reason, from finalize().
        result.problem = error.what();
        return result;
    }
    for (std::size_t i = standardCount; i < game->types_->components().size(); ++i) {
        game->scriptComponents_.push_back(game->types_->components()[i].name);
    }
    game->groups_ = registrar.groups();
    game->systems_ = registrar.systems();
    // The systems and groups are checked once here, in a World of their own, so a refused system
    // refuses the load instead of failing later in the Editor's or the game's World.
    try {
        World check(*game->types_);
        game->addSystems(check.systems());
    } catch (const std::exception& error) {
        result.problem = error.what();
        return result;
    }
    result.types = std::move(game);
    return result;
}

void GameTypes::addSystems(SystemScheduler& systems) const {
    for (const ScriptGroup& group : groups_) {
        systems.defineGroup(group.name, group.phase, group.purpose);
    }
    for (const SystemFactory& factory : systems_) {
        systems.addGameplay(factory);
    }
}

} // namespace engine::scripting
