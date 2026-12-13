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
        // srs.fr.22.1, 22.9: one foldout per component the shown entities share, in the first
        // entity's order (srs.fr.22.16). US-22.3 fills them with their fields.
        for (const SharedComponent& component : header->components) {
            drawComponentFoldout(*header, component);
        }
    }
    drawAddTagDialog();
    drawRemoveComponentDialog();
}

void MainWindowView::drawComponentFoldout(const EntityHeader& header,
                                          const SharedComponent& component) {
    ImGui::PushID(static_cast<int>(component.type.value & 0x7FFF'FFFFU));
    const std::string label = componentLabel(component.name);
    const ImGuiStyle& style = ImGui::GetStyle();

    // srs.fr.22.10: the arrow's state is remembered for the component type.
    if (preferences_ != nullptr) {
        ImGui::SetNextItemOpen(!preferences_->isComponentCollapsed(component.name),
                               ImGuiCond_Always);
    }
    const bool open =
        ImGui::CollapsingHeader((label + "##Foldout").c_str(),
                                ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);
    if (ImGui::IsItemToggledOpen() && preferences_ != nullptr) {
        preferences_->setComponentCollapsed(component.name, !open, ImGui::GetTime());
    }

    // The buttons at the right end of the header: checkbox, (i) and ⋮.
    const float button = ImGui::GetFrameHeight();
    const float buttons = component.hasCheckbox ? 3.0F : 2.0F;
    ImGui::SameLine(ImGui::GetContentRegionMax().x - buttons * button -
                    (buttons - 1.0F) * style.ItemSpacing.x);

    // srs.fr.22.11: the component checkbox; Position and Velocity have none.
    if (component.hasCheckbox) {
        bool enabled = component.enabled.value_or(false);
        ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, !component.enabled.has_value());
        if (ImGui::Checkbox("##Enabled", &enabled)) {
            const engine::TypeId type = component.type;
            applyHeaderEdit((enabled ? "Enable " : "Disable ") + label + " of", header.ids,
                            [this, &header, type, enabled] {
                                (void)setComponentsEnabled(scenes_->world(), header.ids, type,
                                                           enabled);
                            });
        }
        ImGui::PopItemFlag();
        ImGui::SetItemTooltip("Enabled");
        ImGui::SameLine();
    }

    // srs.fr.22.12: the semantic description.
    if (ImGui::Button(ICON_FA_CIRCLE_INFO "##Info", ImVec2(button, button))) {
        componentInfo_ = componentInfo(scenes_->world(), component.type);
        ImGui::OpenPopup("##ComponentInfo");
    }
    ImGui::SetItemTooltip("About this component");
    drawComponentInfo(component.type);
    ImGui::SameLine();

    // srs.fr.22.13: the component menu (E-04).
    if (ImGui::Button(ICON_FA_ELLIPSIS_VERTICAL "##Menu", ImVec2(button, button))) {
        ImGui::OpenPopup("##ComponentMenu");
    }
    ImGui::SetItemTooltip("Component menu");
    if (ImGui::BeginPopup("##ComponentMenu")) {
        drawComponentMenu(header, component);
        ImGui::EndPopup();
    }
    ImGui::PopID();
}

void MainWindowView::drawComponentInfo(engine::TypeId /*type*/) {
    if (!componentInfo_) {
        return;
    }
    ImGui::SetNextWindowSizeConstraints(ImVec2(320.0F, 0.0F), ImVec2(460.0F, FLT_MAX));
    if (!ImGui::BeginPopup("##ComponentInfo")) {
        return;
    }
    const ComponentInfo& info = *componentInfo_;
    ImGui::TextUnformatted(info.label.c_str());
    ImGui::Separator();
    ImGui::PushTextWrapPos(0.0F);
    ImGui::TextUnformatted(info.description.c_str());
    if (!info.fields.empty() &&
        ImGui::BeginTable("##Fields", 3,
                          ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("Field");
        ImGui::TableSetupColumn("Unit");
        ImGui::TableSetupColumn("Meaning");
        ImGui::TableHeadersRow();
        for (const ComponentInfo::Field& field : info.fields) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(field.name.c_str());
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", field.unit.empty() ? "-" : field.unit.c_str());
            ImGui::TableNextColumn();
            ImGui::TextWrapped("%s", field.description.c_str());
        }
        ImGui::EndTable();
    }
    const auto list = [](const char* title, const std::vector<std::string>& names) {
        std::string text;
        for (const std::string& name : names) {
            text += (text.empty() ? "" : ", ") + name;
        }
        ImGui::TextDisabled("%s", title);
        ImGui::SameLine();
        ImGui::TextUnformatted(text.empty() ? "none" : text.c_str());
    };
    list("Needs:", info.needs);
    list("Read by:", info.readBy);
    list("Written by:", info.writtenBy);
    ImGui::PopTextWrapPos();
    ImGui::EndPopup();
}

void MainWindowView::drawComponentMenu(const EntityHeader& header,
                                       const SharedComponent& component) {
    const engine::TypeId type = component.type;
    const std::string label = componentLabel(component.name);
    engine::World& world = scenes_->world();
    const char* clipboardText = ImGui::GetClipboardText();
    const std::string clipboard = clipboardText != nullptr ? clipboardText : "";

    // srs.fr.22.14.
    if (ImGui::MenuItem("Reset")) {
        applyHeaderEdit("Reset " + label + " of", header.ids, [this, &header, type] {
            (void)resetComponents(scenes_->world(), header.ids, type);
        });
    }
    // srs.fr.22.15.
    if (ImGui::MenuItem("Remove Component")) {
        requestRemoveComponent(header, component);
    }
    ImGui::Separator();
    // srs.fr.22.16.
    for (const auto& [name, step] : {std::pair{"Move Up", -1}, std::pair{"Move Down", +1}}) {
        if (ImGui::MenuItem(name, nullptr, false, canMoveComponent(header, type, step))) {
            const int moveBy = step;
            applyHeaderEdit(std::string(name) + " " + label + " of", header.ids,
                            [this, &header, type, moveBy] {
                                (void)moveComponent(scenes_->world(), header.ids, type, moveBy);
                            });
        }
    }
    ImGui::Separator();
    // srs.fr.22.17 to 22.19: the clipboard holds the component as text.
    if (ImGui::MenuItem("Copy Component")) {
        const std::string text = copyComponentText(world, header.ids.front(), type);
        if (!text.empty()) {
            ImGui::SetClipboardText(text.c_str());
        }
    }
    if (ImGui::MenuItem("Paste Component Values", nullptr, false,
                        canPasteComponentValues(world, type, clipboard))) {
        applyHeaderEdit(
            "Paste " + label + " Values of", header.ids, [this, &header, type, &clipboard] {
                (void)pasteComponentValues(scenes_->world(), header.ids, type, clipboard);
            });
    }
    if (ImGui::MenuItem("Paste as New Component", nullptr, false,
                        canPasteAsNewComponent(world, header.ids, clipboard))) {
        applyHeaderEdit("Paste Component to", header.ids, [this, &header, &clipboard] {
            (void)pasteAsNewComponent(scenes_->world(), header.ids, clipboard);
        });
    }
    ImGui::Separator();
    // srs.fr.22.20: about the first shown entity, through the consent-aware sender.
    if (ImGui::MenuItem(ICON_FA_WAND_MAGIC " Ask AI about Component")) {
        assistant_.askAboutEntity(header.ids.front(), componentQuestion(component.name));
        assistantChat_.importEntryPoint(assistant_.messageDraft(), assistant_.attachedContexts());
    }
    // srs.fr.22.21.
    if (ImGui::MenuItem("Open Documentation", nullptr, false, launcher_ != nullptr)) {
        if (!launcher_->openUrl(componentDocumentationUrl(component.name)) && toasts_ != nullptr) {
            toasts_->push({ToastKind::Error, "Could not open the web browser", {}});
        }
    }
}

void MainWindowView::requestRemoveComponent(const EntityHeader& header,
                                            const SharedComponent& component) {
    engine::World& world = scenes_->world();
    PendingRemove remove{
        header.ids, component.type, componentsNeeding(world, header.ids, component.type), {}};
    if (remove.dependents.empty()) {
        const std::vector<engine::TypeId> types{component.type};
        applyHeaderEdit("Remove " + componentLabel(component.name) + " from", header.ids,
                        [this, &header, &types] {
                            (void)removeComponents(scenes_->world(), header.ids, types);
                        });
        return;
    }
    // F-02: name the components that need it; they go only if the user confirms.
    std::string names;
    for (const engine::TypeId dependent : remove.dependents) {
        names += (names.empty() ? "" : ", ") + componentLabel(world.types().find(dependent)->name);
    }
    remove.message = componentLabel(component.name) + " is needed by " + names +
                     ". Removing it also removes them.";
    pendingRemove_ = std::move(remove);
    removeDialogPending_ = true;
}

void MainWindowView::drawRemoveComponentDialog() {
    constexpr const char* title = "Remove Component";
    if (removeDialogPending_) {
        ImGui::OpenPopup(title);
        removeDialogPending_ = false;
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                            ImVec2(0.5F, 0.5F));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    bool close = !pendingRemove_ || scenes_ == nullptr;
    if (pendingRemove_) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28.0F);
        ImGui::TextUnformatted(pendingRemove_->message.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Spacing();
        // srs.fr.35.13: Enter cancels; the destructive button needs a click.
        if (ImGui::Button("Remove All") && scenes_ != nullptr) {
            std::vector<engine::TypeId> types{pendingRemove_->type};
            types.insert(types.end(), pendingRemove_->dependents.begin(),
                         pendingRemove_->dependents.end());
            const std::vector<engine::EntityId> ids = pendingRemove_->ids;
            const std::string name =
                componentLabel(scenes_->world().types().find(pendingRemove_->type)->name);
            applyHeaderEdit("Remove " + name + " from", ids, [this, &ids, &types] {
                (void)removeComponents(scenes_->world(), ids, types);
            });
            close = true;
        }
        ImGui::SameLine();
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
            ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
            ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) {
            close = true;
        }
    }
    if (close) {
        pendingRemove_.reset();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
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
