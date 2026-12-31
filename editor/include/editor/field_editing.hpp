#pragma once

// Editing a component's fields in the Inspector (US-22.3, srs.fr.22.22 to 22.33, DEC-100.1),
// without a window: which rows a foldout shows, which values a field accepts, writing a value to
// every shown entity, the colour and asset helpers, and one undo step per drag. The ImGui panel
// in inspector_panel.cpp draws these.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/type_id.hpp"

namespace engine {
class World;
struct ComponentTypeInfo;
} // namespace engine

namespace editor {

// One row of a component foldout: one field, or the X and Y fields of a pair, which the row shows
// as one number field per axis like a vector field (srs.fr.22.25). `x`, `y` take the component's
// name ("Position", "Velocity"); `offsetX`, `offsetY` become "Offset".
struct FieldRow {
    std::string label;
    std::size_t field = 0;             // index into ComponentTypeInfo::fields
    std::optional<std::size_t> second; // the Y field of a pair
};
[[nodiscard]] std::vector<FieldRow> fieldRows(const engine::ComponentTypeInfo& type);
// A field name as a row shows it: "linearDamping" becomes "Linear damping".
[[nodiscard]] std::string fieldLabel(std::string_view fieldName);

// srs.fr.22.29: a RigidBody shows only the fields of its body type; mass stays, greyed, for
// static and kinematic bodies.
enum class FieldState { Shown, Greyed, Hidden };
[[nodiscard]] FieldState fieldState(const engine::ComponentTypeInfo& type,
                                    const engine::FieldInfo& field, const void* component);

// srs.fr.22.24, 22.56: why `value` is refused for `field` of `component`, or nothing when it is
// accepted. Numbers must be finite and inside the field's allowed range; bounds need their minimum
// below their maximum on both axes.
[[nodiscard]] std::optional<std::string> checkFieldValue(const engine::ComponentTypeInfo& type,
                                                         const engine::FieldInfo& field,
                                                         const void* component,
                                                         const engine::FieldValue& value);

// The value the field has on every entity of `ids` with the component, or nothing when they
// differ (the field then shows "—", srs.fr.22.9) or none has it.
[[nodiscard]] std::optional<engine::FieldValue>
sharedFieldValue(const engine::World& world, const std::vector<engine::EntityId>& ids,
                 engine::TypeId type, std::size_t field);

// Writes `value` into the field on every entity of `ids` with the component. When one of them
// refuses it, nothing changes and the reason comes back (the field flashes red and reverts).
// A Polygon Collider accepts an edit of its count or of a vertex in use only when the vertices make
// a valid polygon, and stores them counter-clockwise (srs.fr.22.57).
// Position and Velocity keep a pending-write mark so a change in Play mode reaches the body.
struct FieldEdit {
    bool changed = false;
    std::optional<std::string> problem;
};
FieldEdit setFieldValue(engine::World& world, const std::vector<engine::EntityId>& ids,
                        engine::TypeId type, std::size_t field, const engine::FieldValue& value);

// srs.fr.3.38: rotations are stored in radians and shown and typed in degrees; every other unit is
// shown as stored. A shown angle is rounded to 0.0001 degrees, so 90 degrees reads 90.
[[nodiscard]] double shownNumber(engine::Unit unit, double stored);
[[nodiscard]] double storedNumber(engine::Unit unit, double shown);
// The unit's name in the Inspector: "deg" for an angle.
[[nodiscard]] std::string shownUnit(engine::Unit unit);

// srs.fr.22.23, 22.33: a drag on a field's label changes the World live, so the Scene view follows,
// and becomes one undo step when it ends. The session keeps the components as they were.
class FieldDrag {
public:
    FieldDrag(const engine::World& world, std::vector<engine::EntityId> ids, engine::TypeId type);
    // Puts the components back as they were before the drag.
    void restore(engine::World& world) const;
    [[nodiscard]] const std::vector<engine::EntityId>& ids() const { return ids_; }
    [[nodiscard]] engine::TypeId type() const { return type_; }

private:
    std::vector<engine::EntityId> ids_;
    engine::TypeId type_;
    std::vector<std::vector<std::byte>> before_; // one per id; empty when it had no component
};

// srs.fr.22.30: a colour field's RGBA value (red in the highest byte) as "#RRGGBBAA" and back;
// "#RRGGBB" is read as opaque. Nothing for text that is not one.
[[nodiscard]] std::string colorHex(std::uint32_t rgba);
[[nodiscard]] std::optional<std::uint32_t> parseColorHex(std::string_view text);

// An asset the picker of an asset field offers (srs.fr.22.26).
struct AssetChoice {
    engine::AssetId id{};
    std::string name; // the asset name the ID is the hash of, such as "Assets/Sprites/Key.png"
    engine::AssetKind kind = engine::AssetKind::Any;
};

// The assets the Editor knows, until the asset database of EP-23 replaces it (DEC-100.1).
class IAssetCatalog {
public:
    virtual ~IAssetCatalog() = default;
    // The assets of `kind`, by name; AssetKind::Any lists all of them.
    [[nodiscard]] virtual std::vector<AssetChoice> assetsOf(engine::AssetKind kind) const = 0;
    // The asset with ID `id`, or nothing when the Editor does not know it.
    [[nodiscard]] virtual std::optional<AssetChoice> find(engine::AssetId id) const = 0;
    // Reads the assets again, such as when a picker opens.
    virtual void refresh() {}
};

// The image files in a project's Assets folder as Sprite assets, named by their path from the
// project root with forward slashes (like scenes, DEC-042 item 7). refresh() reads the folder
// again; Input Maps and Items have no files yet (EP-23, EP-36), so their lists are empty.
class ProjectAssetCatalog final : public IAssetCatalog {
public:
    explicit ProjectAssetCatalog(std::filesystem::path projectRoot);
    void refresh() override;
    [[nodiscard]] std::vector<AssetChoice> assetsOf(engine::AssetKind kind) const override;
    [[nodiscard]] std::optional<AssetChoice> find(engine::AssetId id) const override;
    // The image file of a Sprite asset, for the Scene and Game views.
    [[nodiscard]] std::filesystem::path pathOf(const AssetChoice& asset) const;

private:
    std::filesystem::path root_;
    std::vector<AssetChoice> assets_;
};

// srs.fr.22.27: an asset dragged onto an asset field, as the ImGui payload of type assetPayload.
// The Project panel of EP-23 sends it; an asset of another kind is refused.
inline constexpr const char* assetPayload = "AEGIS_ASSET";
struct AssetDrop {
    engine::AssetId id{};
    engine::AssetKind kind = engine::AssetKind::Any;
};
[[nodiscard]] bool acceptsAsset(const engine::FieldInfo& field, engine::AssetKind dropped);

// What an asset field shows for `id`: its file name, "None" for no asset, or "Unknown asset"
// with the ID when the catalog does not know it.
[[nodiscard]] std::string assetLabel(const IAssetCatalog* catalog, engine::AssetId id);

} // namespace editor
