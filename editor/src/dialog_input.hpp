#pragma once

#include <imgui.h>

#include "editor/dialog_keys.hpp"

namespace editor {

// Enter and Esc of the dialog being drawn, for dialogAnswer().
[[nodiscard]] inline DialogInput dialogInput() {
    DialogInput input;
    input.enter = ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
                  ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
    input.escape = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    return input;
}

} // namespace editor
