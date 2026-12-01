#include "engine/ecs/schema.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"

namespace engine {

namespace {

// A set of tick phases: bit i is tickPhases[i].
using PhaseSet = std::uint32_t;

PhaseSet phaseBit(TickPhase phase) {
    return PhaseSet{1} << static_cast<unsigned>(phase);
}

// The dispatch point after each phase of `phases` (srs.fr.2.76): the next phase, and after the
// last phase of a tick the first phase of the next tick.
PhaseSet nextDispatchPoints(PhaseSet phases) {
    PhaseSet next = 0;
    for (std::size_t i = 0; i < tickPhaseCount; ++i) {
        if ((phases & (PhaseSet{1} << i)) != 0) {
            next |= PhaseSet{1} << ((i + 1) % tickPhaseCount);
        }
    }
    return next;
}

bool declares(const std::vector<DeclaredType>& list, TypeId type) {
    return std::any_of(list.begin(), list.end(),
                       [type](const DeclaredType& declared) { return declared.id == type; });
}

// Fills every system's `subscriptions` with the phases its handlers can run in (D-22). A
// handler runs where its event's publishers run; a publisher that subscribes to events may also
// publish from its own handlers, one dispatch point later. That makes the sets depend on each
// other, so they grow until nothing changes; they only grow, so this ends.
void addHandlerPhases(std::vector<SystemSchema>& systems) {
    std::vector<PhaseSet> handlerPhases(systems.size(), 0);
    const auto runsIn = [&](TypeId event) {
        PhaseSet phases = 0;
        for (std::size_t p = 0; p < systems.size(); ++p) {
            const SystemDeclaration& publisher = systems[p].declaration;
            if (!declares(publisher.publishes, event)) {
                continue;
            }
            phases |= phaseBit(*publisher.phase);
            if (!publisher.subscribes.empty()) {
                phases |= nextDispatchPoints(handlerPhases[p]);
            }
        }
        return phases;
    };
    bool changed = true;
    while (changed) {
        changed = false;
        for (std::size_t s = 0; s < systems.size(); ++s) {
            PhaseSet phases = 0;
            for (const DeclaredType& event : systems[s].declaration.subscribes) {
                phases |= runsIn(event.id);
            }
            if (phases != handlerPhases[s]) {
                handlerPhases[s] = phases;
                changed = true;
            }
        }
    }
    for (SystemSchema& system : systems) {
        for (const DeclaredType& event : system.declaration.subscribes) {
            SubscriptionSchema subscription;
            subscription.event = event.name;
            const PhaseSet phases = runsIn(event.id);
            for (const TickPhase phase : tickPhases) {
                if ((phases & phaseBit(phase)) != 0) {
                    subscription.runsIn.push_back(phase);
                }
            }
            system.subscriptions.push_back(std::move(subscription));
        }
    }
}

} // namespace

Schema buildSchema(const World& world) {
    Schema schema;
    for (const TickPhase phase : tickPhases) {
        schema.phases.emplace_back(tickPhaseName(phase));
    }
    const TypeRegistry& types = world.types();
    schema.components.assign(types.components().begin(), types.components().end());
    schema.events.assign(types.events().begin(), types.events().end());
    schema.enums.assign(types.enumerations().begin(), types.enumerations().end());
    for (const ComponentTypeInfo& component : schema.components) {
        schema.readBy[component.name];
        schema.writtenBy[component.name];
    }

    const SystemScheduler& systems = world.systems();
    schema.groups.assign(systems.groups().begin(), systems.groups().end());
    for (const TickPhase phase : tickPhases) {
        for (const SystemId system : systems.runOrder(phase)) {
            SystemSchema entry;
            entry.declaration = systems.declaration(system);
            entry.declaration.phase = systems.phaseOf(system);
            entry.orderIndex = systems.orderIndex(system);
            entry.enabled = systems.runs(system);
            entry.gameplay = systems.isGameplay(system);
            for (const DeclaredType& type : entry.declaration.reads) {
                schema.readBy[type.name].push_back(entry.declaration.name);
            }
            for (const DeclaredType& type : entry.declaration.writes) {
                schema.writtenBy[type.name].push_back(entry.declaration.name);
            }
            for (const DeclaredType& type : entry.declaration.writesUntracked) {
                schema.writtenBy[type.name].push_back(entry.declaration.name);
            }
            schema.systems.push_back(std::move(entry));
        }
    }
    addHandlerPhases(schema.systems);
    return schema;
}

} // namespace engine
