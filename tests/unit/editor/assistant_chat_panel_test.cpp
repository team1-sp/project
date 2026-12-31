// The AI Assistant panel's message box (srs.fr.33.5, srs.fr.33.6), typed into through a Dear ImGui
// context without a window or renderer.
#include <string>

#include <gtest/gtest.h>
#include <imgui.h>
#include <imgui_internal.h>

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
        drawWindow(focusMessageBox);
        ImGui::Render();
    }
    void drawWindow(bool focusMessageBox) {
        ImGui::SetNextWindowPos(ImVec2(0.0F, 0.0F));
        ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
        ImGui::Begin("AI Assistant");
        panel.draw(focusMessageBox, {true, {}});
        ImGui::End();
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

    // Everything the next frame writes, popups included.
    std::string drawnText() {
        std::string text;
        ImGui::NewFrame();
        ImGui::LogToBuffer();
        drawWindow(false);
        text = context_->LogBuffer.c_str();
        ImGui::LogFinish();
        ImGui::Render();
        return text;
    }
    // Presses the item `label` of the window `window`.
    void activate(const char* window, const char* label) {
        const ImGuiWindow* found = ImGui::FindWindowByName(window);
        ASSERT_NE(found, nullptr);
        ImGui::ActivateItemByID(ImHashStr(label, 0, found->ID));
        frames(3);
    }
    // Presses the item `label` that is drawn after PushID(id) in the window `window`.
    void activate(const char* window, int id, const char* label) {
        const ImGuiWindow* found = ImGui::FindWindowByName(window);
        ASSERT_NE(found, nullptr);
        ImGui::ActivateItemByID(ImHashStr(label, 0, ImHashData(&id, sizeof id, found->ID)));
        frames(3);
    }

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

// srs.fr.33.38
TEST_F(AssistantChatPanelTest,
       SourceFilesOverTheLimit_ShowTheSizeAndTheLimitAndKeepEnterFromSending) {
    items.items[editor::ContextChipType::SourceCode] = aa::SourceCodeContext{{"Scripts/a.cpp"}};
    sizes.bytesPerSourceFile = 300U * 1024U;
    ASSERT_TRUE(chat.attach(editor::ContextChipType::SourceCode));
    type("Why?");

    press(ImGuiKey_Enter);

    EXPECT_TRUE(sender.questions.empty());
    EXPECT_NE(drawnText().find("Source code: 300.0 KB attached, the limit is 200.0 KB."),
              std::string::npos);
}

// srs.fr.33.39
TEST_F(AssistantChatPanelTest, ClickingAChip_ShowsTheContentItAdds) {
    items.items[editor::ContextChipType::Asset] = aa::AssetContext{"Assets/door.png"};
    ASSERT_TRUE(chat.attach(editor::ContextChipType::Asset));
    frames(2);
    EXPECT_EQ(drawnText().find("It adds exactly this to the request:"), std::string::npos);

    activate("AI Assistant", static_cast<int>(chat.chips().chips().front().id), "###Preview");

    EXPECT_NE(drawnText().find("It adds exactly this to the request:"), std::string::npos);
}

TEST_F(AssistantChatPanelTest, ClickingALastRunChip_OffersItsTickRange) {
    items.items[editor::ContextChipType::LastRun] = aa::LastRunContext{};
    ASSERT_TRUE(chat.attach(editor::ContextChipType::LastRun));
    frames(2);

    activate("AI Assistant", static_cast<int>(chat.chips().chips().front().id), "###Preview");

    const std::string text = drawnText();
    EXPECT_NE(text.find("Events and samples of ticks"), std::string::npos) << text;
    EXPECT_NE(text.find("301"), std::string::npos) << text;
    EXPECT_NE(text.find("900"), std::string::npos) << text;
}

TEST_F(AssistantChatPanelTest, ClickingASourceCodeChip_ListsItsFiles) {
    items.items[editor::ContextChipType::SourceCode] =
        aa::SourceCodeContext{{"Scripts/a.cpp", "Scripts/b.cpp"}};
    ASSERT_TRUE(chat.attach(editor::ContextChipType::SourceCode));
    frames(2);

    activate("AI Assistant", static_cast<int>(chat.chips().chips().front().id), "###Preview");

    const std::string text = drawnText();
    EXPECT_NE(text.find("Scripts/a.cpp"), std::string::npos) << text;
    EXPECT_NE(text.find("Scripts/b.cpp"), std::string::npos) << text;
    EXPECT_NE(text.find("Add a file from Scripts"), std::string::npos) << text;
}

// srs.fr.33.43
TEST_F(AssistantChatPanelTest, ShowWhatWasSent_ListsTheItemsAndTheirSizes) {
    loader.sent[0] = {{{"Your question", 4}, {"Source code: Scripts/door.cpp", 2048}}, "Why?"};
    type("Why?");
    press(ImGuiKey_Enter);
    const ImGuiWindow* messages = nullptr;
    for (const ImGuiWindow* window : ImGui::GetCurrentContext()->Windows) {
        if (std::string(window->Name).find("##AssistantMessages") != std::string::npos) {
            messages = window;
        }
    }
    ASSERT_NE(messages, nullptr);

    activate(messages->Name, 0, "Show what was sent");

    const std::string text = drawnText();
    EXPECT_NE(text.find("Source code: Scripts/door.cpp"), std::string::npos) << text;
    EXPECT_NE(text.find("2.0 KB"), std::string::npos) << text;
    EXPECT_NE(text.find("Total"), std::string::npos) << text;
}

// srs.fr.33.44, srs.fr.33.47
TEST_F(AssistantChatPanelTest, PreviewRequest_ShowsTheRequestAndSendsNothing) {
    type("Why?");

    activate("AI Assistant", "Preview Request");

    std::string text = drawnText();
    EXPECT_NE(text.find("Your own text is always sent as you typed it."), std::string::npos)
        << text;
    EXPECT_NE(text.find("left out here until you allow it on Send"), std::string::npos) << text;
    EXPECT_EQ(text.find("Run 7"), std::string::npos) << text;
    const ImGuiWindow* popup = ImGui::GetCurrentContext()->OpenPopupStack.back().Window;
    ASSERT_NE(popup, nullptr);

    activate(popup->Name, "Show it with telemetry");

    text = drawnText();
    EXPECT_NE(text.find("Run 7"), std::string::npos) << text;
    EXPECT_TRUE(sender.questions.empty());
}

} // namespace
