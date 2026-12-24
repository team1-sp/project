// The main window's docks (US-14.3; srs.fr.14.12 to 14.19, 14.21), used with the mouse through a
// Dear ImGui context without a window or renderer.
#include <functional>
#include <map>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <imgui.h>
#include <imgui_internal.h>

#include "editor/main_menu.hpp"
#include "editor/panel_layout.hpp"
#include "panel_dock.hpp"
#include "ui_style.hpp"

namespace {

using editor::Panel;

class PanelDockTest : public testing::Test {
protected:
    PanelDockTest()
        : context_(ImGui::CreateContext()) {
        ImGui::SetCurrentContext(context_);
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(1280.0F, 720.0F);
        io.DeltaTime = 1.0F / 60.0F;
        io.IniFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        io.Fonts->AddFontDefaultVector();
        ImGui::GetStyle() = editor::designStyle();
        frames(4);
    }
    ~PanelDockTest() override { ImGui::DestroyContext(context_); }

    void frame() {
        drawn.clear();
        menuDrawn = false;
        ImGui::NewFrame();
        dock.draw({
            // The Console's tab text changes and its ID does not (US-24.1).
            [this](Panel panel) {
                return panel == Panel::Console
                           ? "Console " + std::to_string(++messages) + "###Console"
                           : std::string(editor::panelName(panel));
            },
            [this](Panel panel) { drawn[panel] = ImGui::GetWindowSize(); },
            [this] {
                menuDrawn = true;
                ImGui::TextUnformatted("menu");
            },
        });
        ImGui::Render();
    }
    void frames(int count) {
        for (int i = 0; i < count; ++i) {
            frame();
        }
    }

    static ImGuiWindow& window(Panel panel) {
        ImGuiWindow* const found = ImGui::FindWindowByName(
            panel == Panel::Console ? "###Console" : editor::panelName(panel));
        IM_ASSERT(found != nullptr);
        return *found;
    }
    static ImVec2 tabOf(Panel panel) { return window(panel).DC.DockTabItemRect.GetCenter(); }
    static ImVec2 centreOf(Panel panel) { return window(panel).Rect().GetCenter(); }
    static ImGuiID dockOf(Panel panel) { return window(panel).DockId; }
    // In front in its dock, or floating.
    static bool isShown(Panel panel) {
        const ImGuiWindow& w = window(panel);
        return w.Active && (!w.DockIsActive || w.DockTabIsVisible);
    }

    void moveTo(ImVec2 position) {
        ImGui::GetIO().AddMousePosEvent(position.x, position.y);
        frames(2);
    }
    void button(int mouseButton, bool down) {
        ImGui::GetIO().AddMouseButtonEvent(mouseButton, down);
        frames(2);
    }
    void click(ImVec2 position, int mouseButton = 0) {
        moveTo(position);
        button(mouseButton, true);
        button(mouseButton, false);
        frames(2);
    }
    // Presses on the panel's tab, pulls it out of its dock and drops it at `target`.
    void dragTab(Panel panel, ImVec2 target) {
        const ImVec2 from = tabOf(panel);
        moveTo(from);
        button(0, true);
        for (int step = 1; step <= 8; ++step) {
            const float t = static_cast<float>(step) / 8.0F;
            moveTo(ImVec2(from.x + (target.x - from.x) * t, from.y + (target.y - from.y) * t));
        }
        frames(4);
        button(0, false);
        frames(4);
    }
    // How far the drop mark of a dock's edge is from the mark in its centre.
    static float edgeMarkOffset() {
        const float half = ImTrunc(ImGui::GetFontSize() * 1.5F);
        return ImTrunc(half * 2.4F);
    }

    editor::PanelLayout layout;
    editor::PanelDock dock{layout};
    std::map<Panel, ImVec2> drawn; // the panels whose contents the last frame drew
    bool menuDrawn = false;
    int messages = 0;

private:
    ImGuiContext* context_;
};

} // namespace

// srs.fr.14.1.
TEST_F(PanelDockTest, Start_ShowsTheDefaultLayout) {
    EXPECT_TRUE(isShown(Panel::Scene));
    EXPECT_TRUE(isShown(Panel::Hierarchy));
    EXPECT_TRUE(isShown(Panel::Project));
    EXPECT_TRUE(isShown(Panel::Inspector));
    EXPECT_FALSE(isShown(Panel::Game));
    EXPECT_FALSE(isShown(Panel::Console));
    EXPECT_EQ(dockOf(Panel::Scene), dockOf(Panel::Game));
    EXPECT_EQ(dockOf(Panel::Project), dockOf(Panel::Console));
    EXPECT_NE(dockOf(Panel::Scene), dockOf(Panel::Hierarchy));
}

// srs.fr.14.12.
TEST_F(PanelDockTest, ClickOnTab_ShowsThePanelInItsDock) {
    click(tabOf(Panel::Game));
    EXPECT_TRUE(isShown(Panel::Game));
    EXPECT_FALSE(isShown(Panel::Scene));
    EXPECT_EQ(layout.active(), Panel::Game);
}

// srs.fr.14.13.
TEST_F(PanelDockTest, DragTabOntoAnotherDocksTabs_MovesItThere) {
    dragTab(Panel::Console, tabOf(Panel::Hierarchy));
    EXPECT_EQ(dockOf(Panel::Console), dockOf(Panel::Hierarchy));
    EXPECT_NE(dockOf(Panel::Console), dockOf(Panel::Project));
    EXPECT_TRUE(isShown(Panel::Console));
}

TEST_F(PanelDockTest, DragTabOntoTheMiddleOfAnotherDock_MovesItThere) {
    dragTab(Panel::Console, centreOf(Panel::Hierarchy));
    EXPECT_EQ(dockOf(Panel::Console), dockOf(Panel::Hierarchy));
}

// srs.fr.14.14.
TEST_F(PanelDockTest, DragTabOntoADocksEdge_SplitsTheDock) {
    const float sceneWidth = window(Panel::Scene).Size.x;
    const ImVec2 centre = centreOf(Panel::Scene);

    dragTab(Panel::Console, ImVec2(centre.x - edgeMarkOffset(), centre.y));

    EXPECT_NE(dockOf(Panel::Console), dockOf(Panel::Scene));
    EXPECT_TRUE(isShown(Panel::Console));
    EXPECT_TRUE(isShown(Panel::Scene));
    EXPECT_LT(window(Panel::Console).Pos.x, window(Panel::Scene).Pos.x);
    EXPECT_FLOAT_EQ(window(Panel::Console).Pos.y, window(Panel::Scene).Pos.y);
    EXPECT_LT(window(Panel::Scene).Size.x, sceneWidth);
}

// srs.fr.14.15.
TEST_F(PanelDockTest, DropTabWhereNoDockAcceptsIt_FloatsInsideTheMainWindow) {
    const ImVec2 centre = centreOf(Panel::Scene);

    dragTab(Panel::Inspector, ImVec2(centre.x + 150.0F, centre.y + 120.0F));

    const ImGuiWindow& inspector = window(Panel::Inspector);
    ASSERT_NE(inspector.DockNode, nullptr); // it keeps its tab
    EXPECT_TRUE(inspector.DockNode->IsFloatingNode());
    EXPECT_TRUE(isShown(Panel::Inspector));
    EXPECT_EQ(inspector.Viewport, ImGui::GetMainViewport());
}

// srs.fr.14.16.
TEST_F(PanelDockTest, RightClickOnTab_OpensTheMenuForThatPanel) {
    click(tabOf(Panel::Console), 1);
    EXPECT_TRUE(menuDrawn);
    EXPECT_EQ(layout.active(), Panel::Console);
}

TEST_F(PanelDockTest, ClickOnTheDocksMenuButton_OpensTheMenuForItsFrontPanel) {
    const ImGuiDockNode& node = *window(Panel::Inspector).DockNode;
    const ImGuiStyle& style = ImGui::GetStyle();
    const float half = ImGui::GetFontSize() * 0.5F;
    click(ImVec2(node.Pos.x + node.Size.x - style.WindowBorderSize - style.FramePadding.x - half,
                 node.Pos.y + style.FramePadding.y + half));
    EXPECT_TRUE(menuDrawn);
    EXPECT_EQ(layout.active(), Panel::Inspector);
}

TEST_F(PanelDockTest, ClickInsideAPanel_OpensNoMenu) {
    click(centreOf(Panel::Scene));
    click(centreOf(Panel::Scene), 1);
    EXPECT_FALSE(menuDrawn);
    EXPECT_EQ(layout.active(), Panel::Scene);
}

// srs.fr.14.17.
TEST_F(PanelDockTest, Maximize_FillsTheMainWindowAndRestoresTheLayout) {
    const ImVec2 size = window(Panel::Inspector).Size;
    const ImGuiID home = dockOf(Panel::Inspector);

    layout.toggleMaximized(Panel::Inspector);
    frames(3);
    EXPECT_EQ(drawn.at(Panel::Inspector).x, 1280.0F);
    EXPECT_EQ(drawn.at(Panel::Inspector).y, 720.0F);
    EXPECT_EQ(layout.active(), Panel::Inspector);

    layout.toggleMaximized(Panel::Inspector);
    frames(3);
    EXPECT_EQ(dockOf(Panel::Inspector), home);
    EXPECT_EQ(drawn.at(Panel::Inspector).x, size.x);
    EXPECT_EQ(layout.active(), Panel::Inspector);
}

// srs.fr.14.18, 14.22.
TEST_F(PanelDockTest, CloseThenShow_PanelComesBackInItsDock) {
    const ImGuiID home = dockOf(Panel::Inspector);
    const ImVec2 position = window(Panel::Inspector).Pos;

    layout.close(Panel::Inspector);
    frames(4);
    EXPECT_FALSE(drawn.contains(Panel::Inspector));

    layout.show(Panel::Inspector);
    frames(4);
    EXPECT_TRUE(isShown(Panel::Inspector));
    EXPECT_EQ(dockOf(Panel::Inspector), home);
    EXPECT_EQ(window(Panel::Inspector).Pos.x, position.x);
    EXPECT_EQ(layout.active(), Panel::Inspector);
}

// srs.fr.14.19.
TEST_F(PanelDockTest, AddTab_ShowsThePanelInTheSameDock) {
    layout.close(Panel::Console);
    frames(3);

    layout.addTab(Panel::Console, Panel::Inspector);
    frames(4);

    EXPECT_EQ(dockOf(Panel::Console), dockOf(Panel::Inspector));
    EXPECT_TRUE(isShown(Panel::Console));
    EXPECT_FALSE(isShown(Panel::Inspector));
}

TEST_F(PanelDockTest, AddTab_AssistantThatWasNeverOpen_GoesBesideTheScene) {
    layout.addTab(Panel::Assistant, Panel::Scene);
    frames(4);
    EXPECT_EQ(dockOf(Panel::Assistant), dockOf(Panel::Scene));
    EXPECT_TRUE(isShown(Panel::Assistant));
}

// srs.fr.14.21.
TEST_F(PanelDockTest, Reset_RestoresTheDefaultLayout) {
    std::map<Panel, ImVec2> before;
    for (int i = 0; i < editor::panelCount; ++i) {
        const auto panel = static_cast<Panel>(i);
        if (layout.isOpen(panel)) {
            before[panel] = window(panel).Pos;
        }
    }
    dragTab(Panel::Console, centreOf(Panel::Hierarchy));
    const ImVec2 centre = centreOf(Panel::Scene);
    dragTab(Panel::Inspector, ImVec2(centre.x + 150.0F, centre.y + 120.0F));
    layout.close(Panel::Project);
    layout.toggleMaximized(Panel::Scene);
    frames(3);

    layout.reset();
    frames(5);

    for (const auto& [panel, position] : before) {
        EXPECT_EQ(window(panel).Pos.x, position.x) << editor::panelName(panel);
        EXPECT_EQ(window(panel).Pos.y, position.y) << editor::panelName(panel);
    }
    EXPECT_TRUE(isShown(Panel::Scene));
    EXPECT_TRUE(isShown(Panel::Hierarchy));
    EXPECT_TRUE(isShown(Panel::Project));
}
