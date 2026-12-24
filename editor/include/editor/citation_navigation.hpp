#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

#include "aegis/assistant/chat.hpp"
#include "aegis/assistant/grounded/citations.hpp"
#include "aegis/assistant/grounded/evidence_sources.hpp"
#include "editor/console_model.hpp"
#include "editor/scene_workspace.hpp"

// Where the citation chips of an answer lead (US-33.3, srs.fr.33.13 to 33.16). Window-free; the
// panel draws the chips.
namespace editor {

enum class RunRecording : std::uint8_t { Recorded, NotRecorded, Deleted };

// The recorded runs a state citation can open. The Telemetry panel implements it in its story.
class IRunNavigator {
public:
    virtual ~IRunNavigator() = default;
    [[nodiscard]] virtual RunRecording recordingOf(std::uint32_t runNumber) const = 0;
    // Opens the Telemetry panel on the run with the scrubber at `point`.
    virtual void openRun(std::uint32_t runNumber, aegis::assistant::StatePoint point) = 0;
};

// Until runs are recorded, no run has a recording.
class NoRecordedRuns final : public IRunNavigator {
public:
    [[nodiscard]] RunRecording recordingOf(std::uint32_t) const override {
        return RunRecording::NotRecorded;
    }
    void openRun(std::uint32_t, aegis::assistant::StatePoint) override {}
};

struct CitationChip {
    // "Tick 41", "Start", "Door (ID 2)" or "Scripts/door.cpp:12".
    std::string label;
    std::string tooltip;
    bool enabled = false;

    bool operator==(const CitationChip&) const = default;
};

// Everything passed in must outlive it.
class CitationNavigator {
public:
    CitationNavigator(const aegis::assistant::SemanticGraphQuery& graph,
                      const aegis::assistant::ProjectSourceReader& scripts,
                      std::filesystem::path projectRoot, IRunNavigator& runs,
                      IEntityNavigator& entities, IExternalCodeEditor& codeEditor,
                      ToastQueue& toasts);

    [[nodiscard]] CitationChip chip(const aegis::assistant::Citation& citation) const;
    // The user clicked the chip. A disabled chip does nothing.
    void open(const aegis::assistant::Citation& citation);

private:
    void openCitation(const aegis::assistant::StateCitation& citation);
    void openCitation(const aegis::assistant::EntityCitation& citation);
    void openCitation(const aegis::assistant::SourceCitation& citation);
    // srs.fr.8.21 and srs.fr.33.58.
    [[nodiscard]] bool isCurrentEntity(const aegis::assistant::EntityCitation& citation) const;

    const aegis::assistant::SemanticGraphQuery& graph_;
    const aegis::assistant::ProjectSourceReader& scripts_;
    std::filesystem::path projectRoot_;
    IRunNavigator& runs_;
    IEntityNavigator& entities_;
    IExternalCodeEditor& codeEditor_;
    ToastQueue& toasts_;
};

} // namespace editor
