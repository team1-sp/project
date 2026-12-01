#include "engine/ecs/type_registry.hpp"

#include <algorithm>

#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"

namespace engine {

namespace {

bool idLess(const std::pair<TypeId, std::uint32_t>& entry, TypeId id) {
    return entry.first < id;
}

// The problems of one component or event type: descriptions (srs.fr.2.38), duplicate field names
// and data members that were not registered as fields.
void checkType(std::string_view kind, const std::string& name, const std::string& description,
               const std::vector<FieldInfo>& fields, std::size_t memberCount,
               std::vector<std::string>& problems) {
    if (description.empty()) {
        problems.push_back(std::string(kind) + " " + name + " has no description");
    }
    for (std::size_t f = 0; f < fields.size(); ++f) {
        const FieldInfo& field = fields[f];
        if (field.description.empty()) {
            problems.push_back("field " + name + "." + field.name + " has no description");
        }
        for (std::size_t g = 0; g < f; ++g) {
            if (fields[g].name == field.name) {
                problems.push_back(std::string(kind) + " " + name + " has two fields named " +
                                   field.name);
            }
        }
    }
    if (fields.size() != memberCount) {
        problems.push_back(std::string(kind) + " " + name + " has " + std::to_string(memberCount) +
                           " data members but " + std::to_string(fields.size()) +
                           " registered fields");
    }
}

} // namespace

TypeRegistry::TypeRegistry() {
    // The built-in components have no enabled flag: the entity's own flag covers them (DEC-47.1).
    component<NameComponent>()
        .describe("The entity's name, shown in the Hierarchy and the Inspector.")
        .alwaysEnabled()
        .field("name", &NameComponent::name, Unit::None,
               "Name of the entity, UTF-8, at most 64 bytes");
    component<EntityInfoComponent>()
        .describe("The entity's tag and layer and the scene it belongs to.")
        .alwaysEnabled()
        .field("tag", &EntityInfoComponent::tag, Unit::None, "One value of the project's tag list")
        .field("layer", &EntityInfoComponent::layer, Unit::None, "Layer from 0 to 31; 0 is Default")
        .field("sourceScene", &EntityInfoComponent::sourceScene, Unit::None,
               "Scene the entity was loaded from or created in");
    component<HierarchyComponent>()
        .describe("The entity's parent and its children in order, as a list of siblings.")
        .alwaysEnabled()
        .field("parent", &HierarchyComponent::parent, Unit::None, "Parent entity; none for a root")
        .field("firstChild", &HierarchyComponent::firstChild, Unit::None, "First child entity")
        .field("nextSibling", &HierarchyComponent::nextSibling, Unit::None,
               "Next child of the same parent")
        .field("prevSibling", &HierarchyComponent::prevSibling, Unit::None,
               "Previous child of the same parent")
        .field("childCount", &HierarchyComponent::childCount, Unit::None, "Number of children");
    for (ComponentTypeInfo& info : components_) {
        info.builtIn = true;
    }
}

void TypeRegistry::finalize() {
    checkOpen("TypeRegistry::finalize");
    std::vector<std::string> problems = problems_;
    std::vector<std::string_view> names;
    for (std::size_t i = 0; i < components_.size(); ++i) {
        const ComponentTypeInfo& info = components_[i];
        names.push_back(info.name);
        checkType("component", info.name, info.description, info.fields, cppTypes_[i].memberCount,
                  problems);
        for (std::size_t j = 0; j < i; ++j) {
            if (components_[j].id == info.id && components_[j].name != info.name) {
                problems.push_back("components " + components_[j].name + " and " + info.name +
                                   " have the same name hash");
            }
        }
    }
    for (std::size_t i = 0; i < events_.size(); ++i) {
        const EventTypeInfo& info = events_[i];
        names.push_back(info.name);
        checkType("event", info.name, info.description, info.fields, eventCppTypes_[i].memberCount,
                  problems);
        for (std::size_t j = 0; j < i; ++j) {
            if (events_[j].id == info.id && events_[j].name != info.name) {
                problems.push_back("events " + events_[j].name + " and " + info.name +
                                   " have the same name hash");
            }
        }
    }
    for (const EnumInfo& info : enums_) {
        names.push_back(info.name);
        if (info.description.empty()) {
            problems.push_back("enum " + info.name + " has no description");
        }
        for (const EnumValueInfo& value : info.values) {
            if (value.description.empty()) {
                problems.push_back("enum value " + info.name + "." + value.name +
                                   " has no description");
            }
        }
    }
    std::sort(names.begin(), names.end());
    for (std::size_t i = 1; i < names.size(); ++i) {
        if (names[i] == names[i - 1]) {
            problems.push_back("two types are named " + std::string(names[i]));
        }
    }
    if (!problems.empty()) {
        std::string message = "TypeRegistry::finalize:";
        for (const std::string& problem : problems) {
            message += " " + problem + ";";
        }
        throw RunError(message);
    }

    byId_.clear();
    for (const ComponentTypeInfo& info : components_) {
        byId_.emplace_back(info.id, info.index);
    }
    std::sort(byId_.begin(), byId_.end());
    eventById_.clear();
    for (const EventTypeInfo& info : events_) {
        eventById_.emplace_back(info.id, info.index);
    }
    std::sort(eventById_.begin(), eventById_.end());
    entityReferences_.clear();
    for (const ComponentTypeInfo& info : components_) {
        if (info.builtIn) {
            continue; // the Hierarchy links are kept by the hierarchy code
        }
        for (const FieldInfo& field : info.fields) {
            if (field.type == FieldType::EntityRef) {
                entityReferences_.push_back(EntityReferenceField{info.index, field.offset});
            }
        }
    }
    finalized_ = true;
}

const ComponentTypeInfo* TypeRegistry::find(TypeId id) const {
    if (finalized_) {
        const auto at = std::lower_bound(byId_.begin(), byId_.end(), id, idLess);
        return at != byId_.end() && at->first == id ? &components_[at->second] : nullptr;
    }
    for (const ComponentTypeInfo& info : components_) {
        if (info.id == id) {
            return &info;
        }
    }
    return nullptr;
}

const EventTypeInfo* TypeRegistry::findEvent(TypeId id) const {
    if (finalized_) {
        const auto at = std::lower_bound(eventById_.begin(), eventById_.end(), id, idLess);
        return at != eventById_.end() && at->first == id ? &events_[at->second] : nullptr;
    }
    for (const EventTypeInfo& info : events_) {
        if (info.id == id) {
            return &info;
        }
    }
    return nullptr;
}

const ComponentTypeInfo* TypeRegistry::find(std::string_view name) const {
    const ComponentTypeInfo* info = find(typeIdFromName(name));
    return info != nullptr && info->name == name ? info : nullptr;
}

const EnumInfo* TypeRegistry::findEnum(std::string_view name) const {
    for (const EnumInfo& info : enums_) {
        if (info.name == name) {
            return &info;
        }
    }
    return nullptr;
}

std::unique_ptr<IComponentPool> TypeRegistry::makePool(const ComponentTypeInfo& info) const {
    return cppTypes_[info.index].makePool(!info.alwaysEnabled, info.tracksWrites);
}

void TypeRegistry::checkOpen(std::string_view operation) const {
    if (finalized_) {
        throw RunError(std::string(operation) + ": the type registry is already finalized");
    }
}

const std::string* TypeRegistry::enumNameOf(const std::type_info& type) const {
    for (std::size_t i = 0; i < enumTypes_.size(); ++i) {
        if (enumTypes_[i] == std::type_index(type)) {
            return &enums_[i].name;
        }
    }
    return nullptr;
}

void registerCoreComponents(TypeRegistry& types) {
    types.component<PositionComponent>()
        .describe("Where the entity is in the world: position, rotation and scale (meters, y up).")
        .alwaysEnabled()
        .tracksWrites()
        .field("x", &PositionComponent::xMeters, Unit::Meters, "Horizontal position")
        .field("y", &PositionComponent::yMeters, Unit::Meters, "Vertical position, up is positive")
        .field("rotation", &PositionComponent::rotationRadians, Unit::Radians,
               "Rotation, counter-clockwise")
        .field("scaleX", &PositionComponent::scaleX, Unit::None, "Horizontal scale factor")
        .field("scaleY", &PositionComponent::scaleY, Unit::None, "Vertical scale factor");
    types.component<VelocityComponent>()
        .describe("How fast the entity moves; the physics body owns it for dynamic bodies.")
        .alwaysEnabled()
        .tracksWrites()
        .field("x", &VelocityComponent::xMetersPerSecond, Unit::MetersPerSecond,
               "Horizontal velocity")
        .field("y", &VelocityComponent::yMetersPerSecond, Unit::MetersPerSecond,
               "Vertical velocity, up is positive");
}

} // namespace engine
