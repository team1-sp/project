// When the AI Assistant's message list follows its newest content, driven without a window.
#include <gtest/gtest.h>

#include "editor/chat_auto_scroll.hpp"

namespace {

TEST(ChatAutoScrollTest, Update_AtTheEnd_FollowsNewContent) {
    editor::ChatAutoScroll scroll;
    static_cast<void>(scroll.update("chat-1", 1, true));

    EXPECT_TRUE(scroll.update("chat-1", 1, true));
}

TEST(ChatAutoScrollTest, Update_ScrolledUp_StaysWhereTheUserReads) {
    editor::ChatAutoScroll scroll;
    static_cast<void>(scroll.update("chat-1", 1, true));

    EXPECT_FALSE(scroll.update("chat-1", 1, false));
}

TEST(ChatAutoScrollTest, Update_QuestionSentWhileScrolledUp_ScrollsOnce) {
    editor::ChatAutoScroll scroll;
    static_cast<void>(scroll.update("chat-1", 1, true));
    static_cast<void>(scroll.update("chat-1", 1, false));

    EXPECT_TRUE(scroll.update("chat-1", 2, false));
    EXPECT_FALSE(scroll.update("chat-1", 2, false));
}

TEST(ChatAutoScrollTest, Update_OtherChatOpened_ScrollsOnce) {
    editor::ChatAutoScroll scroll;
    static_cast<void>(scroll.update("chat-1", 3, true));

    EXPECT_TRUE(scroll.update("chat-2", 1, false));
    EXPECT_FALSE(scroll.update("chat-2", 1, false));
}

} // namespace
