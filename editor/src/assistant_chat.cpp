#include "editor/assistant_chat.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace editor {

namespace aa = aegis::assistant;

namespace {

constexpr std::chrono::seconds sourceMeasuringInterval{1};
constexpr std::size_t maximumTitleCharacters = 60;
constexpr std::string_view failedAnswerMessage = "The answer could not be completed.";

[[nodiscard]] std::string chatTitle(const aa::Chat& chat) {
    const auto question = std::find_if(
        chat.messages.begin(), chat.messages.end(),
        [](const aa::ChatMessage& message) { return message.role == aa::MessageRole::Question; });
    if (question == chat.messages.end()) {
        return chat.id;
    }
    std::string title = question->text;
    std::replace(title.begin(), title.end(), '\n', ' ');
    if (title.size() > maximumTitleCharacters) {
        title.resize(maximumTitleCharacters - 3);
        title += "...";
    }
    return title;
}

[[nodiscard]] std::unique_ptr<aa::Chat> emptyChat(const std::string& id) {
    auto chat = std::make_unique<aa::Chat>();
    chat->id = id;
    return chat;
}

} // namespace

bool isBlankMessage(std::string_view message) {
    return std::all_of(message.begin(), message.end(), [](char character) {
        return std::isspace(static_cast<unsigned char>(character)) != 0;
    });
}

EnterKeyAction enterKeyAction(std::string_view draft, bool shiftHeld) {
    if (shiftHeld) {
        return EnterKeyAction::InsertNewline;
    }
    return isBlankMessage(draft) ? EnterKeyAction::Ignore : EnterKeyAction::Send;
}

AssistantChat::AssistantChat(IChatQuestionSender& sender, const IChatLoader& loader,
                             const IContextItemProvider& items, const IContextSizeEstimator& sizes,
                             ChatIdGenerator nextChatId)
    : sender_(sender)
    , loader_(loader)
    , items_(items)
    , sizes_(sizes)
    , nextChatId_(std::move(nextChatId))
    , chat_(emptyChat(nextChatId_())) {
}

AssistantChat::~AssistantChat() {
    if (answer_ != nullptr) {
        answer_->cancel();
    }
}

void AssistantChat::setDraft(std::string draft) {
    draft_ = std::move(draft);
}

bool AssistantChat::canSend() const {
    return !isAnswering() && !awaitingConsent_ && !isBlankMessage(draft_) &&
           !sourceSize_.overLimit();
}

bool AssistantChat::canPreviewRequest() const {
    // The answering thread writes into the chat, which the preview reads.
    return !isAnswering() && !awaitingConsent_ && !isBlankMessage(draft_);
}

RequestPreview
AssistantChat::previewRequest(const std::vector<std::string>& shownCategories) const {
    if (!canPreviewRequest()) {
        return {{}, {}, "There is no question to preview."};
    }
    return sender_.previewRequest(*chat_, {draft_, chips_.items()}, shownCategories);
}

bool AssistantChat::send() {
    measureSources();
    if (!canSend()) {
        return false;
    }
    const aa::GroundedQuestion question{draft_, chips_.items()};
    SendOutcome outcome = sender_.send(*chat_, question);
    if (outcome.deferred) {
        awaitingConsent_ = true;
        lastError_.clear();
        return false;
    }
    return finishSend(std::move(outcome));
}

bool AssistantChat::finishSend(SendOutcome outcome) {
    if (!outcome.succeeded()) {
        lastError_ = std::move(outcome.error);
        return false;
    }
    // The sender appended the question and the Streaming answer before starting it; the answering
    // thread never changes the number of messages.
    answerIndex_ = chat_->messages.empty() ? 0 : chat_->messages.size() - 1;
    answer_ = std::move(outcome.answer);
    stopRequested_ = false;
    draft_.clear();
    lastError_.clear();
    return true;
}

EnterKeyAction AssistantChat::pressEnter(bool shiftHeld) {
    const EnterKeyAction action = enterKeyAction(draft_, shiftHeld);
    switch (action) {
    case EnterKeyAction::Send:
        static_cast<void>(send());
        break;
    case EnterKeyAction::InsertNewline:
        draft_ += '\n';
        break;
    case EnterKeyAction::Ignore:
        break;
    }
    return action;
}

void AssistantChat::stop() {
    if (!canStop()) {
        return;
    }
    stopRequested_ = true;
    answer_->cancel();
}

void AssistantChat::update() {
    if (chips_.contains(ContextChipType::SourceCode) &&
        std::chrono::steady_clock::now() - sourcesMeasuredAt_ >= sourceMeasuringInterval) {
        measureSources();
    }
    if (answer_ != nullptr && answer_->finished()) {
        collectFinishedAnswer();
    }
    if (awaitingConsent_) {
        if (std::optional<SendOutcome> outcome = sender_.takeDeferred(*chat_)) {
            awaitingConsent_ = false;
            static_cast<void>(finishSend(std::move(*outcome)));
        }
    }
}

void AssistantChat::collectFinishedAnswer() {
    const aa::AnswerResult result = answer_->result();
    answer_.reset();
    stopRequested_ = false;
    if (result.state == aa::MessageState::Failed) {
        lastError_ = result.error.empty() ? std::string(failedAnswerMessage) : result.error;
    }
    sender_.answerFinished(result);
}

std::span<const aa::ChatMessage> AssistantChat::settledMessages() const {
    const std::span<const aa::ChatMessage> all(chat_->messages);
    return isAnswering() ? all.first(std::min(answerIndex_, all.size())) : all;
}

void AssistantChat::removeChip(ContextChipId id) {
    setChips(chips_.without(id));
}

std::vector<ContextChipType> AssistantChat::addableChipTypes() const {
    return chips_.unattachedTypes();
}

bool AssistantChat::canAttach(ContextChipType type) const {
    return !chips_.contains(type) && items_.canProvide(type);
}

bool AssistantChat::attach(ContextChipType type) {
    if (chips_.contains(type)) {
        return false;
    }
    std::optional<aa::ContextItem> item = items_.itemFor(type);
    if (!item) {
        return false;
    }
    setChips(chips_.with(std::move(*item), sizes_));
    return true;
}

void AssistantChat::setChips(ContextChipSet chips) {
    chips_ = std::move(chips);
    sourceSize_ = {};
    for (const ContextChip& chip : chips_.chips()) {
        if (const auto* sources = std::get_if<aa::SourceCodeContext>(&chip.item)) {
            sourceSize_.bytes = sizes_.sourceBytes(*sources);
        }
    }
    sourcesMeasuredAt_ = std::chrono::steady_clock::now();
}

void AssistantChat::measureSources() {
    sourcesMeasuredAt_ = std::chrono::steady_clock::now();
    for (const ContextChip& chip : chips_.chips()) {
        const auto* sources = std::get_if<aa::SourceCodeContext>(&chip.item);
        if (sources != nullptr && sizes_.sourceBytes(*sources) != sourceSize_.bytes) {
            setChips(chips_.updated(chip.id, *sources, sizes_));
            return;
        }
    }
}

template <typename Item>
const Item* AssistantChat::chipItem(ContextChipId id) const {
    const std::vector<ContextChip>& chips = chips_.chips();
    const auto chip = std::find_if(chips.begin(), chips.end(),
                                   [id](const ContextChip& each) { return each.id == id; });
    return chip == chips.end() ? nullptr : std::get_if<Item>(&chip->item);
}

std::optional<ContextPreview> AssistantChat::preview(ContextChipId id) const {
    const std::vector<ContextChip>& chips = chips_.chips();
    const auto chip = std::find_if(chips.begin(), chips.end(),
                                   [id](const ContextChip& each) { return each.id == id; });
    return chip == chips.end() ? std::nullopt : sizes_.preview(chip->item);
}

bool AssistantChat::setRunTicks(ContextChipId id, std::optional<aa::TickRange> ticks) {
    if (chipItem<aa::LastRunContext>(id) == nullptr || (ticks && ticks->first > ticks->last)) {
        return false;
    }
    setChips(chips_.updated(id, aa::LastRunContext{ticks}, sizes_));
    return true;
}

std::vector<std::string> AssistantChat::addableScripts(ContextChipId id) const {
    const auto* sources = chipItem<aa::SourceCodeContext>(id);
    if (sources == nullptr) {
        return {};
    }
    std::vector<std::string> scripts = items_.scriptFiles();
    std::erase_if(scripts, [sources](const std::string& path) {
        return std::find(sources->files.begin(), sources->files.end(), path) !=
               sources->files.end();
    });
    return scripts;
}

bool AssistantChat::addScript(ContextChipId id, const std::string& path) {
    const std::vector<std::string> addable = addableScripts(id);
    if (std::find(addable.begin(), addable.end(), path) == addable.end()) {
        return false;
    }
    aa::SourceCodeContext changed = *chipItem<aa::SourceCodeContext>(id);
    changed.files.push_back(path);
    setChips(chips_.updated(id, std::move(changed), sizes_));
    return true;
}

bool AssistantChat::removeScript(ContextChipId id, const std::string& path) {
    const auto* sources = chipItem<aa::SourceCodeContext>(id);
    if (sources == nullptr) {
        return false;
    }
    aa::SourceCodeContext changed = *sources;
    if (std::erase(changed.files, path) == 0) {
        return false;
    }
    setChips(chips_.updated(id, std::move(changed), sizes_));
    return true;
}

aa::SentRequestResult AssistantChat::sentRequest(std::size_t messageIndex) const {
    return loader_.loadSentRequest(chat_->id, messageIndex);
}

void AssistantChat::storeFeedback(aa::ChatFeedback feedback) {
    if (const aa::StoreResult stored = loader_.saveFeedback(chat_->id, feedback);
        !stored.succeeded()) {
        lastError_ = "Could not store your feedback: " + stored.error;
        return;
    }
    feedback_ = std::move(feedback);
}

void AssistantChat::vote(std::size_t messageIndex, aa::AnswerVote vote) {
    const std::span<const aa::ChatMessage> messages = settledMessages();
    if (messageIndex >= messages.size() || messages[messageIndex].role != aa::MessageRole::Answer) {
        return;
    }
    aa::ChatFeedback changed = feedback_;
    if (voteOf(messageIndex) == vote) {
        changed.votes.erase(messageIndex);
    } else {
        changed.votes[messageIndex] = vote;
    }
    storeFeedback(std::move(changed));
}

std::optional<aa::AnswerVote> AssistantChat::voteOf(std::size_t messageIndex) const {
    const auto found = feedback_.votes.find(messageIndex);
    return found == feedback_.votes.end() ? std::nullopt : std::optional(found->second);
}

void AssistantChat::dismissSuggestion(std::size_t messageIndex, std::size_t suggestion) {
    aa::ChatFeedback changed = feedback_;
    changed.dismissedSuggestions.emplace(messageIndex, suggestion);
    storeFeedback(std::move(changed));
}

bool AssistantChat::isDismissed(std::size_t messageIndex, std::size_t suggestion) const {
    return feedback_.dismissedSuggestions.contains({messageIndex, suggestion});
}

void AssistantChat::importEntryPoint(std::string draft,
                                     const std::vector<AssistantContext>& contexts) {
    if (awaitingConsent_) {
        return;
    }
    draft_ = std::move(draft);
    for (const AssistantContext& context : contexts) {
        if (std::optional<aa::ContextItem> item = toContextItem(context)) {
            setChips(chips_.with(std::move(*item), sizes_));
        }
    }
}

void AssistantChat::keepCurrentChatInHistory() {
    if (chat_->messages.empty()) {
        return;
    }
    std::erase_if(history_,
                  [this](const ChatHistoryEntry& entry) { return entry.chatId == chat_->id; });
    history_.insert(history_.begin(), ChatHistoryEntry{chat_->id, chatTitle(*chat_)});
}

bool AssistantChat::newChat() {
    if (!canSwitchChat()) {
        return false;
    }
    keepCurrentChatInHistory();
    chat_ = emptyChat(nextChatId_());
    feedback_ = {};
    lastError_.clear();
    return true;
}

bool AssistantChat::openChat(const std::string& chatId) {
    if (!canSwitchChat()) {
        return false;
    }
    if (chatId == chat_->id) {
        return true;
    }
    aa::LoadResult loaded = loader_.load(chatId);
    if (!loaded.succeeded()) {
        lastError_ = "Could not open the chat: " + loaded.error;
        return false;
    }
    keepCurrentChatInHistory();
    std::erase_if(history_,
                  [&chatId](const ChatHistoryEntry& entry) { return entry.chatId == chatId; });
    chat_ = std::make_unique<aa::Chat>(std::move(*loaded.chat));
    aa::FeedbackResult feedback = loader_.loadFeedback(chatId);
    feedback_ = std::move(feedback.feedback);
    lastError_ =
        feedback.error.empty() ? std::string() : "Could not read your feedback: " + feedback.error;
    return true;
}

} // namespace editor
