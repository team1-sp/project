#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "aegis/assistant/grounded/grounded_question.hpp"
#include "editor/assistant_entry_points.hpp"
#include "editor/selection.hpp"

// Context chips of the AI Assistant panel (US-33.2, srs.fr.33.9 and srs.fr.33.10). A chip wraps
// one of US-11.1's typed context items, so the chip list is exactly what the next question
// carries. No Dear ImGui here; the panel only draws this state.
namespace editor {

// One value per alternative of aegis::assistant::ContextItem, in the same order.
enum class ContextChipType : std::uint8_t {
    Selection,
    LastRun,
    Graph,
    GraphNodes,
    SourceCode,
    Asset,
    LogEntry,
    ComponentType,
};

inline constexpr std::size_t contextChipTypeCount = 8;
static_assert(std::variant_size_v<aegis::assistant::ContextItem> == contextChipTypeCount,
              "every US-11.1 context item needs a chip type");

inline constexpr std::array<ContextChipType, contextChipTypeCount> allContextChipTypes = {
    ContextChipType::Selection,  ContextChipType::LastRun,       ContextChipType::Graph,
    ContextChipType::GraphNodes, ContextChipType::SourceCode,    ContextChipType::Asset,
    ContextChipType::LogEntry,   ContextChipType::ComponentType,
};

// "Selection", "Last run", "Graph", "Graph nodes", "Source code", "Asset", "Log entry" or
// "Component type".
[[nodiscard]] std::string_view contextChipTypeLabel(ContextChipType type);
[[nodiscard]] ContextChipType contextChipTypeOf(const aegis::assistant::ContextItem& item);
// What the item names, e.g. "2 entities", "ticks 0-599" or "Scripts/door.lua".
[[nodiscard]] std::string contextChipDetail(const aegis::assistant::ContextItem& item);
// "—" when unknown, otherwise "512 B", "1.5 KB" or "2.0 MB".
[[nodiscard]] std::string formatRequestSize(std::optional<std::size_t> bytes);

using ContextChipId = std::uint64_t;

struct ContextChip {
    // Stable for the chip's lifetime and never reused within a chip set.
    ContextChipId id = 0;
    ContextChipType type = ContextChipType::Selection;
    std::string label;
    std::string detail;
    // Bytes this item adds to the request; empty when it could not be measured.
    std::optional<std::size_t> requestBytes;
    // Graph nodes the 500-node limit cut off (srs.fr.33.36); `detail` names them too.
    std::size_t omittedNodes = 0;
    aegis::assistant::ContextItem item;
};

// "Log entry: Scripts/door.cpp (109 B)".
[[nodiscard]] std::string chipText(const ContextChip& chip);
// chipText() with the detail cut at a character boundary and "..." added so that it is at most
// `availableWidth` wide. The label and the size always stay. `widthOf` measures a text.
[[nodiscard]] std::string fittedChipText(const ContextChip& chip, float availableWidth,
                                         const std::function<float(const std::string&)>& widthOf);

// The exact content an item adds to the request (srs.fr.33.39).
struct ContextPreview {
    std::string text;
    std::vector<std::string> dataCategories;
    // What the item asks for but the project does not have.
    std::vector<std::string> unavailable;
    std::size_t omittedNodes = 0;
    // The ticks of a Last run item, also when it uses the default range.
    std::optional<aegis::assistant::TickRange> ticks;
    // Why the item cannot be sent; `text` is then empty.
    std::string error;
};

// Measures how many bytes an item adds to the request without contacting the AI service.
class IContextSizeEstimator {
public:
    virtual ~IContextSizeEstimator() = default;
    [[nodiscard]] virtual std::optional<std::size_t>
    requestBytes(const aegis::assistant::ContextItem& item) const = 0;
    [[nodiscard]] virtual std::optional<ContextPreview>
    preview(const aegis::assistant::ContextItem& item) const {
        static_cast<void>(item);
        return std::nullopt;
    }
    // srs.fr.33.38: the size of the attached files together, also above the limit.
    [[nodiscard]] virtual std::size_t
    sourceBytes(const aegis::assistant::SourceCodeContext& item) const {
        static_cast<void>(item);
        return 0;
    }
};

// Builds the item a chip type attaches from the Editor's current state (selection, latest run,
// Console entry...). Returns nothing when the Editor has nothing of that type to attach.
class IContextItemProvider {
public:
    virtual ~IContextItemProvider() = default;
    [[nodiscard]] virtual std::optional<aegis::assistant::ContextItem>
    itemFor(ContextChipType type) const = 0;
    // Whether itemFor() has an item; asked every frame while the + menu is open.
    [[nodiscard]] virtual bool canProvide(ContextChipType type) const {
        return itemFor(type).has_value();
    }
    // The scripts the user can add to a Source code chip (srs.fr.33.37).
    [[nodiscard]] virtual std::vector<std::string> scriptFiles() const { return {}; }
};

// An immutable list of at most one chip per type. Every change returns a new set.
class ContextChipSet {
public:
    [[nodiscard]] const std::vector<ContextChip>& chips() const noexcept { return chips_; }
    [[nodiscard]] bool empty() const noexcept { return chips_.empty(); }
    [[nodiscard]] bool contains(ContextChipType type) const;
    // srs.fr.33.10: the types the + control lists.
    [[nodiscard]] std::vector<ContextChipType> unattachedTypes() const;
    // Attaches `item`, replacing a chip of the same type. The new chip gets a fresh id.
    [[nodiscard]] ContextChipSet with(aegis::assistant::ContextItem item,
                                      const IContextSizeEstimator& sizes) const;
    // Replaces the item of chip `id`, which keeps its id and place. Unknown ids and an item of
    // another type leave the set unchanged.
    [[nodiscard]] ContextChipSet updated(ContextChipId id, aegis::assistant::ContextItem item,
                                         const IContextSizeEstimator& sizes) const;
    // srs.fr.33.9: removes the chip from the next question. Unknown ids leave the set unchanged.
    [[nodiscard]] ContextChipSet without(ContextChipId id) const;
    // The items the next question carries, in chip order.
    [[nodiscard]] std::vector<aegis::assistant::ContextItem> items() const;

private:
    std::vector<ContextChip> chips_;
    ContextChipId nextId_ = 1;
};

// Converts a context attached by a US-33.1 entry point into US-11.1's item. An empty selection
// converts to nothing.
[[nodiscard]] std::optional<aegis::assistant::ContextItem>
toContextItem(const AssistantContext& context);
[[nodiscard]] std::optional<aegis::assistant::ContextItem>
selectionContextItem(const EditorSelection& selection,
                     const std::vector<engine::EntityId>& entities);

} // namespace editor
