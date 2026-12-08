#include "theme.hpp"

#include <cstddef>

#include <imgui.h>

#include "ui_style.hpp"

// The fonts, embedded by cmake/EmbedFile.cmake.
extern const unsigned char interRegularTtf[];
extern const std::size_t interRegularTtfSize;
extern const unsigned char interSemiBoldTtf[];
extern const std::size_t interSemiBoldTtfSize;
extern const unsigned char jetBrainsMonoTtf[];
extern const std::size_t jetBrainsMonoTtfSize;

namespace editor {

namespace {

ThemeFonts fonts;
// The design's style at the display's scale factor applyTheme() was given, times the scale
// setThemeScale() was given last.
UiStyleScaler scaler;

// The design's interface text is 12 to 13 px.
constexpr float fontSizePixels = 13.0F;

ImFont* addFont(const unsigned char* data, std::size_t size, float sizePixels) {
    ImFontConfig config;
    // The bytes are part of the executable, so the atlas must not free them.
    config.FontDataOwnedByAtlas = false;
    config.OversampleH = 2;
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(data),
                                                      static_cast<int>(size), sizePixels, &config);
}

} // namespace

void applyTheme(float uiScale) {
    // Inter Regular is loaded last: the backend merges the toolbar icons into the last font.
    fonts.mono = addFont(jetBrainsMonoTtf, jetBrainsMonoTtfSize, fontSizePixels);
    fonts.semiBold = addFont(interSemiBoldTtf, interSemiBoldTtfSize, fontSizePixels);
    fonts.regular = addFont(interRegularTtf, interRegularTtfSize, fontSizePixels);
    ImGui::GetIO().FontDefault = fonts.regular;

    scaler.start(designStyle(), uiScale, ImGui::GetStyle());
}

void setThemeScale(float scale) {
    // The whole style is made again from the unscaled design, so repeated changes never add up:
    // scaling the style in use made the sizes the design does not set, such as the main menu
    // bar's safe-area padding, grow with each change and push the menus onto the toolbar. Dear
    // ImGui renders the glyphs at the new size itself (dynamic fonts, DEC-201.3), so text stays
    // sharp.
    (void)scaler.setUserScale(scale, ImGui::GetStyle());
}

float themeDisplayScale() {
    return scaler.displayScale();
}

const ThemeFonts& themeFonts() {
    return fonts;
}

} // namespace editor
