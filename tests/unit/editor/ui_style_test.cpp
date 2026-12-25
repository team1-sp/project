// UI style tests (US-14.7; srs.fr.14.48; DEC-201.3): changing the UI scale any number of times
// gives the same style, font size and menu bar and toolbar layout as a fresh start at the last
// scale. They use a Dear ImGui context without a window or renderer.
#include <array>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <imgui.h>
#include <imgui_internal.h>

#include "editor/editor_preferences.hpp"
#include "ui_style.hpp"

namespace {

using editor::UiStyleScaler;

// Every size ImGuiStyle::ScaleAllSizes() changes, and the font scales.
void expectSameSizes(const ImGuiStyle& actual, const ImGuiStyle& expected) {
#define EXPECT_SAME_FLOAT(field) EXPECT_EQ(actual.field, expected.field) << #field
#define EXPECT_SAME_VEC2(field)                                                                    \
    EXPECT_EQ(actual.field.x, expected.field.x) << #field ".x";                                    \
    EXPECT_EQ(actual.field.y, expected.field.y) << #field ".y"
    EXPECT_SAME_FLOAT(_MainScale);
    EXPECT_SAME_FLOAT(FontSizeBase);
    EXPECT_SAME_FLOAT(FontScaleMain);
    EXPECT_SAME_FLOAT(FontScaleDpi);
    EXPECT_SAME_VEC2(WindowPadding);
    EXPECT_SAME_FLOAT(WindowRounding);
    EXPECT_SAME_FLOAT(WindowBorderSize);
    EXPECT_SAME_VEC2(WindowMinSize);
    EXPECT_SAME_FLOAT(WindowBorderHoverPadding);
    EXPECT_SAME_FLOAT(ChildRounding);
    EXPECT_SAME_FLOAT(ChildBorderSize);
    EXPECT_SAME_FLOAT(PopupRounding);
    EXPECT_SAME_FLOAT(PopupBorderSize);
    EXPECT_SAME_VEC2(FramePadding);
    EXPECT_SAME_FLOAT(FrameBorderSize);
    EXPECT_SAME_FLOAT(FrameRounding);
    EXPECT_SAME_VEC2(ItemSpacing);
    EXPECT_SAME_VEC2(ItemInnerSpacing);
    EXPECT_SAME_VEC2(CellPadding);
    EXPECT_SAME_VEC2(TouchExtraPadding);
    EXPECT_SAME_FLOAT(IndentSpacing);
    EXPECT_SAME_FLOAT(ColumnsMinSpacing);
    EXPECT_SAME_FLOAT(ScrollbarSize);
    EXPECT_SAME_FLOAT(ScrollbarRounding);
    EXPECT_SAME_FLOAT(ScrollbarPadding);
    EXPECT_SAME_FLOAT(GrabMinSize);
    EXPECT_SAME_FLOAT(GrabRounding);
    EXPECT_SAME_FLOAT(LogSliderDeadzone);
    EXPECT_SAME_FLOAT(ImageRounding);
    EXPECT_SAME_FLOAT(ImageBorderSize);
    EXPECT_SAME_FLOAT(TabRounding);
    EXPECT_SAME_FLOAT(TabBorderSize);
    EXPECT_SAME_FLOAT(TabMinWidthBase);
    EXPECT_SAME_FLOAT(TabMinWidthShrink);
    EXPECT_SAME_FLOAT(TabCloseButtonMinWidthSelected);
    EXPECT_SAME_FLOAT(TabCloseButtonMinWidthUnselected);
    EXPECT_SAME_FLOAT(TabBarBorderSize);
    EXPECT_SAME_FLOAT(TabBarOverlineSize);
    EXPECT_SAME_FLOAT(TreeLinesSize);
    EXPECT_SAME_FLOAT(TreeLinesRounding);
    EXPECT_SAME_FLOAT(MenuItemRounding);
    EXPECT_SAME_FLOAT(SelectableRounding);
    EXPECT_SAME_FLOAT(DragDropTargetRounding);
    EXPECT_SAME_FLOAT(DragDropTargetBorderSize);
    EXPECT_SAME_FLOAT(DragDropTargetPadding);
    EXPECT_SAME_FLOAT(ColorMarkerSize);
    EXPECT_SAME_FLOAT(InputTextCursorSize);
    EXPECT_SAME_FLOAT(SeparatorSize);
    EXPECT_SAME_FLOAT(SeparatorTextBorderSize);
    EXPECT_SAME_VEC2(SeparatorTextPadding);
    EXPECT_SAME_FLOAT(DockingSeparatorSize);
    EXPECT_SAME_VEC2(DisplayWindowPadding);
    EXPECT_SAME_VEC2(DisplaySafeAreaPadding);
    EXPECT_SAME_FLOAT(MouseCursorScale);
    EXPECT_SAME_FLOAT(DisabledAlpha);
#undef EXPECT_SAME_VEC2
#undef EXPECT_SAME_FLOAT
}

ImGuiStyle freshStyle(float displayScale, float userScale) {
    UiStyleScaler scaler;
    ImGuiStyle style;
    scaler.start(editor::designStyle(), displayScale, style);
    (void)scaler.setUserScale(userScale, style);
    return style;
}

constexpr std::array<float, 3> displayScales{1.0F, 1.25F, 1.5F};

TEST(UiStyle, ScaleChangesRepeated_EndAtTheFreshStyle) {
    for (const float display : displayScales) {
        UiStyleScaler scaler;
        ImGuiStyle style;
        scaler.start(editor::designStyle(), display, style);
        for (int round = 0; round < 50; ++round) {
            for (const float scale : {0.9F, 1.5F, 1.25F, 1.0F, 1.25F, 1.5F, 1.25F, 1.5F, 1.0F}) {
                (void)scaler.setUserScale(scale, style);
            }
        }
        SCOPED_TRACE(display);
        expectSameSizes(style, freshStyle(display, 1.0F));
        for (const float scale : {0.9F, 1.25F, 1.5F}) {
            (void)scaler.setUserScale(scale, style);
            expectSameSizes(style, freshStyle(display, scale));
        }
    }
}

TEST(UiStyle, AutoScaleTogglesAndWindowHeights_EndAtTheFreshStyle) {
    editor::EditorPreferences preferences;
    UiStyleScaler scaler;
    ImGuiStyle style;
    scaler.start(editor::designStyle(), 1.0F, style);
    // A window dragged taller and shorter, with auto-scaling switched on and off and every
    // preset tried on the way, as the Editor does once per frame.
    for (int round = 0; round < 20; ++round) {
        for (float height = 540.0F; height <= 1440.0F; height += 37.0F) {
            preferences.autoScaleWithWindow = (static_cast<int>(height) / 37 + round) % 3 != 0;
            preferences.uiScalePercent =
                editor::uiScalePresetsPercent.at(static_cast<std::size_t>(round) % 4U);
            (void)scaler.setUserScale(editor::uiScaleFor(preferences, height), style);
        }
    }
    preferences = editor::EditorPreferences();
    for (const float height : {720.0F, 1080.0F, 1440.0F}) {
        (void)scaler.setUserScale(editor::uiScaleFor(preferences, height), style);
        SCOPED_TRACE(height);
        expectSameSizes(style, freshStyle(1.0F, editor::uiScaleFor(preferences, height)));
    }
}

TEST(UiStyle, DesignAt100Percent_KeepsDearImGuiSafeAreaPadding) {
    // The main menu bar moves its items down by the safe-area padding minus the frame padding;
    // that padding growing with each scale change pushed the menus onto the toolbar.
    const ImGuiStyle style = freshStyle(1.0F, 1.0F);
    EXPECT_EQ(style.DisplaySafeAreaPadding.x, ImGuiStyle().DisplaySafeAreaPadding.x);
    EXPECT_EQ(style.DisplaySafeAreaPadding.y, ImGuiStyle().DisplaySafeAreaPadding.y);
    EXPECT_LE(style.DisplaySafeAreaPadding.y, style.FramePadding.y);
}

TEST(UiStyle, ScaleNotAboveZero_IsIgnored) {
    UiStyleScaler scaler;
    ImGuiStyle style;
    scaler.start(editor::designStyle(), 1.0F, style);
    EXPECT_FALSE(scaler.setUserScale(0.0F, style));
    EXPECT_FALSE(scaler.setUserScale(-1.0F, style));
    EXPECT_FALSE(scaler.setUserScale(1.0F, style));
    EXPECT_TRUE(scaler.setUserScale(1.25F, style));
    EXPECT_EQ(scaler.userScale(), 1.25F);
}

// Where the main menu bar, its first menu and the toolbar below it end up in a frame.
struct BarLayout {
    float fontSize = 0.0F;
    float menuBarTop = 0.0F;
    float menuBarBottom = 0.0F;
    float menuLabelTop = 0.0F;
    float menuLabelBottom = 0.0F;
    float toolbarTop = 0.0F;
    float toolbarBottom = 0.0F;
};

// A Dear ImGui context with no window and no renderer, drawing the menu bar and the toolbar the
// way MainWindowView does.
class HeadlessUi {
public:
    HeadlessUi()
        : context_(ImGui::CreateContext()) {
        ImGui::SetCurrentContext(context_);
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(1280.0F, 720.0F);
        io.DeltaTime = 1.0F / 60.0F;
        io.IniFilename = nullptr;
        // Glyphs are baked on demand; nothing uploads them, which the layout does not need.
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        io.Fonts->AddFontDefaultVector();
        scaler_.start(editor::designStyle(), 1.0F, ImGui::GetStyle());
    }
    ~HeadlessUi() { ImGui::DestroyContext(context_); }
    HeadlessUi(const HeadlessUi&) = delete;
    HeadlessUi& operator=(const HeadlessUi&) = delete;

    // Sets the scale after a frame, as MainWindowView::applyPreferences() does.
    void setScale(float scale) {
        ImGui::SetCurrentContext(context_);
        (void)scaler_.setUserScale(scale, ImGui::GetStyle());
    }

    BarLayout frame() {
        ImGui::SetCurrentContext(context_);
        ImGui::NewFrame();
        BarLayout layout;
        layout.fontSize = ImGui::GetFontSize();
        if (ImGui::BeginMainMenuBar()) {
            layout.menuBarTop = ImGui::GetWindowPos().y;
            layout.menuBarBottom = ImGui::GetWindowPos().y + ImGui::GetWindowSize().y;
            if (ImGui::BeginMenu("File")) {
                ImGui::EndMenu();
            }
            layout.menuLabelTop = ImGui::GetItemRectMin().y;
            layout.menuLabelBottom = ImGui::GetItemRectMax().y;
            ImGui::EndMainMenuBar();
        }
        const ImGuiStyle& style = ImGui::GetStyle();
        const float height = ImGui::GetFrameHeight() + 2.0F * style.WindowPadding.y;
        if (ImGui::BeginViewportSideBar("##Toolbar", ImGui::GetMainViewport(), ImGuiDir_Up, height,
                                        ImGuiWindowFlags_NoSavedSettings)) {
            layout.toolbarTop = ImGui::GetWindowPos().y;
            layout.toolbarBottom = ImGui::GetWindowPos().y + ImGui::GetWindowSize().y;
            ImGui::Button("Play");
        }
        ImGui::End();
        ImGui::Render();
        return layout;
    }

    // The layout once it has settled after a scale change.
    BarLayout settled() {
        (void)frame();
        return frame();
    }

private:
    ImGuiContext* context_;
    UiStyleScaler scaler_;
};

void expectSameLayout(const BarLayout& actual, const BarLayout& expected) {
    EXPECT_EQ(actual.fontSize, expected.fontSize);
    EXPECT_EQ(actual.menuBarTop, expected.menuBarTop);
    EXPECT_EQ(actual.menuBarBottom, expected.menuBarBottom);
    EXPECT_EQ(actual.menuLabelTop, expected.menuLabelTop);
    EXPECT_EQ(actual.menuLabelBottom, expected.menuLabelBottom);
    EXPECT_EQ(actual.toolbarTop, expected.toolbarTop);
    EXPECT_EQ(actual.toolbarBottom, expected.toolbarBottom);
}

void expectToolbarBelowMenuBar(const BarLayout& layout) {
    EXPECT_EQ(layout.menuBarTop, 0.0F);
    EXPECT_GE(layout.menuLabelTop, layout.menuBarTop);
    EXPECT_LE(layout.menuLabelBottom, layout.menuBarBottom);
    EXPECT_EQ(layout.toolbarTop, layout.menuBarBottom);
    EXPECT_GT(layout.toolbarBottom, layout.toolbarTop);
}

BarLayout freshLayout(float scale) {
    HeadlessUi ui;
    ui.setScale(scale);
    return ui.settled();
}

TEST(UiStyle, PresetChangesRepeated_KeepToolbarRightBelowMenuBar) {
    std::vector<BarLayout> fresh;
    for (const int percent : editor::uiScalePresetsPercent) {
        fresh.push_back(freshLayout(static_cast<float>(percent) / 100.0F));
        expectToolbarBelowMenuBar(fresh.back());
    }
    // Back and forth between the large scales, then through all of them, as in a hand test.
    constexpr std::array<std::size_t, 10> presets{2, 3, 2, 3, 2, 3, 1, 0, 3, 1};
    HeadlessUi ui;
    for (int round = 0; round < 25; ++round) {
        for (const std::size_t preset : presets) {
            ui.setScale(static_cast<float>(editor::uiScalePresetsPercent.at(preset)) / 100.0F);
            const BarLayout layout = ui.settled();
            SCOPED_TRACE(editor::uiScalePresetsPercent.at(preset));
            expectToolbarBelowMenuBar(layout);
            expectSameLayout(layout, fresh.at(preset));
        }
    }
}

TEST(UiStyle, FontSize_FollowsTheScaleOnly) {
    HeadlessUi ui;
    const float at100 = ui.settled().fontSize;
    for (int round = 0; round < 10; ++round) {
        for (const float scale : {0.9F, 1.5F, 1.25F, 1.0F}) {
            ui.setScale(scale);
            const float fontSize = ui.settled().fontSize;
            // Dear ImGui rounds the size to whole pixels.
            EXPECT_NEAR(fontSize, at100 * scale, 0.5F);
            EXPECT_EQ(fontSize, freshLayout(scale).fontSize);
        }
    }
    EXPECT_EQ(ui.settled().fontSize, at100);
}

// Draws one item in a window of its own under a scripted mouse and reads the item's background
// from what Dear ImGui would draw.
class ItemUnderMouse {
public:
    explicit ItemUnderMouse(std::function<bool()> item)
        : item_(std::move(item))
        , context_(ImGui::CreateContext()) {
        ImGui::SetCurrentContext(context_);
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(400.0F, 300.0F);
        io.DeltaTime = 1.0F / 60.0F;
        io.IniFilename = nullptr;
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        io.Fonts->AddFontDefaultVector();
        ImGui::GetStyle() = editor::designStyle();
        (void)background();
    }
    ~ItemUnderMouse() { ImGui::DestroyContext(context_); }
    ItemUnderMouse(const ItemUnderMouse&) = delete;
    ItemUnderMouse& operator=(const ItemUnderMouse&) = delete;

    void hover() {
        ImGui::GetIO().AddMousePosEvent(centre_.x, centre_.y);
        (void)background();
    }
    void leave() {
        ImGui::GetIO().AddMousePosEvent(390.0F, 290.0F);
        (void)background();
    }
    void press(bool down) {
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, down);
        (void)background();
    }

    // The colour behind the item in a new frame; 0 when nothing is drawn there.
    ImU32 background() {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(0.0F, 0.0F));
        ImGui::SetNextWindowSize(ImVec2(300.0F, 200.0F));
        ImGui::Begin("Items", nullptr, ImGuiWindowFlags_NoDecoration);
        const ImDrawList& drawn = *ImGui::GetWindowDrawList();
        const int before = drawn.VtxBuffer.Size;
        (void)item_();
        // The label is empty, so the background is all the item draws.
        const ImU32 colour = drawn.VtxBuffer.Size > before ? drawn.VtxBuffer[before].col : 0;
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        centre_ = ImVec2((min.x + max.x) / 2.0F, (min.y + max.y) / 2.0F);
        ImGui::End();
        ImGui::Render();
        return colour;
    }

private:
    std::function<bool()> item_;
    ImGuiContext* context_;
    ImVec2 centre_;
};

TEST(UiStyle, Selectable_IsGrayUnderTheMouseAndStaysBlueOnceSelected) {
    bool selected = false;
    ItemUnderMouse row([&selected] {
        const bool clicked = editor::selectable("##Row", selected);
        selected = selected || clicked;
        return clicked;
    });
    const ImU32 gray = ImGui::GetColorU32(ImGuiCol_HeaderHovered);
    const ImU32 blue = ImGui::GetColorU32(ImGuiCol_Header);
    EXPECT_EQ(row.background(), 0U);
    row.hover();
    EXPECT_EQ(row.background(), gray);
    row.press(true);
    row.press(false);
    ASSERT_TRUE(selected);
    EXPECT_EQ(row.background(), blue); // the mouse is still on the row
    row.leave();
    EXPECT_EQ(row.background(), blue);
    row.hover();
    EXPECT_EQ(row.background(), blue);
}

TEST(UiStyle, ToggleButton_IsGrayUnderTheMouseAndStaysBlueWhileOn) {
    bool on = false;
    ItemUnderMouse button([&on] {
        const bool clicked = editor::toggleButton("##Toggle", on, ImVec2(40.0F, 20.0F));
        on = on != clicked;
        return clicked;
    });
    const ImU32 off = ImGui::GetColorU32(ImGuiCol_Button);
    const ImU32 gray = ImGui::GetColorU32(ImGuiCol_ButtonHovered);
    const ImU32 blue = ImGui::GetColorU32(ImGuiCol_ButtonActive);
    EXPECT_EQ(button.background(), off);
    button.hover();
    EXPECT_EQ(button.background(), gray);
    button.press(true);
    button.press(false);
    ASSERT_TRUE(on);
    EXPECT_EQ(button.background(), blue); // the mouse is still on the button
    button.leave();
    EXPECT_EQ(button.background(), blue);
    button.hover();
    button.press(true);
    button.press(false);
    ASSERT_FALSE(on);
    EXPECT_EQ(button.background(), gray);
}

} // namespace
