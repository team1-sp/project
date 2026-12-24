#pragma once

#include <imgui.h>
#include <imgui_internal.h>

#include "editor/dialog_keys.hpp"

namespace editor {

// The keys of the dialog being drawn, for dialogAnswer() and progressDialogAnswer().
[[nodiscard]] inline DialogInput dialogInput() {
    DialogInput input;
    input.enter = ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
                  ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
    input.escape = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    input.control = ImGui::GetIO().KeyCtrl;
    const ImGuiID active = ImGui::GetActiveID();
    const ImGuiInputTextState* text = active != 0 ? ImGui::GetInputTextState(active) : nullptr;
    input.inMultiLineField = text != nullptr && (text->Flags & ImGuiInputTextFlags_Multiline) != 0;
    return input;
}

// The ✕ of a dialog that must stay open when it is clicked (srs.fr.35.14), for a modal begun
// without `p_open`: with it, ImGui closes the modal by itself.
[[nodiscard]] inline bool titleBarCloseClicked() {
    const ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImRect bar = window->TitleBarRect();
    const ImVec2 padding = ImGui::GetStyle().FramePadding;
    const ImVec2 position(bar.Max.x - padding.x - ImGui::GetFontSize(), bar.Min.y + padding.y);
    ImGui::PushClipRect(bar.Min, bar.Max, false);
    const bool clicked = ImGui::CloseButton(ImGui::GetID("##Close"), position);
    ImGui::PopClipRect();
    return clicked;
}

} // namespace editor
