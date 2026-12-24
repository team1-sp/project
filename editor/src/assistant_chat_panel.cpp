#include "assistant_chat_panel.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "aegis/assistant/grounded/answer_blocks.hpp"
#include "aegis/assistant/grounded/citations.hpp"
#include <IconsFontAwesome6.h>

namespace editor {

namespace aa = aegis::assistant;

namespace {

constexpr float messageBoxHeight = 90.0F;
constexpr double spinnerFramesPerSecond = 8.0;
// How close to its end, in pixels, the message list counts as scrolled to the end.
constexpr float scrollEndTolerance = 1.0F;

constexpr ImGuiChildFlags cardFlags =
    ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding;
constexpr const char* chipPreviewPopup = "ChipPreview";
constexpr const char* sentRequestPopup = "SentRequest";
constexpr const char* requestPreviewPopup = "RequestPreview";
constexpr float previewWidthInFontSizes = 34.0F;
constexpr float previewLines = 16.0F;
// How long a shown preview is used before its content is read again.
constexpr double previewSeconds = 1.0;
constexpr ImVec4 errorColor(1.0F, 0.45F, 0.4F, 1.0F);

[[nodiscard]] std::int32_t tickField(engine::Tick tick) {
    constexpr auto maximum = std::numeric_limits<std::int32_t>::max();
    return tick > static_cast<engine::Tick>(maximum) ? maximum : static_cast<std::int32_t>(tick);
}

// Text the user can select and copy, but not change. ImGui does not write to the buffer.
void drawReadOnlyText(const char* id, const std::string& text) {
    std::string buffer = text;
    ImGui::InputTextMultiline(id, buffer.data(), buffer.size() + 1,
                              ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * previewLines),
                              ImGuiInputTextFlags_ReadOnly | ImGuiInputTextFlags_WordWrap);
}

// The same view for Preview Request and Show what was sent (srs.fr.33.47).
void drawRequest(const aa::SentRequest& request) {
    if (ImGui::BeginTable("##RequestItems", 2, ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("Data", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed);
        const auto drawRow = [](const std::string& data, std::size_t bytes) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextWrapped("%s", data.c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(formatRequestSize(bytes).c_str());
        };
        for (const aa::DisclosedItem& item : request.items) {
            drawRow(item.description, item.bytes);
        }
        drawRow("Total", request.document.size());
        ImGui::EndTable();
    }
    ImGui::TextDisabled("The exact request. Your own text follows QUESTION:");
    drawReadOnlyText("##Request", request.document);
}

struct ComposerCallbackData {
    std::string* buffer = nullptr;
    bool* enterPressed = nullptr;
};

// Grows `buffer` for ImGui and turns a plain Enter into a send request (srs.fr.33.5). Shift+Enter
// passes through, so ImGui inserts the new line at the cursor.
int composerCallback(ImGuiInputTextCallbackData* data) {
    auto* context = static_cast<ComposerCallbackData*>(data->UserData);
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        context->buffer->resize(static_cast<std::size_t>(data->BufTextLen));
        data->Buf = context->buffer->data();
        return 0;
    }
    if (data->EventFlag == ImGuiInputTextFlags_CallbackCharFilter && data->EventChar == '\n' &&
        !ImGui::GetIO().KeyShift) {
        *context->enterPressed = true;
        return 1;
    }
    return 0;
}

[[nodiscard]] const char* spinnerFrame() {
    static constexpr std::array<const char*, 4> frames = {"|", "/", "-", "\\"};
    const auto index =
        static_cast<std::size_t>(ImGui::GetTime() * spinnerFramesPerSecond) % frames.size();
    return frames[index];
}

[[nodiscard]] const char* stateSuffix(aa::MessageState state) {
    switch (state) {
    case aa::MessageState::Stopped:
        return " (stopped)";
    case aa::MessageState::Failed:
        return " (failed)";
    case aa::MessageState::Streaming:
    case aa::MessageState::Complete:
        return "";
    }
    return "";
}

void drawMessageHeader(const aa::ChatMessage& message) {
    const bool question = message.role == aa::MessageRole::Question;
    ImGui::TextDisabled("%s%s", question ? "You" : "Assistant", stateSuffix(message.state));
}

// srs.fr.33.17
void drawUnavailable(const std::vector<std::string>& items) {
    if (ImGui::BeginChild("##Unavailable", ImVec2(0.0F, 0.0F), cardFlags)) {
        ImGui::TextUnformatted("Information unavailable");
        std::vector<std::string_view> advice;
        for (const std::string& item : items) {
            ImGui::TextWrapped("%s", item.c_str());
            const std::string_view next = aa::recordingAdvice(item);
            if (std::ranges::find(advice, next) == advice.end()) {
                advice.push_back(next);
            }
        }
        ImGui::Separator();
        for (const std::string_view line : advice) {
            ImGui::TextWrapped("%s", std::string(line).c_str());
        }
    }
    ImGui::EndChild();
}

[[nodiscard]] float textWidth(const std::string& text) {
    return ImGui::CalcTextSize(text.c_str()).x;
}

[[nodiscard]] float smallButtonWidth(const char* label) {
    return ImGui::CalcTextSize(label).x + ImGui::GetStyle().FramePadding.x * 2.0F;
}

// After SameLine(): goes to the next row when an item of `width` does not fit in this one.
void startNewRowUnlessFits(float width) {
    if (ImGui::GetContentRegionAvail().x < width) {
        ImGui::NewLine();
    }
}

// srs.fr.33.21: a green dot when connected, a grey dot when offline.
void drawServiceState(bool connected) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(connected ? ImVec4(0.28F, 0.82F, 0.45F, 1.0F)
                                 : ImVec4(0.55F, 0.55F, 0.55F, 1.0F),
                       ICON_FA_CIRCLE);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", connected ? "AI service connected" : "AI service offline");
    }
}

} // namespace

void AssistantChatPanel::draw(bool focusMessageBox, const AssistantServiceView& service) {
    drawToolbar(service.connected);
    ImGui::Separator();
    drawMessages();
    ImGui::Separator();
    drawChips();
    drawSourceLimit();
    drawComposer(focusMessageBox, service.sendDisabledReason);
    drawChipPreview();
    drawSentRequest();
    drawRequestPreview();
}

void AssistantChatPanel::drawToolbar(bool serviceConnected) {
    drawServiceState(serviceConnected);
    ImGui::SameLine();
    ImGui::BeginDisabled(!chat_.canSwitchChat());
    if (ImGui::Button(ICON_FA_PLUS " New Chat")) {
        static_cast<void>(chat_.newChat());
    }
    ImGui::SameLine();
    if (ImGui::BeginCombo("##History", "History", ImGuiComboFlags_WidthFitPreview)) {
        if (chat_.history().empty()) {
            ImGui::TextDisabled("No earlier chats");
        }
        // Copy: opening a chat changes the list.
        const std::vector<ChatHistoryEntry> entries = chat_.history();
        for (const ChatHistoryEntry& entry : entries) {
            ImGui::PushID(entry.chatId.c_str());
            if (ImGui::Selectable(entry.title.c_str())) {
                static_cast<void>(chat_.openChat(entry.chatId));
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
}

void AssistantChatPanel::drawMessages() {
    const float reserved =
        messageBoxHeight + ImGui::GetFrameHeightWithSpacing() * 3.0F +
        (chat_.sourceSize().overLimit() ? ImGui::GetTextLineHeightWithSpacing() : 0.0F);
    if (ImGui::BeginChild("##AssistantMessages", ImVec2(0.0F, -reserved))) {
        // Before drawing: the range is still the one of the previous frame's content.
        const bool atEnd = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - scrollEndTolerance;
        const std::span<const aa::ChatMessage> messages = chat_.settledMessages();
        for (std::size_t index = 0; index < messages.size(); ++index) {
            drawMessageHeader(messages[index]);
            if (messages[index].role == aa::MessageRole::Question) {
                ImGui::TextWrapped("%s", messages[index].text.c_str());
                drawQuestionActions(index);
            } else {
                drawAnswer(index, messages[index]);
            }
            ImGui::Spacing();
        }
        drawAnswerProgress();
        if (!chat_.lastError().empty()) {
            ImGui::TextColored(errorColor, "%s", chat_.lastError().c_str());
        }
        const auto questions =
            std::ranges::count(messages, aa::MessageRole::Question, &aa::ChatMessage::role);
        if (autoScroll_.update(chat_.currentChatId(), static_cast<std::size_t>(questions), atEnd)) {
            ImGui::SetScrollHereY(1.0F);
        }
    }
    ImGui::EndChild();
}

void AssistantChatPanel::drawAnswer(std::size_t messageIndex, const aa::ChatMessage& message) {
    ImGui::PushID(static_cast<int>(messageIndex));
    if (message.content == aa::MessageContent::DesignSuggestion) {
        drawSuggestion(messageIndex, 0, message.text);
    } else {
        std::size_t suggestions = 0;
        int blockId = 0;
        for (const aa::AnswerBlock& block : aa::splitAnswer(message.text)) {
            ImGui::PushID(blockId++);
            switch (block.kind) {
            case aa::AnswerBlockKind::Text:
                ImGui::TextWrapped("%s", block.text.c_str());
                break;
            case aa::AnswerBlockKind::Unavailable:
                drawUnavailable(block.items);
                break;
            case aa::AnswerBlockKind::Suggestion:
                drawSuggestion(messageIndex, suggestions++, block.text);
                break;
            }
            ImGui::PopID();
        }
    }
    drawCitations(message);
    drawAnswerActions(messageIndex, message.text);
    ImGui::PopID();
}

// srs.fr.33.18: the card only shows and copies the suggestion; nothing applies it.
void AssistantChatPanel::drawSuggestion(std::size_t messageIndex, std::size_t suggestion,
                                        const std::string& text) {
    if (chat_.isDismissed(messageIndex, suggestion)) {
        return;
    }
    if (ImGui::BeginChild("##Suggestion", ImVec2(0.0F, 0.0F), cardFlags)) {
        ImGui::TextUnformatted("Suggestion");
        ImGui::TextWrapped("%s", text.c_str());
        if (ImGui::SmallButton("Copy")) {
            ImGui::SetClipboardText(text.c_str());
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Dismiss")) {
            chat_.dismissSuggestion(messageIndex, suggestion);
        }
    }
    ImGui::EndChild();
}

// srs.fr.33.13
void AssistantChatPanel::drawCitations(const aa::ChatMessage& message) {
    int id = 0;
    for (const aa::Citation& citation : message.citations) {
        CitationChip chip;
        if (citations_ != nullptr) {
            chip = citations_->chip(citation);
        } else if (const aa::DecodedCitation decoded = aa::decodeCitation(citation);
                   decoded.succeeded()) {
            chip.label = aa::describeCitation(*decoded.citation);
        }
        ImGui::PushID(id++);
        if (id > 1) {
            ImGui::SameLine();
            startNewRowUnlessFits(smallButtonWidth(chip.label.c_str()));
        }
        ImGui::BeginDisabled(!chip.enabled);
        const bool clicked = ImGui::SmallButton((chip.label + "###Citation").c_str());
        ImGui::EndDisabled();
        if (!chip.tooltip.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", chip.tooltip.c_str());
        }
        ImGui::PopID();
        if (clicked) {
            citations_->open(citation);
        }
    }
}

// srs.fr.33.19 and srs.fr.33.20
void AssistantChatPanel::drawAnswerActions(std::size_t messageIndex, const std::string& text) {
    if (ImGui::SmallButton(ICON_FA_COPY " Copy###CopyAnswer")) {
        ImGui::SetClipboardText(text.c_str());
    }
    const auto voteButton = [&](aa::AnswerVote vote, const char* label, const char* tooltip) {
        const bool chosen = chat_.voteOf(messageIndex) == vote;
        ImGui::SameLine();
        if (chosen) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        }
        if (ImGui::SmallButton(label)) {
            chat_.vote(messageIndex, vote);
        }
        if (chosen) {
            ImGui::PopStyleColor();
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s. Kept on this computer and sent nowhere.", tooltip);
        }
    };
    voteButton(aa::AnswerVote::Up, ICON_FA_THUMBS_UP "###VoteUp", "Good answer");
    voteButton(aa::AnswerVote::Down, ICON_FA_THUMBS_DOWN "###VoteDown", "Bad answer");
}

void AssistantChatPanel::drawAnswerProgress() {
    if (!chat_.isAnswering()) {
        return;
    }
    ImGui::TextUnformatted(spinnerFrame());
    ImGui::SameLine();
    ImGui::TextUnformatted(chat_.canStop() ? "Preparing the answer..." : "Stopping...");
    ImGui::SameLine();
    ImGui::BeginDisabled(!chat_.canStop());
    if (ImGui::Button(ICON_FA_STOP " Stop")) {
        chat_.stop();
    }
    ImGui::EndDisabled();
}

void AssistantChatPanel::drawChips() {
    std::optional<ContextChipId> removed;
    const float rowWidth = ImGui::GetContentRegionAvail().x;
    for (const ContextChip& chip : chat_.chips().chips()) {
        ImGui::PushID(static_cast<int>(chip.id));
        const float removeWidth = ImGui::GetStyle().ItemSpacing.x +
                                  ImGui::GetStyle().FramePadding.x * 2.0F +
                                  smallButtonWidth(ICON_FA_XMARK);
        const std::string text = fittedChipText(chip, rowWidth - removeWidth, textWidth);
        startNewRowUnlessFits(textWidth(text) + removeWidth);
        if (ImGui::SmallButton((text + "###Preview").c_str())) {
            openChipPreview(chip.id);
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s\nClick to see what it adds to the request.",
                              chipText(chip).c_str());
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(ICON_FA_XMARK)) {
            removed = chip.id;
        }
        ImGui::SameLine();
        ImGui::PopID();
    }
    if (removed) {
        chat_.removeChip(*removed);
    }

    startNewRowUnlessFits(smallButtonWidth(ICON_FA_PLUS));
    const std::vector<ContextChipType> addable = chat_.addableChipTypes();
    ImGui::BeginDisabled(addable.empty());
    if (ImGui::SmallButton(ICON_FA_PLUS "##AddContext")) {
        ImGui::OpenPopup("AddContext");
    }
    ImGui::EndDisabled();
    if (ImGui::BeginPopup("AddContext")) {
        for (const ContextChipType type : addable) {
            const std::string label(contextChipTypeLabel(type));
            if (ImGui::MenuItem(label.c_str(), nullptr, false, chat_.canAttach(type))) {
                static_cast<void>(chat_.attach(type));
            }
        }
        ImGui::EndPopup();
    }
}

// srs.fr.33.38
void AssistantChatPanel::drawSourceLimit() {
    const SourceSize size = chat_.sourceSize();
    if (size.overLimit()) {
        ImGui::TextColored(errorColor, "Source code: %s attached, the limit is %s.",
                           formatRequestSize(size.bytes).c_str(),
                           formatRequestSize(aa::maximumSourceBytes).c_str());
    }
}

void AssistantChatPanel::openChipPreview(ContextChipId id) {
    chipPreview_ = {};
    chipPreview_.chip = id;
    openChipPreview_ = true;
}

// srs.fr.33.39
void AssistantChatPanel::drawChipPreview() {
    if (openChipPreview_) {
        ImGui::OpenPopup(chipPreviewPopup);
        openChipPreview_ = false;
    }
    ImGui::SetNextWindowSizeConstraints(
        ImVec2(ImGui::GetFontSize() * previewWidthInFontSizes, 0.0F),
        ImGui::GetMainViewport()->WorkSize);
    if (!ImGui::BeginPopup(chipPreviewPopup)) {
        return;
    }
    const std::vector<ContextChip>& chips = chat_.chips().chips();
    const auto found = std::ranges::find(chips, chipPreview_.chip, &ContextChip::id);
    if (found == chips.end()) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    // A copy: editing the item replaces the chip.
    const ContextChip chip = *found;
    if (!chipPreview_.content || ImGui::GetTime() - chipPreview_.readAt > previewSeconds) {
        const bool first = !chipPreview_.content.has_value();
        chipPreview_.content = chat_.preview(chip.id).value_or(ContextPreview{});
        chipPreview_.readAt = ImGui::GetTime();
        if (first && chipPreview_.content->ticks) {
            chipPreview_.ticks = {tickField(chipPreview_.content->ticks->first),
                                  tickField(chipPreview_.content->ticks->last)};
        }
    }
    // Also a copy: an edit below makes the next frame read the content again.
    const ContextPreview preview = *chipPreview_.content;
    ImGui::TextUnformatted(chipText(chip).c_str());
    if (chip.type == ContextChipType::LastRun) {
        drawRunTicks(chip.id, preview);
    } else if (chip.type == ContextChipType::SourceCode) {
        drawSourceFiles(chip);
    }
    if (preview.omittedNodes > 0) {
        ImGui::Text("%zu nodes left out by the limit of %zu nodes.", preview.omittedNodes,
                    aa::maximumGraphNodes);
    }
    for (const std::string& missing : preview.unavailable) {
        ImGui::TextWrapped("Not available: %s", missing.c_str());
    }
    if (!preview.error.empty()) {
        ImGui::TextColored(errorColor, "%s", preview.error.c_str());
    } else if (preview.text.empty()) {
        ImGui::TextDisabled("It adds nothing to the request.");
    } else {
        ImGui::TextDisabled("It adds exactly this to the request:");
        drawReadOnlyText("##ChipContent", preview.text);
    }
    ImGui::EndPopup();
}

// srs.fr.33.35: the range of events and samples of a Last run chip.
void AssistantChatPanel::drawRunTicks(ContextChipId id, const ContextPreview& preview) {
    if (!preview.ticks) {
        return;
    }
    ImGui::TextUnformatted("Events and samples of ticks");
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.0F);
    ImGui::InputInt2("##Ticks", chipPreview_.ticks.data());
    const auto reread = [this] { chipPreview_.content.reset(); };
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        const auto [first, last] = chipPreview_.ticks;
        if (first >= 0 && last >= first &&
            chat_.setRunTicks(id, aa::TickRange{static_cast<engine::Tick>(first),
                                                static_cast<engine::Tick>(last)})) {
            chipPreview_.error.clear();
            reread();
        } else {
            chipPreview_.error = "The first tick must not be after the last tick.";
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Last 600 ticks") && chat_.setRunTicks(id, std::nullopt)) {
        chipPreview_.error.clear();
        reread();
    }
    if (!chipPreview_.error.empty()) {
        ImGui::TextColored(errorColor, "%s", chipPreview_.error.c_str());
    }
}

// srs.fr.33.37: the only files the chip sends.
void AssistantChatPanel::drawSourceFiles(const ContextChip& chip) {
    const std::vector<std::string>& files = std::get<aa::SourceCodeContext>(chip.item).files;
    if (files.empty()) {
        ImGui::TextDisabled("No file is attached.");
    }
    bool changed = false;
    for (const std::string& file : files) {
        ImGui::PushID(file.c_str());
        changed =
            (ImGui::SmallButton(ICON_FA_XMARK) && chat_.removeScript(chip.id, file)) || changed;
        ImGui::SameLine();
        ImGui::TextUnformatted(file.c_str());
        ImGui::PopID();
    }
    if (ImGui::BeginCombo("##AddFile", "Add a file from Scripts")) {
        for (const std::string& file : chat_.addableScripts(chip.id)) {
            changed =
                (ImGui::Selectable(file.c_str()) && chat_.addScript(chip.id, file)) || changed;
        }
        ImGui::EndCombo();
    }
    if (changed) {
        chipPreview_.content.reset();
    }
}

void AssistantChatPanel::drawQuestionActions(std::size_t messageIndex) {
    ImGui::PushID(static_cast<int>(messageIndex));
    if (ImGui::SmallButton("Show what was sent")) {
        sentRequest_ = chat_.sentRequest(messageIndex);
        openSentRequest_ = true;
    }
    ImGui::PopID();
}

// srs.fr.33.43
void AssistantChatPanel::drawSentRequest() {
    if (openSentRequest_) {
        ImGui::OpenPopup(sentRequestPopup);
        openSentRequest_ = false;
    }
    ImGui::SetNextWindowSizeConstraints(
        ImVec2(ImGui::GetFontSize() * previewWidthInFontSizes, 0.0F),
        ImGui::GetMainViewport()->WorkSize);
    if (!ImGui::BeginPopup(sentRequestPopup)) {
        return;
    }
    if (!sentRequest_.succeeded()) {
        ImGui::TextWrapped("Not available: %s", sentRequest_.error.c_str());
    } else {
        drawRequest(*sentRequest_.request);
    }
    ImGui::EndPopup();
}

// srs.fr.33.44, srs.fr.33.47
void AssistantChatPanel::drawRequestPreview() {
    if (openRequestPreview_) {
        ImGui::OpenPopup(requestPreviewPopup);
        openRequestPreview_ = false;
    }
    ImGui::SetNextWindowSizeConstraints(
        ImVec2(ImGui::GetFontSize() * previewWidthInFontSizes, 0.0F),
        ImGui::GetMainViewport()->WorkSize);
    if (!ImGui::BeginPopup(requestPreviewPopup)) {
        return;
    }
    if (!requestPreview_.content || ImGui::GetTime() - requestPreview_.readAt > previewSeconds) {
        requestPreview_.content = chat_.previewRequest(requestPreview_.shownCategories);
        requestPreview_.readAt = ImGui::GetTime();
    }
    if (!requestPreview_.content->error.empty()) {
        ImGui::TextColored(errorColor, "%s", requestPreview_.content->error.c_str());
        ImGui::EndPopup();
        return;
    }
    ImGui::TextUnformatted("Send would send this. Your own text is always sent as you typed it.");
    // A checkbox changes the list only after it is drawn.
    std::vector<std::string>& shown = requestPreview_.shownCategories;
    bool changed = false;
    for (const std::string& category : requestPreview_.content->askedCategories) {
        const char* name = category == aa::sourceCodeCategory ? "source code" : category.c_str();
        ImGui::TextWrapped("It also has %s, left out here until you allow it on Send.", name);
        bool show = std::ranges::find(shown, category) != shown.end();
        if (ImGui::Checkbox((std::string("Show it with ") + name).c_str(), &show)) {
            if (show) {
                shown.push_back(category);
            } else {
                std::erase(shown, category);
            }
            changed = true;
        }
    }
    drawRequest(requestPreview_.content->request);
    if (changed) {
        requestPreview_.content.reset();
    }
    ImGui::EndPopup();
}

void AssistantChatPanel::drawComposer(bool focusMessageBox, std::string_view sendDisabledReason) {
    // Mirror model-side changes: an entry point's draft, or the draft a send cleared. Every edit
    // below goes to the model in the same frame, so a difference never comes from typing. While the
    // box is edited, ImGui uses its own copy of the text until it is told to read the buffer again;
    // taking the focus away instead makes it write the old text back.
    const ImGuiID boxId = ImGui::GetID("##AssistantMessage");
    if (chat_.draft() != buffer_) {
        buffer_ = chat_.draft();
        if (ImGuiInputTextState* state = ImGui::GetInputTextState(boxId);
            state != nullptr && ImGui::GetActiveID() == boxId) {
            state->ReloadUserBufAndMoveToEnd();
        }
    }
    if (focusMessageBox || refocusMessageBox_) {
        ImGui::SetKeyboardFocusHere();
        refocusMessageBox_ = false;
    }
    bool enterPressed = false;
    ComposerCallbackData callbackData{&buffer_, &enterPressed};
    const ImGuiInputTextFlags flags =
        ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackCharFilter;
    if (ImGui::InputTextMultiline("##AssistantMessage", buffer_.data(), buffer_.capacity() + 1,
                                  ImVec2(-FLT_MIN, messageBoxHeight), flags, composerCallback,
                                  &callbackData)) {
        chat_.setDraft(buffer_);
    }

    ImGui::BeginDisabled(!chat_.canSend() || !sendDisabledReason.empty());
    const bool sendClicked = ImGui::Button(ICON_FA_PAPER_PLANE " Send");
    ImGui::EndDisabled();
    if (!sendDisabledReason.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        const std::string reason(sendDisabledReason);
        ImGui::SetTooltip("%s", reason.c_str());
    }

    ImGui::SameLine();
    ImGui::BeginDisabled(!chat_.canPreviewRequest());
    if (ImGui::Button("Preview Request")) {
        requestPreview_ = {};
        openRequestPreview_ = true;
    }
    ImGui::EndDisabled();

    // Both keep the draft when the send is rejected; the next frame shows the draft they leave.
    if (enterPressed) {
        static_cast<void>(chat_.pressEnter(false));
    } else if (sendClicked && chat_.send()) {
        // The button took the focus; keep typing in the box.
        refocusMessageBox_ = true;
    }
}

} // namespace editor
