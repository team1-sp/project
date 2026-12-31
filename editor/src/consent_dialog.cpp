#include "consent_dialog.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include <imgui.h>

#include "dialog_input.hpp"
#include "editor/assistant_chat_context.hpp"
#include "editor/question_consent.hpp"

namespace editor {

namespace {

constexpr const char* title = "AI Data Consent";
constexpr float maximumVisibleLines = 10.0F;
// The telemetry dialog opens where the source code dialog was: a double click on the first must
// not answer the second.
constexpr double clickGuardSeconds = 0.4;

// Long descriptions wrap, so the list is as high as its wrapped text, up to maximumVisibleLines;
// beyond that it scrolls.
[[nodiscard]] float listHeight(const std::vector<aegis::assistant::DisclosedItem>& items) {
    const ImGuiStyle& style = ImGui::GetStyle();
    float sizeColumn = 0.0F;
    for (const aegis::assistant::DisclosedItem& item : items) {
        sizeColumn =
            std::max(sizeColumn, ImGui::CalcTextSize(formatRequestSize(item.bytes).c_str()).x);
    }
    const float wrapWidth =
        std::max(ImGui::GetFontSize(), ImGui::GetContentRegionAvail().x - sizeColumn -
                                           style.ScrollbarSize - style.CellPadding.x * 4.0F);
    float height = style.CellPadding.y * 2.0F;
    for (const aegis::assistant::DisclosedItem& item : items) {
        height += ImGui::CalcTextSize(item.description.c_str(), nullptr, false, wrapWidth).y +
                  style.CellPadding.y * 2.0F;
    }
    return std::min(height, maximumVisibleLines * ImGui::GetTextLineHeightWithSpacing());
}

void drawDisclosure(const ConsentRequest& request) {
    const std::string label(dataCategoryLabel(request.category));
    ImGui::Text("This question would send %s to the AI service:", label.c_str());
    const std::vector<aegis::assistant::DisclosedItem>& items = request.disclosure.items;
    const ImVec2 size(0.0F, listHeight(items));
    if (ImGui::BeginTable("##ConsentItems", 2, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg,
                          size)) {
        ImGui::TableSetupColumn("Data", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed);
        for (const aegis::assistant::DisclosedItem& item : items) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextWrapped("%s", item.description.c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(formatRequestSize(item.bytes).c_str());
        }
        ImGui::EndTable();
    }
    ImGui::Text("Total size: %s", formatRequestSize(request.disclosure.totalBytes()).c_str());
}

enum class Answer { None, AllowOnce, AlwaysAllow, Deny, Close };

[[nodiscard]] Answer drawButtons() {
    Answer answer = Answer::None;
    if (ImGui::Button("Allow Once")) {
        answer = Answer::AllowOnce;
    }
    ImGui::SameLine();
    if (ImGui::Button("Always Allow")) {
        answer = Answer::AlwaysAllow;
    }
    ImGui::SameLine();
    if (ImGui::Button("Deny")) {
        answer = Answer::Deny;
    }
    return answer;
}

void apply(ConsentingQuestionSender& consent, Answer answer) {
    switch (answer) {
    case Answer::None:
        break;
    case Answer::AllowOnce:
        consent.allowOnce();
        break;
    case Answer::AlwaysAllow:
        consent.alwaysAllow();
        break;
    case Answer::Deny:
        consent.deny();
        break;
    case Answer::Close:
        consent.close();
        break;
    }
}

} // namespace

void ConsentDialog::draw(ConsentingQuestionSender& consent) {
    const ConsentRequest* request = consent.request();
    if (request == nullptr) {
        return;
    }
    if (!ImGui::IsPopupOpen(title)) {
        ImGui::OpenPopup(title);
        openedAt_ = ImGui::GetTime();
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5F, 0.5F));
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 34.0F, 0.0F));
    bool open = true;
    Answer answer = Answer::None;
    // NoNav: neither Enter nor Space can press a button.
    if (ImGui::BeginPopupModal(title, &open,
                               ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoResize)) {
        drawDisclosure(*request);
        ImGui::Spacing();
        ImGui::BeginDisabled(ImGui::GetTime() - openedAt_ < clickGuardSeconds);
        answer = drawButtons();
        ImGui::EndDisabled();
        // srs.fr.35.15, 33.42.
        if (dialogAnswer(DialogRule::Consent, dialogInput()) == DialogAnswer::Cancel) {
            answer = Answer::Close;
        }
        if (answer != Answer::None) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    apply(consent, open ? answer : Answer::Close);
}

} // namespace editor
