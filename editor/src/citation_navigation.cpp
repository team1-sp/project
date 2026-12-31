#include "editor/citation_navigation.hpp"

#include <optional>
#include <utility>
#include <variant>

#include "aegis/assistant/grounded/content_hash.hpp"

namespace editor {

namespace aa = aegis::assistant;

namespace {

[[nodiscard]] std::string entityLabel(const aa::EntityFacts& entity) {
    return entity.name + " (ID " + std::to_string(static_cast<std::uint64_t>(entity.id)) + ')';
}

[[nodiscard]] CitationChip stateChip(const aa::StateCitation& citation, RunRecording recording) {
    CitationChip chip;
    chip.label =
        citation.point.isStart() ? "Start" : "Tick " + std::to_string(*citation.point.tick());
    switch (recording) {
    case RunRecording::Recorded:
        chip.tooltip = "Open run " + std::to_string(citation.runNumber) + " in the Telemetry panel";
        chip.enabled = true;
        break;
    case RunRecording::NotRecorded:
        chip.tooltip = "No telemetry recorded for this run";
        break;
    case RunRecording::Deleted:
        chip.label += ": Run deleted";
        chip.tooltip = "Run " + std::to_string(citation.runNumber) + " was deleted";
        break;
    }
    return chip;
}

} // namespace

CitationNavigator::CitationNavigator(const aa::SemanticGraphQuery& graph,
                                     const aa::ProjectSourceReader& scripts,
                                     std::filesystem::path projectRoot, IRunNavigator& runs,
                                     IEntityNavigator& entities, IExternalCodeEditor& codeEditor,
                                     ToastQueue& toasts)
    : graph_(graph)
    , scripts_(scripts)
    , projectRoot_(std::move(projectRoot))
    , runs_(runs)
    , entities_(entities)
    , codeEditor_(codeEditor)
    , toasts_(toasts) {
}

CitationChip CitationNavigator::chip(const aa::Citation& citation) const {
    const aa::DecodedCitation decoded = aa::decodeCitation(citation);
    if (!decoded.succeeded()) {
        return {citation.kind + ": unreadable citation", decoded.error, false};
    }
    if (const auto* state = std::get_if<aa::StateCitation>(&*decoded.citation)) {
        return stateChip(*state, runs_.recordingOf(state->runNumber));
    }
    if (const auto* entity = std::get_if<aa::EntityCitation>(&*decoded.citation)) {
        return {entityLabel(entity->entity), "Select " + aa::describeCitation(*entity), true};
    }
    const std::string label = aa::describeCitation(*decoded.citation);
    return {label, "Open in the code editor", true};
}

void CitationNavigator::open(const aa::Citation& citation) {
    if (const aa::DecodedCitation decoded = aa::decodeCitation(citation); decoded.succeeded()) {
        std::visit([this](const auto& value) { openCitation(value); }, *decoded.citation);
    }
}

void CitationNavigator::openCitation(const aa::StateCitation& citation) {
    if (runs_.recordingOf(citation.runNumber) == RunRecording::Recorded) {
        runs_.openRun(citation.runNumber, citation.point);
    }
}

bool CitationNavigator::isCurrentEntity(const aa::EntityCitation& citation) const {
    if (citation.entity.createdAtRuntime) {
        return false;
    }
    const std::optional<aa::EntityFacts> current = graph_.entity(citation.entity.id);
    // Without a run the citation is from Edit mode, where the ID alone names the entity
    // (srs.fr.35.20).
    return current && (!citation.run || current->sameIdentity(citation.entity));
}

void CitationNavigator::openCitation(const aa::EntityCitation& citation) {
    if (isCurrentEntity(citation)) {
        entities_.navigateTo(citation.entity.id);
        return;
    }
    toasts_.push({ToastKind::Info, entityLabel(citation.entity) + " no longer exists", {}});
}

void CitationNavigator::openCitation(const aa::SourceCitation& citation) {
    // Only the exact cited path is looked up, so a file of the same name elsewhere is never opened.
    if (!scripts_.scriptBytes(citation.file)) {
        toasts_.push({ToastKind::Error, "File not found: " + citation.file, {}});
        return;
    }
    const std::filesystem::path file = projectRoot_ / std::filesystem::path(citation.file);
    if (!codeEditor_.open({file.string(), citation.line})) {
        toasts_.push({ToastKind::Error, "Could not start the external code editor", {}});
        return;
    }
    // A file that has grown too large to read has changed too.
    const std::optional<std::string> content = scripts_.readScript(citation.file);
    if (!content || aa::contentHash(*content) != citation.contentHash) {
        toasts_.push({ToastKind::Info, "File changed since this answer", {}});
    }
}

} // namespace editor
