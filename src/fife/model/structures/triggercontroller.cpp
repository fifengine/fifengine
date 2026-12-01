// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "triggercontroller.h"

// Standard C++ library includes
#include <algorithm>
#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// 3rd party library includes

// FIFE includes
#include "cell.h"
#include "cellcache.h"
#include "map.h"
#include "model/metamodel/modelcoords.h"
#include "trigger.h"
#include "util/log/logger.h"

namespace FIFE
{
    namespace
    {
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

    TriggerManager::TriggerManager(Map* map) : m_map(map)
    {
    }

    TriggerManager::~TriggerManager() = default;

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

    void TriggerManager::deleteTrigger(std::string const & triggerName)
    {
        m_triggerNameMap.erase(triggerName);

        // Dropping a trigger invalidates every activation that still refers to it.
        auto const dropForTrigger = [&triggerName](std::vector<TriggerActivation>& queue) {
            std::erase_if(queue, [&triggerName](TriggerActivation const & activation) {
                return activation.triggerId == triggerName;
            });
        };
        dropForTrigger(m_readyBatch);
        dropForTrigger(m_dueQueue);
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

    void TriggerManager::removeTriggerFromLocations(
        std::string const & triggerName, std::vector<Location> const & locs)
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

        // No triggers means there is nothing to evaluate or dispatch yet.
        if (m_triggerNameMap.empty()) {
            return;
        }

        // Condition evaluation, activation snapshots and due-time promotion are
        // added by later trigger tasks. The dispatch guard stays active here so
        // those future paths cannot re-enter the manager.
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
        if (m_dispatching) {
            return;
        }
        m_dispatching = true;

        // Tasks 5+ snapshot the ready batch size here, run ordered actions in a
        // fixed batch and append newly queued activations for the next batch.

        m_dispatching = false;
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
        for (auto const & [name, trigger] : m_triggerNameMap) {
            TriggerRuntimeSnapshot snapshot;
            snapshot.id = name;
            TriggerRuntimeState const & state = trigger->getRuntimeState();
            snapshot.state              = state.state;
            snapshot.fireCount          = state.fireCount;
            snapshot.nextEligibleTime   = state.nextEligibleTime;
            snapshot.pendingExecuteTime = state.pendingExecuteTime;
            snapshot.previousAllTrue    = state.previousAllTrue;
            snapshot.pending            = state.pending;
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
            state.state                 = snapshot.state;
            state.fireCount             = snapshot.fireCount;
            state.nextEligibleTime      = snapshot.nextEligibleTime;
            state.pendingExecuteTime    = snapshot.pendingExecuteTime;
            state.previousAllTrue       = snapshot.previousAllTrue;
            state.pending               = snapshot.pending;
        }
    }

} // namespace FIFE
