#include "engine/ecs/system_scheduler.hpp"

#include <algorithm>
#include <chrono>
#include <tuple>
#include <utility>

#include "engine/core/run_error.hpp"
#include "engine/ecs/world.hpp"

namespace engine {

namespace {

std::size_t indexOf(TickPhase phase) {
    return static_cast<std::size_t>(phase);
}

double millisecondsSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
        .count();
}

} // namespace

SubscriptionId SystemContext::addSubscription(const EventTypeInfo& info, EventHandler handler) {
    return world_.events_.subscribe(info, systemId_, world_.systems_->orderIndex(systemId_),
                                    std::move(handler));
}

void SystemContext::unsubscribe(SubscriptionId subscription) {
    if (!world_.events_.unsubscribe(systemId_, subscription)) {
        throw RunError("system " + access_.name + ": unsubscribe needs a subscription of its own " +
                       "that has not ended");
    }
}

SystemScheduler::SystemScheduler(World& world)
    : world_(world)
    , commands_(world) {
}

SystemScheduler::~SystemScheduler() = default;

void SystemScheduler::defineGroup(std::string_view name, TickPhase phase,
                                  std::string_view purpose) {
    const std::string where = "SystemScheduler::defineGroup: group " + std::string(name);
    if (name.empty() || purpose.empty()) {
        throw RunError(where + " needs a name and a purpose");
    }
    if (findGroup(name) != nullptr || find(name).has_value()) {
        throw RunError(where + ": a system or group already has this name");
    }
    if (phase == TickPhase::PhysicsStep) {
        throw RunError(where + ": the PhysicsStep phase holds no systems");
    }
    groups_.push_back(SystemGroup{std::string(name), std::string(purpose), phase, true});
}

SystemId SystemScheduler::add(const SystemFactory& factory) {
    return addSystem(factory, false);
}

SystemId SystemScheduler::addGameplay(const SystemFactory& factory) {
    return addSystem(factory, true);
}

bool SystemScheduler::isGameplay(SystemId system) const {
    return entry(system).gameplay;
}

SystemId SystemScheduler::addSystem(const SystemFactory& factory, bool gameplay) {
    std::unique_ptr<ISystem> system = factory();
    if (system == nullptr) {
        throw RunError("SystemScheduler::add: the factory made no system");
    }
    SystemDescription description;
    system->describe(description);
    const SystemDeclaration& declared = description.declaration();
    const std::string where = "SystemScheduler::add: system " +
                              (declared.name.empty() ? std::string("(unnamed)") : declared.name);
    if (declared.name.empty() || declared.purpose.empty()) {
        throw RunError(where + " needs a name and a purpose");
    }
    if (find(declared.name).has_value() || findGroup(declared.name) != nullptr) {
        throw RunError(where + ": a system or group already has this name");
    }
    if (declared.place != PhasePlace::Ordered && !declared.group.empty()) {
        throw RunError(where + ": a system with a fixed place belongs to no system group");
    }
    std::optional<TickPhase> phase = declared.phase;
    if (!declared.group.empty()) {
        const SystemGroup* group = findGroup(declared.group);
        if (group == nullptr) {
            throw RunError(where + ": group " + declared.group + " is not defined");
        }
        if (phase.has_value() && *phase != group->phase) {
            throw RunError(where + ": its phase " + tickPhaseName(*phase) + " is not the phase " +
                           tickPhaseName(group->phase) + " of its group " + group->name);
        }
        phase = group->phase;
    }
    if (!phase.has_value()) {
        throw RunError(where + " names no tick phase and no group");
    }
    if (*phase == TickPhase::PhysicsStep) {
        throw RunError(where + ": the PhysicsStep phase holds no systems");
    }
    if (gameplay) {
        // srs.fr.6.1: a gameplay system belongs to a group of a gameplay phase.
        if (declared.group.empty()) {
            throw RunError(where + ": a gameplay system belongs to a system group");
        }
        if (*phase != TickPhase::GameplayInput && *phase != TickPhase::GameplayRules) {
            throw RunError(where +
                           ": a gameplay system runs in the GameplayInput or "
                           "GameplayRules phase, not in " +
                           tickPhaseName(*phase));
        }
        if (!declared.writesUntracked.empty()) {
            throw RunError(where + ": only engine systems may declare untracked writes");
        }
        if (declared.place != PhasePlace::Ordered) {
            throw RunError(where + ": only engine systems have a fixed place in their phase");
        }
    }

    const TypeRegistry& types = world_.types();
    auto access = std::make_unique<SystemAccess>();
    access->name = declared.name;
    access->reads.assign(types.components().size(), 0);
    access->writes.assign(types.components().size(), 0);
    access->writesUntracked.assign(types.components().size(), 0);
    const auto mark = [&](const std::vector<DeclaredType>& list, std::vector<std::uint8_t>* flags) {
        for (const DeclaredType& type : list) {
            const ComponentTypeInfo* info = types.find(type.id);
            if (info == nullptr || info->name != type.name) {
                throw RunError(where + " declares the component type " + type.name +
                               ", which is not registered");
            }
            access->reads[info->index] = 1;
            if (flags != nullptr) {
                (*flags)[info->index] = 1;
            }
        }
    };
    mark(declared.reads, nullptr);
    mark(declared.writes, &access->writes);
    mark(declared.writesUntracked, &access->writesUntracked);
    access->publishes.assign(types.events().size(), 0);
    access->subscribes.assign(types.events().size(), 0);
    const auto markEvents = [&](const std::vector<DeclaredType>& list,
                                std::vector<std::uint8_t>& flags) {
        for (const DeclaredType& type : list) {
            const EventTypeInfo* info = types.findEvent(type.id);
            if (info == nullptr || info->name != type.name) {
                throw RunError(where + " declares the event type " + type.name +
                               ", which is not registered");
            }
            flags[info->index] = 1;
        }
    };
    markEvents(declared.publishes, access->publishes);
    markEvents(declared.subscribes, access->subscribes);
    access->createsEntities = declared.createsEntities;
    access->destroysEntities = declared.destroysEntities;
    access->togglesEnabled = declared.togglesEnabled;
    access->usesRandom = declared.usesRandom;

    // Place it: the new system goes last in the manual order, then the rules decide.
    const auto id = static_cast<SystemId>(entries_.size());
    Entry added;
    added.system = std::move(system);
    added.declaration = declared;
    added.phase = *phase;
    added.gameplay = gameplay;
    added.access = std::move(access);
    added.context = std::make_unique<SystemContext>(world_, *added.access, commands_);
    added.context->system_ = added.system.get();
    added.context->systemId_ = id;
    added.context->phase_ = *phase;
    added.context->gameplay_ = gameplay;
    entries_.push_back(std::move(added));
    std::vector<SystemId> manual = manualOrder_;
    manual.push_back(id);
    PhaseOrder order;
    if (const std::optional<std::string> problem = computeOrder(manual, order)) {
        entries_.pop_back();
        throw RunError(where + ": " + *problem);
    }
    manualOrder_ = std::move(manual);
    runOrder_ = std::move(order);
    reorderSubscriptions();
    Entry& placed = entries_.back();
    placed.system->setup(*placed.context);
    return id;
}

void SystemScheduler::setEnabled(SystemId system, bool enabled) {
    (void)entry(system);
    entries_[system].enabled = enabled;
}

bool SystemScheduler::isEnabled(SystemId system) const {
    return entry(system).enabled;
}

void SystemScheduler::setGroupEnabled(std::string_view group, bool enabled) {
    for (SystemGroup& candidate : groups_) {
        if (candidate.name == group) {
            candidate.enabled = enabled;
            return;
        }
    }
    throw RunError("SystemScheduler::setGroupEnabled: group " + std::string(group) +
                   " is not defined");
}

bool SystemScheduler::isGroupEnabled(std::string_view group) const {
    const SystemGroup* found = findGroup(group);
    if (found == nullptr) {
        throw RunError("SystemScheduler::isGroupEnabled: group " + std::string(group) +
                       " is not defined");
    }
    return found->enabled;
}

bool SystemScheduler::runs(SystemId system) const {
    const Entry& candidate = entry(system);
    if (candidate.declaration.place != PhasePlace::Ordered) {
        return true; // srs.fr.2.128
    }
    if (!candidate.enabled) {
        return false;
    }
    const SystemGroup* group = findGroup(candidate.declaration.group);
    return group == nullptr || group->enabled;
}

OrderResult SystemScheduler::setManualOrder(std::span<const SystemId> order) {
    std::vector<std::uint8_t> seen(entries_.size(), 0);
    for (const SystemId system : order) {
        if (system >= entries_.size() || seen[system] != 0) {
            return {false, "the manual order must name every system exactly once"};
        }
        seen[system] = 1;
    }
    if (order.size() != entries_.size()) {
        return {false, "the manual order must name every system exactly once"};
    }
    PhaseOrder computed;
    if (const std::optional<std::string> problem = computeOrder(order, computed)) {
        return {false, *problem};
    }
    manualOrder_.assign(order.begin(), order.end());
    runOrder_ = std::move(computed);
    reorderSubscriptions();
    return {};
}

std::vector<SystemId> SystemScheduler::defaultOrder() const {
    // 0 without a group, then the groups in definition order.
    const auto groupPlace = [this](const Entry& entry) {
        const SystemGroup* group = findGroup(entry.declaration.group);
        return group == nullptr ? std::ptrdiff_t{0} : group - groups_.data() + 1;
    };
    std::vector<SystemId> order;
    order.reserve(entries_.size());
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        order.push_back(static_cast<SystemId>(i));
    }
    std::sort(order.begin(), order.end(), [&](SystemId a, SystemId b) {
        const Entry& first = entries_[a];
        const Entry& second = entries_[b];
        return std::tuple(indexOf(first.phase), groupPlace(first), first.gameplay,
                          std::string_view(first.declaration.name)) <
               std::tuple(indexOf(second.phase), groupPlace(second), second.gameplay,
                          std::string_view(second.declaration.name));
    });
    return order;
}

OrderResult SystemScheduler::setSavedOrder(std::span<const std::string> names) {
    std::vector<SystemId> order;
    for (const std::string& name : names) {
        const std::optional<SystemId> system = find(name);
        if (system && std::find(order.begin(), order.end(), *system) == order.end()) {
            order.push_back(*system);
        }
    }
    auto place = order.begin(); // behind the previous system of the default order
    for (const SystemId system : defaultOrder()) {
        const auto saved = std::find(order.begin(), order.end(), system);
        place = (saved != order.end() ? saved : order.insert(place, system)) + 1;
    }
    return setManualOrder(order);
}

void SystemScheduler::runPhase(TickPhase phase, const TickContext& context) {
    if (!timingStarted_ || context.tick != timingTick_) {
        for (Entry& candidate : entries_) {
            candidate.ranLastTick = false;
            candidate.lastMilliseconds = 0.0;
        }
        timingTick_ = context.tick;
        timingStarted_ = true;
    }
    struct IssuerGuard {
        CommandBuffer& commands;
        ~IssuerGuard() { commands.setIssuer(nullptr); }
    } guard{commands_};
    world_.settleMoves(); // edits made between ticks
    for (const SystemId system : runOrder_[indexOf(phase)]) {
        if (entries_[system].declaration.place != PhasePlace::AfterDispatch) {
            runSystem(system, phase, context);
        }
    }

    // The dispatch point at the end of the phase (srs.fr.2.47): handlers run here, before the
    // playback, and record their structural changes in the same buffer.
    struct Delivery final : EventBus::Receivers {
        SystemScheduler& owner;
        TickPhase dispatchPhase;
        Tick dispatchTick;

        Delivery(SystemScheduler& scheduler, TickPhase atPhase, Tick atTick)
            : owner(scheduler)
            , dispatchPhase(atPhase)
            , dispatchTick(atTick) {}

        [[nodiscard]] bool receives(SystemId system) const override { return owner.runs(system); }
        void deliver(SystemId system, std::uint32_t subscription, const EventHandler& handler,
                     const EventInfo& info, const void* payload) override {
            owner.deliver(system, subscription, handler, info, payload, dispatchPhase,
                          dispatchTick);
        }
    } delivery{*this, phase, context.tick};
    tickInput_ = &context.input;
    world_.events_.dispatch(delivery, context.tick);
    if (phase == tickPhases.back()) {
        logLimitDrops(); // the tick's last dispatch point is over
    }
    commands_.playback();
    world_.settleMoves();
    for (const SystemId system : runOrder_[indexOf(phase)]) {
        if (entries_[system].declaration.place == PhasePlace::AfterDispatch) {
            runSystem(system, phase, context);
        }
    }
}

void SystemScheduler::runSystem(SystemId system, TickPhase phase, const TickContext& context) {
    if (!runs(system)) {
        return;
    }
    Entry& running = entries_[system];
    running.context->tick_ = context.tick;
    running.context->phase_ = phase;
    running.context->input_ = &context.input;
    commands_.setIssuer(running.access.get());
    const RequesterScope requester(world_, Requester{running.access->name, true});
    const auto start = std::chrono::steady_clock::now();
    running.system->update(*running.context);
    world_.settleMoves();
    running.lastMilliseconds += millisecondsSince(start);
    commands_.setIssuer(nullptr);
    running.ranLastTick = true;
}

void SystemScheduler::logLimitDrops() {
    const std::optional<EventBus::LimitDrops> drops = world_.events_.takeLimitDrops();
    if (!drops) {
        return;
    }
    world_.logError("Event limit reached: " + std::to_string(EventBus::maxDispatchedPerTick) +
                        " events were dispatched in one tick and " +
                        std::to_string(drops->dropped) + " more were dropped, most of them " +
                        world_.types().events()[drops->mostDroppedType].name + " (" +
                        std::to_string(drops->mostDroppedCount) + ")",
                    drops->tick);
}

void SystemScheduler::deliver(SystemId system, std::uint32_t subscription,
                              const EventHandler& handler, const EventInfo& info,
                              const void* payload, TickPhase phase, Tick tick) {
    Entry& receiving = entries_[system];
    receiving.context->tick_ = tick;
    receiving.context->phase_ = phase;
    receiving.context->input_ = tickInput_;
    commands_.setIssuer(receiving.access.get());
    const RequesterScope requester(world_, Requester{receiving.access->name, true});
    const HandlerRun run{info, receiving.access->name, subscription};
    // Field writes are reported while the handler runs, also when it throws.
    struct HandlerGuard {
        const HandlerRun*& handler;
        ~HandlerGuard() { handler = nullptr; }
    } handlerGuard{world_.handler_};
    world_.handler_ = &run;
    EventContext eventContext(*receiving.context);
    const auto start = std::chrono::steady_clock::now();
    handler(info, payload, eventContext);
    world_.settleMoves();
    receiving.lastMilliseconds += millisecondsSince(start);
    commands_.setIssuer(nullptr);
    receiving.ranLastTick = true;
}

void SystemScheduler::reorderSubscriptions() {
    std::vector<std::uint32_t> rankOf(entries_.size(), 0);
    std::uint32_t rank = 0;
    for (const TickPhase phase : tickPhases) {
        for (const SystemId system : runOrder_[indexOf(phase)]) {
            rankOf[system] = rank++;
        }
    }
    world_.events_.reorder(rankOf);
}

std::optional<SystemId> SystemScheduler::find(std::string_view name) const {
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].declaration.name == name) {
            return static_cast<SystemId>(i);
        }
    }
    return std::nullopt;
}

const SystemDeclaration& SystemScheduler::declaration(SystemId system) const {
    return entry(system).declaration;
}

TickPhase SystemScheduler::phaseOf(SystemId system) const {
    return entry(system).phase;
}

std::span<const SystemId> SystemScheduler::runOrder(TickPhase phase) const {
    return runOrder_[indexOf(phase)];
}

std::uint32_t SystemScheduler::orderIndex(SystemId system) const {
    (void)entry(system);
    std::uint32_t index = 0;
    for (const TickPhase phase : tickPhases) {
        for (const SystemId candidate : runOrder_[indexOf(phase)]) {
            if (candidate == system) {
                return index;
            }
            ++index;
        }
    }
    return index;
}

std::vector<SystemTiming> SystemScheduler::lastTickTimings() const {
    std::vector<SystemTiming> timings;
    for (const TickPhase phase : tickPhases) {
        for (const SystemId system : runOrder_[indexOf(phase)]) {
            if (entries_[system].ranLastTick) {
                timings.push_back(SystemTiming{system, entries_[system].lastMilliseconds});
            }
        }
    }
    return timings;
}

const SystemGroup* SystemScheduler::findGroup(std::string_view name) const {
    if (name.empty()) {
        return nullptr;
    }
    for (const SystemGroup& group : groups_) {
        if (group.name == name) {
            return &group;
        }
    }
    return nullptr;
}

const SystemScheduler::Entry& SystemScheduler::entry(SystemId system) const {
    if (system >= entries_.size()) {
        throw RunError("SystemScheduler: no system has the id " + std::to_string(system));
    }
    return entries_[system];
}

std::vector<SystemId> SystemScheduler::resolve(std::string_view name) const {
    if (const std::optional<SystemId> system = find(name)) {
        return {*system};
    }
    std::vector<SystemId> members;
    if (findGroup(name) != nullptr) {
        for (std::size_t i = 0; i < entries_.size(); ++i) {
            if (entries_[i].declaration.group == name) {
                members.push_back(static_cast<SystemId>(i));
            }
        }
    }
    return members;
}

std::optional<std::string> SystemScheduler::computeOrder(std::span<const SystemId> manual,
                                                         PhaseOrder& order) const {
    const std::size_t count = entries_.size();
    std::vector<std::size_t> manualPosition(count, 0);
    for (std::size_t position = 0; position < manual.size(); ++position) {
        manualPosition[manual[position]] = position;
    }
    std::vector<std::vector<SystemId>> successors(count);
    std::vector<std::size_t> predecessors(count, 0);
    // `first` must run before `second`.
    const auto rule = [&](SystemId first, SystemId second) -> std::optional<std::string> {
        if (first == second) {
            return std::nullopt;
        }
        const TickPhase firstPhase = entries_[first].phase;
        const TickPhase secondPhase = entries_[second].phase;
        if (firstPhase == secondPhase) {
            successors[first].push_back(second);
            ++predecessors[second];
            return std::nullopt;
        }
        if (indexOf(firstPhase) < indexOf(secondPhase)) {
            return std::nullopt; // the phase order already keeps it
        }
        return "the rule that " + entries_[first].declaration.name + " runs before " +
               entries_[second].declaration.name + " contradicts the tick phases " +
               tickPhaseName(firstPhase) + " and " + tickPhaseName(secondPhase);
    };
    for (std::size_t i = 0; i < count; ++i) {
        const auto system = static_cast<SystemId>(i);
        for (const std::string& target : entries_[i].declaration.runsBefore) {
            for (const SystemId other : resolve(target)) {
                if (std::optional<std::string> problem = rule(system, other)) {
                    return problem;
                }
            }
        }
        for (const std::string& target : entries_[i].declaration.runsAfter) {
            for (const SystemId other : resolve(target)) {
                if (std::optional<std::string> problem = rule(other, system)) {
                    return problem;
                }
            }
        }
    }
    // The fixed places (srs.fr.3.47), as rules between the systems of one phase.
    for (std::size_t i = 0; i < count; ++i) {
        for (std::size_t j = 0; j < count; ++j) {
            if (entries_[i].phase == entries_[j].phase &&
                entries_[i].declaration.place != entries_[j].declaration.place &&
                (entries_[i].declaration.place == PhasePlace::First ||
                 entries_[j].declaration.place == PhasePlace::AfterDispatch)) {
                successors[i].push_back(static_cast<SystemId>(j));
                ++predecessors[j];
            }
        }
    }
    // Stable topological sort (Kahn): of the systems whose predecessors are all placed, take
    // the one that comes first in the manual order.
    std::vector<SystemId> ready;
    for (std::size_t i = 0; i < count; ++i) {
        if (predecessors[i] == 0) {
            ready.push_back(static_cast<SystemId>(i));
        }
    }
    const auto later = [&manualPosition](SystemId a, SystemId b) {
        return manualPosition[a] > manualPosition[b];
    };
    std::vector<SystemId> placed;
    while (!ready.empty()) {
        const auto next = std::min_element(ready.begin(), ready.end(),
                                           [&](SystemId a, SystemId b) { return later(b, a); });
        const SystemId system = *next;
        ready.erase(next);
        placed.push_back(system);
        for (const SystemId successor : successors[system]) {
            if (--predecessors[successor] == 0) {
                ready.push_back(successor);
            }
        }
    }
    if (placed.size() != count) {
        // Left over: the systems on a cycle and the ones after it. srs.fr.2.52 names the systems
        // in the cycle: those that the rules lead back to themselves.
        const auto isInCycle = [&successors, count](std::size_t start) {
            std::vector<std::uint8_t> reached(count, 0);
            std::vector<SystemId> pending = successors[start];
            while (!pending.empty()) {
                const SystemId system = pending.back();
                pending.pop_back();
                if (system == start) {
                    return true;
                }
                if (reached[system] == 0) {
                    reached[system] = 1;
                    pending.insert(pending.end(), successors[system].begin(),
                                   successors[system].end());
                }
            }
            return false;
        };
        std::string cycle;
        for (std::size_t i = 0; i < count; ++i) {
            if (isInCycle(i)) {
                cycle += (cycle.empty() ? "" : ", ") + entries_[i].declaration.name;
            }
        }
        return "the before/after rules form a cycle between " + cycle;
    }
    for (std::vector<SystemId>& phaseOrder : order) {
        phaseOrder.clear();
    }
    for (const SystemId system : placed) {
        order[indexOf(entries_[system].phase)].push_back(system);
    }
    return std::nullopt;
}

} // namespace engine
