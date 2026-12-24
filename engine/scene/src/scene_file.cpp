#include "engine/scene/scene_file.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <system_error>
#include <utility>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/core/vec2.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/component_pool.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/missing_component.hpp"
#include "engine/ecs/tag_id.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"
#include "engine/scene/label_removal.hpp"
#include <nlohmann/json.hpp>

namespace engine {

namespace {

// Keys keep the order they were written in, so saving is stable and diffs stay small.
using Json = nlohmann::ordered_json;

constexpr std::string_view formatName = "aegis-scene";
constexpr std::uint32_t lastLayer = 31;

std::uint64_t value(EntityId id) {
    return static_cast<std::uint64_t>(id);
}

std::string text(EntityId id) {
    return "entity " + std::to_string(value(id));
}

std::string display(const std::filesystem::path& path) {
    const std::u8string utf8 = path.u8string();
    return std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size());
}

// The member `key` of the object `json`, or null.
const Json* member(const Json& json, const char* key) {
    const auto found = json.find(key);
    return found == json.end() ? nullptr : &*found;
}

// The shortest decimal that reads back as the same float, so the file shows 0.1 rather than
// 0.10000000149011612.
double shortest(float number) {
    char digits[32];
    for (int precision = 6; precision <= 9; ++precision) {
        std::snprintf(digits, sizeof digits, "%.*g", precision, static_cast<double>(number));
        if (std::strtof(digits, nullptr) == number) {
            return std::strtod(digits, nullptr);
        }
    }
    return static_cast<double>(number);
}

// Asset IDs are 64-bit hashes, above what a JSON number keeps exactly in most readers, so they
// are written as hexadecimal text.
std::string hexOf(AssetId id) {
    char digits[24];
    std::snprintf(digits, sizeof digits, "0x%016llx", static_cast<unsigned long long>(id));
    return digits;
}

std::optional<AssetId> assetFromHex(const std::string& digits) {
    if (digits.size() < 3 || digits.size() > 18 || digits[0] != '0' ||
        (digits[1] != 'x' && digits[1] != 'X')) {
        return std::nullopt;
    }
    char* end = nullptr;
    const unsigned long long parsed = std::strtoull(digits.c_str() + 2, &end, 16);
    if (end == nullptr || *end != '\0') {
        return std::nullopt;
    }
    return AssetId{static_cast<std::uint64_t>(parsed)};
}

const EnumValueInfo* enumValue(const TypeRegistry& types, const FieldInfo& field,
                               std::int64_t number) {
    if (const EnumInfo* info = types.findEnum(field.enumType)) {
        for (const EnumValueInfo& candidate : info->values) {
            if (candidate.value == number) {
                return &candidate;
            }
        }
    }
    return nullptr;
}

Json toJson(Vec2 vector) {
    return Json::array({shortest(vector.x), shortest(vector.y)});
}

std::optional<Vec2> vec2FromJson(const Json& json) {
    if (!json.is_array() || json.size() != 2 || !json[0].is_number() || !json[1].is_number()) {
        return std::nullopt;
    }
    return Vec2{static_cast<float>(json[0].get<double>()),
                static_cast<float>(json[1].get<double>())};
}

Json toJson(const TypeRegistry& types, const FieldInfo& field, const FieldValue& fieldValue) {
    switch (field.type) {
    case FieldType::Bool:
        return std::get<bool>(fieldValue);
    case FieldType::Int32:
        return std::get<std::int32_t>(fieldValue);
    case FieldType::Int64:
        return std::get<std::int64_t>(fieldValue);
    case FieldType::UInt8:
    case FieldType::UInt32:
        return std::get<std::uint32_t>(fieldValue);
    case FieldType::Float:
        return shortest(std::get<float>(fieldValue));
    case FieldType::Double:
        return std::get<double>(fieldValue);
    case FieldType::Vec2:
        return toJson(std::get<Vec2>(fieldValue));
    case FieldType::Enum: {
        const std::int64_t number = std::get<std::int64_t>(fieldValue);
        if (const EnumValueInfo* known = enumValue(types, field, number)) {
            return known->name;
        }
        return number;
    }
    case FieldType::EntityRef:
        return value(std::get<EntityId>(fieldValue));
    case FieldType::AssetRef:
        return hexOf(std::get<AssetId>(fieldValue));
    case FieldType::Tag:
        return static_cast<std::uint32_t>(std::get<TagId>(fieldValue));
    case FieldType::FixedString:
        return std::get<std::string>(fieldValue);
    case FieldType::FixedArray: {
        Json ids = Json::array();
        for (const AssetId id : std::get<std::vector<AssetId>>(fieldValue)) {
            ids.push_back(hexOf(id));
        }
        return ids;
    }
    }
    return nullptr;
}

// The field value the JSON holds, or nothing when it is not a value of the field's kind.
std::optional<FieldValue> fromJson(const TypeRegistry& types, const FieldInfo& field,
                                   const Json& json) {
    switch (field.type) {
    case FieldType::Bool:
        if (json.is_boolean()) {
            return FieldValue{json.get<bool>()};
        }
        break;
    case FieldType::Int32:
        if (json.is_number_integer()) {
            const auto number = json.get<std::int64_t>();
            if (number >= std::numeric_limits<std::int32_t>::min() &&
                number <= std::numeric_limits<std::int32_t>::max()) {
                return FieldValue{static_cast<std::int32_t>(number)};
            }
        }
        break;
    case FieldType::Int64:
        if (json.is_number_integer()) {
            return FieldValue{json.get<std::int64_t>()};
        }
        break;
    case FieldType::UInt8:
    case FieldType::UInt32:
        if (json.is_number_unsigned() &&
            json.get<std::uint64_t>() <= std::numeric_limits<std::uint32_t>::max()) {
            return FieldValue{static_cast<std::uint32_t>(json.get<std::uint64_t>())};
        }
        break;
    case FieldType::Float:
        if (json.is_number()) {
            return FieldValue{static_cast<float>(json.get<double>())};
        }
        break;
    case FieldType::Double:
        if (json.is_number()) {
            return FieldValue{json.get<double>()};
        }
        break;
    case FieldType::Vec2:
        if (const std::optional<Vec2> vector = vec2FromJson(json)) {
            return FieldValue{*vector};
        }
        break;
    case FieldType::Enum:
        if (json.is_string()) {
            if (const EnumInfo* info = types.findEnum(field.enumType)) {
                for (const EnumValueInfo& candidate : info->values) {
                    if (candidate.name == json.get<std::string>()) {
                        return FieldValue{candidate.value};
                    }
                }
            }
        } else if (json.is_number_unsigned()) {
            const auto number = static_cast<std::int64_t>(json.get<std::uint64_t>());
            if (enumValue(types, field, number) != nullptr) {
                return FieldValue{number};
            }
        }
        break;
    case FieldType::EntityRef:
        if (json.is_number_unsigned()) {
            return FieldValue{EntityId{json.get<std::uint64_t>()}};
        }
        break;
    case FieldType::AssetRef:
        if (json.is_string()) {
            if (const std::optional<AssetId> asset = assetFromHex(json.get<std::string>())) {
                return FieldValue{*asset};
            }
        }
        break;
    case FieldType::Tag:
        if (json.is_number_unsigned() &&
            json.get<std::uint64_t>() <= std::numeric_limits<std::uint32_t>::max()) {
            return FieldValue{TagId{static_cast<std::uint32_t>(json.get<std::uint64_t>())}};
        }
        break;
    case FieldType::FixedString:
        if (json.is_string()) {
            return FieldValue{json.get<std::string>()};
        }
        break;
    case FieldType::FixedArray:
        if (json.is_array()) {
            std::vector<AssetId> ids;
            for (const Json& item : json) {
                const std::optional<AssetId> asset =
                    item.is_string() ? assetFromHex(item.get<std::string>()) : std::nullopt;
                if (!asset) {
                    return std::nullopt;
                }
                ids.push_back(*asset);
            }
            return FieldValue{std::move(ids)};
        }
        break;
    }
    return std::nullopt;
}

// The Map Bounds the JSON holds, or nothing when they are not a rectangle (srs.fr.22.56).
std::optional<MapBounds> mapBoundsFromJson(const Json& json) {
    const Json* minimum = json.is_object() ? member(json, "min") : nullptr;
    const Json* maximum = json.is_object() ? member(json, "max") : nullptr;
    if (minimum == nullptr || maximum == nullptr) {
        return std::nullopt;
    }
    const std::optional<Vec2> min = vec2FromJson(*minimum);
    const std::optional<Vec2> max = vec2FromJson(*maximum);
    if (!min || !max || !std::isfinite(min->x) || !std::isfinite(min->y) ||
        !std::isfinite(max->x) || !std::isfinite(max->y) || min->x >= max->x || min->y >= max->y) {
        return std::nullopt;
    }
    return MapBounds{*min, *max};
}

// Why `document` is not a scene file this build reads, or nothing.
std::optional<std::string> headerProblem(const Json& document) {
    if (document.is_discarded()) {
        return "the file is not valid JSON";
    }
    const Json* format = document.is_object() ? member(document, "format") : nullptr;
    if (format == nullptr || !format->is_string() || format->get<std::string>() != formatName) {
        return "the file is not an Aegis scene file";
    }
    const Json* version = member(document, "version");
    if (version == nullptr || !version->is_number_unsigned()) {
        return "the scene file has no format version";
    }
    if (version->get<std::uint64_t>() != static_cast<std::uint64_t>(sceneFormatVersion)) {
        return "the scene file has format version " +
               std::to_string(version->get<std::uint64_t>()) + "; this build reads " +
               std::to_string(sceneFormatVersion);
    }
    const Json* list = member(document, "entities");
    if (list == nullptr || !list->is_array()) {
        return "the scene file has no entity list";
    }
    // srs.fr.2.63: every scene file records the highest ID it has used; 0 means none.
    const Json* highest = member(document, "highestId");
    if (highest == nullptr) {
        return "the scene file has no highestId";
    }
    if (!highest->is_number_unsigned() ||
        highest->get<std::uint64_t>() > value(lastEditorEntityId)) {
        return "the scene file's highestId is not 0 or an Editor-range ID";
    }
    return std::nullopt;
}

bool isEditorId(const Json& json) {
    return json.is_number_unsigned() && json.get<std::uint64_t>() != 0 &&
           json.get<std::uint64_t>() <= value(lastEditorEntityId);
}

// One entity of the file, checked before anything is created.
struct Entry {
    const Json* json = nullptr;
    EntityId fileId = noEntity; // its ID in the file
    EntityId id = noEntity;     // its ID in the World: new when the file's ID is in use
    EntityId parent = noEntity; // the parent's ID in the file
};

// What the components of a load need to know about the file's IDs (srs.fr.2.65, 2.65).
struct FileIds {
    const std::map<EntityId, EntityId>& parentOf; // every entity of the file, by file ID
    const std::map<EntityId, EntityId>& newIdOf;  // file ID -> new ID, for IDs that were in use
};

// Collects warnings and writes each to the World's log sink.
class Warnings {
public:
    Warnings(World& world, std::vector<std::string>& out, std::string scene)
        : world_(world)
        , out_(out)
        , scene_(std::move(scene)) {}

    void add(EntityId id, std::string message) { addFor(id, text(id) + ": " + message); }

    // A message that names its entities itself; `id` is the entity the log entry is about.
    void addFor(EntityId id, std::string message) {
        message = "scene " + scene_ + ": " + message;
        world_.warn(message, id);
        out_.push_back(std::move(message));
    }

private:
    World& world_;
    std::vector<std::string>& out_;
    std::string scene_;
};

// A reference read from the file, pointed at the entity's ID in the World. A reference to an
// entity that is not in the file is emptied (srs.fr.2.66).
EntityId resolveReference(EntityId target, const FileIds& file) {
    if (target == noEntity || !file.parentOf.contains(target)) {
        return noEntity;
    }
    const auto moved = file.newIdOf.find(target);
    return moved == file.newIdOf.end() ? target : moved->second;
}

void loadComponents(World& world, Entity e, EntityId id, const Json& list, const FileIds& file,
                    Warnings& warnings, std::vector<EmptiedReference>& emptied) {
    const TypeRegistry& types = world.types();
    std::vector<TypeId> order; // the file's order (srs.fr.22.16, DEC-99.1)
    for (const Json& component : list) {
        const Json* typeName = component.is_object() ? member(component, "type") : nullptr;
        if (typeName == nullptr || !typeName->is_string()) {
            warnings.add(id, "a component without a type name was skipped");
            continue;
        }
        const std::string name = typeName->get<std::string>();
        const ComponentTypeInfo* info = types.find(name);
        if (info == nullptr) {
            // srs.fr.2.22: keep the data as a placeholder that saving writes back unchanged.
            world.addMissingComponent(e, MissingComponent{name, component.dump()});
            warnings.add(id, "component type " + name +
                                 " is not registered; its data is kept unchanged");
            continue;
        }
        if (info->builtIn) {
            warnings.add(id, "the built-in component " + name +
                                 " is written as entity fields, not as a component; skipped");
            continue;
        }
        if (world.component(e, info->id) != nullptr) {
            warnings.add(id, "a second " + name + " component was skipped");
            continue;
        }
        void* raw = world.addComponent(e, info->id);
        order.push_back(info->id);
        if (const Json* fields = member(component, "fields"); fields != nullptr) {
            if (!fields->is_object()) {
                warnings.add(id, name + ".fields is not an object; defaults kept");
            } else {
                for (const FieldInfo& field : info->fields) {
                    const Json* saved = member(*fields, field.name.c_str());
                    if (saved == nullptr) {
                        continue; // a field added since the file was saved keeps its default
                    }
                    std::optional<FieldValue> fieldValue = fromJson(types, field, *saved);
                    if (fieldValue && field.type == FieldType::EntityRef) {
                        const EntityId target = std::get<EntityId>(*fieldValue);
                        const EntityId resolved = resolveReference(target, file);
                        if (target != noEntity && resolved == noEntity) {
                            warnings.add(id, name + "." + field.name + " refers to " +
                                                 text(target) +
                                                 ", which is not in the scene; it was emptied");
                            emptied.push_back(
                                EmptiedReference{id, name + "." + field.name, target});
                        }
                        fieldValue = FieldValue{resolved};
                    }
                    const std::optional<std::string> problem =
                        fieldValue
                            ? writeField(field, raw, *fieldValue)
                            : std::optional<std::string>(
                                  "not a " + std::string(fieldTypeName(field.type)) + " value");
                    if (problem) {
                        warnings.add(id, name + "." + field.name + ": " + *problem +
                                             "; the default was kept");
                    }
                }
                for (const auto& item : fields->items()) {
                    const std::string& key = item.key();
                    bool known = false;
                    for (const FieldInfo& field : info->fields) {
                        known = known || field.name == key;
                    }
                    if (!known) {
                        warnings.add(id, name + " has no field " + key + "; it was ignored");
                    }
                }
            }
        }
        if (const Json* enabled = member(component, "enabled");
            enabled != nullptr && enabled->is_boolean() && !enabled->get<bool>()) {
            if (info->alwaysEnabled) {
                warnings.add(id, name + " has no enabled flag; it stays enabled");
            } else {
                world.setComponentEnabled(e, info->id, false);
            }
        }
    }
    world.setComponentOrder(e, order);
}

} // namespace

SceneSaveResult saveScene(const World& world, AssetId scene, EntityId highestUsed,
                          const std::optional<MapBounds>& mapBounds) {
    SceneSaveResult result;
    const TypeRegistry& types = world.types();

    // The scene's entities in ascending EntityId: the EntityInfo pool is kept sorted (D-3).
    const ComponentPool<EntityInfoComponent>& infos = world.pool<EntityInfoComponent>();
    std::vector<Entity> members;
    std::set<EntityId> ids;
    std::string runtime;
    for (std::size_t pos = 0; pos < infos.size(); ++pos) {
        if (infos.componentAt(pos).sourceScene != scene) {
            continue;
        }
        members.push_back(infos.entityAt(pos));
        ids.insert(infos.idAt(pos));
        if (infos.idAt(pos) >= firstRuntimeEntityId) {
            runtime += (runtime.empty() ? "" : ", ") + std::to_string(value(infos.idAt(pos)));
        }
    }
    if (!runtime.empty()) {
        result.problem = "the scene holds entities with runtime IDs (" + runtime +
                         "), which a scene file cannot keep (srs.fr.2.105)";
        return result;
    }
    // The highest ID the scene has ever used (srs.fr.2.63): its record and its entities.
    EntityId highest = highestUsed <= lastEditorEntityId ? highestUsed : noEntity;
    if (!ids.empty()) {
        highest = std::max(highest, *ids.rbegin());
    }

    // Depth first from the roots: parents before children, children in sibling order, so
    // loading the entities in file order rebuilds the sibling order (srs.fr.2.19, 2.20). The
    // roots come in root order, which loading them in file order rebuilds too (DEC-89.1).
    std::stable_sort(members.begin(), members.end(), [&world](Entity a, Entity b) {
        return world.rootOrder(a) < world.rootOrder(b);
    });
    std::vector<Entity> order;
    std::vector<Entity> pending;
    for (const Entity root : members) {
        const EntityId parent = world.get<HierarchyComponent>(root).parent;
        if (parent != noEntity && ids.contains(parent)) {
            continue;
        }
        if (parent != noEntity) {
            result.warnings.push_back(text(world.idOf(root)) + " has its parent " + text(parent) +
                                      " in another scene; it is saved as a root");
        }
        pending.push_back(root);
        while (!pending.empty()) {
            const Entity e = pending.back();
            pending.pop_back();
            order.push_back(e);
            std::vector<Entity> children;
            for (EntityId child = world.get<HierarchyComponent>(e).firstChild; child != noEntity;
                 child = world.get<HierarchyComponent>(*world.find(child)).nextSibling) {
                if (ids.contains(child)) {
                    children.push_back(*world.find(child));
                }
            }
            pending.insert(pending.end(), children.rbegin(), children.rend());
        }
    }

    Json entities = Json::array();
    for (const Entity e : order) {
        const EntityInfoComponent& info = world.get<EntityInfoComponent>(e);
        const EntityId parent = world.get<HierarchyComponent>(e).parent;
        Json entry;
        entry["id"] = value(world.idOf(e));
        entry["name"] = std::string(world.get<NameComponent>(e).name.view());
        entry["enabled"] = world.isEnabled(e);
        entry["tag"] = static_cast<std::uint32_t>(info.tag);
        entry["layer"] = static_cast<std::uint32_t>(info.layer);
        entry["parent"] = ids.contains(parent) ? value(parent) : std::uint64_t{0};
        Json components = Json::array();
        for (const TypeId typeId : world.componentOrder(e)) {
            const ComponentTypeInfo& type = *types.find(typeId);
            const void* raw = world.component(e, type.id);
            Json component;
            component["type"] = type.name;
            if (!type.alwaysEnabled) {
                component["enabled"] = world.isComponentEnabled(e, type.id);
            }
            Json fields = Json::object();
            for (const FieldInfo& field : type.fields) {
                FieldValue fieldValue = readField(field, raw);
                if (field.type == FieldType::EntityRef) {
                    // srs.fr.2.66: a scene file refers only to entities of the same scene.
                    const EntityId target = std::get<EntityId>(fieldValue);
                    if (target != noEntity && !ids.contains(target)) {
                        result.warnings.push_back(
                            text(world.idOf(e)) + ": " + type.name + "." + field.name +
                            " refers to " + text(target) +
                            ", which is not in this scene; it is saved as empty");
                        fieldValue = FieldValue{noEntity};
                    }
                }
                fields[field.name] = toJson(types, field, fieldValue);
            }
            component["fields"] = std::move(fields);
            components.push_back(std::move(component));
        }
        for (const MissingComponent& missing : world.missingComponents(e)) {
            Json data = Json::parse(missing.data, nullptr, false);
            if (data.is_discarded()) {
                result.warnings.push_back(text(world.idOf(e)) + ": the kept data of component " +
                                          missing.typeName + " is not valid JSON; not saved");
                continue;
            }
            components.push_back(std::move(data));
        }
        entry["components"] = std::move(components);
        entities.push_back(std::move(entry));
    }

    Json document;
    document["format"] = std::string(formatName);
    document["version"] = sceneFormatVersion;
    document["highestId"] = value(highest);
    if (mapBounds) {
        document["mapBounds"] = {{"min", toJson(mapBounds->min)}, {"max", toJson(mapBounds->max)}};
    }
    document["entities"] = std::move(entities);
    // Text that is not valid UTF-8 is replaced instead of failing the save.
    result.text = document.dump(2, ' ', false, Json::error_handler_t::replace) + "\n";
    return result;
}

SceneLoadResult loadScene(World& world, std::string_view sceneText, AssetId scene,
                          const SceneLoadOptions& options) {
    SceneLoadResult result;
    const Json document = Json::parse(sceneText.begin(), sceneText.end(), nullptr, false);
    if (std::optional<std::string> problem = headerProblem(document)) {
        result.problem = std::move(problem);
        return result;
    }
    const Json* list = member(document, "entities");

    // Check every entity before the World changes.
    std::vector<Entry> entries;
    std::map<EntityId, EntityId> parentOf;
    EntityId highest = noEntity;
    for (std::size_t i = 0; i < list->size(); ++i) {
        const Json& json = (*list)[i];
        const Json* id = json.is_object() ? member(json, "id") : nullptr;
        if (id == nullptr || !isEditorId(*id)) {
            result.problem = "entity number " + std::to_string(i + 1) +
                             " in the file has no Editor-range ID (1 to 2^32 - 1)";
            return result;
        }
        const EntityId entityId{id->get<std::uint64_t>()};
        if (parentOf.contains(entityId)) {
            result.problem = "the file has two entities with ID " + std::to_string(value(entityId));
            return result;
        }
        EntityId parent = noEntity;
        if (const Json* saved = member(json, "parent");
            saved != nullptr && saved->is_number_unsigned()) {
            parent = EntityId{saved->get<std::uint64_t>()};
        }
        entries.push_back(Entry{&json, entityId, entityId, parent});
        parentOf[entityId] = parent;
        highest = std::max(highest, entityId);
    }
    for (const Entry& entry : entries) {
        EntityId at = entry.parent;
        for (std::size_t steps = 0; at != noEntity && parentOf.contains(at); ++steps) {
            if (at == entry.id || steps > entries.size()) {
                result.problem = "the parent links of the file form a cycle at " + text(entry.id);
                return result;
            }
            at = parentOf[at];
        }
    }

    // The header check makes highestId present and in range.
    highest = std::max(highest, EntityId{member(document, "highestId")->get<std::uint64_t>()});

    // srs.fr.2.65: an entity whose ID a loaded entity already uses is a different entity and
    // gets a new ID. Every new ID is issued before anything is created.
    std::map<EntityId, EntityId> newIdOf;
    if (options.editorIds != nullptr) {
        options.editorIds->raiseTo(highest); // new IDs above every ID the file has used
    }
    for (Entry& entry : entries) {
        if (!world.find(entry.fileId)) {
            continue;
        }
        if (options.editorIds == nullptr) {
            entry.id = world.allocateRuntimeId();
        } else {
            do {
                const EditorIdResult issued = options.editorIds->next();
                if (issued.problem) {
                    result.problem = text(entry.fileId) +
                                     " needs a new ID, because a loaded entity uses its ID, but "
                                     "none could be issued: " +
                                     *issued.problem;
                    return result;
                }
                entry.id = issued.id;
            } while (world.find(entry.id));
            highest = std::max(highest, entry.id);
        }
        newIdOf[entry.fileId] = entry.id;
    }
    result.highestId = highest;

    std::vector<std::string>& out = result.warnings;
    Warnings warnings(world, out, options.sceneName.empty() ? hexOf(scene) : options.sceneName);
    for (const Entry& entry : entries) {
        if (entry.id != entry.fileId) {
            result.changedIds.push_back(EntityIdChange{entry.fileId, entry.id});
            warnings.addFor(entry.id, text(entry.fileId) + " got the new ID " +
                                          std::to_string(value(entry.id)) +
                                          ", because a loaded entity already uses its ID");
        }
    }
    if (const Json* bounds = member(document, "mapBounds")) {
        result.mapBounds = mapBoundsFromJson(*bounds);
        if (!result.mapBounds) {
            warnings.addFor(noEntity, "mapBounds is not a rectangle with min below max; the scene "
                                      "has no Map Bounds");
        }
    }
    // 1. The entities, with their name, flags, tag and layer.
    for (const Entry& entry : entries) {
        const Entity e = world.createEntity(entry.id);
        result.entities.push_back(e);
        const Json& json = *entry.json;
        if (const Json* name = member(json, "name"); name != nullptr && name->is_string()) {
            const std::string full = name->get<std::string>();
            FixedString<64>& stored = world.get<NameComponent>(e).name;
            if (!stored.assign(full)) {
                stored.assign(std::string_view(full).substr(0, FixedString<64>::capacity));
                warnings.add(entry.id, "the name is longer than 64 bytes and was cut");
            }
        }
        EntityInfoComponent& info = world.get<EntityInfoComponent>(e);
        info.sourceScene = scene;
        if (const Json* tag = member(json, "tag"); tag != nullptr) {
            if (tag->is_number_unsigned() &&
                tag->get<std::uint64_t>() <= std::numeric_limits<std::uint32_t>::max()) {
                info.tag = TagId{static_cast<std::uint32_t>(tag->get<std::uint64_t>())};
            } else {
                warnings.add(entry.id, "the tag is not a tag index; Untagged was kept");
            }
        }
        if (const Json* layer = member(json, "layer"); layer != nullptr) {
            if (layer->is_number_unsigned() && layer->get<std::uint64_t>() <= lastLayer) {
                info.layer = static_cast<std::uint8_t>(layer->get<std::uint64_t>());
            } else {
                warnings.add(entry.id, "the layer is not 0 to 31; Default was kept");
            }
        }
        if (const Json* enabled = member(json, "enabled");
            enabled != nullptr && enabled->is_boolean() && !enabled->get<bool>()) {
            world.setEnabled(e, false);
        }
    }
    // 2. Parent-child relations, in file order, which keeps the sibling order.
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const EntityId parent = entries[i].parent;
        if (parent == noEntity) {
            continue;
        }
        if (!parentOf.contains(parent)) {
            warnings.add(entries[i].id,
                         "its parent " + text(parent) + " is not in the scene; it stays a root");
            continue;
        }
        const auto moved = newIdOf.find(parent);
        world.setParent(result.entities[i],
                        *world.find(moved == newIdOf.end() ? parent : moved->second));
    }
    // 3. Components and field values.
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const Json* components = member(*entries[i].json, "components");
        if (components == nullptr) {
            continue;
        }
        if (!components->is_array()) {
            warnings.add(entries[i].id, "the component list is not a list; skipped");
            continue;
        }
        loadComponents(world, result.entities[i], entries[i].id, *components,
                       FileIds{parentOf, newIdOf}, warnings, result.emptiedReferences);
    }
    return result;
}

std::optional<EntityId> sceneHighestId(std::string_view sceneText) {
    const Json document = Json::parse(sceneText.begin(), sceneText.end(), nullptr, false);
    if (headerProblem(document)) {
        return std::nullopt;
    }
    EntityId highest{member(document, "highestId")->get<std::uint64_t>()};
    for (const Json& json : *member(document, "entities")) {
        const Json* id = json.is_object() ? member(json, "id") : nullptr;
        if (id != nullptr && isEditorId(*id)) {
            highest = std::max(highest, EntityId{id->get<std::uint64_t>()});
        }
    }
    return highest;
}

SceneSaveResult saveSceneFile(const World& world, AssetId scene, const std::filesystem::path& path,
                              EntityId highestUsed, const std::optional<MapBounds>& mapBounds) {
    SceneSaveResult result = saveScene(world, scene, highestUsed, mapBounds);
    if (result.problem) {
        return result;
    }
    std::filesystem::path temporary = path;
    temporary += ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out << result.text;
        out.close();
        if (!out) {
            result.problem = "cannot write " + display(temporary);
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return result;
        }
    }
    std::error_code error;
    std::filesystem::rename(temporary, path, error);
    if (error) {
        result.problem = "cannot replace " + display(path) + ": " + error.message();
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
    }
    return result;
}

SceneLoadResult loadSceneFile(World& world, const std::filesystem::path& path, AssetId scene,
                              SceneLoadOptions options) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        SceneLoadResult result;
        result.problem = "cannot open " + display(path);
        return result;
    }
    std::ostringstream content;
    content << in.rdbuf();
    if (options.sceneName.empty()) {
        options.sceneName = display(path.filename());
    }
    return loadScene(world, content.str(), scene, options);
}

namespace {

const FieldInfo* fieldNamed(const ComponentTypeInfo& type, const std::string& name) {
    for (const FieldInfo& field : type.fields) {
        if (field.name == name) {
            return &field;
        }
    }
    return nullptr;
}

std::string fieldTypeText(const FieldInfo& field) {
    if (field.type == FieldType::Enum) {
        return std::string(fieldTypeName(field.type)) + " " + field.enumType;
    }
    if (field.type == FieldType::FixedString || field.type == FieldType::FixedArray) {
        return std::string(fieldTypeName(field.type)) + "<" + std::to_string(field.count) + ">";
    }
    return std::string(fieldTypeName(field.type));
}

} // namespace

SceneMigration migrateSceneText(std::string_view sceneText, const TypeRegistry& from,
                                const TypeRegistry& to) {
    SceneMigration result;
    result.text = std::string(sceneText);
    Json document = Json::parse(sceneText.begin(), sceneText.end(), nullptr, false);
    if (headerProblem(document)) {
        return result;
    }
    Json* entities = &document["entities"];
    for (Json& entity : *entities) {
        if (!entity.is_object() || !entity.contains("components") ||
            !entity["components"].is_array()) {
            continue;
        }
        std::string who = "entity";
        if (const Json* id = member(entity, "id"); id != nullptr && id->is_number_unsigned()) {
            who += " " + std::to_string(id->get<std::uint64_t>());
        }
        if (const Json* name = member(entity, "name"); name != nullptr && name->is_string()) {
            who += " \"" + name->get<std::string>() + "\"";
        }
        for (Json& component : entity["components"]) {
            const Json* typeName = component.is_object() ? member(component, "type") : nullptr;
            if (typeName == nullptr || !typeName->is_string() || !component.contains("fields") ||
                !component["fields"].is_object()) {
                continue;
            }
            const std::string name = typeName->get<std::string>();
            const ComponentTypeInfo* before = from.find(name);
            const ComponentTypeInfo* after = to.find(name);
            if (before == nullptr || after == nullptr) {
                continue;
            }
            Json& fields = component["fields"];
            std::vector<std::string> dropped;
            for (const auto& item : fields.items()) {
                const FieldInfo* old = fieldNamed(*before, item.key());
                const FieldInfo* now = fieldNamed(*after, item.key());
                if (old == nullptr) {
                    continue; // not a field of the old type either: the load reports it
                }
                const std::string value = item.value().dump();
                if (now == nullptr) {
                    result.warnings.push_back(who + ": " + name + "." + item.key() +
                                              " was removed from the scripts; its value " + value +
                                              " is lost");
                    dropped.push_back(item.key());
                } else if (now->type != old->type || now->enumType != old->enumType ||
                           now->count != old->count) {
                    result.warnings.push_back(who + ": " + name + "." + item.key() +
                                              " changed type from " + fieldTypeText(*old) + " to " +
                                              fieldTypeText(*now) + "; its value " + value +
                                              " was replaced by the default");
                    dropped.push_back(item.key());
                }
            }
            for (const std::string& key : dropped) {
                fields.erase(key);
            }
            result.changed = result.changed || !dropped.empty();
        }
    }
    if (result.changed) {
        result.text = document.dump(2, ' ', false, Json::error_handler_t::replace) + "\n";
    }
    return result;
}

SceneLabelRemoval removeLabelFromScene(std::string_view sceneText, const TypeRegistry& types,
                                       const LabelRemoval& removal) {
    SceneLabelRemoval result;
    result.text = std::string(sceneText);
    Json document = Json::parse(sceneText.begin(), sceneText.end(), nullptr, false);
    if (std::optional<std::string> problem = headerProblem(document)) {
        result.problem = std::move(problem);
        return result;
    }
    const auto replaceTag = [&](Json& tag) {
        // A tag that is not a 32-bit index is not one: loading reports it (scene file format).
        if (!tag.is_number_unsigned() ||
            tag.get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
            return;
        }
        const TagId before{tag.get<std::uint32_t>()};
        const TagId after = tagAfter(removal, before);
        if (after != before) {
            tag = static_cast<std::uint32_t>(after);
            result.changed = true;
        }
    };
    for (Json& entity : document["entities"]) {
        if (!entity.is_object()) {
            continue;
        }
        if (const auto tag = entity.find("tag"); tag != entity.end()) {
            replaceTag(*tag);
        }
        if (const auto layer = entity.find("layer");
            layer != entity.end() && layer->is_number_unsigned() && removal.layer &&
            layer->get<std::uint64_t>() == *removal.layer) {
            *layer = 0u;
            result.changed = true;
        }
        const auto components = entity.find("components");
        if (components == entity.end() || !components->is_array()) {
            continue;
        }
        for (Json& component : *components) {
            const Json* typeName = component.is_object() ? member(component, "type") : nullptr;
            if (typeName == nullptr || !typeName->is_string()) {
                continue;
            }
            const std::string name = typeName->get<std::string>();
            const ComponentTypeInfo* type = types.find(name);
            if (type == nullptr) {
                if (std::find(result.unknownTypes.begin(), result.unknownTypes.end(), name) ==
                    result.unknownTypes.end()) {
                    result.unknownTypes.push_back(name);
                }
                continue;
            }
            const auto fields = component.find("fields");
            if (fields == component.end() || !fields->is_object()) {
                continue;
            }
            for (const FieldInfo& field : type->fields) {
                if (const auto saved = fields->find(field.name);
                    field.type == FieldType::Tag && saved != fields->end()) {
                    replaceTag(*saved);
                }
            }
        }
    }
    if (result.changed) {
        result.text = document.dump(2, ' ', false, Json::error_handler_t::replace) + "\n";
    }
    return result;
}

namespace {

constexpr const char* componentFormat = "aegis-component";

std::optional<Json> parseComponentText(std::string_view text) {
    Json json = Json::parse(text, nullptr, false);
    if (json.is_discarded() || !json.is_object()) {
        return std::nullopt;
    }
    const Json* format = member(json, "format");
    const Json* type = member(json, "type");
    if (format == nullptr || *format != componentFormat || type == nullptr || !type->is_string()) {
        return std::nullopt;
    }
    return json;
}

} // namespace

std::string componentText(const TypeRegistry& types, const ComponentTypeInfo& type,
                          const void* component) {
    Json json;
    json["format"] = componentFormat;
    json["type"] = type.name;
    Json fields = Json::object();
    for (const FieldInfo& field : type.fields) {
        fields[field.name] = toJson(types, field, readField(field, component));
    }
    json["fields"] = std::move(fields);
    return json.dump(2, ' ', false, Json::error_handler_t::replace);
}

std::optional<std::string> componentTextType(std::string_view text) {
    const std::optional<Json> json = parseComponentText(text);
    if (!json) {
        return std::nullopt;
    }
    return (*json)["type"].get<std::string>();
}

bool readComponentText(const TypeRegistry& types, const ComponentTypeInfo& type,
                       std::string_view text, void* component) {
    const std::optional<Json> json = parseComponentText(text);
    if (!json || (*json)["type"].get<std::string>() != type.name) {
        return false;
    }
    const Json* fields = member(*json, "fields");
    if (fields == nullptr || !fields->is_object()) {
        return true;
    }
    for (const FieldInfo& field : type.fields) {
        if (const Json* saved = member(*fields, field.name.c_str())) {
            if (const std::optional<FieldValue> value = fromJson(types, field, *saved)) {
                (void)writeField(field, component, *value);
            }
        }
    }
    return true;
}

} // namespace engine
