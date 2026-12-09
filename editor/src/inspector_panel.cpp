// The Inspector panel (C-05): the entity header of US-22.1 and one foldout per shared component.
// The window-free parts are in editor/inspector.hpp.
#include <algorithm>
#include <array>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "editor/inspector.hpp"
#include "engine/ecs/world.hpp"
#include "main_window_view.hpp"
#include "theme.hpp"
#include <IconsFontAwesome6.h>

namespace editor {

namespace {

constexpr const char* mixedValue = "\xE2\x80\x94"; // "—", srs.fr.22.9
constexpr const char* addTagPopup = "Add Tag";
constexpr const char* stopPlayFirst = "Stop Play mode first"; // srs.fr.17.26

const TagsAndLayers& fallbackLabels() {
    static const TagsAndLayers labels;
    return labels;
}

template <std::size_t N>
void copyInto(std::array<char, N>& buffer, std::string_view text) {
    buffer.fill('\0');
    std::copy_n(text.begin(), std::min(text.size(), N - 1), buffer.begin());
}

} // namespace

void MainWindowView::setTagsAndLayers(const TagsAndLayers* labels, AddTag addTag) {
    tagsAndLayers_ = labels;
    addTag_ = std::move(addTag);
}

void MainWindowView::applyHeaderEdit(std::string_view action,
                                     const std::vector<engine::EntityId>& ids,
                                     const std::function<void()>& change) {
    // srs.fr.17.18: in Play mode an edit applies now, between ticks, and Stop restores the
    // snapshot; only Edit mode edits go on the undo history.
    if (isPlaying()) {
        change();
    } else if (history_ != nullptr) {
        history_->perform(headerStepName(action, scenes_->world(), ids), change);
    }
}

void MainWindowView::drawInspectorPanel() {
    if (selection_ == nullptr) {
        return;
    }
    const std::vector<engine::EntityId> shown =
        inspector_.shownEntities(scenes_->world(), selection_->selectedEntities());
    const std::optional<EntityHeader> header = buildEntityHeader(scenes_->world(), shown);
    if (header) {
        drawEntityHeader(*header);
        // srs.fr.22.1, 22.9: one foldout per component the shown entities share. US-22.2 gives
        // them their ⋮ menu and enabled checkbox, US-22.3 their fields.
        for (const SharedComponent& component : header->components) {
            const std::string label =
                componentLabel(component.name) + "##" + std::to_string(component.type.value);
            (void)ImGui::CollapsingHeader(label.c_str(), ImGuiTreeNodeFlags_DefaultOpen);
        }
    }
    drawAddTagDialog();
}

void MainWindowView::drawEntityHeader(const EntityHeader& header) {
    const TagsAndLayers& labels = tagsAndLayers_ != nullptr ? *tagsAndLayers_ : fallbackLabels();
    const ImGuiStyle& style = ImGui::GetStyle();

    // srs.fr.22.2: the enabled checkbox; for several entities that differ it shows a dash, and a
    // click enables them all.
    bool enabled = header.enabled.value_or(false);
    ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, !header.enabled.has_value());
    if (ImGui::Checkbox("##Enabled", &enabled)) {
        applyHeaderEdit(enabled ? "Enable" : "Disable", header.ids, [this, &header, enabled] {
            (void)setEntitiesEnabled(scenes_->world(), header.ids, enabled);
        });
    }
    ImGui::PopItemFlag();
    ImGui::SetItemTooltip("Enabled");

    // srs.fr.22.3: Enter renames; Escape or leaving the field keeps the old name.
    ImGui::SameLine();
    const float lockWidth = ImGui::GetFrameHeight();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - lockWidth - style.ItemSpacing.x);
    if (ImGui::GetActiveID() != ImGui::GetID("##Name")) {
        copyInto(inspectorName_, header.name.value_or(std::string{}));
    }
    if (ImGui::InputTextWithHint("##Name", mixedValue, inspectorName_.data(), inspectorName_.size(),
                                 ImGuiInputTextFlags_EnterReturnsTrue)) {
        const std::string name = inspectorName_.data();
        if (!name.empty() && header.name != name) {
            applyHeaderEdit("Rename", header.ids, [this, &header, &name] {
                (void)renameEntities(scenes_->world(), header.ids, name);
            });
        }
    }

    // srs.fr.22.8: the padlock.
    ImGui::SameLine();
    const bool locked = inspector_.isLocked();
    if (locked) {
        ImGui::PushStyleColor(ImGuiCol_Button, themeColor::accent);
    }
    if (ImGui::Button(locked ? ICON_FA_LOCK "##Lock" : ICON_FA_LOCK_OPEN "##Lock",
                      ImVec2(lockWidth, lockWidth))) {
        inspector_.toggleLock(header.ids);
    }
    if (locked) {
        ImGui::PopStyleColor();
    }
    ImGui::SetItemTooltip(locked ? "Unlock: show the selection again"
                                 : "Lock: keep showing this entity when the selection changes");

    // srs.fr.22.4: a click on the ID copies it.
    if (header.id) {
        const std::string idText = std::to_string(static_cast<std::uint64_t>(*header.id));
        const std::string label = "ID " + idText;
        ImGui::TextDisabled("%s", label.c_str());
        if (ImGui::IsItemHovered()) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Copy the ID");
        }
        if (ImGui::IsItemClicked() && toasts_ != nullptr) {
            ImGui::SetClipboardText(idText.c_str());
            toasts_->push({ToastKind::Info, "Copied " + idText, {}});
        }
    } else {
        ImGui::TextDisabled("ID %s", mixedValue);
    }

    // srs.fr.22.5 to 22.7: Tag ▾ and Layer ▾ side by side.
    const float half = (ImGui::GetContentRegionAvail().x - style.ItemSpacing.x) / 2.0F;
    ImGui::SetNextItemWidth(half);
    drawTagCombo(header, labels);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(half);
    drawLayerCombo(header, labels);
    ImGui::Separator();
}

void MainWindowView::drawTagCombo(const EntityHeader& header, const TagsAndLayers& labels) {
    const std::string preview =
        header.tag ? "Tag: " + tagLabel(labels, *header.tag) : std::string("Tag: ") + mixedValue;
    if (!ImGui::BeginCombo("##Tag", preview.c_str())) {
        return;
    }
    for (std::size_t index = 0; index < labels.tags.size(); ++index) {
        const engine::TagId tag{static_cast<std::uint32_t>(index)};
        ImGui::PushID(static_cast<int>(index));
        if (ImGui::Selectable(labels.tags[index].c_str(), header.tag == tag) && header.tag != tag) {
            applyHeaderEdit("Set Tag of", header.ids, [this, &header, tag] {
                (void)setEntitiesTag(scenes_->world(), header.ids, tag);
            });
        }
        ImGui::PopID();
    }
    ImGui::Separator();
    // srs.fr.22.6, 17.26: Add Tag… writes the project's tag list, so Play mode disables it.
    const bool canAdd = !isPlaying() && static_cast<bool>(addTag_);
    if (ImGui::Selectable("Add Tag\xE2\x80\xA6", false,
                          canAdd ? ImGuiSelectableFlags_None : ImGuiSelectableFlags_Disabled)) {
        addTagFor_ = header.ids;
        newTagName_.fill('\0');
        newTagError_.clear();
        addTagPending_ = true;
    }
    if (isPlaying()) {
        ImGui::SetItemTooltip("%s", stopPlayFirst);
    }
    ImGui::EndCombo();
}

void MainWindowView::drawLayerCombo(const EntityHeader& header, const TagsAndLayers& labels) {
    const std::string preview = header.layer ? "Layer: " + layerLabel(labels, *header.layer)
                                             : std::string("Layer: ") + mixedValue;
    if (!ImGui::BeginCombo("##Layer", preview.c_str())) {
        return;
    }
    // The named layers, and the shown layer even when it has no name.
    for (std::size_t slot = 0; slot < labels.layers.size(); ++slot) {
        const auto layer = static_cast<std::uint8_t>(slot);
        if (labels.layers.at(slot).empty() && header.layer != layer) {
            continue;
        }
        ImGui::PushID(static_cast<int>(slot));
        const std::string label = std::to_string(slot) + ": " + layerLabel(labels, layer);
        if (ImGui::Selectable(label.c_str(), header.layer == layer) && header.layer != layer) {
            applyHeaderEdit("Set Layer of", header.ids, [this, &header, layer] {
                (void)setEntitiesLayer(scenes_->world(), header.ids, layer);
            });
        }
        ImGui::PopID();
    }
    ImGui::EndCombo();
}

void MainWindowView::drawAddTagDialog() {
    if (addTagPending_) {
        ImGui::OpenPopup(addTagPopup);
        addTagPending_ = false;
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                            ImVec2(0.5F, 0.5F));
    if (!ImGui::BeginPopupModal(addTagPopup, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    // Play mode may start while the dialog is open (F5); then it adds nothing (srs.fr.17.26).
    bool close = isPlaying();
    ImGui::TextUnformatted("Tag name");
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(260.0F);
    const bool entered = ImGui::InputText("##NewTag", newTagName_.data(), newTagName_.size(),
                                          ImGuiInputTextFlags_EnterReturnsTrue);
    if (!newTagError_.empty()) {
        ImGui::TextColored(ImVec4(0.92F, 0.28F, 0.28F, 1.0F), "%s", newTagError_.c_str());
    }
    if ((ImGui::Button("Add") || entered) && !close) {
        const AddTagResult added = addTag_(newTagName_.data());
        if (added.tag && buildEntityHeader(scenes_->world(), addTagFor_)) {
            const engine::TagId tag = *added.tag;
            applyHeaderEdit("Set Tag of", addTagFor_, [this, tag] {
                (void)setEntitiesTag(scenes_->world(), addTagFor_, tag);
            });
            close = true;
        } else {
            newTagError_ = added.error;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        close = true;
    }
    if (close) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

} // namespace editor
