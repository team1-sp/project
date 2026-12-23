#include "editor/field_editing.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <numbers>
#include <system_error>
#include <utility>
#include <variant>

#include "editor/inspector.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/transform.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/physics_box2d/polygon_rule.hpp"

namespace editor {

namespace {

std::string capitalized(std::string_view name) {
    std::string label(name);
    if (!label.empty()) {
        label[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(label[0])));
    }
    return label;
}

// "x" and "y", or "<base>X" and "<base>Y": the base, or nothing when the two are no pair.
std::optional<std::string> pairBase(std::string_view x, std::string_view y) {
    if (x == "x" && y == "y") {
        return std::string(); // the component's own name
    }
    if (x.size() > 1 && y.size() == x.size() && x.back() == 'X' && y.back() == 'Y' &&
        x.substr(0, x.size() - 1) == y.substr(0, y.size() - 1)) {
        return std::string(x.substr(0, x.size() - 1));
    }
    return std::nullopt;
}

bool isNumber(engine::FieldType type) {
    switch (type) {
    case engine::FieldType::Int32:
    case engine::FieldType::Int64:
    case engine::FieldType::UInt8:
    case engine::FieldType::UInt32:
    case engine::FieldType::Float:
    case engine::FieldType::Double:
        return true;
    default:
        return false;
    }
}

std::optional<double> numberOf(const engine::FieldValue& value) {
    if (const auto* f = std::get_if<float>(&value)) {
        return *f;
    }
    if (const auto* d = std::get_if<double>(&value)) {
        return *d;
    }
    if (const auto* i = std::get_if<std::int32_t>(&value)) {
        return *i;
    }
    if (const auto* i = std::get_if<std::int64_t>(&value)) {
        return static_cast<double>(*i);
    }
    if (const auto* u = std::get_if<std::uint32_t>(&value)) {
        return *u;
    }
    return std::nullopt;
}

bool isCollider(std::string_view type) {
    return type == "BoxCollider" || type == "CircleCollider" || type == "PolygonCollider";
}

bool dynamicBody(const engine::ComponentTypeInfo& type, const void* component) {
    return type.id == engine::typeIdOf<engine::RigidBodyComponent>() &&
           static_cast<const engine::RigidBodyComponent*>(component)->bodyType ==
               engine::RigidBodyType::Dynamic;
}

// The allowed range of a number field (srs.fr.22.56); nothing for "any finite number".
struct Range {
    double min;
    double max;
    std::string text; // "0.001 or more", "from 0.01 to 100"
};

std::optional<Range> rangeOf(const engine::ComponentTypeInfo& type, const engine::FieldInfo& field,
                             const void* component) {
    constexpr double any = 1e300;
    const std::string_view t = type.name;
    const std::string_view f = field.name;
    if (t == "RigidBody" && f == "mass" && dynamicBody(type, component)) {
        return Range{0.001, 1'000'000.0, "from 0.001 to 1 000 000 kg"};
    }
    if ((t == "RigidBody" && f == "linearDamping") || (isCollider(t) && f == "friction") ||
        (t == "Unlockable" && f == "interactionRange") || (t == "PlayerInput" && f == "speed")) {
        return Range{0.0, any, "0 or more"};
    }
    if ((t == "BoxCollider" && (f == "width" || f == "height")) ||
        (t == "CircleCollider" && f == "radius")) {
        return Range{0.001, any, "0.001 m or more"};
    }
    if (isCollider(t) && f == "restitution") {
        return Range{0.0, 1.0, "from 0 to 1"};
    }
    if (t == "PolygonCollider" && f == "vertexCount") {
        return Range{3.0, 8.0, "from 3 to 8"};
    }
    if (t == "Camera" && f == "zoom") {
        return Range{0.01, 100.0, "from 0.01 to 100"};
    }
    return std::nullopt;
}

constexpr std::array polygonVertices{
    &engine::PolygonColliderComponent::vertex0, &engine::PolygonColliderComponent::vertex1,
    &engine::PolygonColliderComponent::vertex2, &engine::PolygonColliderComponent::vertex3,
    &engine::PolygonColliderComponent::vertex4, &engine::PolygonColliderComponent::vertex5,
    &engine::PolygonColliderComponent::vertex6, &engine::PolygonColliderComponent::vertex7};

// srs.fr.22.57, after `field` of `polygon` was edited: why its vertices are no valid polygon, or
// nothing, with the vertices then in counter-clockwise order. A vertex past the count can have any
// value until the count includes it.
std::optional<std::string> settlePolygon(engine::PolygonColliderComponent& polygon,
                                         std::string_view field) {
    std::vector<engine::Vec2> vertices;
    bool usedVertex = false;
    for (std::size_t i = 0; i < polygon.vertexCount && i < polygonVertices.size(); ++i) {
        const engine::Vec2 vertex = polygon.*polygonVertices.at(i);
        // Where the vertex is in a run, which places the offset first.
        vertices.push_back(
            engine::Vec2{vertex.x + polygon.offsetXMeters, vertex.y + polygon.offsetYMeters});
        usedVertex = usedVertex || field == "vertex" + std::to_string(i);
    }
    if (!usedVertex && field != "vertexCount") {
        return std::nullopt;
    }
    const engine::physics_box2d::PolygonCheck check = engine::physics_box2d::checkPolygon(vertices);
    if (!check.accepted()) {
        return check.vertex
                   ? fieldLabel("vertex" + std::to_string(*check.vertex)) + " " + check.problem
                   : fieldLabel(field) + ": " + check.problem;
    }
    const engine::PolygonColliderComponent before = polygon;
    for (std::size_t i = 0; i < check.counterClockwise.size(); ++i) {
        polygon.*polygonVertices.at(i) = before.*polygonVertices.at(check.counterClockwise[i]);
    }
    return std::nullopt;
}

} // namespace

std::string fieldLabel(std::string_view fieldName) {
    std::string text = capitalized(fieldName);
    for (std::size_t i = 1; i < text.size(); ++i) {
        if (std::isupper(static_cast<unsigned char>(text[i])) != 0) {
            text[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));
            text.insert(i, " ");
            ++i;
        }
    }
    return text;
}

std::vector<FieldRow> fieldRows(const engine::ComponentTypeInfo& type) {
    std::vector<FieldRow> rows;
    const std::vector<engine::FieldInfo>& fields = type.fields;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        const bool numbers = i + 1 < fields.size() && isNumber(fields[i].type) &&
                             fields[i].type == fields[i + 1].type;
        if (numbers) {
            if (const std::optional<std::string> base =
                    pairBase(fields[i].name, fields[i + 1].name)) {
                rows.push_back(
                    {base->empty() ? componentLabel(type.name) : fieldLabel(*base), i, i + 1});
                ++i;
                continue;
            }
        }
        rows.push_back({fieldLabel(fields[i].name), i, std::nullopt});
    }
    return rows;
}

FieldState fieldState(const engine::ComponentTypeInfo& type, const engine::FieldInfo& field,
                      const void* component) {
    if (type.id != engine::typeIdOf<engine::RigidBodyComponent>() || component == nullptr ||
        dynamicBody(type, component) || field.name == "bodyType") {
        return FieldState::Shown;
    }
    // A static or kinematic body ignores mass, gravity, damping and fixed rotation.
    return field.name == "mass" ? FieldState::Greyed : FieldState::Hidden;
}

std::optional<std::string> checkFieldValue(const engine::ComponentTypeInfo& type,
                                           const engine::FieldInfo& field, const void* component,
                                           const engine::FieldValue& value) {
    const std::string name = fieldLabel(field.name);
    if (const std::optional<double> number = numberOf(value)) {
        if (!std::isfinite(*number)) {
            return name + " must be a finite number";
        }
        // srs.fr.3.44: a scale may be negative, which mirrors, but not smaller than 0.001.
        if (type.id == engine::typeIdOf<engine::PositionComponent>() &&
            (field.name == "scaleX" || field.name == "scaleY") &&
            !engine::isValidScale(static_cast<float>(*number))) {
            return name + " must be at least 0.001 from 0";
        }
        if (const std::optional<Range> range = rangeOf(type, field, component)) {
            if (*number < range->min || *number > range->max) {
                return name + " must be " + range->text;
            }
        }
    }
    // srs.fr.22.56: the mass range counts once the body is dynamic, so becoming dynamic checks it.
    if (type.id == engine::typeIdOf<engine::RigidBodyComponent>() && field.name == "bodyType" &&
        value == engine::FieldValue{static_cast<std::int64_t>(engine::RigidBodyType::Dynamic)}) {
        engine::RigidBodyComponent body =
            *static_cast<const engine::RigidBodyComponent*>(component);
        body.bodyType = engine::RigidBodyType::Dynamic;
        for (const engine::FieldInfo& other : type.fields) {
            if (other.name == "mass") {
                return checkFieldValue(type, other, &body, engine::readField(other, &body));
            }
        }
    }
    if (const auto* v = std::get_if<engine::Vec2>(&value)) {
        if (!std::isfinite(v->x) || !std::isfinite(v->y)) {
            return name + " must be finite numbers";
        }
        // srs.fr.22.56: Camera bounds need their minimum below their maximum on both axes.
        const bool isMin = field.name == "boundsMin";
        if (type.name == "Camera" && (isMin || field.name == "boundsMax")) {
            const std::string_view otherName = isMin ? "boundsMax" : "boundsMin";
            for (const engine::FieldInfo& other : type.fields) {
                if (other.name != otherName) {
                    continue;
                }
                const auto o = std::get<engine::Vec2>(engine::readField(other, component));
                const engine::Vec2 lo = isMin ? *v : o;
                const engine::Vec2 hi = isMin ? o : *v;
                if (!(lo.x < hi.x && lo.y < hi.y)) {
                    return std::string("Bounds need min below max on both axes");
                }
            }
        }
    }
    return std::nullopt;
}

std::optional<engine::FieldValue> sharedFieldValue(const engine::World& world,
                                                   const std::vector<engine::EntityId>& ids,
                                                   engine::TypeId type, std::size_t field) {
    const engine::ComponentTypeInfo* info = world.types().find(type);
    if (info == nullptr || field >= info->fields.size()) {
        return std::nullopt;
    }
    std::optional<engine::FieldValue> shared;
    for (const engine::EntityId id : ids) {
        const std::optional<engine::Entity> e = world.find(id);
        const void* raw = e ? world.component(*e, type) : nullptr;
        if (raw == nullptr) {
            continue;
        }
        engine::FieldValue value = engine::readField(info->fields[field], raw);
        if (shared && *shared != value) {
            return std::nullopt;
        }
        shared = std::move(value);
    }
    return shared;
}

FieldEdit setFieldValue(engine::World& world, const std::vector<engine::EntityId>& ids,
                        engine::TypeId type, std::size_t field, const engine::FieldValue& value) {
    FieldEdit edit;
    const engine::ComponentTypeInfo* info = world.types().find(type);
    if (info == nullptr || info->builtIn || field >= info->fields.size()) {
        return edit;
    }
    const engine::FieldInfo& fieldInfo = info->fields[field];
    // Every entity is checked first, so a refusal changes none of them.
    std::vector<std::pair<engine::Entity, std::vector<std::byte>>> writes;
    for (const engine::EntityId id : ids) {
        const std::optional<engine::Entity> e = world.find(id);
        const void* raw = e ? world.component(*e, type) : nullptr;
        if (raw == nullptr) {
            continue;
        }
        if (std::optional<std::string> problem = checkFieldValue(*info, fieldInfo, raw, value)) {
            edit.problem = std::move(problem);
            return edit;
        }
        std::vector<std::byte> bytes(info->size);
        std::memcpy(bytes.data(), raw, info->size);
        if (std::optional<std::string> problem =
                engine::writeField(fieldInfo, bytes.data(), value)) {
            edit.problem = std::move(problem);
            return edit;
        }
        if (type == engine::typeIdOf<engine::PolygonColliderComponent>()) {
            engine::PolygonColliderComponent polygon;
            std::memcpy(&polygon, bytes.data(), sizeof polygon);
            if (std::optional<std::string> problem = settlePolygon(polygon, fieldInfo.name)) {
                edit.problem = std::move(problem);
                return edit;
            }
            std::memcpy(bytes.data(), &polygon, sizeof polygon);
        }
        if (std::memcmp(bytes.data(), raw, info->size) != 0) {
            writes.emplace_back(*e, std::move(bytes));
        }
    }
    for (const auto& [e, bytes] : writes) {
        std::memcpy(world.component(e, type), bytes.data(), info->size);
        markWrittenIfTracked(world, e, type);
    }
    edit.changed = !writes.empty();
    return edit;
}

double shownNumber(engine::Unit unit, double stored) {
    if (unit != engine::Unit::Radians && unit != engine::Unit::RadiansPerSecond) {
        return stored;
    }
    return std::round(stored * 180.0 / std::numbers::pi * 1e4) / 1e4;
}

double storedNumber(engine::Unit unit, double shown) {
    if (unit != engine::Unit::Radians && unit != engine::Unit::RadiansPerSecond) {
        return shown;
    }
    return shown * std::numbers::pi / 180.0;
}

std::string shownUnit(engine::Unit unit) {
    switch (unit) {
    case engine::Unit::Radians:
        return "deg";
    case engine::Unit::RadiansPerSecond:
        return "deg/s";
    default:
        return std::string(engine::unitName(unit));
    }
}

FieldDrag::FieldDrag(const engine::World& world, std::vector<engine::EntityId> ids,
                     engine::TypeId type)
    : ids_(std::move(ids))
    , type_(type) {
    const engine::ComponentTypeInfo* info = world.types().find(type);
    for (const engine::EntityId id : ids_) {
        const std::optional<engine::Entity> e = world.find(id);
        const void* raw = e && info != nullptr ? world.component(*e, type) : nullptr;
        std::vector<std::byte> bytes;
        if (raw != nullptr) {
            bytes.resize(info->size);
            std::memcpy(bytes.data(), raw, info->size);
        }
        before_.push_back(std::move(bytes));
    }
}

void FieldDrag::restore(engine::World& world) const {
    for (std::size_t i = 0; i < ids_.size(); ++i) {
        const std::optional<engine::Entity> e = world.find(ids_[i]);
        void* raw = e ? world.component(*e, type_) : nullptr;
        if (raw != nullptr && !before_[i].empty()) {
            std::memcpy(raw, before_[i].data(), before_[i].size());
        }
    }
}

std::string colorHex(std::uint32_t rgba) {
    std::array<char, 10> text{};
    (void)std::snprintf(text.data(), text.size(), "#%08X", static_cast<unsigned>(rgba));
    return text.data();
}

std::optional<std::uint32_t> parseColorHex(std::string_view text) {
    if (!text.empty() && text.front() == '#') {
        text.remove_prefix(1);
    }
    if ((text.size() != 6 && text.size() != 8) ||
        !std::all_of(text.begin(), text.end(),
                     [](char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; })) {
        return std::nullopt;
    }
    std::uint32_t value = 0;
    for (const char c : text) {
        const int digit = std::isdigit(static_cast<unsigned char>(c)) != 0
                              ? c - '0'
                              : std::tolower(static_cast<unsigned char>(c)) - 'a' + 10;
        value = (value << 4U) | static_cast<std::uint32_t>(digit);
    }
    return text.size() == 6 ? (value << 8U) | 0xFFU : value;
}

ProjectAssetCatalog::ProjectAssetCatalog(std::filesystem::path projectRoot)
    : root_(std::move(projectRoot)) {
    refresh();
}

void ProjectAssetCatalog::refresh() {
    assets_.clear();
    std::error_code error;
    const std::filesystem::path assets = root_ / "Assets";
    if (!std::filesystem::is_directory(assets, error)) {
        return;
    }
    // The image formats raylib loads.
    static constexpr std::array<std::string_view, 7> images{".png", ".jpg", ".jpeg", ".bmp",
                                                            ".tga", ".gif", ".qoi"};
    for (auto it = std::filesystem::recursive_directory_iterator(
             assets, std::filesystem::directory_options::skip_permission_denied, error);
         !error && it != std::filesystem::recursive_directory_iterator(); it.increment(error)) {
        if (!it->is_regular_file(error)) {
            continue;
        }
        std::string extension = it->path().extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (std::find(images.begin(), images.end(), extension) == images.end()) {
            continue;
        }
        const std::string name = it->path().lexically_relative(root_).generic_string();
        assets_.push_back({engine::assetIdFromName(name), name, engine::AssetKind::Sprite});
    }
    std::sort(assets_.begin(), assets_.end(),
              [](const AssetChoice& a, const AssetChoice& b) { return a.name < b.name; });
}

std::vector<AssetChoice> ProjectAssetCatalog::assetsOf(engine::AssetKind kind) const {
    std::vector<AssetChoice> found;
    for (const AssetChoice& asset : assets_) {
        if (kind == engine::AssetKind::Any || asset.kind == kind) {
            found.push_back(asset);
        }
    }
    return found;
}

std::optional<AssetChoice> ProjectAssetCatalog::find(engine::AssetId id) const {
    const auto found = std::find_if(assets_.begin(), assets_.end(),
                                    [id](const AssetChoice& asset) { return asset.id == id; });
    if (found == assets_.end()) {
        return std::nullopt;
    }
    return *found;
}

std::filesystem::path ProjectAssetCatalog::pathOf(const AssetChoice& asset) const {
    return root_ / std::filesystem::path(asset.name);
}

bool acceptsAsset(const engine::FieldInfo& field, engine::AssetKind dropped) {
    return field.type == engine::FieldType::AssetRef &&
           (field.assetKind == engine::AssetKind::Any || field.assetKind == dropped);
}

std::string assetLabel(const IAssetCatalog* catalog, engine::AssetId id) {
    if (id == engine::noAsset) {
        return "None";
    }
    if (catalog != nullptr) {
        if (const std::optional<AssetChoice> asset = catalog->find(id)) {
            return std::filesystem::path(asset->name).filename().string();
        }
    }
    std::array<char, 32> text{};
    (void)std::snprintf(text.data(), text.size(), "Unknown asset %016llX",
                        static_cast<unsigned long long>(id));
    return text.data();
}

} // namespace editor
