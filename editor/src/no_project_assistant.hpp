#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "aegis/assistant/chat_store.hpp"
#include "aegis/assistant/grounded/context_assembly.hpp"
#include "aegis/assistant/grounded/evidence_sources.hpp"
#include "aegis/assistant/grounded/scripts_folder_reader.hpp"
#include "editor/selection_graph.hpp"

// What the AI Assistant reads while the Editor has no project open, like NoProjectSimulation: an
// empty Semantic Graph, no run, no assets or scripts and no user-local chat area. The Project Hub
// (US-13.x), the Semantic Graph and telemetry recording replace these in their stories. Without a
// project the AI service is offline (US-33.4), so nothing is sent or written.
namespace editor::no_project {

class EmptyGraph final : public aegis::assistant::SemanticGraphQuery {
public:
    [[nodiscard]] std::optional<aegis::assistant::EntityFacts>
    entity(engine::EntityId) const override {
        return std::nullopt;
    }
    [[nodiscard]] aegis::assistant::GraphSlice
    neighbourhood(std::span<const engine::EntityId>, unsigned int, std::size_t) const override {
        return {};
    }
    [[nodiscard]] aegis::assistant::GraphSlice nodes(std::span<const std::string>) const override {
        return {};
    }
    [[nodiscard]] std::optional<aegis::assistant::ComponentTypeFacts>
    componentType(std::string_view) const override {
        return std::nullopt;
    }
};

class NoRuns final : public aegis::assistant::RunTelemetryQuery {
public:
    [[nodiscard]] std::optional<aegis::assistant::RunEvidence> latestRun() const override {
        return std::nullopt;
    }
};

class NoAssets final : public aegis::assistant::AssetCatalogQuery {
public:
    [[nodiscard]] std::optional<aegis::assistant::AssetFacts>
    asset(std::string_view) const override {
        return std::nullopt;
    }
};

class NoScripts final : public aegis::assistant::ProjectSourceReader {
public:
    [[nodiscard]] std::optional<std::string> readScript(std::string_view) const override {
        return std::nullopt;
    }
};

// ChatStore needs a user-local area; with no project there is none, and with no AI service no chat
// is ever saved or loaded.
class NoUserArea final : public aegis::assistant::UserProjectPaths {
public:
    [[nodiscard]] std::filesystem::path userLocalArea() const override { return {}; }
};

struct AssistantSources {
    AssistantSources() = default;
    // Reads scripts from the open project's Scripts folder (srs.fr.33.37).
    explicit AssistantSources(const std::filesystem::path& projectRoot)
        : scripts(std::make_unique<aegis::assistant::ScriptsFolderReader>(projectRoot)) {}

    // Reads the selected entity from the open scene's World once main() attaches it (DEC-484.1);
    // EmptyGraph stays for code that wants no entity at all.
    SelectionGraph graph;
    NoRuns telemetry;
    NoAssets assets;
    std::unique_ptr<const aegis::assistant::ProjectSourceReader> scripts =
        std::make_unique<NoScripts>();

    [[nodiscard]] aegis::assistant::GroundedSources view() const {
        return {graph, telemetry, assets, *scripts};
    }
};

} // namespace editor::no_project
