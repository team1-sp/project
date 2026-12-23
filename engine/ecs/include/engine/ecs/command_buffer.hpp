#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "engine/core/entity_id.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/type_id.hpp"

namespace engine {

class World;
struct SystemAccess;

// Structural changes recorded while systems and event handlers run, and applied together when
// the tick phase ends, after its event dispatch (design/ecs-api-design.md §9, D-4, srs.fr.2.117).
// Until then every query and handler of the phase still sees the World as it was. One buffer
// serves one World; the scheduler (US-2.3) plays it back at the end of every phase.
class CommandBuffer {
public:
    explicit CommandBuffer(World& world);

    // Gives the new entity its handle and next runtime ID at once (D-5), so the ID can be stored
    // in other components straight away. Its components, the built-in ones included, appear at
    // playback, so until then it has none and no query can see it.
    Entity createEntity();
    // Requests that `e` and all its descendants be destroyed at playback (srs.fr.2.3, 2.4). Until
    // then it stays alive and can be found (srs.fr.2.116).
    void destroy(Entity e);
    // Requests a new parent at playback. An entity that is already in the world keeps its world
    // position, rotation and scale (World::reparent(), srs.fr.3.41). An entity this buffer created
    // gets its first place: its Position is relative to `parent` (World::setParent()).
    void setParent(Entity child, Entity parent);
    // Requests adding a component of a registered type at playback (srs.fr.2.6). The value is
    // copied now. Built-in components cannot be added or removed. When every command has run, the
    // components it needs and the entity still lacks are added with default values and an Info
    // message (srs.fr.3.35).
    template <ComponentType T>
    void add(Entity e, T value = T{}) {
        static_assert(std::is_trivially_copyable_v<T>, "managed components come later (§17)");
        recordAdd(e, typeIdOf<T>(), T::typeName, &value, sizeof(T));
    }
    // Requests removing a component at playback (srs.fr.2.7). Refused with a logged error when
    // another component the entity has at that moment needs it (srs.fr.3.36): remove that one
    // first, or add the replacement first.
    template <ComponentType T>
    void remove(Entity e) {
        recordRemove(e, typeIdOf<T>(), T::typeName);
    }

    [[nodiscard]] std::size_t size() const { return commands_.size(); }

    // Applies the commands in the order they were recorded, sorts the pools they changed and
    // empties the buffer (§9). A command that no longer applies, such as destroying an entity a
    // command before it destroyed or adding a component the entity already has, is skipped with
    // a warning naming the entity. An entity created and destroyed in the same buffer, with no
    // child parented to it there, never appears: its slot is freed, its ID is never used again
    // and no observer is told. Afterwards every component field that refers to an entity
    // destroyed here holds noEntity (srs.fr.2.45, D-18).
    void playback();

private:
    friend class SystemScheduler;

    enum class Kind : std::uint8_t { Create, Destroy, SetParent, Add, Remove };

    struct Command {
        Kind kind = Kind::Create;
        Entity entity;                        // the entity the command is about
        EntityId id = noEntity;               // its ID when the command was recorded
        Entity parent;                        // SetParent: nullEntity makes `entity` a root
        TypeId type;                          // Add, Remove
        std::uint32_t bytesAt = 0;            // Add: where the value starts in bytes_
        const SystemAccess* issuer = nullptr; // the system that recorded it, if any
    };

    void recordAdd(Entity e, TypeId type, std::string_view typeName, const void* value,
                   std::size_t size);
    void recordRemove(Entity e, TypeId type, std::string_view typeName);
    void findUnplayed();
    [[nodiscard]] bool isUnplayed(Entity e) const;

    World& world_;
    // The system whose update() or handler runs now; its declaration is checked on every
    // command (srs.fr.2.127). Null outside systems (loading, the Editor, tests).
    void setIssuer(const SystemAccess* issuer) { issuer_ = issuer; }
    void push(Command command);
    [[nodiscard]] std::string source(const Command& command) const;

    const SystemAccess* issuer_ = nullptr;
    std::vector<Command> commands_;
    std::vector<std::byte> bytes_; // values of Add commands, copied when recorded
    // Scratch of playback(), kept so that a playback allocates nothing once warm.
    std::vector<Entity> unplayed_; // created and destroyed in this buffer
    std::vector<Entity> created_;
    std::vector<Entity> parents_;
};

} // namespace engine
