#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "editor/assistant_chat.hpp"
#include "editor/chat_auto_scroll.hpp"
#include "editor/citation_navigation.hpp"

namespace editor {

// What the panel shows about the AI service (srs.fr.33.21, 33.22, 33.29).
struct AssistantServiceView {
    bool connected = false;
    // Shown on the disabled Send; empty when the service can take a question.
    std::string_view sendDisabledReason;
};

// Draws the AI Assistant panel's body with Dear ImGui (US-33.2): History, New Chat, the settled
// messages with their citations, the spinner and Stop while an answer runs, the context chips with
// their + menu, and the message box with Send. All decisions live in AssistantChat.
class AssistantChatPanel {
public:
    explicit AssistantChatPanel(AssistantChat& chat)
        : chat_(chat) {}

    // Where citation chips lead; without it they are disabled. It must outlive the panel.
    void setCitations(CitationNavigator* citations) { citations_ = citations; }

    // Call inside the panel's ImGui window. `focusMessageBox` moves keyboard focus to the box.
    void draw(bool focusMessageBox, const AssistantServiceView& service);

private:
    void drawToolbar(bool serviceConnected);
    void drawMessages();
    void drawAnswerProgress();
    void drawChips();
    void drawSourceLimit();
    void openChipPreview(ContextChipId id);
    void drawChipPreview();
    void drawRunTicks(ContextChipId id, const ContextPreview& preview);
    void drawSourceFiles(const ContextChip& chip);
    void drawQuestionActions(std::size_t messageIndex);
    void drawSentRequest();
    void drawAnswer(std::size_t messageIndex, const aegis::assistant::ChatMessage& message);
    void drawSuggestion(std::size_t messageIndex, std::size_t suggestion, const std::string& text);
    void drawCitations(const aegis::assistant::ChatMessage& message);
    void drawAnswerActions(std::size_t messageIndex, const std::string& text);
    void drawRequestPreview();
    void drawComposer(bool focusMessageBox, std::string_view sendDisabledReason);

    // The content of the clicked chip, read again about once a second while it is shown.
    struct ChipPreview {
        ContextChipId chip = 0;
        std::optional<ContextPreview> content;
        double readAt = 0.0;
        // The tick fields of a Last run chip.
        std::array<std::int32_t, 2> ticks{};
        std::string error;
    };

    // The request Send would send, read again about once a second while it is shown.
    struct ShownRequest {
        std::optional<RequestPreview> content;
        double readAt = 0.0;
        std::vector<std::string> shownCategories;
    };

    AssistantChat& chat_;
    CitationNavigator* citations_ = nullptr;
    ShownRequest requestPreview_;
    ChipPreview chipPreview_;
    aegis::assistant::SentRequestResult sentRequest_;
    // Popups are opened outside the lists that ask for them.
    bool openChipPreview_ = false;
    bool openSentRequest_ = false;
    bool openRequestPreview_ = false;
    // ImGui edits this buffer; it is copied to AssistantChat after each edit.
    std::string buffer_;
    // Set after a send so the box keeps keyboard focus in the next frame.
    bool refocusMessageBox_ = false;
    ChatAutoScroll autoScroll_;
};

} // namespace editor
