// The Inspector's Add Component button, the Add Component picker (F-03) and the Component menu's
// actions (US-22.5, srs.fr.22.47 to 22.55). The window-free parts are in
// editor/component_picker.hpp.
#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "editor/component_picker.hpp"
#include "editor/inspector.hpp"
#include "engine/ecs/world.hpp"
#include "main_window_view.hpp"
#include <IconsFontAwesome6.h>

namespace editor {

namespace {

constexpr const char* pickerPopup = "Add Component##Picker";

// The choice of the menu's `typeName`, from the open scene's registry.
std::optional<ComponentChoice> menuChoice(const engine::World& world, const std::string& typeName) {
    for (const ComponentCategory& category : componentMenuCategories(world.types())) {
        for (const ComponentChoice& choice : category.components) {
            if (choice.typeName == typeName) {
                return choice;
            }
        }
    }
    return std::nullopt;
}

} // namespace

bool MainWindowView::canUseComponentMenu() const {
    // srs.fr.22.53: one or more entities selected. Like the Inspector, it edits in Edit mode
    // (one undo step) and in Play mode (applied at once, srs.fr.17.18).
    return scenes_ != nullptr && scenes_->hasScene() && selection_ != nullptr &&
           !selection_->selectedEntities().empty() && (isPlaying() || history_ != nullptr);
}

bool MainWindowView::canAddComponent(const std::string& typeName) const {
    if (!canUseComponentMenu()) {
        return false;
    }
    const std::optional<ComponentChoice> choice = menuChoice(scenes_->world(), typeName);
    return choice && choice->type.has_value();
}

void MainWindowView::addComponent(const std::string& typeName) {
    if (!canAddComponent(typeName)) {
        return;
    }
    // srs.fr.22.54: every selected entity that lacks it; the others are named in the Console.
    addComponentTo(selection_->selectedEntities(), *menuChoice(scenes_->world(), typeName));
}

void MainWindowView::openComponentPicker() {
    if (!canUseComponentMenu()) {
        return;
    }
    // srs.fr.22.55: for the selected entities, in the middle of the main window.
    picker_.open(selection_->selectedEntities());
    pickerAnchor_.reset();
    pickerOpenPending_ = true;
}

void MainWindowView::addComponentTo(const std::vector<engine::EntityId>& ids,
                                    const ComponentChoice& choice) {
    if (scenes_ == nullptr || !choice.type) {
        return;
    }
    const engine::TypeId type = *choice.type;
    std::vector<engine::EntityId> lacking;
    for (const engine::EntityId id : ids) {
        if (editor::canAddComponent(scenes_->world(), {id}, choice)) {
            lacking.push_back(id);
        }
    }
    AddComponentResult result;
    if (!lacking.empty()) {
        applyHeaderEdit("Add " + choice.label + " to", lacking, [this, &ids, &result, type] {
            result = addComponentToEntities(scenes_->world(), ids, type);
        });
    } else {
        result.skipped = ids;
    }
    for (const engine::EntityId id : result.skipped) {
        if (!scenes_->world().find(id)) {
            continue;
        }
        engine::LogEntry entry;
        entry.severity = engine::LogSeverity::Warning;
        entry.message = skippedComponentWarning(scenes_->world(), id, choice.label);
        entry.entity = id;
        console_.write(std::move(entry));
    }
    if (!result.added.empty()) {
        // srs.fr.22.51: the new foldout is open, and the Inspector scrolls to it at the bottom.
        if (preferences_ != nullptr) {
            preferences_->setComponentCollapsed(choice.typeName, false, ImGui::GetTime());
        }
        scrollToComponent_ = type;
    }
}

void MainWindowView::drawAddComponentButton(const EntityHeader& header) {
    ImGui::Spacing();
    const float width = std::min(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 16.0F);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() +
                         std::max(0.0F, (ImGui::GetContentRegionAvail().x - width) / 2.0F));
    // srs.fr.22.47: opens the picker under the button with its search box focused.
    if (ImGui::Button("Add Component", ImVec2(width, 0.0F))) {
        picker_.open(header.ids);
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        pickerAnchor_ = engine::Vec2{min.x, max.y};
        pickerOpenPending_ = true;
    }
}

void MainWindowView::drawComponentPicker() {
    if (pickerOpenPending_) {
        ImGui::OpenPopup(pickerPopup);
        pickerSearch_.fill('\0');
        pickerOpenPending_ = false;
    }
    const float em = ImGui::GetFontSize();
    if (pickerAnchor_) {
        ImGui::SetNextWindowPos(ImVec2(pickerAnchor_->x, pickerAnchor_->y), ImGuiCond_Appearing);
    } else {
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                                ImVec2(0.5F, 0.5F));
    }
    if (!ImGui::BeginPopup(pickerPopup)) {
        if (picker_.isOpen()) {
            picker_.close(); // closed by a click outside
        }
        return;
    }
    if (scenes_ == nullptr || !scenes_->hasScene() || !picker_.isOpen()) {
        picker_.close();
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    const engine::World& world = scenes_->world();
    const std::vector<ComponentCategory> catalog = componentCatalog(world.types());

    // srs.fr.22.47, 22.48: the search box, focused when the picker opens and after a category
    // opens or closes; Enter chooses the highlighted row.
    if (ImGui::IsWindowAppearing() || pickerRefocus_) {
        ImGui::SetKeyboardFocusHere();
        pickerRefocus_ = false;
    }
    ImGui::SetNextItemWidth(em * 30.0F + ImGui::GetStyle().ItemSpacing.x);
    const bool entered = ImGui::InputTextWithHint(
        "##Search", ICON_FA_MAGNIFYING_GLASS " Search components", pickerSearch_.data(),
        pickerSearch_.size(), ImGuiInputTextFlags_EnterReturnsTrue);
    picker_.setSearch(pickerSearch_.data());
    bool refocus = false;

    std::vector<ComponentPickerModel::Row> rows = picker_.rows(world, catalog);
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) {
        picker_.moveHighlight(+1, rows.size());
    }
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) {
        picker_.moveHighlight(-1, rows.size());
    }

    // srs.fr.22.49: the open category's title with the Back arrow.
    if (picker_.canGoBack()) {
        const std::string category = *picker_.category();
        if (ImGui::Button(ICON_FA_ARROW_LEFT "##Back")) {
            picker_.back();
            refocus = true;
        }
        ImGui::SetItemTooltip("Back to the categories");
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(category.c_str());
    } else {
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", picker_.search().empty() ? "Categories" : "Search results");
    }

    std::optional<ComponentPickerModel::Row> chosen;
    // A popup sizes itself to its contents, so the two panes have fixed sizes.
    const float paneHeight = em * 14.0F;
    ImGui::BeginChild("##Rows", ImVec2(em * 13.0F, paneHeight), ImGuiChildFlags_Borders);
    const int highlighted = picker_.highlighted(rows.size());
    if (rows.empty()) {
        ImGui::TextDisabled("No component matches");
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const ComponentPickerModel::Row& row = rows[i];
        const bool isHighlighted = static_cast<int>(i) == highlighted;
        std::string label = row.label;
        if (row.isCategory) {
            label += "  " ICON_FA_CHEVRON_RIGHT;
        }
        ImGui::PushID(static_cast<int>(i));
        // srs.fr.22.52: a component the entities already have is disabled; it can still be
        // highlighted, so the right pane says why.
        if (!row.enabled) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        }
        if (ImGui::Selectable(label.c_str(), isHighlighted)) {
            chosen = row;
        }
        if (!row.enabled) {
            ImGui::PopStyleColor();
        }
        // srs.fr.22.50: hovering highlights the row and shows its description.
        // Only a moving mouse takes the highlight, so the arrow keys keep it otherwise.
        const ImVec2 moved = ImGui::GetIO().MouseDelta;
        if (ImGui::IsItemHovered() && (moved.x != 0.0F || moved.y != 0.0F)) {
            picker_.highlight(static_cast<int>(i));
        }
        if (isHighlighted &&
            (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_UpArrow))) {
            ImGui::SetScrollHereY();
        }
        ImGui::PopID();
    }
    ImGui::EndChild();

    // srs.fr.22.50: the highlighted row's semantic description.
    ImGui::SameLine();
    ImGui::BeginChild("##Description", ImVec2(em * 17.0F, paneHeight), ImGuiChildFlags_Borders);
    const int shown = picker_.highlighted(rows.size());
    if (shown >= 0) {
        const ComponentPickerModel::Row& row = rows[static_cast<std::size_t>(shown)];
        ImGui::TextUnformatted(row.label.c_str());
        ImGui::Separator();
        ImGui::PushTextWrapPos(0.0F);
        const std::string description = pickerDescription(row, catalog);
        ImGui::TextUnformatted(description.c_str());
        ImGui::PopTextWrapPos();
    }
    ImGui::EndChild();

    if (entered && shown >= 0) {
        chosen = rows[static_cast<std::size_t>(shown)];
    }
    bool close = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    if (chosen) {
        const ComponentPickerModel::Choice choice = picker_.choose(*chosen);
        if (choice.category) {
            pickerSearch_.fill('\0');
            refocus = true;
        }
        if (choice.component) {
            // srs.fr.22.51: add, close the picker and show the new foldout.
            const std::vector<engine::EntityId> ids = picker_.entities();
            addComponentTo(ids, *choice.component);
            close = true;
        }
    }
    if (entered) {
        refocus = true; // Enter takes the focus from the search box; give it back
    }
    pickerRefocus_ = refocus && !close;
    if (close) {
        picker_.close();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

} // namespace editor
