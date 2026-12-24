// US-33.3: what the citation chips show and where they lead (srs.fr.33.13 to 33.16, 33.58).
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "../assistant/grounded/demo_run.hpp"
#include "../assistant/grounded/grounded_fakes.hpp"
#include "aegis/assistant/grounded/content_hash.hpp"
#include "editor/citation_navigation.hpp"

namespace {

namespace aa = aegis::assistant;

class FakeRuns final : public editor::IRunNavigator {
public:
    [[nodiscard]] editor::RunRecording recordingOf(std::uint32_t) const override { return state; }
    void openRun(std::uint32_t runNumber, aa::StatePoint point) override {
        opened.push_back({runNumber, point});
    }
    editor::RunRecording state = editor::RunRecording::Recorded;
    std::vector<aa::StateCitation> opened;
};

class FakeEntities final : public editor::IEntityNavigator {
public:
    void navigateTo(engine::EntityId entity) override { visited.push_back(entity); }
    std::vector<engine::EntityId> visited;
};

class FakeCodeEditor final : public editor::IExternalCodeEditor {
public:
    bool open(const engine::SourceLocation& source) override {
        opened.push_back(source);
        return starts;
    }
    bool starts = true;
    std::vector<engine::SourceLocation> opened;
};

struct CitationNavigationTest : ::testing::Test {
    CitationNavigationTest() {
        sources.graph.entities = {grounded_test::doorFacts()};
        sources.scripts.files = {{"Scripts/door.cpp", "int door;\n"}};
    }

    void expectToast(const std::string& text) {
        const std::vector<editor::Toast> shown = toasts.takePending();
        ASSERT_EQ(shown.size(), 1U);
        EXPECT_EQ(shown.front().text, text);
    }

    static aa::Citation doorSource() {
        return aa::encodeCitation(
            aa::SourceCitation{"Scripts/door.cpp", 1, aa::contentHash("int door;\n")});
    }

    grounded_test::Sources sources;
    FakeRuns runs;
    FakeEntities entities;
    FakeCodeEditor codeEditor;
    editor::ToastQueue toasts;
    editor::CitationNavigator navigator{sources.graph, sources.scripts, "/project", runs,
                                        entities,      codeEditor,      toasts};
};

TEST_F(CitationNavigationTest, StateCitation_NamesItsTickOrStartAndOpensTheRunThere) {
    const aa::Citation tick = aa::encodeCitation(aa::StateCitation{7, aa::StatePoint::atTick(41)});
    const aa::Citation start = aa::encodeCitation(aa::StateCitation{7, aa::StatePoint::start()});
    EXPECT_EQ(navigator.chip(tick).label, "Tick 41");
    EXPECT_EQ(navigator.chip(start).label, "Start");
    EXPECT_TRUE(navigator.chip(tick).enabled);

    navigator.open(tick);
    navigator.open(start);

    EXPECT_EQ(runs.opened, (std::vector<aa::StateCitation>{{7, aa::StatePoint::atTick(41)},
                                                           {7, aa::StatePoint::start()}}));
}

TEST_F(CitationNavigationTest, StateCitation_WithoutARecordingOrOfADeletedRunIsDisabled) {
    const aa::Citation tick = aa::encodeCitation(aa::StateCitation{7, aa::StatePoint::atTick(41)});
    runs.state = editor::RunRecording::NotRecorded;
    EXPECT_EQ(navigator.chip(tick),
              (editor::CitationChip{"Tick 41", "No telemetry recorded for this run", false}));
    navigator.open(tick);

    runs.state = editor::RunRecording::Deleted;
    EXPECT_EQ(navigator.chip(tick).label, "Tick 41: Run deleted");
    EXPECT_FALSE(navigator.chip(tick).enabled);
    navigator.open(tick);

    EXPECT_TRUE(runs.opened.empty());
}

TEST_F(CitationNavigationTest, EntityCitation_SelectsTheCurrentEntityThatMatches) {
    const aa::RunReference run{7, aa::StatePoint::atTick(41)};
    const aa::Citation door =
        aa::encodeCitation(aa::EntityCitation{grounded_test::doorFacts(), run});
    EXPECT_EQ(navigator.chip(door).label, "Door (ID 2)");

    navigator.open(door);
    EXPECT_EQ(entities.visited, std::vector<engine::EntityId>{engine::EntityId{2}});

    // Renamed since the run: a recorded entity no longer matches, a citation from Edit mode does.
    sources.graph.entities[0].name = "Gate";
    navigator.open(door);
    EXPECT_EQ(entities.visited.size(), 1U);
    expectToast("Door (ID 2) no longer exists");
    navigator.open(aa::encodeCitation(aa::EntityCitation{grounded_test::doorFacts(), {}}));
    EXPECT_EQ(entities.visited.size(), 2U);
}

TEST_F(CitationNavigationTest, EntityCitation_CreatedAtRuntimeNeverMatchesACurrentEntity) {
    const aa::EntityFacts ring = grounded_test::runtimeRingFacts(5);
    sources.graph.entities = {ring};

    navigator.open(aa::encodeCitation(aa::EntityCitation{ring, aa::RunReference{7, {}}}));

    EXPECT_TRUE(entities.visited.empty());
    EXPECT_EQ(toasts.takePending().size(), 1U);
}

TEST_F(CitationNavigationTest, FileCitation_OpensTheFileAtTheLine) {
    EXPECT_EQ(navigator.chip(doorSource()).label, "Scripts/door.cpp:1");

    navigator.open(doorSource());

    ASSERT_EQ(codeEditor.opened.size(), 1U);
    EXPECT_EQ(std::filesystem::path(codeEditor.opened[0].file),
              std::filesystem::path("/project") / "Scripts/door.cpp");
    EXPECT_EQ(codeEditor.opened[0].line, 1U);
    EXPECT_TRUE(toasts.takePending().empty());
}

TEST_F(CitationNavigationTest, FileCitation_OfAChangedFileOpensItAndSaysSo) {
    sources.scripts.files["Scripts/door.cpp"] = "int gate;\n";
    navigator.open(doorSource());
    EXPECT_EQ(codeEditor.opened.size(), 1U);
    expectToast("File changed since this answer");
}

TEST_F(CitationNavigationTest, FileCitation_OfAMissingFileOpensNothingNotEvenANamesake) {
    sources.scripts.files = {{"Scripts/old/door.cpp", "int door;\n"}};
    navigator.open(doorSource());
    EXPECT_TRUE(codeEditor.opened.empty());
    expectToast("File not found: Scripts/door.cpp");
    EXPECT_TRUE(navigator.chip(doorSource()).enabled);
}

TEST_F(CitationNavigationTest, FileCitation_ThatCannotBeOpenedSaysSo) {
    codeEditor.starts = false;
    navigator.open(doorSource());
    expectToast("Could not start the external code editor");
}

TEST_F(CitationNavigationTest, UnreadableCitation_IsShownDisabled) {
    const editor::CitationChip chip = navigator.chip({"state", "nonsense"});
    EXPECT_EQ(chip.label, "state: unreadable citation");
    EXPECT_FALSE(chip.enabled);
    navigator.open({"state", "nonsense"});
    EXPECT_TRUE(runs.opened.empty());
}

} // namespace
