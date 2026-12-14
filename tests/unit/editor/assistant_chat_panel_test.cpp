// The AI Assistant panel's message box (srs.fr.33.5, srs.fr.33.6), typed into through a Dear ImGui
// context without a window or renderer.
#include <string>

#include <gtest/gtest.h>
#include <imgui.h>

#include "assistant_chat_fakes.hpp"
#include "assistant_chat_panel.hpp"
#include "editor/assistant_chat.hpp"

namespace {

using namespace chat_test;

class AssistantChatPanelTest : public testing::Test {
protected:
    AssistantChatPanelTest()
        : context_(ImGui::CreateContext()) {
        ImGui::SetCurrentContext(context_);
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(400.0F, 600.0F);
        io.DeltaTime = 1.0F / 60.0F;
        io.IniFilename = nullptr;
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        io.Fonts->AddFontDefaultVector();
        frame(true); // puts the keyboard focus in the message box
        frames(3);
    }
    ~AssistantChatPanelTest() override { ImGui::DestroyContext(context_); }

    void frame(bool focusMessageBox = false) {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(0.0F, 0.0F));
        ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
        ImGui::Begin("AI Assistant");
        panel.draw(focusMessageBox, {true, {}});
        ImGui::End();
        ImGui::Render();
    }
    void frames(int count) {
        for (int i = 0; i < count; ++i) {
            frame();
        }
    }
    void type(const char* text) {
        ImGui::GetIO().AddInputCharactersUTF8(text);
        frames(3);
    }
    void press(ImGuiKey key) {
        ImGui::GetIO().AddKeyEvent(key, true);
        frames(2);
        ImGui::GetIO().AddKeyEvent(key, false);
        frames(3);
    }

    FakeSender sender;
    FakeLoader loader;
    FakeItems items;
    FakeSizes sizes;
    editor::AssistantChat chat{sender, loader, items, sizes, [] { return std::string("chat-1"); }};
    editor::AssistantChatPanel panel{chat};

private:
    ImGuiContext* context_;
};

TEST_F(AssistantChatPanelTest, Enter_SendsTheQuestionAndEmptiesTheBox) {
    type("Why is the door locked?");
    ASSERT_EQ(chat.draft(), "Why is the door locked?");

    press(ImGuiKey_Enter);

    ASSERT_EQ(sender.questions.size(), 1U);
    EXPECT_EQ(sender.questions[0].text, "Why is the door locked?");
    EXPECT_EQ(chat.draft(), "");
}

TEST_F(AssistantChatPanelTest, TypingAfterEnter_StartsANewQuestion) {
    type("First");
    press(ImGuiKey_Enter);

    type("Second");

    EXPECT_EQ(chat.draft(), "Second");
}

TEST_F(AssistantChatPanelTest, Enter_RejectedSendKeepsTheText) {
    sender.rejection = "offline";
    type("Why?");

    press(ImGuiKey_Enter);

    EXPECT_EQ(chat.draft(), "Why?");
    type(" Again");
    EXPECT_EQ(chat.draft(), "Why? Again");
}

TEST_F(AssistantChatPanelTest, DraftChangedWhileTheBoxIsEdited_ReplacesTheText) {
    type("Old");

    chat.setDraft("New");
    frames(2);
    type("er");

    EXPECT_EQ(chat.draft(), "Newer");
}

} // namespace
