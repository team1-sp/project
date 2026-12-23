#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace editor {

// Decides when the AI Assistant's message list scrolls to its end: after a question is sent, after
// another chat is opened, and when content is added while the user is at the end. A user who
// scrolled up to read earlier messages is left there. Window-free; the panel does the scrolling.
class ChatAutoScroll {
public:
    // Call once per drawn frame. `questionCount` counts the questions shown in the chat `chatId`;
    // `atEnd` tells whether the list was scrolled to its end before this frame's content. Returns
    // whether to scroll to the end.
    [[nodiscard]] bool update(std::string_view chatId, std::size_t questionCount, bool atEnd);

private:
    std::string chatId_;
    std::size_t questionCount_ = 0;
};

} // namespace editor
