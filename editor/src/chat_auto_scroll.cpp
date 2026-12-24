#include "editor/chat_auto_scroll.hpp"

namespace editor {

bool ChatAutoScroll::update(std::string_view chatId, std::size_t questionCount, bool atEnd) {
    const bool otherChat = chatId != chatId_;
    const bool questionSent = questionCount > questionCount_;
    if (otherChat) {
        chatId_ = chatId;
    }
    questionCount_ = questionCount;
    return otherChat || questionSent || atEnd;
}

} // namespace editor
