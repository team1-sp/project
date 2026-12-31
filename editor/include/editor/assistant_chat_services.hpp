#pragma once

#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "aegis/assistant/chat_store.hpp"
#include "aegis/assistant/grounded/context_assembly.hpp"
#include "aegis/assistant/grounded/evidence_sources.hpp"
#include "aegis/assistant/grounded/grounded_assistant.hpp"
#include "aegis/assistant/read_only_assistant.hpp"
#include "editor/ai_privacy_settings.hpp"
#include "editor/assistant_chat.hpp"
#include "editor/assistant_chat_context.hpp"
#include "editor/console_model.hpp"
#include "editor/question_consent.hpp"
#include "editor/selection.hpp"
#include "editor/selection_graph.hpp"
#include "engine/bridge/agent_bridge.hpp"

// Production implementations of the AssistantChat seams. They use only the public interfaces of
// US-11.1 (GroundedAssistant), US-11.2 (AnswerOperation, ChatStore) and US-33.1 (selection and
// latest-run sources); nothing here contacts an AI service except through AgentBridge.
namespace editor {

struct GroundedAnswerSettings {
    std::string modelId;
    std::chrono::milliseconds timeout{std::chrono::seconds(60)};
};

// Asks through US-11.1's GroundedAssistant::ask() and runs the returned US-11.2 AnswerOperation on
// its own thread. Cancelling calls AnswerOperation::cancel(). `bridge` may be null while no AI
// service is configured; every send is then rejected with the assistant's reason.
class GroundedChatQuestionSender final : public IChatQuestionSender {
public:
    GroundedChatQuestionSender(aegis::assistant::ChatStore& store,
                               engine::bridge::AgentBridge* bridge,
                               aegis::assistant::GroundedSources sources,
                               const aegis::assistant::DataTransmissionPolicy& policy,
                               GroundedAnswerSettings settings);

    [[nodiscard]] SendOutcome send(aegis::assistant::Chat& chat,
                                   const aegis::assistant::GroundedQuestion& question) override;
    // Sends an already assembled context without reading the sources again (US-33.4).
    [[nodiscard]] SendOutcome sendAssembled(aegis::assistant::Chat& chat,
                                            aegis::assistant::AssembledContext context);

private:
    [[nodiscard]] aegis::assistant::GroundedAssistant assistantFor(aegis::assistant::Chat& chat);

    aegis::assistant::ChatStore& store_;
    engine::bridge::AgentBridge* bridge_;
    aegis::assistant::GroundedSources sources_;
    const aegis::assistant::DataTransmissionPolicy& policy_;
    GroundedAnswerSettings settings_;
};

// Sends approved questions to the Service address and Model of the project's AI settings as they
// are when the question is sent (US-33.4). `settings` is null while no project is open.
class ServiceQuestionSender final : public IApprovedQuestionSender {
public:
    using BridgeFactory = AgentBridgeRequestRunner::BridgeFactory;

    ServiceQuestionSender(aegis::assistant::ChatStore& store,
                          const AiPrivacySettingsController* settings,
                          aegis::assistant::GroundedSources sources, BridgeFactory bridgeFactory);

    [[nodiscard]] SendOutcome
    sendApproved(aegis::assistant::Chat& chat, aegis::assistant::AssembledContext context,
                 const aegis::assistant::DataTransmissionPolicy& policy) override;

private:
    aegis::assistant::ChatStore& store_;
    const AiPrivacySettingsController* settings_;
    aegis::assistant::GroundedSources sources_;
    BridgeFactory bridgeFactory_;
    // Kept while its answer runs; the chat runs one answer at a time.
    std::unique_ptr<engine::bridge::AgentBridge> bridge_;
};

class ChatStoreLoader final : public IChatLoader {
public:
    explicit ChatStoreLoader(const aegis::assistant::ChatStore& store)
        : store_(store) {}

    [[nodiscard]] aegis::assistant::LoadResult load(const std::string& chatId) const override;
    [[nodiscard]] aegis::assistant::SentRequestResult
    loadSentRequest(const std::string& chatId, std::size_t messageIndex) const override;
    [[nodiscard]] aegis::assistant::FeedbackResult
    loadFeedback(const std::string& chatId) const override {
        return store_.loadFeedback(chatId);
    }
    [[nodiscard]] aegis::assistant::StoreResult
    saveFeedback(const std::string& chatId,
                 const aegis::assistant::ChatFeedback& feedback) const override {
        return store_.saveFeedback(chatId, feedback);
    }

private:
    const aegis::assistant::ChatStore& store_;
};

// Measures and previews an item as the text its evidence adds to US-11.1's context document. It
// reads only the const sources and contacts no AI service; measuring is not sending, so it
// ignores the data-sharing policy.
class GroundedContextSizeEstimator final : public IContextSizeEstimator {
public:
    explicit GroundedContextSizeEstimator(aegis::assistant::GroundedSources sources);

    [[nodiscard]] std::optional<std::size_t>
    requestBytes(const aegis::assistant::ContextItem& item) const override;
    [[nodiscard]] std::optional<ContextPreview>
    preview(const aegis::assistant::ContextItem& item) const override;
    [[nodiscard]] std::size_t
    sourceBytes(const aegis::assistant::SourceCodeContext& item) const override;

private:
    aegis::assistant::GroundedSources sources_;
};

// Builds items from the Editor's state. Selection and Graph come from the current entity
// selection, Last run from the latest run, Log entry from the Console's selected entry. Graph is
// offered only when the Semantic Graph has nodes for it, so not before EP-10 fills it. Source code
// lists the scripts that define the selected entities' types (srs.fr.33.37) and is offered when the
// project has scripts. Graph nodes, Asset and Component type have no Editor selection yet (their
// panels belong to later stories), so they return nothing.
class EditorContextItemProvider final : public IContextItemProvider {
public:
    EditorContextItemProvider(const ISelectionSource& selection, const ILatestRunSource& latestRun,
                              const ConsoleModel& console,
                              const aegis::assistant::SemanticGraphQuery& graph,
                              const aegis::assistant::ProjectSourceReader& scripts,
                              const IEntityTypeSource& types);

    [[nodiscard]] std::optional<aegis::assistant::ContextItem>
    itemFor(ContextChipType type) const override;
    [[nodiscard]] bool canProvide(ContextChipType type) const override;
    [[nodiscard]] std::vector<std::string> scriptFiles() const override;

private:
    const ISelectionSource& selection_;
    const ILatestRunSource& latestRun_;
    const ConsoleModel& console_;
    const aegis::assistant::SemanticGraphQuery& graph_;
    const aegis::assistant::ProjectSourceReader& scripts_;
    const IEntityTypeSource& types_;
};

// "chat-<milliseconds since epoch>-<counter>", accepted by ChatStore.
[[nodiscard]] std::string makeChatId(std::chrono::system_clock::time_point now,
                                     unsigned int counter);

} // namespace editor
