#include "engine/ecs/system_context.hpp"

#include <utility>

#include "engine/ecs/field_write_observer.hpp"

namespace engine {

const FieldInfo& SystemContext::fieldAt(const ComponentTypeInfo& type, std::size_t offset) {
    for (const FieldInfo& field : type.fields) {
        if (field.offset == offset) {
            return field;
        }
    }
    throw RunError("SystemContext::set: " + type.name + " has no registered field at byte " +
                   std::to_string(offset));
}

void SystemContext::reportWrite(Entity e, const ComponentTypeInfo& type, const FieldInfo& field,
                                FieldValue oldValue, FieldValue newValue) const {
    const FieldWrite write{*world_.handler_,    world_.idOf(e),     type, field,
                           std::move(oldValue), std::move(newValue)};
    for (IFieldWriteObserver* observer : world_.fieldWriteObservers_) {
        observer->onFieldWritten(write);
    }
}

} // namespace engine
