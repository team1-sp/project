#include "ui_style.hpp"

namespace editor {

namespace {

ImVec4 rgb(unsigned int hex, float alpha = 1.0F) {
    constexpr float channelMax = 255.0F;
    return ImVec4(static_cast<float>((hex >> 16) & 0xFFU) / channelMax,
                  static_cast<float>((hex >> 8) & 0xFFU) / channelMax,
                  static_cast<float>(hex & 0xFFU) / channelMax, alpha);
}

// Colours from the palette of the Figma design (aegis-figma-update-6).
void setColours(ImGuiStyle& style) {
    ImVec4* c = style.Colors;
    c[ImGuiCol_Text] = rgb(0xE6E6E6);
    c[ImGuiCol_TextDisabled] = rgb(0x6A6A6A);
    c[ImGuiCol_WindowBg] = rgb(0x282828);
    c[ImGuiCol_ChildBg] = rgb(0x282828);
    c[ImGuiCol_PopupBg] = rgb(0x2D2D2D);
    c[ImGuiCol_Border] = rgb(0x1A1A1A);
    c[ImGuiCol_BorderShadow] = rgb(0x000000, 0.0F);
    c[ImGuiCol_FrameBg] = rgb(0x1E1E1E);
    c[ImGuiCol_FrameBgHovered] = rgb(0x2A2A2A);
    c[ImGuiCol_FrameBgActive] = rgb(0x303030);
    c[ImGuiCol_TitleBg] = rgb(0x1F1F1F);
    c[ImGuiCol_TitleBgActive] = rgb(0x1F1F1F);
    c[ImGuiCol_TitleBgCollapsed] = rgb(0x1F1F1F);
    c[ImGuiCol_MenuBarBg] = rgb(0x232323);
    c[ImGuiCol_ScrollbarBg] = rgb(0x232323);
    c[ImGuiCol_ScrollbarGrab] = rgb(0x4A4A4A);
    c[ImGuiCol_ScrollbarGrabHovered] = rgb(0x555555);
    c[ImGuiCol_ScrollbarGrabActive] = rgb(0x5E5E5E);
    c[ImGuiCol_CheckMark] = rgb(0x6AA8E8);
    c[ImGuiCol_SliderGrab] = rgb(0x6AA8E8);
    c[ImGuiCol_SliderGrabActive] = rgb(0x7FB2E5);
    c[ImGuiCol_Button] = rgb(0x3A3A3A);
    c[ImGuiCol_ButtonHovered] = rgb(0x4A4A4A);
    c[ImGuiCol_ButtonActive] = rgb(0x3A79BB);
    c[ImGuiCol_Header] = rgb(0x2C5D87);
    c[ImGuiCol_HeaderHovered] = rgb(0x3A3A3A);
    c[ImGuiCol_HeaderActive] = rgb(0x3A79BB);
    c[ImGuiCol_Separator] = rgb(0x3A3A3A);
    c[ImGuiCol_SeparatorHovered] = rgb(0x3A79BB);
    c[ImGuiCol_SeparatorActive] = rgb(0x3A79BB);
    c[ImGuiCol_ResizeGrip] = rgb(0x000000, 0.0F);
    c[ImGuiCol_ResizeGripHovered] = rgb(0x3A79BB, 0.6F);
    c[ImGuiCol_ResizeGripActive] = rgb(0x3A79BB);
    c[ImGuiCol_InputTextCursor] = rgb(0xE6E6E6);
    c[ImGuiCol_Tab] = rgb(0x2D2D2D);
    c[ImGuiCol_TabHovered] = rgb(0x3A3A3A);
    c[ImGuiCol_TabSelected] = rgb(0x3C3C3C);
    c[ImGuiCol_TabSelectedOverline] = rgb(0x3A79BB);
    c[ImGuiCol_TabDimmed] = rgb(0x2D2D2D);
    c[ImGuiCol_TabDimmedSelected] = rgb(0x353535);
    c[ImGuiCol_TabDimmedSelectedOverline] = rgb(0x3A79BB);
    c[ImGuiCol_DockingPreview] = rgb(0x3A79BB, 0.6F);
    c[ImGuiCol_DockingEmptyBg] = rgb(0x1B1B1B);
    c[ImGuiCol_TableHeaderBg] = rgb(0x2D2D2D);
    c[ImGuiCol_TableBorderStrong] = rgb(0x1A1A1A);
    c[ImGuiCol_TableBorderLight] = rgb(0x2E2E2E);
    c[ImGuiCol_TextSelectedBg] = rgb(0x3A79BB, 0.4F);
    c[ImGuiCol_NavCursor] = rgb(0x3A79BB);
    c[ImGuiCol_ModalWindowDimBg] = rgb(0x000000, 0.41F);
}

// Sizes of the design at 100 %: 3 px corners, compact paddings and 22 px tabs.
void setDesignSizes(ImGuiStyle& style) {
    style.WindowRounding = 0.0F;
    style.ChildRounding = 0.0F;
    style.FrameRounding = 3.0F;
    style.PopupRounding = 3.0F;
    style.ScrollbarRounding = 3.0F;
    style.GrabRounding = 3.0F;
    style.TabRounding = 3.0F;
    style.WindowBorderSize = 1.0F;
    style.FrameBorderSize = 0.0F;
    style.PopupBorderSize = 1.0F;
    style.TabBorderSize = 0.0F;
    style.TabBarBorderSize = 1.0F;
    style.TabBarOverlineSize = 2.0F;
    style.WindowPadding = ImVec2(8.0F, 6.0F);
    style.FramePadding = ImVec2(8.0F, 4.0F);
    style.ItemSpacing = ImVec2(6.0F, 4.0F);
    style.ItemInnerSpacing = ImVec2(4.0F, 4.0F);
    style.ScrollbarSize = 12.0F;
    style.DockingSeparatorSize = 2.0F;
    style.DisabledAlpha = 0.45F;
}

} // namespace

ImGuiStyle designStyle() {
    ImGuiStyle style;
    setColours(style);
    setDesignSizes(style);
    return style;
}

ImGuiStyle scaledStyle(const ImGuiStyle& design, float displayScale, float userScale) {
    const float display = displayScale > 0.0F ? displayScale : 1.0F;
    const float user = userScale > 0.0F ? userScale : 1.0F;
    // A copy of the design is scaled, never the style in use: ScaleAllSizes() rounds every size
    // down and also scales sizes the design leaves at Dear ImGui's values, such as the main menu
    // bar's safe-area padding, so scaling the scaled style again would let them drift.
    ImGuiStyle style = design;
    style.ScaleAllSizes(display * user);
    style.FontScaleDpi = display;
    style.FontScaleMain = user;
    return style;
}

void UiStyleScaler::start(const ImGuiStyle& design, float displayScale, ImGuiStyle& style) {
    design_ = design;
    displayScale_ = displayScale > 0.0F ? displayScale : 1.0F;
    userScale_ = 1.0F;
    style = scaledStyle(design_, displayScale_, userScale_);
}

bool UiStyleScaler::setUserScale(float userScale, ImGuiStyle& style) {
    if (userScale <= 0.0F || userScale == userScale_) {
        return false;
    }
    userScale_ = userScale;
    style = scaledStyle(design_, displayScale_, userScale_);
    return true;
}

bool selectable(const char* label, bool selected, ImGuiSelectableFlags flags, const ImVec2& size) {
    if (selected) {
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImGui::GetStyleColorVec4(ImGuiCol_Header));
    }
    const bool clicked = ImGui::Selectable(label, selected, flags, size);
    if (selected) {
        ImGui::PopStyleColor();
    }
    return clicked;
}

bool toggleButton(const char* label, bool on, const ImVec2& size) {
    if (on) {
        const ImVec4 blue = ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive);
        ImGui::PushStyleColor(ImGuiCol_Button, blue);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, blue);
    }
    const bool clicked = ImGui::Button(label, size);
    if (on) {
        ImGui::PopStyleColor(2);
    }
    return clicked;
}

} // namespace editor
