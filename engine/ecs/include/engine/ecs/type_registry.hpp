#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

#include "engine/core/run_error.hpp"
#include "engine/ecs/component_pool.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/type_id.hpp"

namespace engine {

enum class ComponentKind : std::uint8_t {
    Unmanaged, // trivially copyable: pools can be copied as raw memory (D-14)
    Managed,   // owns heap memory; comes with the first managed component (§17)
};

// What the registry knows about one component type: its semantic description (srs.fr.2.12) and
// its layout (design/ecs-api-design.md §11). Which systems read and write it is derived from the
// system declarations when the schema is built (D-8), never typed here.
struct ComponentTypeInfo {
    TypeId id;
    std::string name; // T::typeName
    std::string description;
    ComponentKind kind = ComponentKind::Unmanaged;
    bool isTag = false;         // an empty type
    bool alwaysEnabled = false; // no enabled flag of its own (srs.fr.2.11; DEC-47.1)
    bool builtIn = false;       // every entity has it from creation to destruction (D-12)
    bool tracksWrites = false;  // keeps pending-write marks (D-27): Position, Velocity
    std::uint32_t size = 0;     // sizeof the component
    std::uint32_t index = 0;    // dense type index in registration order; never saved
    std::vector<FieldInfo> fields;
    // The component types the entity needs beside this one (srs.fr.3.34). Each entry is met by
    // any one of its types, so {BoxCollider, CircleCollider, PolygonCollider} reads "at least one
    // collider". A type that is not registered meets nothing and is never asked for.
    std::vector<std::vector<TypeId>> requiredComponents;
    // The bytes of a default-constructed component, for Reset (srs.fr.22.14).
    std::vector<std::byte> defaultValue;
};

// What the registry knows about one event type (srs.fr.2.48, 2.82): its semantic description and
// its payload fields, described like a component's (event bus design E-4). The event bus adds
// the envelope: sequence number, publication tick, phase and publisher (EventInfo).
struct EventTypeInfo {
    TypeId id;
    std::string name; // E::typeName
    std::string description;
    std::uint32_t size = 0;  // sizeof the payload
    std::uint32_t index = 0; // dense index among the event types; never saved
    std::vector<FieldInfo> fields;
};

// A field of a component type that holds an EntityId. Destroying an entity clears every such
// field that refers to it (srs.fr.2.45, D-18). The built-in Hierarchy links are left out: the
// hierarchy code keeps them consistent itself.
struct EntityReferenceField {
    std::uint32_t typeIndex = 0; // the component type's dense index
    std::uint32_t offset = 0;    // the field's byte offset inside the component
};

struct EnumValueInfo {
    std::string name;
    std::int64_t value = 0;
    std::string description;
};

struct EnumInfo {
    std::string name;
    std::string description;
    std::vector<EnumValueInfo> values;
};

class TypeRegistry;

namespace detail {

// Converts to any type. Never defined: it only counts the members of an aggregate.
struct AnyField {
    template <typename U>
    operator U() const; // NOLINT(google-explicit-constructor)
};

// The number of non-static data members of the aggregate T: the largest number of values that
// brace-initialise it (the technique of Boost.PFR, without the dependency). A static member such
// as typeName does not count.
template <typename T, typename... A>
consteval std::size_t memberCount() {
    if constexpr (sizeof...(A) < 64 &&
                  requires { T{std::declval<A>()..., std::declval<AnyField>()}; }) {
        return memberCount<T, A..., AnyField>();
    } else {
        return sizeof...(A);
    }
}

using PoolFactory = std::unique_ptr<IComponentPool> (*)(bool hasEnabledFlags, bool tracksWrites);

template <typename T>
std::unique_ptr<IComponentPool> makePool(bool hasEnabledFlags, bool tracksWrites) {
    return std::make_unique<ComponentPool<T>>(hasEnabledFlags, tracksWrites);
}

} // namespace detail

// Registers one component type's description and fields (design/ecs-api-design.md §11). Members
// are named through member pointers; there are no macros (D-6).
template <ComponentType T>
class ComponentBuilder {
public:
    // What the component means (srs.fr.2.12). Required (srs.fr.2.39).
    ComponentBuilder& describe(std::string_view text);
    // The component has no enabled flag of its own (srs.fr.2.11: Position and Velocity).
    ComponentBuilder& alwaysEnabled();
    // A system's non-const access marks a pending write that PhysicsSyncIn applies and clears
    // (D-27, DEC-040). For Position and Velocity.
    ComponentBuilder& tracksWrites();
    // srs.fr.3.34: the entity needs a component of each of `Ts` (needs<Position, Velocity>()), or
    // of at least one of `Ts` (needsOneOf<BoxCollider, CircleCollider, PolygonCollider>()).
    template <ComponentType... Ts>
    ComponentBuilder& needs();
    template <ComponentType... Ts>
    ComponentBuilder& needsOneOf();
    // Registers a data member as a field, with its unit and description. Every non-static data
    // member must be registered; TypeRegistry::finalize() refuses the type otherwise.
    template <typename M>
    ComponentBuilder& field(std::string_view name, M T::* member, Unit unit,
                            std::string_view description);
    // The field registered last holds an asset of `kind` (an AssetRef field), or an RGBA colour
    // (a UInt32 field); the Inspector edits it with a picker (srs.fr.22.26, 22.30).
    ComponentBuilder& assetKind(AssetKind kind);
    ComponentBuilder& rgbaColor();

private:
    friend class TypeRegistry;

    ComponentBuilder(TypeRegistry& registry, std::size_t index)
        : registry_(registry)
        , index_(index) {}

    ComponentTypeInfo& info();

    TypeRegistry& registry_;
    std::size_t index_;
};

// Registers one event type's description and payload fields, like ComponentBuilder (E-4).
template <EcsType E>
class EventBuilder {
public:
    // What the event means (srs.fr.2.48). Required (srs.fr.2.39).
    EventBuilder& describe(std::string_view text);
    // Registers a payload member as a field (srs.fr.2.83). Every non-static data member must be
    // registered; TypeRegistry::finalize() refuses the type otherwise.
    template <typename M>
    EventBuilder& field(std::string_view name, M E::* member, Unit unit,
                        std::string_view description);

private:
    friend class TypeRegistry;

    EventBuilder(TypeRegistry& registry, std::size_t index)
        : registry_(registry)
        , index_(index) {}

    EventTypeInfo& info();

    TypeRegistry& registry_;
    std::size_t index_;
};

// Registers the values of an enum class used in component fields.
template <typename E>
class EnumBuilder {
public:
    EnumBuilder& value(E enumValue, std::string_view name, std::string_view description);

private:
    friend class TypeRegistry;

    EnumBuilder(TypeRegistry& registry, std::size_t index)
        : registry_(registry)
        , index_(index) {}

    TypeRegistry& registry_;
    std::size_t index_;
};

// Every component and enum type a World can hold, with its semantic description (srs.fr.2.12,
// 2.36 to 2.39; design/ecs-api-design.md §11). Types are registered, then finalize() checks them
// and freezes the registry. Any number of Worlds can share one finalized registry (D-23); nothing
// in it is global.
class TypeRegistry {
public:
    // Starts with the built-in components (D-12): Name, EntityInfo and Hierarchy.
    TypeRegistry();

    template <ComponentType T>
    ComponentBuilder<T> component();

    // An event type systems publish and subscribe to (srs.fr.2.46). Payloads are plain data,
    // copied when published; managed payloads come later (event bus design §11).
    template <EcsType E>
    EventBuilder<E> event();

    template <typename E>
    EnumBuilder<E> enumeration(std::string_view name, std::string_view description);

    // Checks every registered type and freezes the registry. Refused, with one RunError that
    // lists every problem, when a type or field has no description (srs.fr.2.39), two types share
    // a name or a name hash (srs.fr.2.40), two fields of a type share a name, or a component or
    // event has a data member that was not registered as a field.
    void finalize();
    [[nodiscard]] bool isFinalized() const { return finalized_; }

    [[nodiscard]] std::span<const ComponentTypeInfo> components() const { return components_; }
    [[nodiscard]] std::span<const EventTypeInfo> events() const { return events_; }
    [[nodiscard]] std::span<const EnumInfo> enumerations() const { return enums_; }
    [[nodiscard]] const ComponentTypeInfo* find(TypeId id) const;
    [[nodiscard]] const ComponentTypeInfo* find(std::string_view name) const;
    // Also checks that the type registered under T's name is T itself.
    template <ComponentType T>
    [[nodiscard]] const ComponentTypeInfo* find() const;
    [[nodiscard]] const EventTypeInfo* findEvent(TypeId id) const;
    // Also checks that the event type registered under E's name is E itself.
    template <EcsType E>
    [[nodiscard]] const EventTypeInfo* findEvent() const;
    [[nodiscard]] const EnumInfo* findEnum(std::string_view name) const;
    // The EntityId fields of the component types, built by finalize() (D-18).
    [[nodiscard]] std::span<const EntityReferenceField> entityReferences() const {
        return entityReferences_;
    }

    // A new, empty pool for a registered type; World creates one per type.
    [[nodiscard]] std::unique_ptr<IComponentPool> makePool(const ComponentTypeInfo& info) const;

private:
    template <ComponentType>
    friend class ComponentBuilder;
    template <EcsType>
    friend class EventBuilder;
    template <typename>
    friend class EnumBuilder;

    // C++ types are compared by their typeid names, not by std::type_index: a project-script
    // library (US-2.7) has type_info objects of its own for the same type, which only compare
    // equal by name on every platform.
    struct CppType {
        std::string type;
        detail::PoolFactory makePool;
        std::size_t memberCount;
    };

    struct EventCppType {
        std::string type;
        std::size_t memberCount;
    };

    void checkOpen(std::string_view operation) const;
    [[nodiscard]] const std::string* enumNameOf(const std::type_info& type) const;
    // The description of the data member `member` of the component or event `owner`.
    template <typename Owner, typename M>
    [[nodiscard]] FieldInfo makeField(std::string_view owner, std::string_view name,
                                      M Owner::* member, Unit unit, std::string_view description);

    std::vector<ComponentTypeInfo> components_;
    std::vector<CppType> cppTypes_; // parallel to components_
    std::vector<EventTypeInfo> events_;
    std::vector<EventCppType> eventCppTypes_; // parallel to events_
    std::vector<EnumInfo> enums_;
    std::vector<std::string> enumTypes_; // typeid names, parallel to enums_
    std::vector<std::string> problems_;  // found while registering, reported by finalize()
    std::vector<std::pair<TypeId, std::uint32_t>> byId_;      // sorted by finalize()
    std::vector<std::pair<TypeId, std::uint32_t>> eventById_; // sorted by finalize()
    std::vector<EntityReferenceField> entityReferences_;      // built by finalize()
    bool finalized_ = false;
};

// --- templates ---

template <ComponentType T>
ComponentBuilder<T> TypeRegistry::component() {
    static_assert(std::is_aggregate_v<T>, "components are aggregates (coding standard §4)");
    static_assert(std::is_trivially_copyable_v<T>,
                  "managed components (std::string, std::vector) come later (design §17)");
    checkOpen("TypeRegistry::component");
    ComponentTypeInfo info;
    info.id = typeIdOf<T>();
    info.name = std::string(T::typeName);
    info.isTag = std::is_empty_v<T>;
    info.size = static_cast<std::uint32_t>(sizeof(T));
    info.index = static_cast<std::uint32_t>(components_.size());
    const T defaultValue{};
    info.defaultValue.resize(sizeof(T));
    std::memcpy(info.defaultValue.data(), &defaultValue, sizeof(T));
    components_.push_back(std::move(info));
    cppTypes_.push_back(CppType{typeid(T).name(), &detail::makePool<T>, detail::memberCount<T>()});
    return ComponentBuilder<T>(*this, components_.size() - 1);
}

template <ComponentType T>
const ComponentTypeInfo* TypeRegistry::find() const {
    const ComponentTypeInfo* info = find(typeIdOf<T>());
    if (info != nullptr && cppTypes_[info->index].type != typeid(T).name()) {
        throw RunError("TypeRegistry: the type registered as " + info->name +
                       " is a different C++ type");
    }
    return info;
}

template <EcsType E>
EventBuilder<E> TypeRegistry::event() {
    static_assert(std::is_aggregate_v<E>, "events are aggregates, like components (E-4)");
    static_assert(std::is_trivially_copyable_v<E>,
                  "managed event payloads come later (event bus design §11)");
    checkOpen("TypeRegistry::event");
    EventTypeInfo info;
    info.id = typeIdOf<E>();
    info.name = std::string(E::typeName);
    info.size = static_cast<std::uint32_t>(sizeof(E));
    info.index = static_cast<std::uint32_t>(events_.size());
    events_.push_back(std::move(info));
    eventCppTypes_.push_back(EventCppType{typeid(E).name(), detail::memberCount<E>()});
    return EventBuilder<E>(*this, events_.size() - 1);
}

template <EcsType E>
const EventTypeInfo* TypeRegistry::findEvent() const {
    const EventTypeInfo* info = findEvent(typeIdOf<E>());
    if (info != nullptr && eventCppTypes_[info->index].type != typeid(E).name()) {
        throw RunError("TypeRegistry: the event type registered as " + info->name +
                       " is a different C++ type");
    }
    return info;
}

template <typename Owner, typename M>
FieldInfo TypeRegistry::makeField(std::string_view owner, std::string_view name, M Owner::* member,
                                  Unit unit, std::string_view description) {
    constexpr FieldType type = fieldTypeOf<M>();
    FieldInfo entry;
    entry.name = std::string(name);
    entry.type = type;
    entry.unit = unit;
    entry.description = std::string(description);
    entry.size = static_cast<std::uint32_t>(sizeof(M));
    if constexpr (type == FieldType::FixedString) {
        static_assert(std::is_standard_layout_v<M> && sizeof(M) == M::capacity + 1,
                      "FixedString<N> must be N chars followed by its length byte");
        entry.count = static_cast<std::uint32_t>(M::capacity);
    }
    if constexpr (type == FieldType::FixedArray) {
        static_assert(std::is_standard_layout_v<M> && sizeof(M) == (M::capacity + 1) * 8,
                      "FixedArray<T, N> must be N values followed by their count");
        entry.count = static_cast<std::uint32_t>(M::capacity);
    }
    if constexpr (type == FieldType::Enum) {
        const std::string* enumName = enumNameOf(typeid(M));
        if (enumName == nullptr) {
            problems_.push_back("field " + std::string(owner) + "." + entry.name +
                                " uses an enum that is not registered");
        } else {
            entry.enumType = *enumName;
        }
    }
    // The offset from a default-constructed instance, which also gives the default value.
    const Owner probe{};
    entry.offset = static_cast<std::uint32_t>(reinterpret_cast<const std::byte*>(&(probe.*member)) -
                                              reinterpret_cast<const std::byte*>(&probe));
    entry.defaultValue = readField(entry, &probe);
    return entry;
}

template <EcsType E>
EventTypeInfo& EventBuilder<E>::info() {
    return registry_.events_[index_];
}

template <EcsType E>
EventBuilder<E>& EventBuilder<E>::describe(std::string_view text) {
    registry_.checkOpen("EventBuilder::describe");
    info().description = std::string(text);
    return *this;
}

template <EcsType E>
template <typename M>
EventBuilder<E>& EventBuilder<E>::field(std::string_view name, M E::* member, Unit unit,
                                        std::string_view description) {
    registry_.checkOpen("EventBuilder::field");
    FieldInfo entry = registry_.makeField(info().name, name, member, unit, description);
    info().fields.push_back(std::move(entry));
    return *this;
}

template <typename E>
EnumBuilder<E> TypeRegistry::enumeration(std::string_view name, std::string_view description) {
    static_assert(std::is_enum_v<E> && std::is_unsigned_v<std::underlying_type_t<E>>,
                  "enum fields need an enum class with an unsigned underlying type");
    checkOpen("TypeRegistry::enumeration");
    enums_.push_back(EnumInfo{std::string(name), std::string(description), {}});
    enumTypes_.emplace_back(typeid(E).name());
    return EnumBuilder<E>(*this, enums_.size() - 1);
}

template <ComponentType T>
ComponentTypeInfo& ComponentBuilder<T>::info() {
    return registry_.components_[index_];
}

template <ComponentType T>
ComponentBuilder<T>& ComponentBuilder<T>::describe(std::string_view text) {
    registry_.checkOpen("ComponentBuilder::describe");
    info().description = std::string(text);
    return *this;
}

template <ComponentType T>
ComponentBuilder<T>& ComponentBuilder<T>::tracksWrites() {
    registry_.checkOpen("ComponentBuilder::tracksWrites");
    info().tracksWrites = true;
    return *this;
}

template <ComponentType T>
template <ComponentType... Ts>
ComponentBuilder<T>& ComponentBuilder<T>::needs() {
    registry_.checkOpen("ComponentBuilder::needs");
    (info().requiredComponents.push_back({typeIdOf<Ts>()}), ...);
    return *this;
}

template <ComponentType T>
template <ComponentType... Ts>
ComponentBuilder<T>& ComponentBuilder<T>::needsOneOf() {
    registry_.checkOpen("ComponentBuilder::needsOneOf");
    info().requiredComponents.push_back({typeIdOf<Ts>()...});
    return *this;
}

template <ComponentType T>
ComponentBuilder<T>& ComponentBuilder<T>::assetKind(AssetKind kind) {
    registry_.checkOpen("ComponentBuilder::assetKind");
    if (info().fields.empty() || (info().fields.back().type != FieldType::AssetRef &&
                                  info().fields.back().type != FieldType::FixedArray)) {
        throw RunError("ComponentBuilder::assetKind: the last field of " + info().name +
                       " is not an asset reference");
    }
    info().fields.back().assetKind = kind;
    return *this;
}

template <ComponentType T>
ComponentBuilder<T>& ComponentBuilder<T>::rgbaColor() {
    registry_.checkOpen("ComponentBuilder::rgbaColor");
    if (info().fields.empty() || info().fields.back().type != FieldType::UInt32) {
        throw RunError("ComponentBuilder::rgbaColor: the last field of " + info().name +
                       " is not a UInt32");
    }
    info().fields.back().rgbaColor = true;
    return *this;
}

template <ComponentType T>
ComponentBuilder<T>& ComponentBuilder<T>::alwaysEnabled() {
    registry_.checkOpen("ComponentBuilder::alwaysEnabled");
    info().alwaysEnabled = true;
    return *this;
}

template <ComponentType T>
template <typename M>
ComponentBuilder<T>& ComponentBuilder<T>::field(std::string_view name, M T::* member, Unit unit,
                                                std::string_view description) {
    registry_.checkOpen("ComponentBuilder::field");
    FieldInfo entry = registry_.makeField(info().name, name, member, unit, description);
    info().fields.push_back(std::move(entry));
    return *this;
}

template <typename E>
EnumBuilder<E>& EnumBuilder<E>::value(E enumValue, std::string_view name,
                                      std::string_view description) {
    registry_.checkOpen("EnumBuilder::value");
    registry_.enums_[index_].values.push_back(EnumValueInfo{
        std::string(name), static_cast<std::int64_t>(enumValue), std::string(description)});
    return *this;
}

} // namespace engine
