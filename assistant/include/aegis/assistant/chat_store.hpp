#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>

#include "aegis/assistant/chat.hpp"
#include "aegis/assistant/chat_feedback.hpp"
#include "aegis/assistant/grounded/sent_request.hpp"

namespace aegis::assistant {

// Supplied by the project layer. It deliberately exposes only the user's local project area, so
// chat persistence cannot accidentally select shared project settings.
class UserProjectPaths {
public:
    virtual ~UserProjectPaths() = default;

    [[nodiscard]] virtual std::filesystem::path userLocalArea() const = 0;
};

struct StoreResult {
    std::string error;

    [[nodiscard]] bool succeeded() const noexcept { return error.empty(); }
};

struct LoadResult {
    std::optional<Chat> chat;
    std::string error;

    [[nodiscard]] bool succeeded() const noexcept { return chat.has_value() && error.empty(); }
};

struct SentRequestResult {
    std::optional<SentRequest> request;
    std::string error;

    [[nodiscard]] bool succeeded() const noexcept { return request.has_value() && error.empty(); }
};

struct FeedbackResult {
    ChatFeedback feedback;
    std::string error;

    [[nodiscard]] bool succeeded() const noexcept { return error.empty(); }
};

// Versioned, atomic chat persistence under <user-local>/assistant/chats. Existing corrupt or
// unsupported files are never overwritten.
class ChatStore {
public:
    explicit ChatStore(const UserProjectPaths& paths)
        : paths_(paths) {}

    [[nodiscard]] StoreResult save(const Chat& chat) const;
    [[nodiscard]] LoadResult load(const std::string& chatId) const;
    [[nodiscard]] std::filesystem::path chatFilePath(const std::string& chatId) const;

    // What the question at `messageIndex` of the chat sent (srs.fr.33.43), one file per question
    // under <chatId>.sent beside the chat file. Saving replaces an earlier record.
    [[nodiscard]] StoreResult saveSentRequest(const std::string& chatId, std::size_t messageIndex,
                                              const SentRequest& request) const;
    [[nodiscard]] SentRequestResult loadSentRequest(const std::string& chatId,
                                                    std::size_t messageIndex) const;
    // Forgets the record of a question that was not sent after all.
    void removeSentRequest(const std::string& chatId, std::size_t messageIndex) const noexcept;

    // The user's votes and dismissed suggestions, in <chatId>.feedback beside the chat file. A
    // chat without marks has no file and loads as empty feedback.
    [[nodiscard]] StoreResult saveFeedback(const std::string& chatId,
                                           const ChatFeedback& feedback) const;
    [[nodiscard]] FeedbackResult loadFeedback(const std::string& chatId) const;

private:
    [[nodiscard]] std::filesystem::path sentRequestPath(const std::string& chatId,
                                                        std::size_t messageIndex) const;

    const UserProjectPaths& paths_;
};

} // namespace aegis::assistant
