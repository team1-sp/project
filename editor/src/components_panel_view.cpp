// The Components panel (C-15, C-15b; US-26.1): draws what editor/components_panel.hpp lists.
#include <cfloat>
#include <string>
#include <vector>

#include <imgui.h>

#include "editor/components_panel.hpp"
#include "editor/scene_workspace.hpp"
#include "editor/systems_panel.hpp"
#include "engine/ecs/world.hpp"
#include "main_window_view.hpp"
#include "theme.hpp"
#include <IconsFontAwesome6.h>

namespace editor {

void MainWindowView::refreshComponents() {
    components_.refresh(systems_->world(),
                        projectComponents_ ? projectComponents_() : ProjectComponents{});
    listedTypes_ = &systems_->world().types();
    listedScene_ = scenes_ != nullptr ? scenes_->sceneId() : engine::AssetId{};
}

void MainWindowView::drawComponentsPanel() {
    // The list is a copy: it is made again when the panel comes to the front, when the scripts or
    // the scene were replaced, and with Refresh.
    if (ImGui::IsWindowAppearing() || listedTypes_ != &systems_->world().types() ||
        (scenes_ != nullptr && listedScene_ != scenes_->sceneId())) {
        refreshComponents();
    }
    drawComponentsToolbar();

    const std::vector<const ComponentRow*> rows = components_.rows();
    if (rows.empty() && componentSearch_.front() != '\0') {
        // C-15b (srs.fr.26.6, 26.7).
        ImGui::Spacing();
        ImGui::TextDisabled("No components match \"%s\"", componentSearch_.data());
        if (ImGui::Button("Clear Search")) {
            componentSearch_.fill('\0');
            components_.setSearch({});
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(); // US-26.3
        ImGui::Button(ICON_FA_PLUS " New Component Script...");
        ImGui::EndDisabled();
        return;
    }
    if (!ImGui::BeginTable("##Components", componentColumnCount,
                           ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                               ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchProp)) {
        return;
    }
    for (int i = 0; i < componentColumnCount; ++i) {
        const auto column = static_cast<ComponentColumn>(i);
        const bool wide = column == ComponentColumn::Fields;
        ImGui::TableSetupColumn(componentColumnLabel(column), ImGuiTableColumnFlags_WidthStretch,
                                wide                                  ? 2.0F
                                : column == ComponentColumn::Entities ? 0.5F
                                                                      : 1.0F);
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
    for (int i = 0; i < componentColumnCount; ++i) {
        const auto column = static_cast<ComponentColumn>(i);
        ImGui::TableSetColumnIndex(i);
        std::string label = componentColumnLabel(column);
        if (components_.sortedBy() == column) {
            label += " " ICON_FA_CARET_DOWN; // srs.fr.26.8
        }
        ImGui::TableHeader((label + "###" + std::to_string(i)).c_str());
        if (ImGui::IsItemClicked()) {
            sortComponentsBy_ = column; // after the rows, which point into the list
        }
    }
    const auto cell = [](const std::string& text) {
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(text.c_str());
        if (ImGui::IsItemHovered() &&
            ImGui::GetItemRectSize().x > ImGui::GetContentRegionAvail().x) {
            ImGui::SetTooltip("%s", text.c_str()); // the column cuts it off
        }
    };
    for (const ComponentRow* row : rows) {
        ImGui::TableNextRow();
        cell(row->name);
        cell(row->category);
        cell(joinedNames(row->fields));
        cell(std::to_string(row->entities));
        cell(joinedNames(row->readBy));
        cell(joinedNames(row->writtenBy));
        cell(row->definedIn);
    }
    ImGui::EndTable();
    if (sortComponentsBy_) {
        components_.clickColumn(*sortComponentsBy_);
        sortComponentsBy_.reset();
    }
}

void MainWindowView::drawComponentsToolbar() {
    const auto filter = [this](const char* label, ComponentFilter value) {
        const bool active = components_.filter() == value;
        if (active) {
            ImGui::PushStyleColor(ImGuiCol_Button, themeColor::accent);
        }
        if (ImGui::Button(label)) {
            components_.setFilter(value);
        }
        if (active) {
            ImGui::PopStyleColor();
        }
        ImGui::SameLine();
    };
    filter("All", ComponentFilter::All);
    filter("Built in", ComponentFilter::BuiltIn);
    filter("Project", ComponentFilter::Project);
    const char* refresh = ICON_FA_ROTATE " Refresh";
    const float refreshWidth =
        ImGui::CalcTextSize(refresh).x + ImGui::GetStyle().FramePadding.x * 2.0F;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - refreshWidth -
                            ImGui::GetStyle().ItemSpacing.x);
    if (searchFocusPending_ && panels_.active() == Panel::Components) {
        ImGui::SetKeyboardFocusHere(); // srs.fr.16.16
        searchFocusPending_ = false;
    }
    if (ImGui::InputTextWithHint("##ComponentSearch", ICON_FA_MAGNIFYING_GLASS " Search components",
                                 componentSearch_.data(), componentSearch_.size())) {
        components_.setSearch(componentSearch_.data());
    }
    ImGui::SameLine();
    if (ImGui::Button(refresh)) {
        refreshComponents(); // srs.fr.26.9
    }
}

} // namespace editor
