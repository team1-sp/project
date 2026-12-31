#include "help_dialogs.hpp"

#include <algorithm>

#include <imgui.h>

#include "dialog_input.hpp"
#include "editor/about.hpp"
#include "engine/core/version.hpp"
#include "engine/physics_box2d/box2d_info.hpp"
#include "engine/rendering_raylib/raylib_info.hpp"
#include "licences.hpp"
#include "theme.hpp"
#include <IconsFontAwesome6.h>

namespace editor {

namespace {

constexpr const char* shortcutsPopup = "Keyboard Shortcuts";
constexpr const char* aboutPopup = "About Aegis";

// The next dialog opens in the middle of the main window, `widthEm` font sizes wide, with a height
// that fits its contents.
void placeDialog(float widthEm) {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                            ImVec2(0.5F, 0.5F));
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * widthEm, 0.0F));
}

constexpr ImGuiWindowFlags dialogFlags =
    ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings;

// The dialog's Close button at the right, its primary button. True when the user closes the dialog
// with it, Enter or Esc (srs.fr.35.1, 35.2).
bool drawClose() {
    const float width = ImGui::CalcTextSize("Close").x + ImGui::GetStyle().FramePadding.x * 2.0F;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() +
                         std::max(0.0F, ImGui::GetContentRegionAvail().x - width));
    ImGui::PushStyleColor(ImGuiCol_Button, themeColor::accent);
    const bool clicked = ImGui::Button("Close");
    ImGui::PopStyleColor();
    return clicked || dialogAnswer(DialogRule::General, dialogInput()) != DialogAnswer::None;
}

} // namespace

void drawShortcutGroups(const std::vector<ShortcutGroup>& groups) {
    for (const ShortcutGroup& group : groups) {
        ImGui::PushFont(themeFonts().semiBold, 0.0F);
        ImGui::TextUnformatted(group.menu.c_str());
        ImGui::PopFont();
        if (ImGui::BeginTable(group.menu.c_str(), 2, ImGuiTableFlags_RowBg)) {
            ImGui::TableSetupColumn("Command", ImGuiTableColumnFlags_WidthStretch, 2.0F);
            ImGui::TableSetupColumn("Shortcut", ImGuiTableColumnFlags_WidthStretch, 1.0F);
            for (const ShortcutRow& row : group.rows) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::BeginDisabled(!row.isBuilt);
                ImGui::TextUnformatted(row.name.c_str());
                ImGui::TableNextColumn();
                ImGui::PushFont(themeFonts().mono, 0.0F);
                ImGui::TextUnformatted(row.keys.c_str());
                ImGui::PopFont();
                ImGui::EndDisabled();
            }
            ImGui::EndTable();
        }
        ImGui::Spacing();
    }
}

bool HelpDialogs::draw(const std::vector<ShortcutGroup>& shortcuts, bool canEdit) {
    if (shortcutsPending_) {
        shortcutsPending_ = false;
        search_.fill('\0');
        ImGui::OpenPopup(shortcutsPopup);
    }
    if (aboutPending_) {
        aboutPending_ = false;
        ImGui::OpenPopup(aboutPopup);
    }
    drawAbout();
    return drawShortcuts(shortcuts, canEdit);
}

bool HelpDialogs::drawShortcuts(const std::vector<ShortcutGroup>& shortcuts, bool canEdit) {
    placeDialog(44.0F);
    bool open = true;
    if (!ImGui::BeginPopupModal(shortcutsPopup, &open, dialogFlags)) {
        return false;
    }
    // srs.fr.34.7.
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    (void)ImGui::InputTextWithHint("##SearchShortcuts",
                                   ICON_FA_MAGNIFYING_GLASS " Search shortcuts", search_.data(),
                                   search_.size());
    const std::vector<ShortcutGroup> matching = matchingShortcuts(shortcuts, search_.data());
    if (ImGui::BeginChild("##Shortcuts", ImVec2(0.0F, ImGui::GetFontSize() * 26.0F))) {
        if (matching.empty()) {
            ImGui::TextDisabled("No command matches");
        }
        drawShortcutGroups(matching);
    }
    ImGui::EndChild();
    ImGui::Separator();
    ImGui::BeginDisabled(!canEdit);
    const bool edit = ImGui::Button("Edit in Preferences");
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (drawClose() || edit) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    return edit;
}

void HelpDialogs::drawAbout() {
    placeDialog(38.0F);
    bool open = true;
    if (!ImGui::BeginPopupModal(aboutPopup, &open, dialogFlags)) {
        return;
    }
    // srs.fr.34.5: the versions this Editor was built with, not a typed copy of them.
    if (aboutLines_.empty()) {
        aboutLines_ =
            aboutLines(engine::engineVersion(), engine::rendering_raylib::linkedRaylibVersion(),
                       engine::physics_box2d::linkedBox2dVersion());
    }
    ImGui::PushFont(themeFonts().mono, 0.0F);
    for (const std::string& line : aboutLines_) {
        ImGui::TextUnformatted(line.c_str());
    }
    ImGui::PopFont();
    ImGui::Spacing();
    ImGui::SeparatorText("Third-party licences");
    if (ImGui::BeginChild("##Licences", ImVec2(0.0F, ImGui::GetFontSize() * 20.0F),
                          ImGuiChildFlags_Borders)) {
        for (const ThirdPartyLicence& entry : thirdPartyLicences()) {
            const std::string label = entry.library + "  -  " + entry.licence;
            if (ImGui::TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth)) {
                ImGui::PushTextWrapPos(0.0F);
                ImGui::TextUnformatted(entry.text.data(), entry.text.data() + entry.text.size());
                ImGui::PopTextWrapPos();
                ImGui::TreePop();
            }
        }
    }
    ImGui::EndChild();
    ImGui::Spacing();
    if (drawClose()) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

} // namespace editor
