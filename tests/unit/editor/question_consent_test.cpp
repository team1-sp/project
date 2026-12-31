// US-33.4: service state and data consent in front of every question. Headless; the AI service is
// the fake AgentBridge and the dialog's buttons are the sender's four answers.
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "../assistant/grounded/demo_run.hpp"
#include "../assistant/grounded/grounded_fakes.hpp"
#include "assistant_chat_fakes.hpp"
#include "editor/ai_privacy_settings.hpp"
#include "editor/assistant_chat.hpp"
#include "editor/assistant_chat_services.hpp"
#include "editor/question_consent.hpp"

namespace {

namespace aa = aegis::assistant;
using namespace std::chrono_literals;
using editor::ContextChipType;
using editor::ProjectDataCategory;
using engine::bridge::ServiceFailureKind;

constexpr auto waitLimit = 5s;
constexpr const char* unavailable = "AI service unavailable";

// Answers every health check with `serving` at the next poll.
class InstantRequests final : public editor::IAiServiceRequestRunner {
public:
    void requestHealth(std::uint64_t id, std::string address, std::chrono::milliseconds) override {
        editor::AiServiceResponse response;
        response.requestId = id;
        response.kind = editor::AiServiceRequestKind::Health;
        response.address = std::move(address);
        response.health.status = serving ? engine::bridge::HealthServingStatus::Serving
                                         : engine::bridge::HealthServingStatus::NotServing;
        completed.push_back(std::move(response));
    }
    void requestModels(std::uint64_t, std::string, std::chrono::milliseconds) override {}
    [[nodiscard]] std::vector<editor::AiServiceResponse> takeCompleted() override {
        return std::exchange(completed, {});
    }

    bool serving = true;
    std::vector<editor::AiServiceResponse> completed;
};

// ServiceQuestionSender owns the bridges it makes; this one forwards to the test's fake.
class ForwardingBridge final : public engine::bridge::AgentBridge {
public:
    explicit ForwardingBridge(engine::bridge::AgentBridge& target)
        : target_(target) {}
    [[nodiscard]] engine::bridge::ExchangeResult
    exchange(const engine::bridge::Observation& observation,
             std::chrono::milliseconds timeout) override {
        return target_.exchange(observation, timeout);
    }
    [[nodiscard]] engine::bridge::HealthCheckResult
    checkHealth(std::chrono::milliseconds timeout) override {
        return target_.checkHealth(timeout);
    }
    [[nodiscard]] engine::bridge::ModelListResult
    listModels(std::chrono::milliseconds timeout) override {
        return target_.listModels(timeout);
    }
    [[nodiscard]] std::unique_ptr<engine::bridge::AssistantResponseStream>
    startAssistantResponse(const engine::bridge::AssistantRequest& request,
                           std::chrono::milliseconds timeout) override {
        return target_.startAssistantResponse(request, timeout);
    }

private:
    engine::bridge::AgentBridge& target_;
};

class QuestionConsentTest : public testing::Test {
protected:
    void SetUp() override {
        std::filesystem::remove_all(root);
        editor::AiPrivacySettings defaults;
        defaults.serviceAddress = "localhost:50051";
        defaults.modelIdentifier = "model-a";
        settingsStore = std::make_unique<editor::AiPrivacySettingsStore>(root, defaults);
        settings = std::make_unique<editor::AiPrivacySettingsController>(*settingsStore, requests);
        sources.telemetry.run = grounded_test::baseRun();
        sources.scripts.files = {{"Scripts/door.cpp", "bool unlocked = false;\n"}};
        items.items[ContextChipType::LastRun] = aa::LastRunContext{};
        items.items[ContextChipType::SourceCode] = aa::SourceCodeContext{{"Scripts/door.cpp"}};
        service = std::make_unique<editor::ServiceQuestionSender>(
            chats, settings.get(), sources.view(), [this](std::string address) {
                addresses.push_back(std::move(address));
                return std::make_unique<ForwardingBridge>(bridge);
            });
        consent = std::make_unique<editor::ConsentingQuestionSender>(settings.get(), sources.view(),
                                                                     *service, toasts);
        chat = std::make_unique<editor::AssistantChat>(
            *consent, loader, items, sizes, [this] { return "chat-" + std::to_string(++counter); });
    }

    void TearDown() override {
        chat.reset();
        std::filesystem::remove_all(root);
    }

    void connect() {
        settings->testConnection();
        settings->poll();
        ASSERT_TRUE(consent->isServiceConnected());
    }

    // Connected, with both project-data chips attached and a typed question.
    void askWithBothCategories() {
        connect();
        attachBoth();
        chat->setDraft("Why?");
        EXPECT_FALSE(chat->send());
        EXPECT_TRUE(chat->isAwaitingConsent());
    }

    void attachBoth() {
        ASSERT_TRUE(chat->attach(ContextChipType::LastRun));
        ASSERT_TRUE(chat->attach(ContextChipType::SourceCode));
    }

    void finishAnswer() {
        chat->update();
        const auto deadline = std::chrono::steady_clock::now() + waitLimit;
        while (chat->isAnswering() && std::chrono::steady_clock::now() < deadline) {
            chat->update();
            std::this_thread::sleep_for(1ms);
        }
        ASSERT_FALSE(chat->isAnswering());
    }

    void expectAsks(ProjectDataCategory category) {
        ASSERT_NE(consent->request(), nullptr);
        EXPECT_EQ(consent->request()->category, category);
    }

    void expectNothingSentAndQuestionKept(const std::string& draft, std::size_t chips) {
        EXPECT_TRUE(bridge.requests.empty());
        EXPECT_EQ(chat->draft(), draft);
        EXPECT_EQ(chat->chips().chips().size(), chips);
        EXPECT_TRUE(chat->settledMessages().empty());
        EXPECT_FALSE(chat->isAwaitingConsent());
    }

    void expectUnavailableToasts(std::size_t count) {
        EXPECT_EQ(toasts.takePending(),
                  std::vector<editor::Toast>(count, {editor::ToastKind::Error, unavailable, {}}));
    }

    [[nodiscard]] const std::string& sentDocument() const {
        return bridge.requests.back().semanticGraphStructure;
    }

    static std::filesystem::path testRoot() {
        return std::filesystem::temp_directory_path() /
               ("aegis-us334-" +
                std::string(testing::UnitTest::GetInstance()->current_test_info()->name()));
    }

    std::filesystem::path root = testRoot();
    InstantRequests requests;
    grounded_test::Sources sources;
    grounded_test::FakeBridge bridge;
    std::vector<std::string> addresses;
    grounded_test::FixedUserProjectPaths paths{root};
    aa::ChatStore chats{paths};
    editor::ChatStoreLoader loader{chats};
    chat_test::FakeItems items;
    chat_test::FakeSizes sizes;
    editor::ToastQueue toasts;
    std::unique_ptr<editor::AiPrivacySettingsStore> settingsStore;
    std::unique_ptr<editor::AiPrivacySettingsController> settings;
    std::unique_ptr<editor::ServiceQuestionSender> service;
    std::unique_ptr<editor::ConsentingQuestionSender> consent;
    std::unique_ptr<editor::AssistantChat> chat;
    unsigned int counter = 0;
};

// srs.fr.33.22: Send and Enter.
TEST_F(QuestionConsentTest, OfflineSendAndEnterSendNothingShowTheToastAndKeepTheQuestion) {
    attachBoth();
    chat->setDraft("Why?");
    EXPECT_EQ(consent->sendDisabledReason(), unavailable);

    EXPECT_FALSE(chat->send());
    EXPECT_EQ(chat->pressEnter(false), editor::EnterKeyAction::Send);

    expectNothingSentAndQuestionKept("Why?", 2);
    expectUnavailableToasts(2);
    EXPECT_EQ(consent->request(), nullptr);
}

// srs.fr.33.22: Diagnose Last Run, and Ask about Selection, which only prepares the question.
TEST_F(QuestionConsentTest, OfflineEntryPointsKeepTheirQuestionAndChipsInTheMessageBox) {
    editor::ChatEntryPointSender entryPoints(*chat);
    const std::vector<editor::AssistantContext> lastRun = {
        editor::LastRunContext{{7, 120}, editor::TickRange{0, 120}}};

    entryPoints.sendNewQuestion({"Diagnose the last run.", lastRun});

    expectNothingSentAndQuestionKept("Diagnose the last run.", 1);
    expectUnavailableToasts(1);

    EXPECT_TRUE(consent->reportIfOffline());
    expectUnavailableToasts(1);
    connect();
    EXPECT_FALSE(consent->reportIfOffline());
    expectUnavailableToasts(0);
}

TEST_F(QuestionConsentTest, WithoutAProjectTheServiceIsOffline) {
    editor::ConsentingQuestionSender noProject(nullptr, sources.view(), *service, toasts);
    aa::Chat empty;

    const editor::SendOutcome outcome = noProject.send(empty, {"Why?", {}});

    EXPECT_FALSE(outcome.succeeded());
    EXPECT_FALSE(outcome.deferred);
    EXPECT_EQ(noProject.sendDisabledReason(), unavailable);
    expectUnavailableToasts(1);
}

TEST_F(QuestionConsentTest, ConnectedServiceWithoutAModelRefusesWithTheReason) {
    settings->setAddressDraft("other.example:1");
    ASSERT_TRUE(settings->commitAddressOnFocusLoss());
    settings->poll();
    ASSERT_TRUE(consent->isServiceConnected());
    chat->setDraft("Why?");

    EXPECT_FALSE(chat->send());

    EXPECT_EQ(consent->sendDisabledReason(), "Select a model");
    EXPECT_EQ(chat->lastError(), "Select a model");
    expectNothingSentAndQuestionKept("Why?", 0);
}

TEST_F(QuestionConsentTest, QuestionWithoutProjectDataIsSentWithoutAskingToTheConfiguredService) {
    connect();
    chat->setDraft("What is a tick?");

    EXPECT_TRUE(chat->send()) << chat->lastError();
    finishAnswer();

    ASSERT_EQ(bridge.requests.size(), 1U);
    EXPECT_EQ(bridge.requests[0].modelId, "model-a");
    EXPECT_EQ(addresses, std::vector<std::string>{"localhost:50051"});
    EXPECT_EQ(chat->draft(), "");
}

// srs.fr.33.23, 33.24: one dialog per category, source code first, listing what would be sent.
TEST_F(QuestionConsentTest, AsksForEachCategorySeparatelyAndSendsNothingBeforeBothAnswers) {
    askWithBothCategories();

    ASSERT_NO_FATAL_FAILURE(expectAsks(ProjectDataCategory::SourceCode));
    ASSERT_EQ(consent->request()->disclosure.items.size(), 1U);
    EXPECT_EQ(consent->request()->disclosure.items[0].description, "Scripts/door.cpp");
    chat->update();
    EXPECT_TRUE(chat->isAwaitingConsent());
    EXPECT_FALSE(chat->canSend());
    EXPECT_FALSE(chat->newChat());

    consent->allowOnce();
    ASSERT_NO_FATAL_FAILURE(expectAsks(ProjectDataCategory::Telemetry));
    EXPECT_EQ(consent->request()->disclosure.items.at(0).description,
              "Run 7, Start and ticks 0-120: creation records, entity positions");
    chat->update();
    EXPECT_TRUE(bridge.requests.empty());

    consent->allowOnce();
    EXPECT_EQ(consent->request(), nullptr);
    finishAnswer();
    ASSERT_EQ(bridge.requests.size(), 1U);
    EXPECT_NE(sentDocument().find("bool unlocked"), std::string::npos);
    EXPECT_NE(sentDocument().find("RUN 7"), std::string::npos);
    EXPECT_EQ(chat->draft(), "");
}

// srs.fr.33.25.
TEST_F(QuestionConsentTest, AllowOnceCoversOnlyThisQuestion) {
    askWithBothCategories();
    consent->allowOnce();
    consent->allowOnce();
    finishAnswer();
    EXPECT_FALSE(settings->settings().allowSourceCode);
    EXPECT_FALSE(settings->settings().allowTelemetry);

    chat->setDraft("And now?");
    EXPECT_FALSE(chat->send());
    ASSERT_NO_FATAL_FAILURE(expectAsks(ProjectDataCategory::SourceCode));
    EXPECT_EQ(bridge.requests.size(), 1U);
}

// srs.fr.33.26.
TEST_F(QuestionConsentTest, AlwaysAllowSendsAndTurnsOnOnlyThatCategory) {
    askWithBothCategories();
    consent->alwaysAllow();
    EXPECT_TRUE(settings->settings().allowSourceCode);
    EXPECT_FALSE(settings->settings().allowTelemetry);
    ASSERT_NO_FATAL_FAILURE(expectAsks(ProjectDataCategory::Telemetry));
    consent->allowOnce();
    finishAnswer();
    EXPECT_NE(sentDocument().find("bool unlocked"), std::string::npos);

    chat->setDraft("And now?");
    EXPECT_FALSE(chat->send());
    ASSERT_NO_FATAL_FAILURE(expectAsks(ProjectDataCategory::Telemetry));
}

// srs.fr.33.27.
TEST_F(QuestionConsentTest, DenySendsTheQuestionWithoutThatCategoryAndSaysSoInTheChat) {
    askWithBothCategories();
    consent->allowOnce();
    consent->deny();
    finishAnswer();

    ASSERT_EQ(bridge.requests.size(), 1U);
    EXPECT_EQ(bridge.requests[0].question, "Why?");
    EXPECT_EQ(sentDocument().find("RUN 7"), std::string::npos);
    EXPECT_NE(sentDocument().find("bool unlocked"), std::string::npos);
    EXPECT_EQ(bridge.requests[0].dataCategories,
              (std::vector<std::string>{"source-code", "question"}));
    const std::string answer = chat->settledMessages().back().text;
    EXPECT_EQ(answer.rfind("Note: telemetry was not sent, so this answer may be limited.", 0), 0U)
        << answer;
    EXPECT_FALSE(settings->settings().allowTelemetry);
}

TEST_F(QuestionConsentTest, DenyingBothStillSendsTheTypedQuestion) {
    askWithBothCategories();
    consent->deny();
    ASSERT_NO_FATAL_FAILURE(expectAsks(ProjectDataCategory::Telemetry));
    consent->deny();
    finishAnswer();

    EXPECT_EQ(bridge.requests.at(0).dataCategories, std::vector<std::string>{"question"});
    EXPECT_EQ(sentDocument().find("door.cpp"), std::string::npos);
}

// srs.fr.33.41: an allowed category is sent without asking unless Ask before every send is on.
TEST_F(QuestionConsentTest, AllowedCategoriesAreAskedAboutOnlyWithAskBeforeEverySend) {
    settings->allowAlways(ProjectDataCategory::SourceCode);
    settings->allowAlways(ProjectDataCategory::Telemetry);
    connect();
    attachBoth();
    chat->setDraft("Why?");
    EXPECT_TRUE(chat->send()) << chat->lastError();
    finishAnswer();
    EXPECT_EQ(bridge.requests.size(), 1U);

    settings->setAskBeforeEverySend(true);
    chat->setDraft("Again?");
    EXPECT_FALSE(chat->send());
    ASSERT_NO_FATAL_FAILURE(expectAsks(ProjectDataCategory::SourceCode));
}

// srs.fr.33.42, also after the first category was allowed.
TEST_F(QuestionConsentTest, ClosingTheDialogSendsNothingAndKeepsTheQuestion) {
    askWithBothCategories();
    consent->allowOnce();
    consent->close();
    chat->update();

    expectNothingSentAndQuestionKept("Why?", 2);
    EXPECT_TRUE(chat->lastError().empty());
    EXPECT_TRUE(chat->canSend());
}

// The dialog and the request come from one snapshot: later changes are never sent unseen.
TEST_F(QuestionConsentTest, DataChangedWhileTheDialogIsOpenIsNotSent) {
    askWithBothCategories();
    sources.scripts.files["Scripts/door.cpp"] = "int secretAddedLater;\n";
    consent->allowOnce();
    consent->allowOnce();
    finishAnswer();

    EXPECT_NE(sentDocument().find("bool unlocked"), std::string::npos);
    EXPECT_EQ(sentDocument().find("secretAddedLater"), std::string::npos);
}

TEST_F(QuestionConsentTest, EarlierAnswerThatCarriesTelemetryNeedsConsentAgain) {
    connect();
    ASSERT_TRUE(chat->attach(ContextChipType::LastRun));
    chat->setDraft("Why?");
    EXPECT_FALSE(chat->send());
    consent->allowOnce();
    finishAnswer();
    chat->removeChip(chat->chips().chips().at(0).id);

    chat->setDraft("Thanks. What next?");
    EXPECT_FALSE(chat->send());
    ASSERT_NO_FATAL_FAILURE(expectAsks(ProjectDataCategory::Telemetry));
    EXPECT_EQ(consent->request()->disclosure.items.at(0).description,
              "2 earlier messages of this chat");
    consent->deny();
    finishAnswer();
    EXPECT_NE(sentDocument().find("[earlier message left out: contains telemetry]"),
              std::string::npos);
}

TEST_F(QuestionConsentTest, ServiceThatGoesOfflineDuringTheDialogGetsNothing) {
    askWithBothCategories();
    settings->reportUnreachable("localhost:50051");
    consent->allowOnce();
    consent->allowOnce();
    chat->update();

    expectNothingSentAndQuestionKept("Why?", 2);
    expectUnavailableToasts(1);
}

TEST_F(QuestionConsentTest, EntryPointCannotReplaceAQuestionThatWaitsForConsent) {
    askWithBothCategories();
    editor::ChatEntryPointSender entryPoints(*chat);

    entryPoints.sendNewQuestion({"Diagnose the last run.", {}});

    EXPECT_EQ(chat->draft(), "Why?");
    ASSERT_NO_FATAL_FAILURE(expectAsks(ProjectDataCategory::SourceCode));
}

TEST_F(QuestionConsentTest, EntryPointQuestionIsSentThroughTheSameConsent) {
    connect();
    editor::ChatEntryPointSender entryPoints(*chat);
    entryPoints.sendNewQuestion(
        {"Diagnose the last run.", {editor::LastRunContext{{7, 120}, editor::TickRange{0, 120}}}});
    ASSERT_NO_FATAL_FAILURE(expectAsks(ProjectDataCategory::Telemetry));
    consent->allowOnce();
    finishAnswer();
    EXPECT_EQ(bridge.requests.at(0).question, "Diagnose the last run.");
    EXPECT_EQ(chat->draft(), "");
}

class UnreachableAnswerTest : public QuestionConsentTest,
                              public testing::WithParamInterface<ServiceFailureKind> {};

// srs.fr.33.21.
TEST_P(UnreachableAnswerTest, TakesTheServiceOfflineUntilATestSucceeds) {
    connect();
    bridge.control->result = {engine::bridge::AssistantStreamOutcome::Failed, "no answer",
                              GetParam()};
    chat->setDraft("Why?");
    ASSERT_TRUE(chat->send());
    finishAnswer();

    EXPECT_FALSE(consent->isServiceConnected());
    EXPECT_EQ(chat->lastError(), "no answer");
    expectUnavailableToasts(1);
    connect();
}

INSTANTIATE_TEST_SUITE_P(Kinds, UnreachableAnswerTest,
                         testing::Values(ServiceFailureKind::Unavailable,
                                         ServiceFailureKind::DeadlineExceeded));

TEST_F(QuestionConsentTest, OtherAnswerFailuresLeaveTheServiceConnected) {
    connect();
    bridge.control->result = {engine::bridge::AssistantStreamOutcome::Failed, "bad request",
                              ServiceFailureKind::RemoteStatus};
    chat->setDraft("Why?");
    ASSERT_TRUE(chat->send());
    finishAnswer();

    EXPECT_TRUE(consent->isServiceConnected());
    expectUnavailableToasts(0);
}

// srs.fr.33.47: the preview leaves out what the user has not allowed, and equals what is sent.
TEST_F(QuestionConsentTest, PreviewRequest_IsExactlyWhatDenyThenAllowOnceSends) {
    connect();
    attachBoth();
    chat->setDraft("Why? See Scripts/mine.cpp, line 3, tick 41.");
    const editor::RequestPreview bare = chat->previewRequest({});
    const editor::RequestPreview telemetry = chat->previewRequest({"telemetry"});
    const editor::RequestPreview both = chat->previewRequest({"source-code", "telemetry"});

    EXPECT_EQ(bare.askedCategories, (std::vector<std::string>{"source-code", "telemetry"}));
    EXPECT_EQ(bare.request.document.find("Scripts/door.cpp"), std::string::npos);
    EXPECT_EQ(bare.request.document.find("RUN 7"), std::string::npos);
    // srs.fr.33.44: the typed text stays as typed, whatever it names.
    EXPECT_NE(bare.request.document.find("QUESTION\nWhy? See Scripts/mine.cpp, line 3, tick 41.\n"),
              std::string::npos);
    EXPECT_EQ(bare.request.items.front().description, "Your own text, as you typed it");
    EXPECT_NE(both.request.document.find("Scripts/door.cpp"), std::string::npos);
    EXPECT_TRUE(bridge.requests.empty());
    EXPECT_EQ(consent->request(), nullptr);

    EXPECT_FALSE(chat->send());
    expectAsks(ProjectDataCategory::SourceCode);
    consent->deny();
    consent->allowOnce();
    finishAnswer();

    ASSERT_EQ(bridge.requests.size(), 1U);
    EXPECT_EQ(sentDocument(), telemetry.request.document);
    // Show what was sent shows the same content afterwards.
    const aa::SentRequestResult sent = chat->sentRequest(0);
    ASSERT_TRUE(sent.succeeded()) << sent.error;
    EXPECT_EQ(*sent.request, telemetry.request);
}

TEST_F(QuestionConsentTest, PreviewRequest_IncludesAllowedCategoriesAndWorksOffline) {
    settings->allowAlways(ProjectDataCategory::Telemetry);
    attachBoth();
    EXPECT_FALSE(chat->canPreviewRequest());
    chat->setDraft("Why?");
    ASSERT_TRUE(chat->canPreviewRequest());

    const editor::RequestPreview preview = chat->previewRequest({});

    EXPECT_EQ(preview.askedCategories, std::vector<std::string>{"source-code"});
    EXPECT_NE(preview.request.document.find("RUN 7"), std::string::npos);
    EXPECT_TRUE(toasts.takePending().empty());
}

// srs.fr.33.48
TEST_F(QuestionConsentTest, ReopenedChat_SendsItsEarlierDataOnlyAfterConsent) {
    aa::Chat stored{aa::chatFormatVersion, "stored", {}};
    stored.messages = {{aa::MessageRole::Question,
                        aa::MessageState::Complete,
                        {},
                        "Earlier?",
                        {},
                        {"question", "telemetry"}},
                       {aa::MessageRole::Answer,
                        aa::MessageState::Complete,
                        {},
                        "At tick 41.",
                        {},
                        {"question", "telemetry"}}};
    ASSERT_TRUE(chats.save(stored).succeeded());
    connect();
    ASSERT_TRUE(chat->openChat("stored")) << chat->lastError();
    EXPECT_TRUE(bridge.requests.empty());
    chat->setDraft("And now?");

    EXPECT_FALSE(chat->send());
    expectAsks(ProjectDataCategory::Telemetry);
    EXPECT_TRUE(bridge.requests.empty());
    consent->deny();
    finishAnswer();

    ASSERT_EQ(bridge.requests.size(), 1U);
    EXPECT_EQ(sentDocument().find("At tick 41."), std::string::npos);
    EXPECT_NE(sentDocument().find("[earlier message left out: contains telemetry]"),
              std::string::npos);
}

// srs.fr.33.49
TEST_F(QuestionConsentTest, NewServiceAddress_AsksAgainForACategoryAllowedForTheOldOne) {
    settings->allowAlways(ProjectDataCategory::Telemetry);
    settings->setAddressDraft("localhost:50052");
    ASSERT_TRUE(settings->commitAddressOnFocusLoss());
    settings->poll();
    ASSERT_TRUE(chat->attach(ContextChipType::LastRun));
    chat->setDraft("Why?");

    EXPECT_EQ(chat->previewRequest({}).askedCategories, std::vector<std::string>{"telemetry"});
}

} // namespace
