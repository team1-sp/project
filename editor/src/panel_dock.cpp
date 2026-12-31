#include "panel_dock.hpp"

#include <functional>
#include <optional>
#include <string>

#include <imgui.h>
#include <imgui_internal.h>

#include <IconsFontAwesome6.h>

namespace editor {

namespace {

constexpr const char* dockSpaceName = "MainDockSpace";
constexpr const char* maximizedWindow = "##MaximizedPanel";
constexpr const char* menuPopup = "##PanelTabMenu";

// The Default layout of srs.fr.14.1 and B-01, built in the dock space `dockSpaceId`.
void buildDefaultLayout(ImGuiID dockSpaceId, const ImGuiViewport& viewport,
                        const std::function<std::string(Panel)>& title) {
    constexpr float sidePanelShare = 0.2F;
    constexpr float inspectorShare = 0.25F;
    constexpr float bottomShare = 0.3F;

    ImGui::DockBuilderRemoveNode(dockSpaceId);
    ImGui::DockBuilderAddNode(dockSpaceId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockSpaceId, viewport.WorkSize);

    ImGuiID centre = dockSpaceId;
    const ImGuiID bottom =
        ImGui::DockBuilderSplitNode(centre, ImGuiDir_Down, bottomShare, nullptr, &centre);
    const ImGuiID left =
        ImGui::DockBuilderSplitNode(centre, ImGuiDir_Left, sidePanelShare, nullptr, &centre);
    const ImGuiID right =
        ImGui::DockBuilderSplitNode(centre, ImGuiDir_Right, inspectorShare, nullptr, &centre);

    const auto dock = [&title](Panel panel, ImGuiID node) {
        ImGui::DockBuilderDockWindow(title(panel).c_str(), node);
    };
    dock(Panel::Hierarchy, left);
    dock(Panel::Systems, left);
    dock(Panel::Scene, centre);
    dock(Panel::Game, centre);
    dock(Panel::Inspector, right);
    dock(Panel::Assistant, right);
    dock(Panel::Project, bottom);
    dock(Panel::Console, bottom);
    dock(Panel::Components, bottom);
    ImGui::DockBuilderFinish(dockSpaceId);
}

// Dear ImGui calls this where its own dock menu would be. Closing that menu and leaving a mark on
// the dock lets PanelDock open the panel tab menu instead.
void markMenuRequest(ImGuiContext* /*context*/, ImGuiDockNode* node, ImGuiTabBar* /*tabs*/) {
    node->HostWindow->StateStorage.SetBool(node->ID, true);
    ImGui::CloseCurrentPopup();
}

ImGuiWindowClass panelClass() {
    ImGuiWindowClass result;
    // A floating panel has a tab and a ⋮ button too.
    result.DockingAlwaysTabBar = true;
    result.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_NoCloseButton;
    return result;
}

} // namespace

void PanelDock::draw(const Parts& parts) {
    const ImGuiViewport& viewport = *ImGui::GetMainViewport();
    ImGui::GetCurrentContext()->DockNodeWindowMenuHandler = &markMenuRequest;

    const PanelLayout::Changes changes = layout_.takeChanges();
    const ImGuiID dockSpaceId = ImGui::GetID(dockSpaceName);
    if (layoutAge_ == 0 || changes.reset) {
        buildDefaultLayout(dockSpaceId, viewport, parts.title);
        layoutAge_ = 0;
    }
    const ImGuiWindowClass dockClass = panelClass();
    ImGui::DockSpaceOverViewport(dockSpaceId, &viewport, ImGuiDockNodeFlags_None, &dockClass);

    std::optional<Panel> front = changes.front;
    ImGuiID dockInto = 0;
    if (changes.addedTab) {
        const ImGuiWindow* beside =
            ImGui::FindWindowByName(parts.title(changes.addedTab->beside).c_str());
        dockInto = beside != nullptr ? beside->DockId : 0;
        nextFront_ = front;
        front.reset();
    } else if (nextFront_) {
        front = front ? front : nextFront_;
        nextFront_.reset();
    }
    // The keyboard goes back to the panel that no longer fills the main window.
    const std::optional<Panel> maximized = layout_.maximized();
    if (!front && !maximized && maximizedBefore_ && layout_.isOpen(*maximizedBefore_)) {
        front = maximizedBefore_;
    }

    for (int i = 0; i < panelCount; ++i) {
        const auto panel = static_cast<Panel>(i);
        if (!layout_.isOpen(panel)) {
            continue;
        }
        ImGui::SetNextWindowClass(&dockClass);
        if (changes.addedTab && changes.addedTab->panel == panel && dockInto != 0) {
            ImGui::SetNextWindowDockID(dockInto, ImGuiCond_Always);
        }
        // The Default layout starts with Scene, Hierarchy and Project in front of the others.
        const bool startsInFront =
            panel == Panel::Scene || panel == Panel::Hierarchy || panel == Panel::Project;
        if (front == panel || (layoutAge_ == 1 && startsInFront && !front)) {
            ImGui::SetNextWindowFocus();
        }
        drawPanel(panel, parts);
    }
    if (const std::optional<Panel> panel = layout_.maximized()) {
        drawMaximized(*panel, parts);
    }
    maximizedBefore_ = layout_.maximized();
    if (layoutAge_ < 2) {
        ++layoutAge_;
    }
    drawMenuButtons(parts);
    drawMenu(parts);
}

void PanelDock::drawPanel(Panel panel, const Parts& parts) {
    // Only the AI Assistant's tab has a close button of its own.
    bool open = true;
    const bool visible =
        ImGui::Begin(parts.title(panel).c_str(), panel == Panel::Assistant ? &open : nullptr);
    // After Begin() the last item is the panel's tab.
    if (ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right)) {
        openMenu(panel);
    }
    if (visible) {
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows)) {
            layout_.setActive(panel);
        }
        if (layout_.maximized() == panel) {
            ImGui::TextDisabled("Maximized");
        } else {
            parts.contents(panel);
        }
    }
    ImGui::End();
    if (!open) {
        layout_.close(panel);
    }
}

void PanelDock::drawMaximized(Panel panel, const Parts& parts) {
    // The whole area between the toolbar and the status bar, like Maximize on Play (DEC-94.1).
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    if (maximizedBefore_ != panel) {
        ImGui::SetNextWindowFocus();
    }
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                       ImGuiWindowFlags_NoDocking |
                                       ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin(maximizedWindow, nullptr, flags)) {
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows)) {
            layout_.setActive(panel);
        }
        const float button = ImGui::GetFrameHeight();
        ImGui::AlignTextToFramePadding();
        const std::string title = parts.title(panel);
        ImGui::TextUnformatted(title.substr(0, title.find("##")).c_str());
        bool menu = ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right);
        ImGui::SameLine();
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - button);
        menu |= ImGui::Button(ICON_FA_ELLIPSIS_VERTICAL "##PanelMenu", ImVec2(button, button));
        if (menu) {
            openMenu(panel);
        }
        ImGui::Separator();
        parts.contents(panel);
    }
    ImGui::End();
}

void PanelDock::openMenu(Panel panel) {
    layout_.setActive(panel);
    menuOpenPending_ = true;
}

void PanelDock::drawMenuButtons(const Parts& parts) {
    const ImGuiContext& context = *ImGui::GetCurrentContext();
    const ImGuiStyle& style = ImGui::GetStyle();
    for (int i = 0; i < panelCount; ++i) {
        const auto panel = static_cast<Panel>(i);
        const ImGuiWindow* window = ImGui::FindWindowByName(parts.title(panel).c_str());
        if (!layout_.isOpen(panel) || window == nullptr || window->DockNode == nullptr ||
            window->DockNode->VisibleWindow != window || window->DockNode->HostWindow == nullptr ||
            !window->DockNode->HasWindowMenuButton) {
            continue;
        }
        const ImGuiDockNode& node = *window->DockNode;
        ImGuiStorage& marks = node.HostWindow->StateStorage;
        if (marks.GetBool(node.ID)) {
            marks.SetBool(node.ID, false);
            openMenu(panel);
        }
        // Dear ImGui draws a list icon on the button; the design has a ⋮ there (E-07).
        const float size = ImGui::GetFontSize();
        const ImVec2 min(node.Pos.x + node.Size.x - style.WindowBorderSize - style.FramePadding.x -
                             size,
                         node.Pos.y + style.FramePadding.y);
        const ImVec2 max(min.x + size, min.y + size);
        const ImGuiID id = ImGui::DockNodeGetWindowMenuButtonId(&node);
        const bool hovered = context.HoveredId == id || context.HoveredIdPreviousFrame == id;
        ImDrawList& drawList = *node.HostWindow->DrawList;
        drawList.PushClipRect(min, max);
        drawList.AddRectFilled(
            min, max,
            ImGui::GetColorU32(node.IsFocused ? ImGuiCol_TitleBgActive : ImGuiCol_TitleBg));
        if (hovered) {
            drawList.AddRectFilled(min, max, ImGui::GetColorU32(ImGuiCol_ButtonHovered));
        }
        const ImVec2 glyph = ImGui::CalcTextSize(ICON_FA_ELLIPSIS_VERTICAL);
        drawList.AddText(ImVec2((min.x + max.x - glyph.x) * 0.5F, (min.y + max.y - glyph.y) * 0.5F),
                         ImGui::GetColorU32(ImGuiCol_Text), ICON_FA_ELLIPSIS_VERTICAL);
        drawList.PopClipRect();
    }
}

void PanelDock::drawMenu(const Parts& parts) {
    if (menuOpenPending_) {
        menuOpenPending_ = false;
        ImGui::OpenPopup(menuPopup);
    }
    if (ImGui::BeginPopup(menuPopup)) {
        parts.menu();
        ImGui::EndPopup();
    }
}

} // namespace editor
