#pragma once

#include <imgui.h>

namespace editor {

// The Editor's Dear ImGui style and its scaling, without a window (DEC-201.3), so the tests can
// check them: the editor_ui_style library, built wherever Dear ImGui is.

// The colours and sizes of the Figma design (B-01, C-01) at 100 %, unscaled.
[[nodiscard]] ImGuiStyle designStyle();

// `design` with its sizes scaled by `displayScale` (the display's scaling) times `userScale`
// (Preferences' UI scale and the main window's size), and its fonts drawn at that scale. It
// depends only on its arguments. A value of 0 or less counts as 1.
[[nodiscard]] ImGuiStyle scaledStyle(const ImGuiStyle& design, float displayScale, float userScale);

// Keeps the unscaled design and makes the style in use from it at each scale change, so any
// sequence of changes ends in the same style as a fresh start at the last scale.
class UiStyleScaler {
public:
    // Starts at `displayScale` and a user scale of 1; writes the style to `style`.
    void start(const ImGuiStyle& design, float displayScale, ImGuiStyle& style);
    // Sets the user scale and writes the style to `style`. False, and `style` is left alone,
    // when `userScale` is the current one or not above 0.
    bool setUserScale(float userScale, ImGuiStyle& style);

    [[nodiscard]] float displayScale() const { return displayScale_; }
    [[nodiscard]] float userScale() const { return userScale_; }

private:
    ImGuiStyle design_;
    float displayScale_ = 1.0F;
    float userScale_ = 1.0F;
};

// ImGui::Selectable() for a list where a click selects: gray under the mouse, blue when selected.
// Dear ImGui alone draws every row under the mouse gray, also a selected one (#563).
bool selectable(const char* label, bool selected,
                ImGuiSelectableFlags flags = ImGuiSelectableFlags_None,
                const ImVec2& size = ImVec2(0.0F, 0.0F));

// ImGui::Button() for a toggle or one choice of several: gray under the mouse, blue while `on`,
// also under the mouse.
bool toggleButton(const char* label, bool on, const ImVec2& size = ImVec2(0.0F, 0.0F));

} // namespace editor
