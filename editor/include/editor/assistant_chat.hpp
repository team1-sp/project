#pragma once

#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "aegis/assistant/chat.hpp"
#include "aegis/assistant/chat_store.hpp"
#include "aegis/assistant/grounded/grounded_question.hpp"
#include "aegis/assistant/read_only_assistant.hpp"
#include "editor/assistant_chat_context.hpp"
#include "editor/assistant_entry_points.hpp"

// Window-free chat state of the AI Assistant panel (US-33.2, srs.fr.33.5 to srs.fr.33.12). It
// owns the composer draft, the context chips, the open chat and the History list, and reaches the
// assistant only through the injected sender, so consent and offline rules (US-33.3) can decorate
// sending without this class knowing. Dear ImGui only draws this state.
namespace editor {

// srs.fr.33.5: a message of only whitespace counts as empty.
[[nodiscard]] bool isBlankMessage(std::string_view message);

enum class EnterKeyAction { Send, InsertNewline, Ignore };

// srs.fr.33.5: Enter sends, Shift+Enter inserts a new line, Enter on an empty message does nothing.
[[nodiscard]] EnterKeyAction enterKeyAction(std::string_view draft, bool shiftHeld);

// A running answer. US-11.2's AnswerOperation streams into the chat on another thread; until
// finished() returns true, only the answer message is written, and only by that thread.
class IActiveAnswer {
public:
    virtual ~IActiveAnswer() = default;
    [[nodiscard]] virtual bool finished() const = 0;
    // Forwards to US-11.2's cancellation; safe to call at any time.
    virtual void cancel() noexcept = 0;
    // Valid once finished() returned true.
    [[nodiscard]] virtual aegis::assistant::AnswerResult result() const = 0;
};

struct SendOutcome {
    std::unique_ptr<IActiveAnswer> answer;
    std::string error;
    // The question waits for the user's consent; takeDeferred() returns the final outcome.
    bool deferred = false;

    [[nodiscard]] bool succeeded() const noexcept { return answer != nullptr && error.empty(); }
};

// The request a question would send now (srs.fr.33.47).
struct RequestPreview {
    // As Show what was sent shows it afterwards.
    aegis::assistant::SentRequest request;
    // The categories in the question that the user is asked about on Send. The request leaves them
    // out, unless the preview was asked to show them.
    std::vector<std::string> askedCategories;
    // Why the question cannot be sent; `request` is then empty.
    std::string error;
};

// The panel's only sending seam. On success the implementation has appended the question and a
// Streaming answer to `chat`; on error the chat is unchanged.
class IChatQuestionSender {
public:
    virtual ~IChatQuestionSender() = default;
    [[nodiscard]] virtual SendOutcome send(aegis::assistant::Chat& chat,
                                           const aegis::assistant::GroundedQuestion& question) = 0;

    // Assembles `question` as send() does, and sends nothing. `shownCategories` are shown as if the
    // user had already allowed them; that allows nothing.
    [[nodiscard]] virtual RequestPreview
    previewRequest(const aegis::assistant::Chat& chat,
                   const aegis::assistant::GroundedQuestion& question,
                   const std::vector<std::string>& shownCategories) const {
        static_cast<void>(chat);
        static_cast<void>(question);
        static_cast<void>(shownCategories);
        return {{}, {}, "This question cannot be previewed."};
    }

    // The final outcome of a deferred send, once the user has decided. An outcome with neither an
    // answer nor an error means that nothing was sent and the user already knows why.
    [[nodiscard]] virtual std::optional<SendOutcome> takeDeferred(aegis::assistant::Chat& chat) {
        static_cast<void>(chat);
        return std::nullopt;
    }
    // Called once with the result of every answer this sender started.
    virtual void answerFinished(const aegis::assistant::AnswerResult& result) {
        static_cast<void>(result);
    }
};

// Reads a saved chat back and keeps the user's marks on it (US-11.2's ChatStore in production).
class IChatLoader {
public:
    virtual ~IChatLoader() = default;
    [[nodiscard]] virtual aegis::assistant::LoadResult load(const std::string& chatId) const = 0;
    // What the question at `messageIndex` sent (srs.fr.33.43).
    [[nodiscard]] virtual aegis::assistant::SentRequestResult
    loadSentRequest(const std::string& chatId, std::size_t messageIndex) const {
        static_cast<void>(chatId);
        static_cast<void>(messageIndex);
        return {{}, "no record of what this question sent was kept"};
    }
    // The user's votes and dismissed suggestions, kept in the user's local area.
    [[nodiscard]] virtual aegis::assistant::FeedbackResult
    loadFeedback(const std::string& chatId) const {
        static_cast<void>(chatId);
        return {};
    }
    [[nodiscard]] virtual aegis::assistant::StoreResult
    saveFeedback(const std::string& chatId, const aegis::assistant::ChatFeedback& feedback) const {
        static_cast<void>(chatId);
        static_cast<void>(feedback);
        return {};
    }
};

struct ChatHistoryEntry {
    std::string chatId;
    // The chat's first question, shortened.
    std::string title;

    bool operator==(const ChatHistoryEntry&) const = default;
};

// srs.fr.33.38: the attached source files together.
struct SourceSize {
    std::size_t bytes = 0;

    [[nodiscard]] bool overLimit() const noexcept {
        return bytes > aegis::assistant::maximumSourceBytes;
    }
};

class AssistantChat {
public:
    // Returns a new id accepted by ChatStore ([A-Za-z0-9_-]+), unique within the project.
    using ChatIdGenerator = std::function<std::string()>;

    AssistantChat(IChatQuestionSender& sender, const IChatLoader& loader,
                  const IContextItemProvider& items, const IContextSizeEstimator& sizes,
                  ChatIdGenerator nextChatId);

    AssistantChat(const AssistantChat&) = delete;
    AssistantChat& operator=(const AssistantChat&) = delete;
    AssistantChat(AssistantChat&&) = delete;
    AssistantChat& operator=(AssistantChat&&) = delete;
    // Cancels a running answer and waits for it to end.
    ~AssistantChat();

    // Composer.
    [[nodiscard]] const std::string& draft() const noexcept { return draft_; }
    void setDraft(std::string draft);
    // srs.fr.33.6: false while the message is empty, an answer is running, the question waits for
    // consent or the attached source files are too large (srs.fr.33.38). Whether the AI service can
    // take it is the sender's decision (US-33.4).
    [[nodiscard]] bool canSend() const;
    // srs.fr.33.6. On success the draft is cleared and the chips are kept for the next question; on
    // a rejected send the draft, chips and chat are unchanged and lastError() says why.
    bool send();
    // srs.fr.33.47: whether there is a question to preview. The service may be offline.
    [[nodiscard]] bool canPreviewRequest() const;
    // The exact request Send would send now; see IChatQuestionSender::previewRequest().
    [[nodiscard]] RequestPreview
    previewRequest(const std::vector<std::string>& shownCategories) const;
    // srs.fr.33.5. Returns what the key did.
    EnterKeyAction pressEnter(bool shiftHeld);
    // The last rejection or answer failure; cleared by the next successful send.
    [[nodiscard]] const std::string& lastError() const noexcept { return lastError_; }

    // The sent question waits for the AI data consent dialog (US-33.4). Until it is decided the
    // draft and chips stay, and the chat cannot be switched.
    [[nodiscard]] bool isAwaitingConsent() const noexcept { return awaitingConsent_; }

    // Answer progress (srs.fr.33.7, srs.fr.33.8).
    [[nodiscard]] bool isAnswering() const noexcept { return answer_ != nullptr; }
    [[nodiscard]] bool canStop() const noexcept { return isAnswering() && !stopRequested_; }
    // Cancels the running answer once; the part received so far stays, marked Stopped.
    void stop();
    // Call once per frame: collects a finished answer and the outcome of a decided consent, and
    // measures the attached source files again about once a second.
    void update();

    // The messages the panel may draw now: every message, except the answer still being written by
    // the answering thread.
    [[nodiscard]] std::span<const aegis::assistant::ChatMessage> settledMessages() const;
    [[nodiscard]] const std::string& currentChatId() const noexcept { return chat_->id; }

    // Context chips (srs.fr.33.9, srs.fr.33.10).
    [[nodiscard]] const ContextChipSet& chips() const noexcept { return chips_; }
    void removeChip(ContextChipId id);
    [[nodiscard]] std::vector<ContextChipType> addableChipTypes() const;
    [[nodiscard]] bool canAttach(ContextChipType type) const;
    bool attach(ContextChipType type);
    // The exact content the chip adds to the request (srs.fr.33.39).
    [[nodiscard]] std::optional<ContextPreview> preview(ContextChipId id) const;
    // srs.fr.33.35: limits a Last run chip's events and samples to `ticks`, or to the default last
    // 600 ticks. A range that ends before it starts is refused.
    bool setRunTicks(ContextChipId id, std::optional<aegis::assistant::TickRange> ticks);
    // srs.fr.33.37: the files of a Source code chip. Only scripts of the project can be added.
    [[nodiscard]] std::vector<std::string> addableScripts(ContextChipId id) const;
    bool addScript(ContextChipId id, const std::string& path);
    bool removeScript(ContextChipId id, const std::string& path);
    [[nodiscard]] SourceSize sourceSize() const noexcept { return sourceSize_; }
    // Reads the sizes of the attached files again, since the user edits them in another program.
    void measureSources();
    // Takes the draft and contexts a US-33.1 entry point (Ask about selection) prepared. Ignored
    // while a question waits for consent, which it would replace.
    void importEntryPoint(std::string draft, const std::vector<AssistantContext>& contexts);

    // What the question at `messageIndex` of settledMessages() sent (srs.fr.33.43).
    [[nodiscard]] aegis::assistant::SentRequestResult sentRequest(std::size_t messageIndex) const;

    // srs.fr.33.20: votes on the answer at `messageIndex`, or takes the same vote back. Nothing is
    // sent anywhere. If the vote cannot be stored, it is not shown either and lastError() says why.
    void vote(std::size_t messageIndex, aegis::assistant::AnswerVote vote);
    [[nodiscard]] std::optional<aegis::assistant::AnswerVote>
    voteOf(std::size_t messageIndex) const;
    // srs.fr.33.18: hides a suggestion card for good. `suggestion` counts within the answer.
    void dismissSuggestion(std::size_t messageIndex, std::size_t suggestion);
    [[nodiscard]] bool isDismissed(std::size_t messageIndex, std::size_t suggestion) const;

    // Chats (srs.fr.33.11, srs.fr.33.12). Switching waits until no answer is running.
    [[nodiscard]] bool canSwitchChat() const noexcept {
        return !isAnswering() && !awaitingConsent_;
    }
    bool newChat();
    // Earlier chats, most recent first; the open chat is not listed.
    [[nodiscard]] const std::vector<ChatHistoryEntry>& history() const noexcept { return history_; }
    bool openChat(const std::string& chatId);

private:
    bool finishSend(SendOutcome outcome);
    void collectFinishedAnswer();
    void keepCurrentChatInHistory();
    void setChips(ContextChipSet chips);
    void storeFeedback(aegis::assistant::ChatFeedback feedback);
    template <typename Item>
    [[nodiscard]] const Item* chipItem(ContextChipId id) const;

    IChatQuestionSender& sender_;
    const IChatLoader& loader_;
    const IContextItemProvider& items_;
    const IContextSizeEstimator& sizes_;
    ChatIdGenerator nextChatId_;

    // Heap-owned so its address stays fixed while an answer writes into it.
    std::unique_ptr<aegis::assistant::Chat> chat_;
    std::string draft_;
    ContextChipSet chips_;
    aegis::assistant::ChatFeedback feedback_;
    SourceSize sourceSize_;
    std::chrono::steady_clock::time_point sourcesMeasuredAt_;
    std::vector<ChatHistoryEntry> history_;
    std::unique_ptr<IActiveAnswer> answer_;
    std::size_t answerIndex_ = 0;
    bool stopRequested_ = false;
    bool awaitingConsent_ = false;
    std::string lastError_;
};

} // namespace editor
