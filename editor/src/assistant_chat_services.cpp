#include "editor/assistant_chat_services.hpp"

#include <algorithm>
#include <atomic>
#include <memory>
#include <thread>
#include <utility>

#include "aegis/assistant/grounded/answer_format.hpp"
#include "aegis/assistant/grounded/script_definitions.hpp"

namespace editor {

namespace aa = aegis::assistant;

namespace {

constexpr const char* measuringQuestion = "?";

// Runs one US-11.2 AnswerOperation on its own thread. AnswerOperation::run() blocks until the
// stream ends; cancel() is thread-safe and keeps the received text, marking it Stopped.
class ThreadedAnswer final : public IActiveAnswer {
public:
    explicit ThreadedAnswer(std::unique_ptr<aa::AnswerOperation> operation)
        : operation_(std::move(operation))
        , worker_([this] {
            result_ = operation_->run();
            finished_.store(true, std::memory_order_release);
        }) {}

    ThreadedAnswer(const ThreadedAnswer&) = delete;
    ThreadedAnswer& operator=(const ThreadedAnswer&) = delete;
    ThreadedAnswer(ThreadedAnswer&&) = delete;
    ThreadedAnswer& operator=(ThreadedAnswer&&) = delete;

    ~ThreadedAnswer() override {
        operation_->cancel();
        worker_.join();
    }

    [[nodiscard]] bool finished() const override {
        return finished_.load(std::memory_order_acquire);
    }

    void cancel() noexcept override { operation_->cancel(); }

    [[nodiscard]] aa::AnswerResult result() const override {
        if (!finished()) {
            return {aa::MessageState::Streaming, {}};
        }
        return result_;
    }

private:
    std::unique_ptr<aa::AnswerOperation> operation_;
    aa::AnswerResult result_;
    std::atomic_bool finished_ = false;
    // Last member: it starts after everything it uses is constructed.
    std::thread worker_;
};

// Measuring is not sending: the estimator only assembles the context document.
class MeasureEverything final : public aa::DataTransmissionPolicy {
public:
    [[nodiscard]] bool allows(std::string_view) const override { return true; }
};

// The item alone, without a question or earlier messages.
[[nodiscard]] aa::AssemblyResult assembleAlone(const aa::ContextItem& item,
                                               const aa::GroundedSources& sources) {
    return aa::assembleContext({measuringQuestion, {item}}, aa::Chat{}, sources,
                               MeasureEverything{});
}

// srs.fr.33.37: the scripts that define the entities' component types, and the systems that work
// on them: those that use such a script-defined type or can run on the entity. Sharing only an
// engine type such as Position is not enough, since most systems do.
[[nodiscard]] std::vector<std::string> defaultScripts(const aa::ProjectSourceReader& scripts,
                                                      const EntityTypes& types) {
    std::vector<std::string> defined;
    for (const std::string& component : types.components) {
        if (!aa::scriptsDefining(scripts, std::vector{component}, {}).empty()) {
            defined.push_back(component);
        }
    }
    std::vector<std::string> systems;
    for (const SystemUse& use : types.systems) {
        const bool usesDefined = std::any_of(
            use.components.begin(), use.components.end(), [&defined](const std::string& name) {
                return std::find(defined.begin(), defined.end(), name) != defined.end();
            });
        if (usesDefined || use.canRunOnEntity) {
            systems.push_back(use.system);
        }
    }
    return aa::scriptsDefining(scripts, defined, systems);
}

[[nodiscard]] SendOutcome runAnswer(aa::StartAnswerResult started) {
    if (!started.succeeded()) {
        return {nullptr, started.error.empty() ? "The question could not be sent." : started.error};
    }
    return {std::make_unique<ThreadedAnswer>(std::move(started.operation)), {}};
}

} // namespace

GroundedChatQuestionSender::GroundedChatQuestionSender(aa::ChatStore& store,
                                                       engine::bridge::AgentBridge* bridge,
                                                       aa::GroundedSources sources,
                                                       const aa::DataTransmissionPolicy& policy,
                                                       GroundedAnswerSettings settings)
    : store_(store)
    , bridge_(bridge)
    , sources_(sources)
    , policy_(policy)
    , settings_(std::move(settings)) {
}

aa::GroundedAssistant GroundedChatQuestionSender::assistantFor(aa::Chat& chat) {
    return {chat, store_, bridge_, sources_, policy_, settings_.modelId, settings_.timeout};
}

SendOutcome GroundedChatQuestionSender::send(aa::Chat& chat, const aa::GroundedQuestion& question) {
    return runAnswer(assistantFor(chat).ask(question));
}

SendOutcome GroundedChatQuestionSender::sendAssembled(aa::Chat& chat,
                                                      aa::AssembledContext context) {
    return runAnswer(assistantFor(chat).askAssembled(std::move(context)));
}

ServiceQuestionSender::ServiceQuestionSender(aa::ChatStore& store,
                                             const AiPrivacySettingsController* settings,
                                             aa::GroundedSources sources,
                                             BridgeFactory bridgeFactory)
    : store_(store)
    , settings_(settings)
    , sources_(sources)
    , bridgeFactory_(std::move(bridgeFactory)) {
}

SendOutcome ServiceQuestionSender::sendApproved(aa::Chat& chat, aa::AssembledContext context,
                                                const aa::DataTransmissionPolicy& policy) {
    if (settings_ == nullptr) {
        return {nullptr, "No project is open."};
    }
    const AiPrivacySettings& settings = settings_->settings();
    bridge_ = bridgeFactory_(settings.serviceAddress);
    GroundedChatQuestionSender sender(store_, bridge_.get(), sources_, policy,
                                      GroundedAnswerSettings{settings.modelIdentifier});
    return sender.sendAssembled(chat, std::move(context));
}

aa::LoadResult ChatStoreLoader::load(const std::string& chatId) const {
    return store_.load(chatId);
}

aa::SentRequestResult ChatStoreLoader::loadSentRequest(const std::string& chatId,
                                                       std::size_t messageIndex) const {
    return store_.loadSentRequest(chatId, messageIndex);
}

GroundedContextSizeEstimator::GroundedContextSizeEstimator(aa::GroundedSources sources)
    : sources_(sources) {
}

std::optional<std::size_t>
GroundedContextSizeEstimator::requestBytes(const aa::ContextItem& item) const {
    const aa::AssemblyResult assembled = assembleAlone(item, sources_);
    if (!assembled.succeeded()) {
        return std::nullopt;
    }
    return aa::renderEvidence(assembled.context->evidence).size();
}

std::optional<ContextPreview>
GroundedContextSizeEstimator::preview(const aa::ContextItem& item) const {
    ContextPreview preview;
    aa::AssemblyResult assembled = assembleAlone(item, sources_);
    if (!assembled.succeeded()) {
        preview.error = std::move(assembled.error);
        return preview;
    }
    aa::AssembledContext& context = *assembled.context;
    preview.text = aa::renderEvidence(context.evidence);
    preview.dataCategories = std::move(context.dataCategories);
    preview.unavailable = std::move(context.unavailable);
    for (const aa::GraphSlice& graph : context.evidence.graphs) {
        preview.omittedNodes += graph.omittedNodes;
    }
    if (context.evidence.run) {
        preview.ticks = context.evidence.run->includedTicks;
    }
    return preview;
}

std::size_t GroundedContextSizeEstimator::sourceBytes(const aa::SourceCodeContext& item) const {
    std::size_t total = 0;
    for (const std::string& path : item.files) {
        total += sources_.scripts.scriptBytes(path).value_or(0);
    }
    return total;
}

EditorContextItemProvider::EditorContextItemProvider(const ISelectionSource& selection,
                                                     const ILatestRunSource& latestRun,
                                                     const ConsoleModel& console,
                                                     const aa::SemanticGraphQuery& graph,
                                                     const aa::ProjectSourceReader& scripts,
                                                     const IEntityTypeSource& types)
    : selection_(selection)
    , latestRun_(latestRun)
    , console_(console)
    , graph_(graph)
    , scripts_(scripts)
    , types_(types) {
}

std::optional<aa::ContextItem> EditorContextItemProvider::itemFor(ContextChipType type) const {
    switch (type) {
    case ContextChipType::Selection:
        return selectionContextItem(selection_.currentSelection(), selection_.currentEntities());
    case ContextChipType::LastRun:
        if (!latestRun_.latestRun()) {
            return std::nullopt;
        }
        return aa::LastRunContext{};
    case ContextChipType::Graph: {
        aa::GraphContext graph{selection_.currentEntities()};
        // One node is enough to know that there is something to attach.
        if (graph_.neighbourhood(graph.focus, 0, 1).nodes.empty()) {
            return std::nullopt;
        }
        return graph;
    }
    case ContextChipType::LogEntry: {
        const engine::LogEntry* entry = console_.selectedEntry();
        if (entry == nullptr) {
            return std::nullopt;
        }
        return aa::LogEntryContext{
            aa::LogEntryFacts{engine::logSeverityName(entry->severity), entry->message, entry->tick,
                              entry->stackTrace.value_or(std::string()), entry->tick.has_value()}};
    }
    case ContextChipType::SourceCode: {
        if (scripts_.listScripts().empty()) {
            return std::nullopt;
        }
        return aa::SourceCodeContext{
            defaultScripts(scripts_, types_.typesOf(selection_.currentEntities()))};
    }
    case ContextChipType::GraphNodes:
    case ContextChipType::Asset:
    case ContextChipType::ComponentType:
        return std::nullopt;
    }
    return std::nullopt;
}

bool EditorContextItemProvider::canProvide(ContextChipType type) const {
    // The default files need every script read; the menu only asks whether there are any.
    return type == ContextChipType::SourceCode ? !scripts_.listScripts().empty()
                                               : itemFor(type).has_value();
}

std::vector<std::string> EditorContextItemProvider::scriptFiles() const {
    return scripts_.listScripts();
}

std::string makeChatId(std::chrono::system_clock::time_point now, unsigned int counter) {
    const auto milliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    return "chat-" + std::to_string(milliseconds) + '-' + std::to_string(counter);
}

} // namespace editor
