// US-33.2: typed context chips (srs.fr.33.9, srs.fr.33.10).
#include <cstddef>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "../assistant/grounded/grounded_fakes.hpp"
#include "assistant_chat_fakes.hpp"
#include "editor/assistant_chat_context.hpp"
#include "editor/assistant_chat_services.hpp"
#include "editor/console_model.hpp"
#include "editor/entity_navigation.hpp"
#include "editor/status_bar.hpp"

namespace {

using namespace chat_test;
using editor::ContextChipSet;
using editor::ContextChipType;

struct ExpectedChip {
    ContextChipType type;
    std::string label;
    std::string detail;
    std::string size;
};

TEST(AssistantContextChips, EveryContextTypeBecomesATypedChipWithItsSize) {
    const std::vector<ExpectedChip> expected = {
        {ContextChipType::Selection, "Selection", "2 entities", "100 B"},
        {ContextChipType::LastRun, "Last run", "last 600 ticks", "200 B"},
        {ContextChipType::Graph, "Graph", "whole graph", "300 B"},
        {ContextChipType::GraphNodes, "Graph nodes", "3 nodes", "400 B"},
        {ContextChipType::SourceCode, "Source code", "Scripts/door.lua", "500 B"},
        {ContextChipType::Asset, "Asset", "Sprites/door.png", "600 B"},
        {ContextChipType::LogEntry, "Log entry", "Door is locked", "700 B"},
        {ContextChipType::ComponentType, "Component type", "Door", "800 B"},
    };
    const FakeSizes sizes;
    ContextChipSet chips;
    for (aa::ContextItem item : oneItemOfEveryType()) {
        chips = chips.with(std::move(item), sizes);
    }

    ASSERT_EQ(chips.chips().size(), expected.size());
    std::set<editor::ContextChipId> ids;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const editor::ContextChip& chip = chips.chips()[i];
        SCOPED_TRACE(expected[i].label);
        EXPECT_EQ(chip.type, expected[i].type);
        EXPECT_EQ(chip.label, expected[i].label);
        EXPECT_EQ(chip.detail, expected[i].detail);
        EXPECT_EQ(editor::formatRequestSize(chip.requestBytes), expected[i].size);
        EXPECT_EQ(editor::contextChipTypeOf(chip.item), expected[i].type);
        ids.insert(chip.id);
    }
    EXPECT_EQ(ids.size(), expected.size());
    EXPECT_TRUE(chips.unattachedTypes().empty());
}

TEST(AssistantContextChips, RequestSizesAreFormattedForReading) {
    EXPECT_EQ(editor::formatRequestSize(std::nullopt), "\xE2\x80\x94");
    EXPECT_EQ(editor::formatRequestSize(0), "0 B");
    EXPECT_EQ(editor::formatRequestSize(1023), "1023 B");
    EXPECT_EQ(editor::formatRequestSize(1536), "1.5 KB");
    EXPECT_EQ(editor::formatRequestSize(2U * 1024U * 1024U), "2.0 MB");
}

// Every byte is one unit wide, so the expected texts can be counted.
float byteWidth(const std::string& text) {
    return static_cast<float>(text.size());
}

editor::ContextChip logChip(std::string detail) {
    editor::ContextChip chip;
    chip.label = "Log entry";
    chip.detail = std::move(detail);
    chip.requestBytes = 109;
    return chip;
}

TEST(ContextChipText, TextThatFitsIsShownInFull) {
    const editor::ContextChip chip = logChip("door.cpp");
    const std::string full = "Log entry: door.cpp (109 B)";

    EXPECT_EQ(editor::chipText(chip), full);
    EXPECT_EQ(editor::fittedChipText(chip, byteWidth(full), byteWidth), full);
}

TEST(ContextChipText, LongDetailIsCutToTheWidthAndKeepsLabelAndSize) {
    const editor::ContextChip chip = logChip("/a/long/path/Scripts/door.cpp");

    EXPECT_EQ(editor::fittedChipText(chip, 28.0F, byteWidth), "Log entry: /a/lon... (109 B)");
}

TEST(ContextChipText, CutNeverSplitsACharacter) {
    // Each "\xC5\x9F" is one two-byte character; the width leaves room for three bytes of detail.
    const editor::ContextChip chip = logChip("\xC5\x9F\xC5\x9F\xC5\x9F\xC5\x9F\xC5\x9F");

    EXPECT_EQ(editor::fittedChipText(chip, 25.0F, byteWidth), "Log entry: \xC5\x9F... (109 B)");
}

TEST(ContextChipText, NarrowPanelStillShowsLabelAndSize) {
    EXPECT_EQ(editor::fittedChipText(logChip("door.cpp"), 0.0F, byteWidth),
              "Log entry: ... (109 B)");
}

TEST(AssistantContextChips, DetailsDescribeRangesFocusAndCounts) {
    EXPECT_EQ(editor::contextChipDetail(aa::LastRunContext{aa::TickRange{10, 20}}), "ticks 10-20");
    EXPECT_EQ(editor::contextChipDetail(aa::GraphContext{{engine::EntityId{1}}}),
              "around 1 entity");
    EXPECT_EQ(editor::contextChipDetail(aa::SourceCodeContext{{"Scripts/a.lua", "Scripts/b.lua"}}),
              "2 files");
}

TEST(AssistantContextChips, RemovingAChipKeepsTheOthersAndTheirIds) {
    const FakeSizes sizes;
    const ContextChipSet chips =
        ContextChipSet{}.with(aa::GraphContext{}, sizes).with(aa::AssetContext{"a.png"}, sizes);
    const editor::ContextChipId graphId = chips.chips()[0].id;
    const editor::ContextChipId assetId = chips.chips()[1].id;

    const ContextChipSet remaining = chips.without(graphId);

    EXPECT_EQ(chips.chips().size(), 2U) << "the original set is unchanged";
    ASSERT_EQ(remaining.chips().size(), 1U);
    EXPECT_EQ(remaining.chips()[0].id, assetId);
    EXPECT_EQ(remaining.items().size(), 1U);
    EXPECT_EQ(remaining.without(999).chips().size(), 1U);
}

TEST(AssistantContextChips, ReattachingATypeReplacesItsChipWithANewId) {
    const FakeSizes sizes;
    const ContextChipSet first = ContextChipSet{}.with(aa::AssetContext{"a.png"}, sizes);

    const ContextChipSet second = first.with(aa::AssetContext{"b.png"}, sizes);

    ASSERT_EQ(second.chips().size(), 1U);
    EXPECT_EQ(second.chips()[0].detail, "b.png");
    EXPECT_NE(second.chips()[0].id, first.chips()[0].id);
}

TEST(AssistantContextChips, UnattachedTypesExcludeAttachedOnes) {
    const FakeSizes sizes;
    const ContextChipSet chips = ContextChipSet{}
                                     .with(aa::SelectionContext{}, sizes)
                                     .with(aa::ComponentTypeContext{"Door"}, sizes);

    const std::vector<ContextChipType> unattached = chips.unattachedTypes();

    EXPECT_EQ(unattached.size(), editor::contextChipTypeCount - 2);
    for (const ContextChipType type : unattached) {
        EXPECT_NE(type, ContextChipType::Selection);
        EXPECT_NE(type, ContextChipType::ComponentType);
    }
}

TEST(AssistantContextChips, EntryPointContextsConvertToUs111Items) {
    const auto selection = editor::toContextItem(
        editor::SelectionContext{editor::EntitySelection{engine::EntityId{5}}});
    ASSERT_TRUE(selection.has_value());
    EXPECT_EQ(std::get<aa::SelectionContext>(*selection).entities,
              std::vector<engine::EntityId>{engine::EntityId{5}});

    const auto lastRun = editor::toContextItem(
        editor::LastRunContext{editor::LatestRun{3, 900}, editor::TickRange{301, 900}});
    ASSERT_TRUE(lastRun.has_value());
    EXPECT_EQ(std::get<aa::LastRunContext>(*lastRun).ticks, (aa::TickRange{301, 900}));

    const auto several = editor::toContextItem(editor::SelectionContext{
        editor::EntitySelection{engine::EntityId{5}}, {engine::EntityId{3}, engine::EntityId{5}}});
    EXPECT_EQ(std::get<aa::SelectionContext>(*several).entities.size(), 2U);

    const auto event =
        editor::toContextItem(editor::SelectionContext{editor::EventSelection{7, 41, 2}});
    ASSERT_TRUE(event.has_value());
    EXPECT_EQ(std::get<aa::SelectionContext>(*event).event->tick, 41U);
    EXPECT_EQ(editor::contextChipDetail(*event), "event at tick 41");

    const auto finding =
        editor::toContextItem(editor::SelectionContext{editor::FindingSelection{"f1"}});
    ASSERT_TRUE(finding.has_value());
    EXPECT_EQ(std::get<aa::SelectionContext>(*finding).findingId, "f1");
    EXPECT_EQ(editor::contextChipDetail(*finding), "finding f1");

    EXPECT_FALSE(editor::toContextItem(editor::SelectionContext{}).has_value());
}

} // namespace

namespace {

class OneRun final : public editor::ILatestRunSource {
public:
    [[nodiscard]] std::optional<editor::LatestRun> latestRun() const override { return run; }
    std::optional<editor::LatestRun> run;
};

// Answers every graph query with `slice`.
class FixedGraph final : public aa::SemanticGraphQuery {
public:
    [[nodiscard]] std::optional<aa::EntityFacts> entity(engine::EntityId) const override {
        return std::nullopt;
    }
    [[nodiscard]] aa::GraphSlice neighbourhood(std::span<const engine::EntityId>, unsigned int,
                                               std::size_t) const override {
        return slice;
    }
    [[nodiscard]] aa::GraphSlice nodes(std::span<const std::string>) const override {
        return slice;
    }
    [[nodiscard]] std::optional<aa::ComponentTypeFacts>
    componentType(std::string_view) const override {
        return std::nullopt;
    }

    aa::GraphSlice slice;
};

class FixedTypes final : public editor::IEntityTypeSource {
public:
    [[nodiscard]] editor::EntityTypes
    typesOf(const std::vector<engine::EntityId>& entities) const override {
        return entities.empty() ? editor::EntityTypes{} : types;
    }

    editor::EntityTypes types;
};

TEST(AssistantContextProvider, BuildsItemsFromTheEditorsSelectionRunAndConsole) {
    editor::EntityNavigation selection;
    OneRun runs;
    editor::EditorStatus status;
    editor::ConsoleModel console(status);
    FixedGraph graph;
    grounded_test::FakeScripts scripts;
    FixedTypes types;
    graph.slice.nodes.emplace_back();
    const editor::EditorContextItemProvider provider(selection, runs, console, graph, scripts,
                                                     types);

    EXPECT_FALSE(provider.itemFor(ContextChipType::Selection).has_value());
    EXPECT_FALSE(provider.itemFor(ContextChipType::LastRun).has_value());
    EXPECT_FALSE(provider.itemFor(ContextChipType::LogEntry).has_value());
    EXPECT_TRUE(
        std::get<aa::GraphContext>(*provider.itemFor(ContextChipType::Graph)).focus.empty());
    for (const ContextChipType type : {ContextChipType::GraphNodes, ContextChipType::SourceCode,
                                       ContextChipType::Asset, ContextChipType::ComponentType}) {
        EXPECT_FALSE(provider.itemFor(type).has_value());
    }

    selection.navigateTo(engine::EntityId{4});
    runs.run = editor::LatestRun{2, 120};
    console.write({engine::LogSeverity::Error, "Door is locked", 41, std::nullopt, std::nullopt,
                   std::nullopt});
    console.select(0);

    EXPECT_EQ(
        std::get<aa::SelectionContext>(*provider.itemFor(ContextChipType::Selection)).entities,
        std::vector<engine::EntityId>{engine::EntityId{4}});
    EXPECT_EQ(std::get<aa::GraphContext>(*provider.itemFor(ContextChipType::Graph)).focus,
              std::vector<engine::EntityId>{engine::EntityId{4}});
    EXPECT_TRUE(provider.itemFor(ContextChipType::LastRun).has_value());
    const auto logEntry =
        std::get<aa::LogEntryContext>(*provider.itemFor(ContextChipType::LogEntry));
    EXPECT_EQ(logEntry.entry.message, "Door is locked");
    EXPECT_EQ(logEntry.entry.tick, std::optional<engine::Tick>(41));
    EXPECT_TRUE(logEntry.entry.loggedDuringRun);
}

TEST(AssistantContextProvider, GraphWithoutNodes_CannotBeAttached) {
    editor::EntityNavigation selection;
    const OneRun runs;
    editor::EditorStatus status;
    const editor::ConsoleModel console(status);
    FixedGraph graph;
    grounded_test::FakeScripts scripts;
    FixedTypes types;
    const editor::EditorContextItemProvider provider(selection, runs, console, graph, scripts,
                                                     types);

    EXPECT_FALSE(provider.itemFor(ContextChipType::Graph).has_value());
    selection.navigateTo(engine::EntityId{4});
    EXPECT_FALSE(provider.itemFor(ContextChipType::Graph).has_value());

    graph.slice.nodes.emplace_back();
    EXPECT_TRUE(provider.itemFor(ContextChipType::Graph).has_value());
}

TEST(AssistantContextProvider, SeveralSelectedEntities_AreAllAttached) {
    editor::EntityNavigation selection;
    const OneRun runs;
    editor::EditorStatus status;
    const editor::ConsoleModel console(status);
    FixedGraph graph;
    grounded_test::FakeScripts scripts;
    FixedTypes types;
    graph.slice.nodes.emplace_back();
    const editor::EditorContextItemProvider provider(selection, runs, console, graph, scripts,
                                                     types);
    const std::vector<engine::EntityId> both{engine::EntityId{4}, engine::EntityId{9}};
    selection.selectEntities(both);

    EXPECT_EQ(
        std::get<aa::SelectionContext>(*provider.itemFor(ContextChipType::Selection)).entities,
        both);
    EXPECT_EQ(std::get<aa::GraphContext>(*provider.itemFor(ContextChipType::Graph)).focus, both);
}

TEST(AssistantContextProvider, SourceCode_ListsTheFilesOfTheSelectionsTypesAndNoneWithoutOne) {
    editor::EntityNavigation selection;
    const OneRun runs;
    editor::EditorStatus status;
    const editor::ConsoleModel console(status);
    const FixedGraph graph;
    grounded_test::FakeScripts scripts;
    FixedTypes types;
    types.types.components = {"Door"};
    const editor::EditorContextItemProvider provider(selection, runs, console, graph, scripts,
                                                     types);
    EXPECT_FALSE(provider.canProvide(ContextChipType::SourceCode));
    EXPECT_FALSE(provider.itemFor(ContextChipType::SourceCode).has_value());

    scripts.files = {
        {"Scripts/door.h", "struct Door { static constexpr auto typeName = \"Door\"; };"},
        {"Scripts/other.h", "struct Other {};"}};
    ASSERT_TRUE(provider.canProvide(ContextChipType::SourceCode));
    EXPECT_TRUE(std::get<aa::SourceCodeContext>(*provider.itemFor(ContextChipType::SourceCode))
                    .files.empty());

    selection.navigateTo(engine::EntityId{4});
    EXPECT_EQ(std::get<aa::SourceCodeContext>(*provider.itemFor(ContextChipType::SourceCode)).files,
              std::vector<std::string>{"Scripts/door.h"});

    // Position is not defined in the scripts: only a system that can run on the entity counts.
    scripts.files["Scripts/lock.h"] = "class Lock { void describe(D& d) { d.name(\"Lock\"); } };";
    scripts.files["Scripts/move.h"] = "class Move { void describe(D& d) { d.name(\"Move\"); } };";
    scripts.files["Scripts/fly.h"] = "class Fly { void describe(D& d) { d.name(\"Fly\"); } };";
    types.types.components = {"Door", "Position"};
    types.types.systems = {
        {"Lock", {"Door"}, false}, {"Move", {"Position"}, true}, {"Fly", {"Position"}, false}};
    EXPECT_EQ(std::get<aa::SourceCodeContext>(*provider.itemFor(ContextChipType::SourceCode)).files,
              (std::vector<std::string>{"Scripts/door.h", "Scripts/lock.h", "Scripts/move.h"}));
    scripts.files.erase("Scripts/lock.h");
    scripts.files.erase("Scripts/move.h");
    scripts.files.erase("Scripts/fly.h");
    EXPECT_EQ(provider.scriptFiles(),
              (std::vector<std::string>{"Scripts/door.h", "Scripts/other.h"}));
}

TEST(ContextChipSet, Updated_KeepsTheChipsIdAndRefusesAnotherType) {
    const chat_test::FakeSizes sizes;
    const editor::ContextChipSet chips = editor::ContextChipSet{}.with(aa::LastRunContext{}, sizes);
    const editor::ContextChipId id = chips.chips().front().id;

    const editor::ContextChipSet changed =
        chips.updated(id, aa::LastRunContext{aa::TickRange{5, 9}}, sizes);
    ASSERT_EQ(changed.chips().size(), 1U);
    EXPECT_EQ(changed.chips().front().id, id);
    EXPECT_EQ(changed.chips().front().detail, "ticks 5-9");

    EXPECT_EQ(chips.updated(id, aa::AssetContext{"a.png"}, sizes).chips().front().detail,
              chips.chips().front().detail);
    EXPECT_EQ(chips.updated(id + 1, aa::LastRunContext{aa::TickRange{5, 9}}, sizes)
                  .chips()
                  .front()
                  .detail,
              chips.chips().front().detail);
}

TEST(ContextChipSet, GraphChip_ShowsHowManyNodesWereLeftOut) {
    grounded_test::Sources sources;
    sources.graph.slice.nodes.emplace_back();
    sources.graph.slice.omittedNodes = 12;
    const editor::GroundedContextSizeEstimator sizes(sources.view());

    const editor::ContextChipSet chips = editor::ContextChipSet{}.with(aa::GraphContext{}, sizes);

    EXPECT_EQ(chips.chips().front().detail, "whole graph, 12 nodes left out");
    EXPECT_EQ(sizes.preview(aa::GraphContext{})->omittedNodes, 12U);
}

} // namespace
