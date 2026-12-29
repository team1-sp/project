// The Systems panel (C-09, US-25.1 to US-25.3): draws what editor/systems_panel.hpp lists.
#include <algorithm>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "dialog_input.hpp"
#include "editor/inspector.hpp"
#include "editor/systems_panel.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "main_window_view.hpp"
#include "theme.hpp"
#include "ui_style.hpp"
#include <IconsFontAwesome6.h>

namespace editor {

namespace {

constexpr const char* systemPayload = "AEGIS_SYSTEM";

// srs.fr.25.8: why the handle or the checkbox just drawn is disabled.
void explainEngineSystem(const SystemRow& row) {
    if (row.alwaysRuns && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("Engine system: always runs");
    }
}

} // namespace

void MainWindowView::drawSystemsPanel() {
    if (ImGui::Button("Reset Order")) {
        ImGui::OpenPopup("Reset Order##Confirm");
    }
    drawResetOrderDialog();

    const engine::World& world = systems_->world();
    const float available = ImGui::GetContentRegionAvail().y;
    const float listHeight = selectedSystem_.empty() ? available : available * 0.62F;
    // Changed after the rows are drawn, so a row never shows an order that is gone.
    std::optional<std::pair<engine::SystemId, engine::SystemId>> moved;
    if (ImGui::BeginTable("##Systems", 4, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg,
                          ImVec2(0.0F, listHeight))) {
        const float font = ImGui::GetFontSize();
        ImGui::TableSetupColumn("##Handle", ImGuiTableColumnFlags_WidthFixed, font);
        ImGui::TableSetupColumn("System, by tick phase", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("ms", ImGuiTableColumnFlags_WidthFixed, font * 3.0F);
        ImGui::TableSetupColumn("On", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableHeadersRow();
        for (const SystemPhase& phase : systemPhases(world)) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(1);
            ImGui::TextDisabled("%s", phase.label.c_str());
            for (const SystemRow& row : phase.rows) {
                if (const std::optional<engine::SystemId> dropped = drawSystemRow(row)) {
                    moved.emplace(*dropped, row.id);
                }
            }
        }
        // srs.fr.25.7: no handle and no checkbox, because this is no system of the tick.
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextDisabled(ICON_FA_LOCK);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted("Per render frame · read-only");
        ImGui::PushStyleColor(ImGuiCol_Text, themeColor::mutedText);
        ImGui::TextWrapped("Camera follow and bounds · Rendering and presentation · once per "
                           "render frame, not per tick; not reorderable");
        ImGui::PopStyleColor();
        ImGui::EndTable();
    }
    if (moved) {
        (void)systems_->move(moved->first, moved->second); // srs.fr.25.3
    }
    drawSystemDetails();
}

std::optional<engine::SystemId> MainWindowView::drawSystemRow(const SystemRow& row) {
    std::optional<engine::SystemId> dropped;
    const engine::SystemScheduler& systems = systems_->world().systems();
    ImGui::PushID(static_cast<int>(row.id));
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::BeginDisabled(row.alwaysRuns);
    ImGui::Selectable(ICON_FA_GRIP_LINES "##Handle");
    if (ImGui::IsItemHovered()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    }
    if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoDisableHover)) {
        ImGui::SetDragDropPayload(systemPayload, &row.id, sizeof row.id);
        ImGui::TextUnformatted(row.name.c_str());
        ImGui::EndDragDropSource();
    }
    explainEngineSystem(row);
    ImGui::EndDisabled();

    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    const std::string label = std::to_string(row.number) + "  " + row.name;
    if (!row.enabled) {
        ImGui::PushStyleColor(ImGuiCol_Text, themeColor::mutedText);
    }
    // srs.fr.25.5: a click shows, or hides, the system's components below the list.
    if (selectable(label.c_str(), selectedSystem_ == row.name)) {
        selectedSystem_ = selectedSystem_ == row.name ? std::string() : row.name;
    }
    if (!row.enabled) {
        ImGui::PopStyleColor();
    }
    if (ImGui::BeginDragDropTarget()) {
        const ImGuiPayload* payload = ImGui::GetDragDropPayload();
        engine::SystemId system = row.id;
        if (payload != nullptr && payload->IsDataType(systemPayload)) {
            std::memcpy(&system, payload->Data, sizeof system);
        }
        // A system stays in its tick phase, and the physics synchronization keeps its place.
        if (!row.alwaysRuns && system < systems.size() &&
            systems.phaseOf(system) == systems.phaseOf(row.id) &&
            ImGui::AcceptDragDropPayload(systemPayload) != nullptr) {
            dropped = system;
        }
        ImGui::EndDragDropTarget();
    }

    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    if (row.milliseconds) {
        // srs.fr.25.4.
        const ImVec4 color = row.slow() ? ImVec4(0.92F, 0.28F, 0.28F, 1.0F)
                                        : ImGui::GetStyleColorVec4(ImGuiCol_Text);
        ImGui::TextColored(color, "%.2f", *row.milliseconds);
    } else {
        ImGui::TextDisabled("—");
    }

    ImGui::TableNextColumn();
    bool enabled = row.enabled;
    ImGui::BeginDisabled(row.alwaysRuns);
    if (ImGui::Checkbox("##On", &enabled)) {
        systems_->setEnabled(row.id, enabled); // srs.fr.25.2
    }
    explainEngineSystem(row);
    ImGui::EndDisabled();
    ImGui::PopID();
    return dropped;
}

void MainWindowView::drawSystemDetails() {
    const engine::World& world = systems_->world();
    const std::optional<engine::SystemId> selected = world.systems().find(selectedSystem_);
    if (!selected) {
        selectedSystem_.clear(); // its script is gone
        return;
    }
    const engine::SystemDeclaration& system = world.systems().declaration(*selected);
    ImGui::Separator();
    if (ImGui::BeginChild("##SystemDetails")) {
        ImGui::PushFont(themeFonts().semiBold);
        ImGui::TextUnformatted(system.name.c_str());
        ImGui::PopFont();
        ImGui::TextWrapped("%s", system.purpose.c_str());
        // Each component opens its description (srs.fr.25.5).
        bool openInfo = false;
        const auto list = [&](const char* title,
                              const std::vector<const std::vector<engine::DeclaredType>*>& parts) {
            ImGui::Spacing();
            ImGui::TextDisabled("%s", title);
            bool any = false;
            for (const std::vector<engine::DeclaredType>* part : parts) {
                for (const engine::DeclaredType& type : *part) {
                    any = true;
                    ImGui::PushID(title);
                    if (ImGui::TextLink(componentLabel(type.name).c_str())) {
                        componentInfo_ = componentInfo(world, type.id);
                        openInfo = true;
                    }
                    ImGui::PopID();
                }
            }
            if (!any) {
                ImGui::TextUnformatted("none");
            }
        };
        list("Reads", {&system.reads});
        list("Writes", {&system.writes, &system.writesUntracked});
        if (openInfo) {
            ImGui::OpenPopup("##ComponentInfo");
        }
        drawComponentInfo();
    }
    ImGui::EndChild();
}

void MainWindowView::drawResetOrderDialog() {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                            ImVec2(0.5F, 0.5F));
    bool open = true;
    if (!ImGui::BeginPopupModal("Reset Order##Confirm", &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    ImGui::TextUnformatted(
        "Discard the manual order of the systems and restore the default order?");
    ImGui::TextDisabled("This cannot be undone.");
    ImGui::Spacing();
    // srs.fr.35.13: Enter cancels; the reset needs a click.
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    if (ImGui::Button("Reset Order")) {
        systems_->resetOrder(); // srs.fr.25.6
        ImGui::CloseCurrentPopup();
    }
    ImGui::PopItemFlag();
    ImGui::SameLine();
    if (ImGui::Button("Cancel") ||
        dialogAnswer(DialogRule::Destructive, dialogInput()) == DialogAnswer::Cancel) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

} // namespace editor
