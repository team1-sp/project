// The Inspector panel (C-05): the entity header of US-22.1 and one foldout per shared component.
// The window-free parts are in editor/inspector.hpp.
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "dialog_input.hpp"
#include "editor/entity_reference.hpp"
#include "editor/field_editing.hpp"
#include "editor/inspector.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/type_registry.hpp"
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
        drawAddComponentButton(*header);
    } else if (selection_->selectedEntities().empty()) {
        // srs.fr.14.36.
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("Select an entity or asset to see its properties");
        ImGui::PopStyleColor();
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
    drawComponentInfo();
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
    if (open) {
        drawComponentFields(header, component);
    }
    // srs.fr.22.51: a component just added is scrolled into view.
    if (scrollToComponent_ == component.type) {
        ImGui::SetScrollHereY(1.0F);
        scrollToComponent_.reset();
    }
    ImGui::PopID();
}

// --- Field editing (US-22.3) ---

namespace {

constexpr double flashSeconds = 0.8;

bool isColliderType(engine::TypeId type) {
    return type == engine::typeIdOf<engine::BoxColliderComponent>() ||
           type == engine::typeIdOf<engine::CircleColliderComponent>() ||
           type == engine::typeIdOf<engine::PolygonColliderComponent>();
}

// A number of a field as a FieldValue of the field's own type; nothing when it does not fit.
std::optional<engine::FieldValue> numberValue(engine::FieldType type, double number) {
    switch (type) {
    case engine::FieldType::Float:
        return engine::FieldValue{static_cast<float>(number)};
    case engine::FieldType::Double:
        return engine::FieldValue{number};
    case engine::FieldType::Int32:
        return engine::FieldValue{static_cast<std::int32_t>(std::llround(number))};
    case engine::FieldType::Int64:
        return engine::FieldValue{static_cast<std::int64_t>(std::llround(number))};
    case engine::FieldType::UInt8:
    case engine::FieldType::UInt32:
        if (number < 0.0) {
            return std::nullopt;
        }
        return engine::FieldValue{static_cast<std::uint32_t>(std::llround(number))};
    default:
        return std::nullopt;
    }
}

std::optional<double> numberOfValue(const engine::FieldValue& value, int axis) {
    if (const auto* v = std::get_if<engine::Vec2>(&value)) {
        return axis == 1 ? v->y : v->x;
    }
    return std::visit(
        [](const auto& held) -> std::optional<double> {
            using H = std::decay_t<decltype(held)>;
            if constexpr (std::is_arithmetic_v<H> && !std::is_same_v<H, bool>) {
                return static_cast<double>(held);
            } else {
                return std::nullopt;
            }
        },
        value);
}

std::string numberText(double number, bool integer) {
    std::array<char, 64> text{};
    if (integer) {
        (void)std::snprintf(text.data(), text.size(), "%lld", std::llround(number));
    } else {
        (void)std::snprintf(text.data(), text.size(), "%.6g", number);
    }
    return text.data();
}

bool isIntegerField(engine::FieldType type) {
    return type == engine::FieldType::Int32 || type == engine::FieldType::Int64 ||
           type == engine::FieldType::UInt8 || type == engine::FieldType::UInt32;
}

// srs.fr.22.24: text that is a whole finite number, or nothing.
std::optional<double> parseNumber(const char* text) {
    char* end = nullptr;
    const double number = std::strtod(text, &end);
    if (end == text) {
        return std::nullopt;
    }
    while (*end == ' ') {
        ++end;
    }
    if (*end != '\0' || !std::isfinite(number)) {
        return std::nullopt;
    }
    return number;
}

} // namespace

void MainWindowView::flashField(const std::string& key, std::string problem) {
    flashes_[key] = FieldFlash{ImGui::GetTime() + flashSeconds, std::move(problem)};
}

bool MainWindowView::flashing(const std::string& key) const {
    const auto found = flashes_.find(key);
    return found != flashes_.end() && found->second.until > ImGui::GetTime();
}

void MainWindowView::commitField(const EntityHeader& header, const engine::ComponentTypeInfo& type,
                                 std::size_t field, const engine::FieldValue& value,
                                 const std::string& key) {
    engine::World& world = scenes_->world();
    // Tried first, then put back, so a refusal flashes and a change is one undo step.
    const FieldDrag before(world, header.ids, type.id);
    const FieldEdit tried = setFieldValue(world, header.ids, type.id, field, value);
    if (tried.problem) {
        flashField(key, *tried.problem);
        return;
    }
    if (!tried.changed) {
        return;
    }
    before.restore(world);
    const engine::TypeId typeId = type.id;
    applyHeaderEdit("Change " + fieldLabel(type.fields[field].name) + " of", header.ids,
                    [this, &header, typeId, field, &value] {
                        (void)setFieldValue(scenes_->world(), header.ids, typeId, field, value);
                    });
}

void MainWindowView::beginFieldDrag(const EntityHeader& header, engine::TypeId type,
                                    const std::string& key) {
    fieldDrag_.emplace(scenes_->world(), header.ids, type);
    dragKey_ = key;
    dragValue_.reset();
}

void MainWindowView::dragFieldTo(const EntityHeader& header, engine::TypeId type, std::size_t field,
                                 const engine::FieldValue& value) {
    if (!setFieldValue(scenes_->world(), header.ids, type, field, value).problem) {
        dragValue_ = value;
    } else {
        dragValue_.reset(); // refused: the World holds the values from before the drag
    }
}

void MainWindowView::endFieldDrag(const engine::ComponentTypeInfo& type, std::size_t field) {
    if (!fieldDrag_) {
        return;
    }
    engine::World& world = scenes_->world();
    const std::vector<engine::EntityId> ids = fieldDrag_->ids();
    // Not read back from the field: storing a polygon's vertices can change their order.
    const std::optional<engine::FieldValue> final = dragValue_;
    fieldDrag_->restore(world);
    const std::optional<engine::FieldValue> start = sharedFieldValue(world, ids, type.id, field);
    fieldDrag_.reset();
    dragKey_.clear();
    // srs.fr.22.33: the whole drag is one undo step, from its start to its end.
    if (final && final != start) {
        const engine::TypeId typeId = type.id;
        const engine::FieldValue value = *final;
        applyHeaderEdit("Change " + fieldLabel(type.fields[field].name) + " of", ids,
                        [this, &ids, typeId, field, &value] {
                            (void)setFieldValue(scenes_->world(), ids, typeId, field, value);
                        });
    }
}

void MainWindowView::drawComponentFields(const EntityHeader& header,
                                         const SharedComponent& component) {
    engine::World& world = scenes_->world();
    const engine::ComponentTypeInfo& type = *world.types().find(component.type);
    const std::optional<engine::Entity> first = world.find(header.ids.front());
    const void* firstRaw = first ? world.component(*first, type.id) : nullptr;
    if (firstRaw == nullptr) {
        return;
    }

    // srs.fr.22.32: Edit Collider shows the collider's handles in the Scene view.
    if (isColliderType(type.id)) {
        const bool editing = editedCollider_ == type.id;
        if (editing) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        }
        if (ImGui::Button(ICON_FA_VECTOR_SQUARE " Edit Collider")) {
            editedCollider_ = editing ? std::nullopt : std::optional<engine::TypeId>(type.id);
        }
        if (editing) {
            ImGui::PopStyleColor();
        }
        ImGui::SetItemTooltip(editing ? "End collider editing"
                                      : "Show handles for the size and offset in the Scene view");
    }

    if (!ImGui::BeginTable("##Fields", 2, ImGuiTableFlags_SizingStretchProp)) {
        return;
    }
    ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 0.42F);
    ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.58F);
    for (const FieldRow& row : fieldRows(type)) {
        const engine::FieldInfo& field = type.fields[row.field];
        const FieldState state = fieldState(type, field, firstRaw);
        if (state == FieldState::Hidden) {
            continue; // srs.fr.22.29
        }
        ImGui::PushID(static_cast<int>(row.field));
        ImGui::BeginDisabled(state == FieldState::Greyed || field.type == engine::FieldType::Tag);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        const std::string key = std::to_string(type.id.value) + "." + std::to_string(row.field);
        const bool draggable = !row.second && field.type != engine::FieldType::Vec2 &&
                               numberValue(field.type, 0.0).has_value() && !field.rgbaColor;
        // srs.fr.22.23: dragging a number field's label changes the value.
        if (draggable) {
            ImGui::Selectable(row.label.c_str(), false, ImGuiSelectableFlags_None);
            if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            }
            if (ImGui::IsItemActivated()) {
                beginFieldDrag(header, type.id, key);
            }
            if (ImGui::IsItemActive() && fieldDrag_ && dragKey_ == key) {
                fieldDrag_->restore(world);
                const std::optional<engine::FieldValue> start =
                    sharedFieldValue(world, header.ids, type.id, row.field);
                const double base =
                    start ? shownNumber(field.unit, numberOfValue(*start, -1).value_or(0.0)) : 0.0;
                const double delta = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0.0F).x;
                const double step = isIntegerField(field.type) ? 0.1 : 0.01;
                const double speed = ImGui::GetIO().KeyShift ? 10.0 : 1.0;
                if (const std::optional<engine::FieldValue> value = numberValue(
                        field.type, storedNumber(field.unit, base + delta * step * speed))) {
                    dragFieldTo(header, type.id, row.field, *value);
                }
            }
            if (ImGui::IsItemDeactivated() && dragKey_ == key) {
                endFieldDrag(type, row.field);
            }
        } else {
            ImGui::TextUnformatted(row.label.c_str());
        }
        if (!field.description.empty()) {
            ImGui::SetItemTooltip(
                "%s%s%s", field.description.c_str(), field.unit == engine::Unit::None ? "" : " (",
                field.unit == engine::Unit::None ? "" : (shownUnit(field.unit) + ")").c_str());
        }
        ImGui::TableNextColumn();
        drawFieldValue(header, type, row);
        if (flashing(key)) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0F, 0.45F, 0.45F, 1.0F));
            ImGui::TextWrapped("%s", flashes_[key].problem.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    ImGui::EndTable();
}

void MainWindowView::drawNumberBox(const EntityHeader& header,
                                   const engine::ComponentTypeInfo& type, std::size_t field,
                                   int axis, const std::string& key, const char* dragLabel) {
    engine::World& world = scenes_->world();
    const engine::FieldInfo& info = type.fields[field];
    const std::string boxKey = key + (axis >= 0 ? (axis == 0 ? ".x" : ".y") : "");
    const std::optional<engine::FieldValue> shared =
        sharedFieldValue(world, header.ids, type.id, field);
    std::optional<double> number = shared ? numberOfValue(*shared, axis) : std::nullopt;
    if (number) {
        number = shownNumber(info.unit, *number); // rotations in degrees (srs.fr.3.38)
    }
    const bool integer = isIntegerField(info.type);

    // The value made from a number typed or dragged into this box.
    const auto valueOf = [&](double typed) -> std::optional<engine::FieldValue> {
        if (axis < 0) {
            return numberValue(info.type, storedNumber(info.unit, typed));
        }
        engine::Vec2 vector =
            shared ? std::get<engine::Vec2>(*shared)
                   : std::get<engine::Vec2>(engine::readField(
                         info, world.component(*world.find(header.ids.front()), type.id)));
        (axis == 0 ? vector.x : vector.y) = static_cast<float>(storedNumber(info.unit, typed));
        return engine::FieldValue{vector};
    };

    // srs.fr.22.23: an axis label of a vector row drags that axis.
    if (dragLabel != nullptr) {
        ImGui::Selectable(dragLabel, false, ImGuiSelectableFlags_None,
                          ImVec2(ImGui::CalcTextSize(dragLabel).x, 0.0F));
        if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        }
        if (ImGui::IsItemActivated()) {
            beginFieldDrag(header, type.id, boxKey);
        }
        if (ImGui::IsItemActive() && fieldDrag_ && dragKey_ == boxKey) {
            fieldDrag_->restore(world);
            const std::optional<engine::FieldValue> start =
                sharedFieldValue(world, header.ids, type.id, field);
            const double base =
                start ? shownNumber(info.unit, numberOfValue(*start, axis).value_or(0.0)) : 0.0;
            const double delta = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0.0F).x;
            const double speed = ImGui::GetIO().KeyShift ? 0.1 : 0.01;
            if (const std::optional<engine::FieldValue> value = valueOf(base + delta * speed)) {
                dragFieldTo(header, type.id, field, *value);
            }
        }
        if (ImGui::IsItemDeactivated() && dragKey_ == boxKey) {
            endFieldDrag(type, field);
        }
        ImGui::SameLine(0.0F, 4.0F);
    }

    // srs.fr.22.22: the text is stored on Enter or when focus moves away.
    const bool red = flashing(boxKey) || flashing(key);
    if (red) {
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.55F, 0.12F, 0.12F, 1.0F));
    }
    const bool typing = typingKey_ == boxKey;
    std::array<char, 128> shownText{};
    if (!typing) {
        const std::string shown = number ? numberText(*number, integer) : std::string("—");
        std::snprintf(shownText.data(), shownText.size(), "%s", shown.c_str());
    }
    std::array<char, 128>& buffer = typing ? typingText_ : shownText;
    ImGui::InputText(("##" + boxKey).c_str(), buffer.data(), buffer.size(),
                     ImGuiInputTextFlags_AutoSelectAll);
    if (ImGui::IsItemActivated() && !typing) {
        typingKey_ = boxKey;
        typingText_ = shownText;
    }
    if (typing) {
        if (ImGui::IsItemDeactivated()) {
            typingKey_.clear();
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                // srs.fr.22.24: text that is not a number flashes red and reverts.
                const std::optional<double> typed = parseNumber(typingText_.data());
                const std::optional<engine::FieldValue> value =
                    typed ? valueOf(*typed) : std::nullopt;
                if (!value) {
                    flashField(key, "Not a valid number");
                } else {
                    commitField(header, type, field, *value, key);
                }
            }
        }
    }
    if (red) {
        ImGui::PopStyleColor();
    }
}

void MainWindowView::drawAssetField(const EntityHeader& header,
                                    const engine::ComponentTypeInfo& type, std::size_t field,
                                    const std::string& key) {
    engine::World& world = scenes_->world();
    const engine::FieldInfo& info = type.fields[field];
    const std::optional<engine::FieldValue> shared =
        sharedFieldValue(world, header.ids, type.id, field);
    const std::string label =
        shared ? assetLabel(assets_, std::get<engine::AssetId>(*shared)) : std::string("—");
    const float clear = ImGui::GetFrameHeight();
    const float width = ImGui::GetContentRegionAvail().x - clear - ImGui::GetStyle().ItemSpacing.x;

    // srs.fr.22.26: a click opens the picker of the field's kind of asset.
    if (ImGui::Button((label + "##Asset").c_str(), ImVec2(std::max(width, 40.0F), 0.0F))) {
        if (assets_ != nullptr) {
            assets_->refresh();
        }
        ImGui::OpenPopup("##AssetPicker");
    }
    ImGui::SetItemTooltip("Click to pick an asset, or drop one here");
    // srs.fr.22.27: an asset dragged from the Project panel (EP-23) is assigned when it is of the
    // field's kind; ImGui does not take a payload of another kind.
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload =
                ImGui::AcceptDragDropPayload(assetPayload, ImGuiDragDropFlags_AcceptPeekOnly)) {
            AssetDrop drop{};
            std::memcpy(&drop, payload->Data,
                        std::min(sizeof drop, static_cast<std::size_t>(payload->DataSize)));
            if (acceptsAsset(info, drop.kind)) {
                if (ImGui::AcceptDragDropPayload(assetPayload) != nullptr) {
                    commitField(header, type, field, engine::FieldValue{drop.id}, key);
                }
            } else if (payload->IsDelivery()) {
                flashField(key, "That asset is not a " + std::string(info.name) + " asset");
            }
        }
        ImGui::EndDragDropTarget();
    }
    if (ImGui::BeginPopup("##AssetPicker")) {
        if (ImGui::Selectable("None")) {
            commitField(header, type, field, engine::FieldValue{engine::noAsset}, key);
        }
        const std::vector<AssetChoice> choices =
            assets_ != nullptr ? assets_->assetsOf(info.assetKind) : std::vector<AssetChoice>{};
        if (choices.empty()) {
            ImGui::TextDisabled("No assets of this kind in the project yet");
        }
        for (const AssetChoice& choice : choices) {
            if (ImGui::Selectable(choice.name.c_str())) {
                commitField(header, type, field, engine::FieldValue{choice.id}, key);
            }
        }
        ImGui::EndPopup();
    }
    // srs.fr.22.28: ✕ clears the field.
    ImGui::SameLine();
    if (ImGui::Button(ICON_FA_XMARK "##Clear", ImVec2(clear, 0.0F))) {
        commitField(header, type, field, engine::FieldValue{engine::noAsset}, key);
    }
    ImGui::SetItemTooltip("Clear");
}

void MainWindowView::drawEntityField(const EntityHeader& header,
                                     const engine::ComponentTypeInfo& type, std::size_t field,
                                     const std::string& key) {
    const engine::World& world = std::as_const(*scenes_).world();
    const std::optional<engine::FieldValue> shared =
        sharedFieldValue(world, header.ids, type.id, field);
    const engine::EntityId current =
        shared ? std::get<engine::EntityId>(*shared) : engine::noEntity;
    const bool isSet = world.find(current).has_value();
    const std::string label = shared ? entityReferenceText(world, current) : std::string("—");
    const float side = ImGui::GetFrameHeight();
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float width = ImGui::GetContentRegionAvail().x - 2.0F * (side + gap);

    // srs.fr.36.36: the referenced entity's name and ID.
    if (!isSet && current != engine::noEntity) {
        ImGui::PushStyleColor(ImGuiCol_Text, themeColor::warningText);
    }
    ImGui::Button((label + "##Entity").c_str(), ImVec2(std::max(width, 40.0F), 0.0F));
    if (!isSet && current != engine::noEntity) {
        ImGui::PopStyleColor();
    }
    // srs.fr.36.40.
    if (isSet && selection_ != nullptr && ImGui::IsItemHovered() &&
        ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        selection_->navigateTo(current);
        hierarchy_.reveal(world, current);
    }
    ImGui::SetItemTooltip(
        "%s\n%s", label.c_str(), // the button cuts a long name off
        isSet ? "Double-click to select the entity, or drop another from the Hierarchy here"
              : "Drop an entity from the Hierarchy here");
    // srs.fr.36.37.
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(entityPayload)) {
            engine::EntityId id = engine::noEntity;
            std::memcpy(&id, payload->Data,
                        std::min(sizeof id, static_cast<std::size_t>(payload->DataSize)));
            setEntityReference(header, type, field, id, key);
        }
        ImGui::EndDragDropTarget();
    }
    ImGui::SameLine();
    // srs.fr.36.38.
    if (ImGui::Button(ICON_FA_CROSSHAIRS "##PickEntity", ImVec2(side, 0.0F))) {
        const ImVec2 below(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y);
        entityPick_ =
            EntityPick{header.ids, type.id, field, key, current, engine::Vec2{below.x, below.y}};
        entityPickSearch_.fill('\0');
    }
    ImGui::SetItemTooltip("Pick an entity");
    ImGui::SameLine();
    if (ImGui::Button(ICON_FA_XMARK "##ClearEntity", ImVec2(side, 0.0F))) {
        setEntityReference(header, type, field, engine::noEntity, key);
    }
    ImGui::SetItemTooltip("Clear");
}

void MainWindowView::setEntityReference(const EntityHeader& header,
                                        const engine::ComponentTypeInfo& type, std::size_t field,
                                        engine::EntityId target, const std::string& key) {
    const std::string problem =
        referenceProblem(std::as_const(*scenes_).world(), header.ids, target);
    if (problem.empty()) {
        commitField(header, type, field, engine::FieldValue{target}, key);
    } else if (toasts_ != nullptr) {
        toasts_->push({ToastKind::Error, problem, {}});
    }
}

bool MainWindowView::pickEntity(engine::EntityId target) {
    if (!entityPick_) {
        return false;
    }
    const EntityPick pick = *std::exchange(entityPick_, std::nullopt);
    const engine::World& world = std::as_const(*scenes_).world();
    const std::optional<EntityHeader> header = buildEntityHeader(world, pick.ids);
    const engine::ComponentTypeInfo* type = world.types().find(pick.type);
    if (header && type != nullptr) {
        setEntityReference(*header, *type, pick.field, target, pick.key);
    }
    return true;
}

void MainWindowView::drawPickEntityDialog() {
    if (!entityPick_) {
        return;
    }
    // The field goes away with its scene, entities or component; then nothing is left to set.
    const engine::World* world =
        scenes_ != nullptr && scenes_->hasScene() ? &std::as_const(*scenes_).world() : nullptr;
    const bool fieldExists =
        world != nullptr && world->types().find(entityPick_->type) != nullptr &&
        std::all_of(entityPick_->ids.begin(), entityPick_->ids.end(), [&](engine::EntityId id) {
            const std::optional<engine::Entity> e = world->find(id);
            return e && world->component(*e, entityPick_->type) != nullptr;
        });
    if (!fieldExists) {
        entityPick_.reset();
        return;
    }
    const float font = ImGui::GetFontSize();
    // Beside the field's button, so that most of the Scene view stays free to click.
    const ImVec2 size(font * 26.0F, font * 24.0F);
    const ImGuiViewport& viewport = *ImGui::GetMainViewport();
    const float lowest = viewport.WorkPos.y + viewport.WorkSize.y - size.y;
    ImGui::SetNextWindowPos(ImVec2(entityPick_->at.x, std::min(entityPick_->at.y, lowest)),
                            ImGuiCond_Appearing, ImVec2(1.0F, 0.0F));
    ImGui::SetNextWindowSize(size, ImGuiCond_Appearing);
    // Not modal: a click on an entity in the Scene view or the Hierarchy also chooses it
    // (srs.fr.36.39).
    bool open = true;
    std::optional<engine::EntityId> chosen;
    if (ImGui::Begin("Pick Entity", &open,
                     ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoCollapse |
                         ImGuiWindowFlags_NoSavedSettings)) {
        const engine::ComponentTypeInfo& type = *world->types().find(entityPick_->type);
        ImGui::TextDisabled("%s, %s", componentLabel(type.name).c_str(),
                            fieldLabel(type.fields[entityPick_->field].name).c_str());
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(-FLT_MIN);
        const bool searched =
            ImGui::InputTextWithHint("##PickSearch", "Search by name or ID",
                                     entityPickSearch_.data(), entityPickSearch_.size());
        const std::vector<EntityChoice> choices = entityChoices(
            *world, scenes_->sceneEntities(), entityPick_->ids, entityPickSearch_.data());
        if (searched && !choices.empty()) {
            entityPick_->highlighted = choices.front().id; // what Enter chooses is in the list
        }
        const float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetTextLineHeight() * 2.5F;
        const auto row = [&](const std::string& text, engine::EntityId id) {
            ImGui::PushID(static_cast<int>(static_cast<std::uint64_t>(id)));
            if (ImGui::Selectable(text.c_str(), entityPick_->highlighted == id,
                                  ImGuiSelectableFlags_AllowDoubleClick)) {
                entityPick_->highlighted = id;
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    chosen = id;
                }
            }
            ImGui::PopID();
        };
        if (ImGui::BeginChild("##Entities", ImVec2(0.0F, -footer), ImGuiChildFlags_Borders)) {
            row("None", engine::noEntity);
            for (const EntityChoice& choice : choices) {
                row(choice.text, choice.id);
            }
            if (choices.empty()) {
                ImGui::TextDisabled("No matching entities");
            }
        }
        ImGui::EndChild();
        ImGui::TextWrapped("You can also click an entity in the Scene view or Hierarchy.");
        const DialogAnswer keys = dialogAnswer(
            DialogRule::General, ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)
                                     ? dialogInput()
                                     : DialogInput{});
        if (ImGui::Button("Cancel") || keys == DialogAnswer::Cancel) {
            open = false;
        }
        ImGui::SameLine();
        if (ImGui::Button("Select") || keys == DialogAnswer::Primary) {
            chosen = entityPick_->highlighted;
        }
    }
    ImGui::End();
    if (chosen) {
        (void)pickEntity(*chosen);
    } else if (!open) {
        entityPick_.reset();
    }
}

void MainWindowView::drawColorField(const EntityHeader& header,
                                    const engine::ComponentTypeInfo& type, std::size_t field,
                                    const std::string& key) {
    engine::World& world = scenes_->world();
    const std::optional<engine::FieldValue> shared =
        sharedFieldValue(world, header.ids, type.id, field);
    const std::uint32_t rgba = shared ? std::get<std::uint32_t>(*shared) : 0xFFFFFFFFU;
    const auto channel = [rgba](unsigned shift) {
        return static_cast<float>((rgba >> shift) & 0xFFU) / 255.0F;
    };
    std::array<float, 4> colour{channel(24), channel(16), channel(8), channel(0)};
    const auto pack = [](const std::array<float, 4>& c) {
        std::uint32_t value = 0;
        for (const float part : c) {
            value = (value << 8U) |
                    static_cast<std::uint32_t>(std::lround(std::clamp(part, 0.0F, 1.0F) * 255.0F));
        }
        return value;
    };
    // srs.fr.22.30: a click opens a colour picker with a hex field.
    if (ImGui::ColorButton("##Swatch", ImVec4(colour[0], colour[1], colour[2], colour[3]),
                           ImGuiColorEditFlags_AlphaPreviewHalf,
                           ImVec2(ImGui::GetContentRegionAvail().x, 0.0F))) {
        ImGui::OpenPopup("##ColourPicker");
    }
    if (ImGui::BeginPopup("##ColourPicker")) {
        if (ImGui::ColorPicker4("##Picker", colour.data(),
                                ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoSidePreview |
                                    ImGuiColorEditFlags_NoInputs)) {
            if (!fieldDrag_ || dragKey_ != key) {
                beginFieldDrag(header, type.id, key);
            }
            dragFieldTo(header, type.id, field, engine::FieldValue{pack(colour)});
        }
        if (ImGui::IsItemDeactivated() && dragKey_ == key) {
            endFieldDrag(type, field);
        }
        ImGui::TextUnformatted("Hex");
        ImGui::SameLine();
        static std::array<char, 16> hex{};
        if (!ImGui::IsAnyItemActive() || typingKey_ != key + ".hex") {
            std::snprintf(hex.data(), hex.size(), "%s", colorHex(rgba).c_str());
        }
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7.0F);
        ImGui::InputText("##Hex", hex.data(), hex.size());
        if (ImGui::IsItemActivated()) {
            typingKey_ = key + ".hex";
        }
        if (ImGui::IsItemDeactivated()) {
            typingKey_.clear();
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                if (const std::optional<std::uint32_t> parsed = parseColorHex(hex.data())) {
                    commitField(header, type, field, engine::FieldValue{*parsed}, key);
                } else {
                    flashField(key, "Use #RRGGBB or #RRGGBBAA");
                }
            }
        }
        ImGui::EndPopup();
    }
}

void MainWindowView::drawFieldValue(const EntityHeader& header,
                                    const engine::ComponentTypeInfo& type, const FieldRow& row) {
    engine::World& world = scenes_->world();
    const engine::FieldInfo& field = type.fields[row.field];
    const std::string key = std::to_string(type.id.value) + "." + std::to_string(row.field);
    const std::optional<engine::FieldValue> shared =
        sharedFieldValue(world, header.ids, type.id, row.field);
    ImGui::SetNextItemWidth(-FLT_MIN);

    // srs.fr.22.25: a vector, or an X and Y pair, shows one number box per axis.
    if (row.second || field.type == engine::FieldType::Vec2) {
        const float half =
            (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2.0F;
        const float labelWidth = ImGui::CalcTextSize("X").x + 4.0F;
        ImGui::PushItemWidth(half - labelWidth);
        if (row.second) {
            drawNumberBox(header, type, row.field, -1, key, "X");
            ImGui::SameLine();
            drawNumberBox(header, type, *row.second, -1,
                          std::to_string(type.id.value) + "." + std::to_string(*row.second), "Y");
        } else {
            drawNumberBox(header, type, row.field, 0, key, "X");
            ImGui::SameLine();
            drawNumberBox(header, type, row.field, 1, key, "Y");
        }
        ImGui::PopItemWidth();
        return;
    }
    if (field.rgbaColor) {
        drawColorField(header, type, row.field, key);
        return;
    }
    switch (field.type) {
    case engine::FieldType::Bool: {
        bool on = shared && std::get<bool>(*shared);
        ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, !shared.has_value());
        if (ImGui::Checkbox("##Bool", &on)) {
            commitField(header, type, row.field, engine::FieldValue{on}, key);
        }
        ImGui::PopItemFlag();
        return;
    }
    case engine::FieldType::Enum: {
        const engine::EnumInfo* info = world.types().findEnum(field.enumType);
        const std::int64_t current = shared ? std::get<std::int64_t>(*shared) : -1;
        std::string preview = "—";
        if (info != nullptr) {
            for (const engine::EnumValueInfo& value : info->values) {
                if (shared && value.value == current) {
                    preview = value.name;
                }
            }
        }
        // srs.fr.22.29: picking a body type changes which RigidBody fields are shown.
        if (ImGui::BeginCombo("##Enum", preview.c_str()) && info != nullptr) {
            for (const engine::EnumValueInfo& value : info->values) {
                if (ImGui::Selectable(value.name.c_str(), shared && value.value == current)) {
                    commitField(header, type, row.field, engine::FieldValue{value.value}, key);
                }
                if (!value.description.empty()) {
                    ImGui::SetItemTooltip("%s", value.description.c_str());
                }
            }
            ImGui::EndCombo();
        }
        return;
    }
    case engine::FieldType::AssetRef:
        drawAssetField(header, type, row.field, key);
        return;
    case engine::FieldType::EntityRef:
        drawEntityField(header, type, row.field, key);
        return;
    case engine::FieldType::FixedString: {
        std::array<char, 256> text{};
        if (shared) {
            std::snprintf(text.data(), text.size(), "%s", std::get<std::string>(*shared).c_str());
        }
        if (typingKey_ == key) {
            ImGui::InputText("##Text", typingText_.data(), typingText_.size());
        } else {
            ImGui::InputText("##Text", text.data(), text.size());
            if (ImGui::IsItemActivated()) {
                typingKey_ = key;
                std::snprintf(typingText_.data(), typingText_.size(), "%s", text.data());
            }
        }
        if (ImGui::IsItemDeactivated() && typingKey_ == key) {
            typingKey_.clear();
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                commitField(header, type, row.field,
                            engine::FieldValue{std::string(typingText_.data())}, key);
            }
        }
        return;
    }
    case engine::FieldType::FixedArray: {
        // Shown only: the + and - buttons of a list (srs.fr.22.31) are not built yet.
        std::string list = shared ? "" : "—";
        if (shared) {
            for (const engine::AssetId id : std::get<std::vector<engine::AssetId>>(*shared)) {
                list += (list.empty() ? "" : ", ") + assetLabel(assets_, id);
            }
        }
        ImGui::TextDisabled("%s", list.empty() ? "Empty" : list.c_str());
        return;
    }
    case engine::FieldType::Tag:
        ImGui::TextDisabled("Tag");
        return;
    default:
        drawNumberBox(header, type, row.field, -1, key, nullptr);
        return;
    }
}

void MainWindowView::drawComponentInfo() {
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
    bool open = true;
    if (!ImGui::BeginPopupModal(title, &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        if (!open) {
            pendingRemove_.reset(); // srs.fr.35.2
        }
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
        if (ImGui::Button("Cancel") ||
            dialogAnswer(DialogRule::Destructive, dialogInput()) == DialogAnswer::Cancel) {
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

    for (const std::string& problem : header.problems) { // srs.fr.18.15
        ImGui::PushStyleColor(ImGuiCol_Text, themeColor::errorText);
        ImGui::TextWrapped(ICON_FA_CIRCLE_EXCLAMATION " %s", problem.c_str());
        ImGui::PopStyleColor();
    }
    // srs.fr.3.43
    if (header.approximated) {
        ImGui::PushStyleColor(ImGuiCol_Text, themeColor::warningText);
        ImGui::TextWrapped(ICON_FA_TRIANGLE_EXCLAMATION " %s", approximatedShapeText);
        ImGui::PopStyleColor();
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
    bool open = true;
    if (!ImGui::BeginPopupModal(addTagPopup, &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    // Play mode may start while the dialog is open (F5); then it adds nothing (srs.fr.17.26).
    bool close = isPlaying();
    ImGui::TextUnformatted("Tag name");
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(260.0F);
    const TagsAndLayers& labels = tagsAndLayers_ != nullptr ? *tagsAndLayers_ : fallbackLabels();
    if (ImGui::InputText("##NewTag", newTagName_.data(), newTagName_.size())) {
        newTagError_ = tagNameProblem(labels, newTagName_.data());
    }
    const bool leftField = ImGui::IsItemDeactivated();
    // srs.fr.35.3: Add waits for a valid name.
    const bool valid = tagNameProblem(labels, newTagName_.data()).empty();
    const DialogInput input = dialogInput();
    const DialogAnswer keys = dialogAnswer(DialogRule::General, input, valid);
    if (leftField && input.enter && !valid) {
        ImGui::SetKeyboardFocusHere(-1); // Enter did nothing: the user goes on typing
    }
    if (!newTagError_.empty()) {
        ImGui::TextColored(ImVec4(0.92F, 0.28F, 0.28F, 1.0F), "%s", newTagError_.c_str());
    }
    ImGui::BeginDisabled(!valid);
    const bool add = ImGui::Button("Add") || keys == DialogAnswer::Primary;
    ImGui::EndDisabled();
    if (add && !close) {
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
    if (ImGui::Button("Cancel") || keys == DialogAnswer::Cancel) {
        close = true;
    }
    if (close) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

} // namespace editor
