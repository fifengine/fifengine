// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "triggercontroller.h"

// Standard C++ library includes
#include <algorithm>
#include <cstdint>
#include <exception>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// 3rd party library includes

// FIFE includes
#include "cell.h"
#include "cellcache.h"
#include "instance.h"
#include "layer.h"
#include "map.h"
#include "model/metamodel/modelcoords.h"
#include "trigger.h"
#include "util/log/logger.h"

namespace FIFE
{
    namespace
    {
        TriggerManager::ErrorClearHook g_errorClearHook = nullptr;

        void clearPendingScriptError()
        {
            if (g_errorClearHook != nullptr) {
                g_errorClearHook();
            }
        }

        Logger& _log()
        {
            static Logger log(LM_STRUCTURES);
            return log;
        }

        void trigger_deleter(Trigger* trigger)
        {
            // Custom deleter required by unique_ptr<Trigger, void(*)(Trigger*)>; ownership
            // is handed to this function explicitly, so the raw delete is intentional.
            delete trigger; // NOLINT(cppcoreguidelines-owning-memory)
        }
    } // namespace

    void TriggerManager::setErrorClearHook(ErrorClearHook hook)
    {
        g_errorClearHook = hook;
    }

    TriggerManager::TriggerManager(Map* map) : m_map(map)
    {
    }

    TriggerManager::~TriggerManager()
    {
        for (auto& [id, tracked] : m_entityGenerations) {
            if (tracked.instance != nullptr) {
                tracked.instance->removeDeleteListener(this);
            }
        }
    }

    void TriggerManager::onInstanceDeleted(Instance* instance)
    {
        if (instance == nullptr) {
            return;
        }
        auto const it = m_entityGenerations.find(instance->getId());
        if (it != m_entityGenerations.end() && it->second.instance == instance) {
            // Keep the generation so a recycled numeric id cannot match an old
            // snapshot; only the live pointer becomes invalid.
            it->second.instance = nullptr;
        }
    }

    EntityRef TriggerManager::entityRefFor(Instance* instance)
    {
        EntityRef ref;
        if (instance == nullptr) {
            return ref;
        }
        ref.id = instance->getId();
        if (ref.id == 0) {
            return ref;
        }
        auto& tracked = m_entityGenerations[ref.id];
        if (tracked.generation == 0) {
            tracked.generation = 1;
            instance->addDeleteListener(this);
        } else if (tracked.instance != instance) {
            // Same numeric id, different instance: the id was recycled.
            ++tracked.generation;
            instance->addDeleteListener(this);
        }
        tracked.instance = instance;
        ref.generation   = tracked.generation;
        return ref;
    }

    Trigger* TriggerManager::createTrigger(std::string const & triggerName)
    {
        std::unique_ptr<Trigger, void (*)(Trigger*)> trigger(new Trigger(triggerName), &trigger_deleter);
        auto [it, inserted] = m_triggerNameMap.emplace(triggerName, std::move(trigger));
        if (!inserted) {
            // FL_WARN(
            // _log(),
            // std::format(
            // "TriggerManager::createTrigger() - Trigger {} already exists.... ignoring.", triggerName));
        }
        return it->second.get();
    }

    Trigger* TriggerManager::createTriggerOnCoordinate(
        std::string const & triggerName, Layer* layer, ModelCoordinate const & pt)
    {
        assert(layer);

        Trigger* trigger = createTrigger(triggerName);
        trigger->assign(layer, pt);
        return trigger;
    }

    Trigger* TriggerManager::createTriggerOnCoordinates(
        std::string const & triggerName, Layer* layer, std::vector<ModelCoordinate> const & coords)
    {
        assert(layer);

        Trigger* trigger = createTrigger(triggerName);
        for (auto const & coord : coords) {
            trigger->assign(layer, coord);
        }
        return trigger;
    }

    Trigger* TriggerManager::createTriggerOnRect(std::string const & triggerName, Layer* layer, Rect const & rec)
    {
        assert(layer);
        CellCache* cellCache = layer->getCellCache();
        assert(cellCache);

        Trigger* trigger               = createTrigger(triggerName);
        std::vector<Cell*> const cells = cellCache->getCellsInRect(rec);
        for (auto const & cell : cells) {
            trigger->assign(cell);
        }
        return trigger;
    }

    Trigger* TriggerManager::createTriggerOnLocation(std::string const & triggerName, Location const & loc)
    {
        assert(loc.getLayer());
        [[maybe_unused]] auto* cellCache = loc.getLayer()->getCellCache();
        assert(cellCache);

        Trigger* trigger = createTrigger(triggerName);
        trigger->assign(loc.getLayer(), loc.getLayerCoordinates());
        return trigger;
    }

    Trigger* TriggerManager::createTriggerOnLocations(
        std::string const & triggerName, std::vector<Location> const & locs)
    {
        Trigger* trigger = createTrigger(triggerName);
        for (auto const & loc : locs) {
            trigger->assign(loc.getLayer(), loc.getLayerCoordinates());
        }
        return trigger;
    }

    Trigger* TriggerManager::createTriggerOnCell(std::string const & triggerName, Cell* cell)
    {
        assert(cell);

        Trigger* trigger = createTrigger(triggerName);
        trigger->assign(cell);
        return trigger;
    }

    Trigger* TriggerManager::createTriggerOnCells(std::string const & triggerName, std::vector<Cell*> const & cells)
    {
        Trigger* trigger = createTrigger(triggerName);
        for (auto* cell : cells) {
            trigger->assign(cell);
        }
        return trigger;
    }

    Trigger* TriggerManager::createTriggerOnInstance(std::string const & triggerName, Instance* instance)
    {
        assert(instance);

        Trigger* trigger = createTrigger(triggerName);
        trigger->attach(instance);
        return trigger;
    }

    Trigger* TriggerManager::getTrigger(std::string const & triggerName)
    {
        auto it = m_triggerNameMap.find(triggerName);
        if (it != m_triggerNameMap.end()) {
            return it->second.get();
        }
        return nullptr;
    }

    void TriggerManager::deferredDelete(std::string const & triggerName)
    {
        if (m_dispatching) {
            if (std::ranges::find(m_pendingDeletions, triggerName) == m_pendingDeletions.end()) {
                m_pendingDeletions.push_back(triggerName);
            }
            return;
        }
        m_triggerNameMap.erase(triggerName);

        // Dropping a trigger invalidates every activation that still refers to it.
        auto const dropForTrigger = [&triggerName](std::vector<TriggerActivation>& queue) {
            std::erase_if(queue, [&triggerName](TriggerActivation const & activation) {
                return activation.triggerId == triggerName;
            });
        };
        dropForTrigger(m_readyBatch);
        dropForTrigger(m_dueQueue);
        std::erase_if(m_eventBatch, [&triggerName](TriggerEventRecord const & event) {
            return event.triggerId == triggerName;
        });
        std::erase_if(m_recordedEvents, [&triggerName](TriggerEventRecord const & event) {
            return event.triggerId == triggerName;
        });
    }

    void TriggerManager::deleteTrigger(std::string const & triggerName)
    {
        deferredDelete(triggerName);
    }

    void TriggerManager::removeTriggerFromCoordinate(
        std::string const & triggerName, Layer* layer, ModelCoordinate const & pt)
    {
        auto it = m_triggerNameMap.find(triggerName);
        if (it != m_triggerNameMap.end()) {
            it->second->remove(layer, pt);
        }
    }

    void TriggerManager::removeTriggerFromCoordinates(
        std::string const & triggerName, Layer* layer, std::vector<ModelCoordinate> const & coords)
    {
        auto it = m_triggerNameMap.find(triggerName);
        if (it != m_triggerNameMap.end()) {
            for (auto const & coord : coords) {
                it->second->remove(layer, coord);
            }
        }
    }

    void TriggerManager::removeTriggerFromRect(std::string const & triggerName, Layer* layer, Rect const & rec)
    {
        auto it = m_triggerNameMap.find(triggerName);
        if (it != m_triggerNameMap.end()) {
            std::vector<Cell*> const cells = layer->getCellCache()->getCellsInRect(rec);
            for (auto const & cell : cells) {
                it->second->remove(cell);
            }
        }
    }

    void TriggerManager::removeTriggerFromLocation(std::string const & triggerName, Location const & loc)
    {
        auto it = m_triggerNameMap.find(triggerName);
        if (it != m_triggerNameMap.end()) {
            it->second->remove(loc.getLayer(), loc.getLayerCoordinates());
        }
    }

    void TriggerManager::removeTriggerFromLocations(std::string const & triggerName, std::vector<Location> const & locs)
    {
        auto it = m_triggerNameMap.find(triggerName);
        if (it != m_triggerNameMap.end()) {
            for (auto const & loc : locs) {
                it->second->remove(loc.getLayer(), loc.getLayerCoordinates());
            }
        }
    }

    void TriggerManager::removeTriggerFromCell(std::string const & triggerName, Cell* cell)
    {
        auto it = m_triggerNameMap.find(triggerName);
        if (it != m_triggerNameMap.end()) {
            it->second->remove(cell);
        }
    }

    void TriggerManager::removeTriggerFromCells(std::string const & triggerName, std::vector<Cell*> const & cells)
    {
        auto it = m_triggerNameMap.find(triggerName);
        if (it != m_triggerNameMap.end()) {
            for (auto* cell : cells) {
                it->second->remove(cell);
            }
        }
    }

    void TriggerManager::removeTriggerFromInstance(std::string const & triggerName, Instance const * instance)
    {
        auto it = m_triggerNameMap.find(triggerName);
        if (it != m_triggerNameMap.end()) {
            if (it->second->getAttached() == instance) {
                it->second->detach();
            }
        }
    }

    std::vector<Trigger*> TriggerManager::getAllTriggers()
    {
        std::vector<Trigger*> triggers;
        auto it = m_triggerNameMap.begin();
        for (; it != m_triggerNameMap.end(); ++it) {
            triggers.push_back(it->second.get());
        }
        return triggers;
    }

    std::vector<std::string> TriggerManager::getAllTriggerNames()
    {
        std::vector<std::string> names;
        auto it = m_triggerNameMap.begin();
        for (; it != m_triggerNameMap.end(); ++it) {
            names.push_back(it->first);
        }
        return names;
    }

    namespace
    {
        bool isEventCondition(TriggerConditionType type)
        {
            return type == TriggerConditionType::CELL_ENTER || type == TriggerConditionType::CELL_EXIT ||
                   type == TriggerConditionType::CELL_BLOCKING_CHANGE ||
                   type == TriggerConditionType::INSTANCE_CHANGE || type == TriggerConditionType::INSTANCE_DELETE;
        }
    } // namespace

    void TriggerManager::recordEvent(TriggerEventRecord const & event)
    {
        m_recordedEvents.push_back(event);
    }

    void TriggerManager::recordEvent(
        TriggerId const & triggerId,
        TriggerConditionType type,
        std::string const & actorName,
        ModelCoordinate const & cell)
    {
        TriggerEventRecord event;
        event.triggerId  = triggerId;
        event.type       = type;
        event.actorName  = actorName;
        event.cell       = cell;
        event.position.x = static_cast<double>(cell.x);
        event.position.y = static_cast<double>(cell.y);
        event.position.z = static_cast<double>(cell.z);
        m_recordedEvents.push_back(event);
    }

    std::size_t TriggerManager::getEventBatchCount() const
    {
        return m_eventBatch.size();
    }

    void TriggerManager::clearEventBatch()
    {
        m_recordedEvents.clear();
        m_eventBatch.clear();
    }

    bool TriggerManager::sameActor(TriggerEventRecord const & a, TriggerEventRecord const & b)
    {
        if (a.actor.valid() && b.actor.valid()) {
            return a.actor.id == b.actor.id && a.actor.generation == b.actor.generation;
        }
        // Script-injected events carry names rather than runtime handles; names
        // still give a meaningful correlation context.
        return a.actorName == b.actorName;
    }

    bool TriggerManager::conditionMatches(
        TriggerId const & triggerId, TriggerConditionSpec const & spec, std::vector<TriggerEventRecord> const & batch)
    {
        if (!isEventCondition(spec.type)) {
            // Sampled/script conditions are evaluated by later tasks against
            // live state; they cannot be satisfied by an event record.
            return false;
        }
        return std::ranges::any_of(batch, [&](TriggerEventRecord const & event) {
            return event.triggerId == triggerId && event.type == spec.type;
        });
    }

    bool TriggerManager::evaluateConditions(Trigger& trigger, std::uint64_t now)
    {
        auto const & specs = trigger.getDefinition().conditions;
        if (specs.empty()) {
            return false;
        }

        auto& runtime = trigger.getRuntimeState();
        if (runtime.conditionState.size() != specs.size()) {
            runtime.conditionState.resize(specs.size());
        }

        std::vector<TriggerEventRecord const *> chosen;
        for (std::size_t i = 0; i < specs.size(); ++i) {
            auto const & spec = specs.at(i);
            auto& condState   = runtime.conditionState.at(i);

            if (isEventCondition(spec.type)) {
                if (!conditionMatches(trigger.getName(), spec, m_eventBatch)) {
                    return false;
                }
                auto const it = std::ranges::find_if(m_eventBatch, [&](TriggerEventRecord const & event) {
                    return event.triggerId == trigger.getName() && event.type == spec.type;
                });
                if (it == m_eventBatch.end()) {
                    return false;
                }
                chosen.push_back(&(*it));
                condState.matchedThisTick = true;
                continue;
            }

            condState.matchedThisTick = false;
            if (spec.type == TriggerConditionType::DISTANCE) {
                Instance* subject = resolveInstance(spec.subjectName);
                if (subject == nullptr) {
                    return false;
                }
                ExactModelCoordinate const a = subject->getLocation().getExactLayerCoordinates();
                ExactModelCoordinate b       = spec.point;
                if (!spec.usePoint && !spec.targetName.empty()) {
                    const Instance* target = resolveInstance(spec.targetName);
                    if (target == nullptr) {
                        return false;
                    }
                    b = target->getLocation().getExactLayerCoordinates();
                }
                double const dx   = a.x - b.x;
                double const dy   = a.y - b.y;
                double const dz   = a.z - b.z;
                bool const inside = (dx * dx + dy * dy + dz * dz) <= (spec.radius * spec.radius);
                condState.inside  = inside;
                if (!inside) {
                    return false;
                }
                continue;
            }

            if (spec.type == TriggerConditionType::TIMER) {
                if (condState.timerConsumed) {
                    return false;
                }
                if (!condState.timerInitialized) {
                    // Initialize on first evaluation after enabling, not at load time.
                    condState.nextDue          = now + spec.intervalMs;
                    condState.timerInitialized = true;
                    return false;
                }
                if (now < condState.nextDue) {
                    return false;
                }
                if (spec.timerRepeat && spec.intervalMs > 0) {
                    do {
                        condState.nextDue += spec.intervalMs;
                    } while (condState.nextDue <= now); // skip missed intervals
                } else {
                    condState.timerConsumed = true;
                }
                continue;
            }

            if (spec.type == TriggerConditionType::SCRIPT) {
                auto const it = m_conditions.find(spec.scriptHandler);
                if (it == m_conditions.end() || it->second == nullptr) {
                    return false;
                }
                if (!it->second->poll(trigger)) {
                    return false;
                }
                continue;
            }

            return false;
        }

        // Event conditions must share a correlation context. Unrelated actors
        // in the same cycle must not satisfy an AND trigger.
        if (chosen.size() > 1) {
            for (std::size_t i = 1; i < chosen.size(); ++i) {
                if (!sameActor(*chosen.front(), *chosen.at(i))) {
                    return false;
                }
            }
        }
        return true;
    }

    bool TriggerManager::captureActivation(Trigger& trigger, TriggerActivation& activation)
    {
        auto const & specs = trigger.getDefinition().conditions;
        if (specs.empty()) {
            return false;
        }

        TriggerEventRecord const * first = nullptr;
        TriggerConditionType reason      = specs.front().type;
        for (std::size_t i = 0; i < specs.size(); ++i) {
            auto const & spec = specs.at(i);
            if (!isEventCondition(spec.type)) {
                continue;
            }
            if (!conditionMatches(trigger.getName(), spec, m_eventBatch)) {
                return false;
            }
            auto const it = std::ranges::find_if(m_eventBatch, [&](TriggerEventRecord const & event) {
                return event.triggerId == trigger.getName() && event.type == spec.type;
            });
            if (it == m_eventBatch.end()) {
                return false;
            }
            if (first == nullptr) {
                first  = &(*it);
                reason = first->type;
            } else if (!sameActor(*first, *it)) {
                return false;
            }
        }

        activation                = TriggerActivation{};
        activation.triggerId      = trigger.getName();
        activation.mapId          = m_map != nullptr ? m_map->getName() : std::string{};
        activation.reason         = reason;
        activation.conditionIndex = 0;
        activation.activationTime = first != nullptr ? first->gameTime : 0;
        if (first != nullptr) {
            activation.actor          = first->actor;
            activation.actorName      = first->actorName;
            activation.source         = first->source;
            activation.sourceName     = first->sourceName;
            activation.eventPosition  = first->position;
            activation.eventCell      = first->cell;
            activation.eventLayerName = first->layerName;
            // Prefer real generational identity when the entity is still live;
            // injected/script events keep their recorded (possibly invalid) ref.
            if (Instance* actor = resolveInstance(activation.actorName)) {
                activation.actor = entityRefFor(actor);
            }
            if (Instance* source = resolveInstance(activation.sourceName)) {
                activation.source = entityRefFor(source);
            }
        } else {
            // Timer/distance-only triggers get their event-time data from the spec.
            auto const & spec        = specs.front();
            activation.eventPosition = spec.point;
            if (!spec.cells.empty()) {
                activation.eventCell = spec.cells.front();
            }
            activation.eventLayerName = spec.layerName;
        }
        return true;
    }

    Instance* TriggerManager::resolveInstance(std::string const & name) const
    {
        if (name.empty() || m_map == nullptr) {
            return nullptr;
        }
        for (auto* layer : m_map->getLayers()) {
            Instance* instance = layer->getInstance(name);
            if (instance != nullptr) {
                return instance;
            }
        }
        return nullptr;
    }

    Instance* TriggerManager::resolveEntity(EntityRef const & ref, std::string const & name) const
    {
        if (!ref.valid()) {
            return nullptr;
        }
        auto const it = m_entityGenerations.find(ref.id);
        if (it == m_entityGenerations.end() || it->second.generation != ref.generation ||
            it->second.instance == nullptr) {
            return nullptr;
        }
        Instance* byName = resolveInstance(name);
        return it->second.instance == byName ? byName : nullptr;
    }

    void TriggerManager::dispatchDueTriggers(std::uint64_t now)
    {
        // Snapshot the ready batch first; activations generated by actions stay
        // queued for the next dispatch boundary.
        std::vector<Trigger*> due;
        for (auto const& [name, trigger] : m_triggerNameMap) {
            auto const & state = trigger->getRuntimeState();
            if (state.state == TriggerExecutionState::PENDING && now >= state.pendingExecuteTime) {
                due.push_back(trigger.get());
            }
        }

        m_dispatching = true;
        for (auto* trigger : due) {
            auto it = m_triggerNameMap.find(trigger->getName());
            if (it == m_triggerNameMap.end() || it->second.get() != trigger) {
                continue; // deleted by an earlier action in this batch
            }
            auto& runtime = trigger->getRuntimeState();
            runtime.state = TriggerExecutionState::EXECUTING;
            runtime.fireCount++; // count when dispatch starts
            trigger->markTriggered();

            TriggerEvent event(
                trigger,
                m_map,
                resolveEntity(runtime.pending.actor, runtime.pending.actorName),
                resolveEntity(runtime.pending.source, runtime.pending.sourceName),
                runtime.pending,
                now);

            // Snapshot the ordered action list before running any action.
            std::vector<ITriggerAction*> actions;
            if (auto* runtimeAction = trigger->getRuntimeAction()) {
                actions.push_back(runtimeAction);
            }
            for (auto const & spec : trigger->getDefinition().actions) {
                auto const actionIt = m_actions.find(spec.handler);
                if (actionIt != m_actions.end() && actionIt->second != nullptr) {
                    actions.push_back(actionIt->second);
                }
            }

            for (auto* action : actions) {
                try {
                    action->onTrigger(event);
                } catch (std::exception const & e) {
                    clearPendingScriptError();
                    FL_WARN(_log(), std::format("Trigger action '{}' failed: {}", trigger->getName(), e.what()));
                } catch (...) {
                    clearPendingScriptError();
                    FL_WARN(
                        _log(), std::format("Trigger action '{}' failed with unknown exception", trigger->getName()));
                }
            }
            try {
                trigger->notifyListeners();
            } catch (std::exception const & e) {
                clearPendingScriptError();
                FL_WARN(_log(), std::format("Trigger listener for '{}' failed: {}", trigger->getName(), e.what()));
            } catch (...) {
                clearPendingScriptError();
                FL_WARN(_log(), std::format("Trigger listener for '{}' failed", trigger->getName()));
            }

            auto const & policy   = trigger->getDefinition().policy;
            bool const reachedCap = policy.maxFires.has_value() && policy.maxFires.value() > 0 &&
                                    runtime.fireCount >= policy.maxFires.value();
            if (policy.firePolicy == TriggerFirePolicy::ONCE || reachedCap) {
                runtime.state = TriggerExecutionState::DISABLED;
            } else {
                runtime.nextEligibleTime = now + policy.cooldownMs;
                runtime.state            = TriggerExecutionState::COOLDOWN;
            }
        }
        m_dispatching = false;

        for (auto const & name : m_pendingDeletions) {
            deferredDelete(name);
        }
        m_pendingDeletions.clear();
    }

    void TriggerManager::update(std::uint64_t simulationStep)
    {
        if (m_dispatching) {
            return;
        }

        if (simulationStep != 0) {
            if (simulationStep == m_simulationStep) {
                return;
            }
            m_simulationStep = simulationStep;
        } else {
            ++m_simulationStep;
        }

        // Consume the events collected during the gameplay update. Event
        // conditions are never latched across cycles.
        m_eventBatch = std::move(m_recordedEvents);
        m_recordedEvents.clear();

        if (m_triggerNameMap.empty()) {
            return;
        }

        std::uint64_t const now = m_map != nullptr ? m_map->getTimeProvider()->getGameTime64() : 0;

        for (auto const& [name, trigger] : m_triggerNameMap) {
            auto& runtime = trigger->getRuntimeState();
            if (runtime.state == TriggerExecutionState::DISABLED || trigger->getDefinition().conditions.empty()) {
                continue;
            }
            // Legacy listeners latch isTriggered() directly; do not dispatch the
            // same activation twice through the new state machine.
            if (trigger->isTriggered() && runtime.state == TriggerExecutionState::ARMED && runtime.fireCount == 0) {
                continue;
            }

            bool const all = evaluateConditions(*trigger, now);
            if (runtime.state == TriggerExecutionState::ARMED) {
                bool const rising       = all && !runtime.previousAllTrue;
                runtime.previousAllTrue = all;
                if (rising && now >= runtime.nextEligibleTime) {
                    TriggerActivation activation;
                    if (captureActivation(*trigger, activation)) {
                        auto const & policy        = trigger->getDefinition().policy;
                        activation.executeAt       = activation.activationTime + policy.delayMs;
                        runtime.pending            = activation;
                        runtime.pendingExecuteTime = activation.executeAt;
                        runtime.state              = TriggerExecutionState::PENDING;
                    }
                }
            }
        }

        dispatchDueTriggers(now);

        for (auto const& [name, trigger] : m_triggerNameMap) {
            auto& runtime = trigger->getRuntimeState();
            if (runtime.state == TriggerExecutionState::COOLDOWN && now >= runtime.nextEligibleTime) {
                runtime.state           = TriggerExecutionState::ARMED;
                runtime.previousAllTrue = false; // require a fresh rising edge
            }
        }

        dispatchReadyBatch();
    }

    std::uint64_t TriggerManager::getSimulationStep() const
    {
        return m_simulationStep;
    }

    std::size_t TriggerManager::getPendingActivationCount() const
    {
        return m_readyBatch.size() + m_dueQueue.size();
    }

    void TriggerManager::dispatchReadyBatch()
    {
        // Tasks 5+ snapshot the ready batch size here, run ordered actions in a
        // fixed batch and append newly queued activations for the next batch.
    }

    void TriggerManager::registerAction(std::string const & name, ITriggerAction* action)
    {
        m_actions[name] = action;
    }

    void TriggerManager::unregisterAction(std::string const & name)
    {
        m_actions.erase(name);
    }

    void TriggerManager::registerCondition(std::string const & name, IScriptCondition* condition)
    {
        m_conditions[name] = condition;
    }

    void TriggerManager::unregisterCondition(std::string const & name)
    {
        m_conditions.erase(name);
    }

    std::vector<TriggerRuntimeSnapshot> TriggerManager::exportRuntimeState() const
    {
        std::vector<TriggerRuntimeSnapshot> snapshots;
        snapshots.reserve(m_triggerNameMap.size());
        for (auto const& [name, trigger] : m_triggerNameMap) {
            TriggerRuntimeSnapshot snapshot;
            snapshot.id                       = name;
            TriggerRuntimeState const & state = trigger->getRuntimeState();
            snapshot.state                    = state.state;
            snapshot.fireCount                = state.fireCount;
            snapshot.nextEligibleTime         = state.nextEligibleTime;
            snapshot.pendingExecuteTime       = state.pendingExecuteTime;
            snapshot.previousAllTrue          = state.previousAllTrue;
            snapshot.pending                  = state.pending;
            snapshots.push_back(snapshot);
        }
        return snapshots;
    }

    void TriggerManager::importRuntimeState(std::vector<TriggerRuntimeSnapshot> const & snapshots)
    {
        for (auto const & snapshot : snapshots) {
            auto it = m_triggerNameMap.find(snapshot.id);
            if (it == m_triggerNameMap.end()) {
                FL_DBG(_log(), std::format("TriggerManager::importRuntimeState() - no trigger named {}", snapshot.id));
                continue;
            }
            TriggerRuntimeState& state = it->second->getRuntimeState();
            state.state                = snapshot.state;
            state.fireCount            = snapshot.fireCount;
            state.nextEligibleTime     = snapshot.nextEligibleTime;
            state.pendingExecuteTime   = snapshot.pendingExecuteTime;
            state.previousAllTrue      = snapshot.previousAllTrue;
            state.pending              = snapshot.pending;
            if (snapshot.state == TriggerExecutionState::DISABLED && snapshot.fireCount > 0) {
                it->second->markTriggered();
            }
        }
    }

} // namespace FIFE
