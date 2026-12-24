// US-33.4: what a question would send of one data category, and the same question without it.
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "aegis/assistant/grounded/answer_format.hpp"
#include "aegis/assistant/grounded/data_consent.hpp"
#include "aegis/assistant/grounded/diagnosis.hpp"
#include "demo_run.hpp"
#include "grounded_fakes.hpp"

namespace {

using namespace aegis::assistant;

class DataConsentTest : public ::testing::Test {
protected:
    AssembledContext assemble(const GroundedQuestion& question) {
        AssemblyResult result = assembleContext(question, chat, sources.view(), allowAll);
        EXPECT_TRUE(result.succeeded()) << result.error;
        return result.context.value_or(AssembledContext{});
    }

    static std::string document(const AssembledContext& context) {
        return renderContextDocument(context, diagnose(context));
    }

    static std::vector<std::string> descriptions(const CategoryDisclosure& disclosure) {
        std::vector<std::string> all;
        for (const DisclosedItem& item : disclosure.items) {
            all.push_back(item.description);
        }
        return all;
    }

    static bool carries(const AssembledContext& context, std::string_view category) {
        return std::find(context.dataCategories.begin(), context.dataCategories.end(), category) !=
               context.dataCategories.end();
    }

    void addEarlierMessage(std::string text, std::vector<std::string> categories) {
        chat.messages.push_back({MessageRole::Answer,
                                 MessageState::Complete,
                                 MessageContent::Conversation,
                                 std::move(text),
                                 {},
                                 std::move(categories)});
    }

    grounded_test::Sources sources;
    grounded_test::FakePolicy allowAll;
    Chat chat{chatFormatVersion, "chat", {}};
};

TEST_F(DataConsentTest, QuestionWithoutProjectDataDisclosesNothing) {
    const AssembledContext context = assemble({"Why?", {}});
    EXPECT_TRUE(discloseCategory(context, sourceCodeCategory).items.empty());
    EXPECT_TRUE(discloseCategory(context, telemetryCategory).items.empty());
}

TEST_F(DataConsentTest, SourceCodeListsEveryFileNameWithItsSizeAndTheTotal) {
    sources.scripts.files = {{"Scripts/a.cpp", "int a;\n"},
                             {"Scripts/b.cpp", std::string(500, 'b') + "\n"}};
    const AssembledContext context =
        assemble({"q", {SourceCodeContext{{"Scripts/a.cpp", "Scripts/b.cpp"}}}});

    const CategoryDisclosure disclosure = discloseCategory(context, sourceCodeCategory);

    EXPECT_EQ(descriptions(disclosure),
              (std::vector<std::string>{"Scripts/a.cpp", "Scripts/b.cpp"}));
    EXPECT_GE(disclosure.items[0].bytes, std::string("int a;\n").size());
    EXPECT_GT(disclosure.items[1].bytes, 500U);
    EXPECT_EQ(disclosure.totalBytes(), disclosure.items[0].bytes + disclosure.items[1].bytes);
    EXPECT_TRUE(discloseCategory(context, telemetryCategory).items.empty());
}

TEST_F(DataConsentTest, TelemetryListsTheRunItsTickRangeAndOnlyTheDataKindsPresent) {
    RunEvidence run = grounded_test::baseRun();
    run.events = {{41, 30, "UnlockFailedEvent", {}, {}}};
    sources.telemetry.run = run;

    const CategoryDisclosure disclosure =
        discloseCategory(assemble({"q", {LastRunContext{TickRange{10, 60}}}}), telemetryCategory);

    ASSERT_EQ(disclosure.items.size(), 1U);
    EXPECT_EQ(disclosure.items[0].description,
              "Run 7, Start and ticks 10-60: creation records, events");
    EXPECT_GT(disclosure.totalBytes(), 0U);
}

TEST_F(DataConsentTest, EarlierMessagesAreDisclosedAndLeftOutWhole) {
    addEarlierMessage("Tick 41 shows the failure.", {"question", "telemetry"});
    addEarlierMessage("Plain answer.", {"question"});
    const AssembledContext context = assemble({"And now?", {}});

    const CategoryDisclosure disclosure = discloseCategory(context, telemetryCategory);
    ASSERT_EQ(disclosure.items.size(), 1U);
    EXPECT_EQ(disclosure.items[0].description, "1 earlier message of this chat");
    EXPECT_EQ(disclosure.totalBytes(), std::string("Tick 41 shows the failure.").size());

    const AssembledContext denied = withoutCategory(context, telemetryCategory);
    const std::string sent = document(denied);
    EXPECT_EQ(sent.find("Tick 41"), std::string::npos);
    EXPECT_NE(sent.find("[earlier message left out: contains telemetry]"), std::string::npos);
    EXPECT_NE(sent.find("Plain answer."), std::string::npos);
    EXPECT_TRUE(discloseCategory(denied, telemetryCategory).items.empty());
}

TEST_F(DataConsentTest, WithoutSourceCodeNoFileNamePathLineOrContentRemains) {
    sources.scripts.files = {{"Scripts/door.cpp", "bool unlocked = false;\n"}};
    sources.assets.assets = {{"door.cpp", "Scripts/door.cpp", "script", 10, {}, true},
                             {"door.png", "Assets/door.png", "texture", 9, {}, false}};
    sources.graph.slice.nodes = {
        {"s1", GraphNodeKind::System, "DoorSystem", std::nullopt, "Scripts/door.cpp"},
        {"a1", GraphNodeKind::Asset, "door.cpp", std::nullopt, {}},
        {"c1", GraphNodeKind::ComponentType, "Door", std::nullopt, {}}};
    sources.graph.slice.edges = {{"s1", "c1", "writes"}, {"a1", "s1", "defines"}};
    addEarlierMessage("See door.cpp line 3.", {"question", "source-code"});

    const AssembledContext context = assemble(
        {"q",
         {SourceCodeContext{{"Scripts/door.cpp"}}, AssetContext{"Scripts/door.cpp"},
          AssetContext{"Scripts/gone.cpp"}, AssetContext{"Assets/door.png"}, GraphContext{},
          LogEntryContext{{"Error", "Failed in door.cpp:3", std::nullopt, "door.cpp:3", false}}}});
    ASSERT_FALSE(discloseCategory(context, sourceCodeCategory).items.empty());

    const AssembledContext denied = withoutCategory(context, sourceCodeCategory);
    const std::string sent = document(denied);

    EXPECT_EQ(sent.find("door.cpp"), std::string::npos) << sent;
    EXPECT_EQ(sent.find("gone.cpp"), std::string::npos) << sent;
    EXPECT_EQ(sent.find("Scripts/"), std::string::npos) << sent;
    EXPECT_EQ(sent.find("bool unlocked"), std::string::npos) << sent;
    // Everything that is not source code stays.
    EXPECT_NE(sent.find("DoorSystem"), std::string::npos);
    EXPECT_NE(sent.find("edge s1 -writes-> c1"), std::string::npos);
    EXPECT_NE(sent.find("Assets/door.png"), std::string::npos);
    EXPECT_FALSE(carries(denied, sourceCodeCategory));
    EXPECT_TRUE(carries(denied, semanticGraphCategory));
    EXPECT_TRUE(discloseCategory(denied, sourceCodeCategory).items.empty());
}

TEST_F(DataConsentTest, WithoutTelemetryNoRunEventNodeOrEventRelationRemains) {
    sources.telemetry.run = grounded_test::baseRun();
    sources.graph.slice.nodes = {
        {"e1", GraphNodeKind::Entity, "Player", grounded_test::playerFacts(), {}},
        {"e2", GraphNodeKind::Entity, "Door", grounded_test::doorFacts(), {}},
        {"ev", GraphNodeKind::Event, "UnlockFailedEvent", std::nullopt, {}}};
    sources.graph.slice.edges = {{"e1", "e2", "collided with"},
                                 {"e1", "ev", "caused"},
                                 {"e2", "e1", "requires"},
                                 {"e2", "e1", "triggered"}};
    const AssembledContext context =
        assemble({"q",
                  {LastRunContext{}, GraphContext{},
                   LogEntryContext{{"Error", "Door is locked", 41, {}, true}},
                   LogEntryContext{{"Info", "Project opened", std::nullopt, {}, false}}}});
    EXPECT_EQ(descriptions(discloseCategory(context, telemetryCategory)),
              (std::vector<std::string>{
                  "Run 7, Start and ticks 0-120: creation records, entity positions",
                  "Graph: 1 event node, 3 event relations", "Log entry at tick 41"}));

    const AssembledContext denied = withoutCategory(context, telemetryCategory);
    const std::string sent = document(denied);

    EXPECT_EQ(sent.find("RUN 7"), std::string::npos) << sent;
    EXPECT_EQ(sent.find("UnlockFailedEvent"), std::string::npos) << sent;
    EXPECT_EQ(sent.find("collided with"), std::string::npos) << sent;
    EXPECT_EQ(sent.find("triggered"), std::string::npos) << sent;
    EXPECT_EQ(sent.find("Door is locked"), std::string::npos) << sent;
    EXPECT_NE(sent.find("edge e2 -requires-> e1"), std::string::npos);
    EXPECT_NE(sent.find("Project opened"), std::string::npos);
    EXPECT_FALSE(carries(denied, telemetryCategory));
}

TEST_F(DataConsentTest, RemovingOneCategoryLeavesTheOtherUntouched) {
    sources.telemetry.run = grounded_test::baseRun();
    sources.scripts.files = {{"Scripts/door.cpp", "int door;\n"}};
    const AssembledContext context =
        assemble({"q", {SourceCodeContext{{"Scripts/door.cpp"}}, LastRunContext{}}});

    const AssembledContext noSource = withoutCategory(context, sourceCodeCategory);
    EXPECT_TRUE(noSource.evidence.run.has_value());
    EXPECT_TRUE(carries(noSource, telemetryCategory));
    const AssembledContext noTelemetry = withoutCategory(context, telemetryCategory);
    EXPECT_EQ(noTelemetry.evidence.sources.size(), 1U);
    EXPECT_TRUE(carries(noTelemetry, sourceCodeCategory));
}

// A message left out for one category no longer passes on its other categories (srs.fr.33.59).
TEST_F(DataConsentTest, LeftOutMessageTakesItsOtherCategoriesWithIt) {
    addEarlierMessage("door.cpp failed at tick 3", {"question", "source-code", "telemetry"});
    const AssembledContext denied = withoutCategory(assemble({"q", {}}), sourceCodeCategory);
    EXPECT_TRUE(discloseCategory(denied, telemetryCategory).items.empty());
    EXPECT_FALSE(carries(denied, telemetryCategory));
}

TEST_F(DataConsentTest, LogMessageNamingASourceFileCountsAsSourceCode) {
    const AssembledContext context = assemble(
        {"q", {LogEntryContext{{"Error", "Build: door.cpp(12): error", std::nullopt, {}, false}}}});
    EXPECT_TRUE(carries(context, sourceCodeCategory));
    EXPECT_EQ(descriptions(discloseCategory(context, sourceCodeCategory)),
              std::vector<std::string>{"Log entry message: Build: door.cpp(12): error"});
}

TEST(NamesSourceFile, RecognisesFilesAndLinesButNotOrdinaryText) {
    for (const std::string_view text :
         {"Scripts/door", "door.cpp", "at Door.HPP:12", "see door.h", "failed on line 12"}) {
        EXPECT_TRUE(namesSourceFile(text)) << text;
    }
    for (const std::string_view text : {"Door is locked", "Assets/door.png", "v1.2 loaded",
                                        "hello.world", "a deadline 12", ".cpp", "door.history"}) {
        EXPECT_FALSE(namesSourceFile(text)) << text;
    }
}

// srs.fr.33.40: none of the records US-33.6 adds survives when telemetry is denied.
TEST_F(DataConsentTest, WithoutTelemetry_NoSelectedRecordReportFindingOrHeaderRemains) {
    RunEvidence run = grounded_test::baseRun();
    run.reportValues = {{"outcome", "Max ticks"}};
    run.header = {{"seed", "4242"}};
    run.schema = {"component Door"};
    run.events = {{41, 30, "UnlockFailedEvent", {}, {}}};
    run.findings = {{"BF-1", "Stuck", {}, {{7, 60}}, "Player does not move"}};
    sources.telemetry.run = run;
    SelectionContext event;
    event.event = RunEventReference{7, 41, 0};
    SelectionContext finding;
    finding.findingId = "BF-1";
    const AssembledContext context = assemble({"q", {LastRunContext{}, event, finding}});

    EXPECT_EQ(descriptions(discloseCategory(context, telemetryCategory)),
              (std::vector<std::string>{
                  "Run 7, tick 41: event UnlockFailedEvent", "Bug finding BF-1",
                  "Run 7, Start and ticks 0-120: test report, bug findings, recording header, "
                  "recording schema, creation records, events, entity positions"}));

    const AssembledContext denied = withoutCategory(context, telemetryCategory);
    const std::string sent = document(denied);
    for (const std::string_view secret :
         {"BF-1", "Stuck", "UnlockFailedEvent", "4242", "Max ticks", "tick 41", "RUN 7"}) {
        EXPECT_EQ(sent.find(secret), std::string::npos) << secret;
    }
    EXPECT_FALSE(carries(denied, telemetryCategory));
}

// srs.fr.33.50
TEST_F(DataConsentTest, Asset_OnlyAScriptsNameAndPathCountAsSourceCode) {
    sources.assets.assets = {
        {"door.cpp", "Scripts/door.cpp", "Script", 10, {}, true},
        {"door.h.png", "Assets/door.h.png", "Texture", 9, {{"filter", "Point"}}, false},
        {"line 2.png", "Assets/line 2.png", "Texture", 9, {}, false}};

    const AssembledContext image = assemble({"q", {AssetContext{"Assets/door.h.png"}}});
    EXPECT_TRUE(image.dataCategories.empty());
    EXPECT_NE(document(withoutCategory(image, sourceCodeCategory)).find("import filter=\"Point\""),
              std::string::npos);
    EXPECT_TRUE(assemble({"q", {AssetContext{"Assets/line 2.png"}}}).dataCategories.empty());

    const AssembledContext script = assemble({"q", {AssetContext{"Scripts/door.cpp"}}});
    EXPECT_TRUE(carries(script, sourceCodeCategory));
    EXPECT_EQ(document(withoutCategory(script, sourceCodeCategory)).find("door.cpp"),
              std::string::npos);
}

// srs.fr.33.53
TEST_F(DataConsentTest, GraphNodes_CarryTheEdgesBetweenThemAndTheirCategories) {
    sources.graph.slice.nodes = {{"e1", GraphNodeKind::Entity, "Door", std::nullopt, {}},
                                 {"ev", GraphNodeKind::Event, "Unlocked", std::nullopt, {}},
                                 {"s1", GraphNodeKind::System, "Doors", std::nullopt, "door.cpp"},
                                 {"x", GraphNodeKind::Entity, "Other", std::nullopt, {}}};
    sources.graph.slice.edges = {
        {"ev", "e1", "triggered"}, {"s1", "e1", "writes"}, {"e1", "x", "has"}};
    const AssembledContext context = assemble({"q", {GraphNodesContext{{"e1", "ev", "s1"}}}});

    EXPECT_TRUE(carries(context, telemetryCategory));
    EXPECT_TRUE(carries(context, sourceCodeCategory));
    const std::string all = document(context);
    EXPECT_NE(all.find("edge ev -triggered-> e1"), std::string::npos) << all;
    EXPECT_EQ(all.find("Other"), std::string::npos) << all;

    const std::string denied =
        document(withoutCategory(withoutCategory(context, telemetryCategory), sourceCodeCategory));
    EXPECT_EQ(denied.find("triggered"), std::string::npos) << denied;
    EXPECT_EQ(denied.find("Unlocked"), std::string::npos) << denied;
    EXPECT_EQ(denied.find("door.cpp"), std::string::npos) << denied;
    EXPECT_NE(denied.find("edge s1 -writes-> e1"), std::string::npos) << denied;
}

// US-33.8 (srs.fr.33.54): one file name per kind of field that a project or a run fills in.
class FieldClassificationTest : public DataConsentTest {
protected:
    FieldClassificationTest() {
        EntityFacts door = grounded_test::doorFacts();
        door.components = {{"Script file=\"Scripts/f1.cpp\" note=\"a b=c\" speed=2", "See f2.hpp"}};
        sources.graph.entities = {door};
        sources.graph.types = {
            {"Door", "Kept", {"key AssetId \"set by f3.cpp\"", "open Bool"}, {}, {}}};
        RunEvidence run = grounded_test::baseRun();
        run.reportValues = {{"outcome", "Max ticks"}, {"detail", "f4.cpp failed"}};
        run.report = {{DebugFlag::NoCollider, false, "stopped on line 12"}};
        run.findings = {{"BF-1", "Stuck", {}, {{7, 60}}, "f5.cpp does not move it"}};
        run.header = {{"seed", "4242"}, {"scripts", "f6.cpp"}};
        run.schema = {"component Door", "system Doors in f7.cpp"};
        run.events = {{41, 30, "UnlockFailedEvent", {}, {{"cause", "f8.cpp"}, {"item", "Key"}}}};
        run.writes = {{StatePoint::atTick(41), 31, "Doors", {}, "Script.file", "f9.cpp"}};
        run.samples = {{41, {}, "Script.file", "f10.cpp"}, {42, {}, "Script.file", "f10.cpp"}};
        sources.telemetry.run = run;
        event.event = RunEventReference{7, 41, 0};
        finding.findingId = "BF-1";
    }

    GroundedQuestion everything() const {
        return {"What does f0.cpp do?",
                {SelectionContext{{engine::EntityId{2}}, {}, {}}, ComponentTypeContext{"Door"},
                 LastRunContext{}, event, finding}};
    }

    SelectionContext event;
    SelectionContext finding;
};

TEST_F(FieldClassificationTest, SourceNamesInAnyField_AreDisclosedAsSourceCode) {
    const AssembledContext context = assemble(everything());

    EXPECT_TRUE(carries(context, sourceCodeCategory));
    const std::vector<std::string> listed =
        descriptions(discloseCategory(context, sourceCodeCategory));
    for (const std::string_view expected :
         {"Component description: See f2.hpp", "Component field: key AssetId \"set by f3.cpp\"",
          "Test report value: f4.cpp failed", "Test report reason: stopped on line 12",
          "Bug finding description: f5.cpp does not move it", "Recording header value: f6.cpp",
          "Recording schema: system Doors in f7.cpp", "Event data: f8.cpp",
          "Recorded field value: f9.cpp", "Recorded field value: f10.cpp"}) {
        EXPECT_EQ(std::count(listed.begin(), listed.end(), expected), 1) << expected;
    }
    EXPECT_EQ(listed.size(), 11U); // and the component values
}

TEST_F(FieldClassificationTest, WithoutSourceCode_OnlyTheFieldsThatNameItAreRemoved) {
    const AssembledContext denied = withoutCategory(assemble(everything()), sourceCodeCategory);
    const std::string sent = document(denied);

    for (int file = 1; file <= 10; ++file) {
        EXPECT_EQ(sent.find('f' + std::to_string(file) + '.'), std::string::npos) << file << sent;
    }
    EXPECT_EQ(sent.find("line 12"), std::string::npos);
    for (const std::string_view kept :
         {"component Script file=[left out: contains source-code] note=\"a b=c\" speed=2",
          "field open Bool", "outcome=\"Max ticks\"", "seed=\"4242\"", "schema component Door",
          "item=\"Key\"", "bug-finding BF-1 class=\"Stuck\"", "What does f0.cpp do?"}) {
        EXPECT_NE(sent.find(kept), std::string::npos) << kept << '\n' << sent;
    }
    EXPECT_FALSE(carries(denied, sourceCodeCategory));
    EXPECT_TRUE(carries(denied, telemetryCategory));
    EXPECT_TRUE(discloseCategory(denied, sourceCodeCategory).items.empty());
}

TEST_F(FieldClassificationTest, WithoutTelemetry_TheSelectionKeepsItsOtherFields) {
    const std::string sent = document(withoutCategory(assemble(everything()), telemetryCategory));
    EXPECT_NE(sent.find("Scripts/f1.cpp"), std::string::npos);
    for (int file = 4; file <= 10; ++file) {
        EXPECT_EQ(sent.find('f' + std::to_string(file) + '.'), std::string::npos) << file << sent;
    }
}

TEST_F(FieldClassificationTest, ComponentLine_AQuotedPathIsRemovedToItsEnd) {
    EntityFacts door = grounded_test::doorFacts();
    door.components = {{"Script file=\"Scripts/a b=c/secret\" speed=2", ""}};
    sources.graph.entities = {door};
    const AssembledContext denied = withoutCategory(
        assemble({"q", {SelectionContext{{engine::EntityId{2}}, {}, {}}}}), sourceCodeCategory);
    EXPECT_EQ(denied.evidence.entities[0].components[0].values,
              "Script file=[left out: contains source-code] speed=2");
}

TEST_F(FieldClassificationTest, OrdinaryValuesAndNames_AreNeitherCategory) {
    EntityFacts line = grounded_test::doorFacts();
    line.name = "Finish line 2";
    line.components = {{"Text value=\"Go to line 3\" size=1.5", "Shown on line 1"}};
    sources.graph.entities = {line};
    EXPECT_FALSE(carries(assemble({"q", {SelectionContext{{engine::EntityId{2}}, {}, {}}}}),
                         sourceCodeCategory));
}

TEST_F(FieldClassificationTest, SourceCodeNotAllowed_RemovesTheFieldsWithoutRefusingTheItem) {
    allowAll.denied = {std::string(sourceCodeCategory)};
    const AssembledContext context = assemble(everything());
    EXPECT_FALSE(carries(context, sourceCodeCategory));
    EXPECT_EQ(document(context).find("f4.cpp"), std::string::npos);
    EXPECT_NE(document(context).find("Max ticks"), std::string::npos);
}

// srs.fr.33.55
TEST_F(DataConsentTest, LogEntry_WithATickIsTelemetryAndItsMessageMayAlsoBeSource) {
    const AssembledContext context =
        assemble({"q", {LogEntryContext{{"Error", "door.cpp failed", 41, {}, false}}}});
    EXPECT_TRUE(carries(context, sourceCodeCategory));
    EXPECT_TRUE(carries(context, telemetryCategory));

    const std::string noSource = document(withoutCategory(context, sourceCodeCategory));
    EXPECT_EQ(noSource.find("door.cpp"), std::string::npos);
    EXPECT_NE(noSource.find("tick=41"), std::string::npos);
    EXPECT_TRUE(withoutCategory(context, telemetryCategory).evidence.logEntries.empty());
}

// srs.fr.33.56
TEST_F(DataConsentTest, History_AnswerWithTwoCategoriesIsLeftOutWhenEitherIsDenied) {
    addEarlierMessage("See door.cpp at tick 41.", {"question", "source-code", "telemetry"});
    addEarlierMessage("Plain.", {"question"});
    chat.messages[0].citations = {{"source", "secret citation"}};
    const AssembledContext context = assemble({"Is door.cpp wrong at tick 41?", {}});
    EXPECT_EQ(document(context).find("secret citation"), std::string::npos);

    for (const std::string_view category : {sourceCodeCategory, telemetryCategory}) {
        const AssembledContext denied = withoutCategory(context, category);
        ASSERT_EQ(denied.history.size(), 2U);
        EXPECT_EQ(denied.history[0].text, leftOutPlaceholder(category));
        EXPECT_EQ(denied.history[1].text, "Plain.");
        EXPECT_EQ(denied.question, "Is door.cpp wrong at tick 41?");
        EXPECT_TRUE(denied.dataCategories.empty());
    }
}

} // namespace
