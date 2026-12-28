// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "trigger.h"

// Standard C++ library includes
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

// 3rd party library includes

// FIFE includes
#include "cell.h"
#include "cellcache.h"
#include "instance.h"
#include "layer.h"
#include "location.h"
#include "triggercontroller.h"
#include "util/base/exception.h"

namespace FIFE
{

    class TriggerChangeListener :
        public CellChangeListener,
        public InstanceChangeListener,
        public InstanceDeleteListener
    {
        public:
            explicit TriggerChangeListener(Trigger* trigger) : m_trigger(trigger)
            {
            }
            ~TriggerChangeListener() override                               = default;
            TriggerChangeListener(TriggerChangeListener const &)            = delete;
            TriggerChangeListener& operator=(TriggerChangeListener const &) = delete;
            TriggerChangeListener(TriggerChangeListener&&)                  = delete;
            TriggerChangeListener& operator=(TriggerChangeListener&&)       = delete;

            // InstanceDeleteListener callback
            void onInstanceDeleted(Instance* instance) override
            {
                m_trigger->recordEngineEvent(TriggerConditionType::INSTANCE_DELETE, instance, nullptr);
                std::vector<TriggerCondition> const & types = m_trigger->getTriggerConditions();
                if (std::ranges::find(types, INSTANCE_TRIGGER_DELETE) != types.end()) {
                    m_trigger->setTriggered();
                }
                m_trigger->detach();
            }

            // CellChangeListener callback
            void onInstanceEnteredCell(Cell* cell, Instance* instance) override
            {
                m_trigger->recordEngineEvent(TriggerConditionType::CELL_ENTER, instance, cell);
                std::vector<TriggerCondition> const & types = m_trigger->getTriggerConditions();
                if (std::ranges::find(types, CELL_TRIGGER_ENTER) != types.end()) {
                    std::vector<Instance*> const & restrict = m_trigger->getEnabledInstances();
                    if (m_trigger->isEnabledForAllInstances() ||
                        std::ranges::find(restrict, instance) != restrict.end()) {
                        m_trigger->setTriggered();
                    }
                }
            }

            // CellChangeListener callback
            void onInstanceExitedCell(Cell* cell, Instance* instance) override
            {
                m_trigger->recordEngineEvent(TriggerConditionType::CELL_EXIT, instance, cell);
                std::vector<TriggerCondition> const & types = m_trigger->getTriggerConditions();
                if (std::ranges::find(types, CELL_TRIGGER_EXIT) != types.end()) {
                    std::vector<Instance*> const & restrict = m_trigger->getEnabledInstances();
                    if (m_trigger->isEnabledForAllInstances() ||
                        std::ranges::find(restrict, instance) != restrict.end()) {
                        m_trigger->setTriggered();
                    }
                }
            }

            // CellChangeListener callback
            void onBlockingChangedCell(
                Cell* cell, [[maybe_unused]] CellTypeInfo type, [[maybe_unused]] bool blocks) override
            {
                m_trigger->recordEngineEvent(TriggerConditionType::CELL_BLOCKING_CHANGE, nullptr, cell);
                std::vector<TriggerCondition> const & types = m_trigger->getTriggerConditions();
                if (std::ranges::find(types, CELL_TRIGGER_BLOCKING_CHANGE) != types.end()) {
                    m_trigger->setTriggered();
                }
            }

            // InstanceChangeListener callback
            void onInstanceChanged(Instance* instance, InstanceChangeInfo info) override
            {
                if (info != ICHANGE_NO_CHANGES) {
                    m_trigger->recordEngineEvent(TriggerConditionType::INSTANCE_CHANGE, instance, nullptr);
                }
                std::vector<TriggerCondition> const & types = m_trigger->getTriggerConditions();
                if (m_trigger->getAttached() == instance && (info & ICHANGE_CELL) == ICHANGE_CELL) {
                    m_trigger->move();
                }

                if (types.empty()) {
                    return;
                }

                auto const hasTrigger = [&](InstanceChangeInfo change, TriggerCondition condition) {
                    return (info & change) == change && std::ranges::find(types, condition) != types.end();
                };

                if (hasTrigger(ICHANGE_LOC, INSTANCE_TRIGGER_LOCATION) ||
                    hasTrigger(ICHANGE_ROTATION, INSTANCE_TRIGGER_ROTATION) ||
                    hasTrigger(ICHANGE_SPEED, INSTANCE_TRIGGER_SPEED) ||
                    hasTrigger(ICHANGE_ACTION, INSTANCE_TRIGGER_ACTION) ||
                    hasTrigger(ICHANGE_TIME_MULTIPLIER, INSTANCE_TRIGGER_TIME_MULTIPLIER) ||
                    hasTrigger(ICHANGE_SAYTEXT, INSTANCE_TRIGGER_SAYTEXT) ||
                    hasTrigger(ICHANGE_BLOCK, INSTANCE_TRIGGER_BLOCK) ||
                    hasTrigger(ICHANGE_CELL, INSTANCE_TRIGGER_CELL) ||
                    hasTrigger(ICHANGE_TRANSPARENCY, INSTANCE_TRIGGER_TRANSPARENCY) ||
                    hasTrigger(ICHANGE_VISIBLE, INSTANCE_TRIGGER_VISIBLE) ||
                    hasTrigger(ICHANGE_STACKPOS, INSTANCE_TRIGGER_STACKPOS) ||
                    hasTrigger(ICHANGE_VISUAL, INSTANCE_TRIGGER_VISUAL)) {
                    m_trigger->setTriggered();
                }
            }

        private:
            Trigger* m_trigger;
    };

    Trigger::Trigger() :
        m_triggered(false),
        m_enabledAll(false),
        m_changeListener(new TriggerChangeListener(this)),
        m_attached(nullptr),
        m_definition(),
        m_runtimeState(),
        m_runtimeAction(nullptr)
    {
    }

    Trigger::Trigger(std::string name) :
        m_name(std::move(name)),
        m_triggered(false),
        m_enabledAll(false),
        m_changeListener(new TriggerChangeListener(this)),
        m_attached(nullptr),
        // GCC/Clang -Werror=missing-field-initializers: initialize all aggregate members.
        m_definition{
            .id             = m_name,
            .startEnabled   = true,
            .resetOnMapLoad = false,
            .policy         = ActivationPolicy{},
            .conditions     = {},
            .actions        = {}},
        m_runtimeState(),
        m_runtimeAction(nullptr)
    {
    }

    Trigger::~Trigger()
    {
        detach();
        auto it = m_assigned.begin();
        for (; it != m_assigned.end(); ++it) {
            (*it)->removeChangeListener(m_changeListener);
        }
        delete m_changeListener;
    }

    void Trigger::addTriggerListener(ITriggerListener* listener)
    {
        auto it = std::ranges::find(m_triggerListeners, listener);
        if (it == m_triggerListeners.end()) {
            m_triggerListeners.push_back(listener);
        }
    }

    void Trigger::removeTriggerListener(ITriggerListener const * listener)
    {
        auto i = m_triggerListeners.begin();
        while (i != m_triggerListeners.end()) {
            if ((*i) == listener) {
                // set the pointer to null, so it can be removed later
                *i = nullptr;
                return;
            }
            ++i;
        }
    }

    void Trigger::reset()
    {
        m_triggered = false;

        // Re-arm the runtime state (trigger design section 5.4).
        m_runtimeState.state              = TriggerExecutionState::ARMED;
        m_runtimeState.fireCount          = 0;
        m_runtimeState.nextEligibleTime   = 0;
        m_runtimeState.pendingExecuteTime = 0;
        m_runtimeState.previousAllTrue    = false;
        m_runtimeState.pending            = TriggerActivation{};
        m_runtimeState.conditionState.clear();
    }

    void Trigger::markTriggered()
    {
        m_triggered = true;
    }

    void Trigger::notifyListeners()
    {
        auto i = m_triggerListeners.begin();
        while (i != m_triggerListeners.end()) {
            if (*i != nullptr) {
                (*i)->onTriggered();
            }
            ++i;
        }
        // remove null pointer
        auto [first, last] = std::ranges::remove(m_triggerListeners, nullptr);
        m_triggerListeners.erase(first, last);
    }

    void Trigger::setTriggered()
    {
        if (!m_triggered) {
            m_triggered = true;
            notifyListeners();
        }
    }

    void Trigger::setManager(TriggerManager* manager)
    {
        m_manager = manager;
    }

    void Trigger::recordEngineEvent(TriggerConditionType type, Instance* actor, Cell* cell)
    {
        // Legacy conditions use the direct-latch path and are deliberately left
        // untouched. Only typed (new-style) specs go through the state machine.
        if (m_manager == nullptr || !m_triggerConditions.empty()) {
            return;
        }
        auto const & specs      = m_definition.conditions;
        bool const hasTypedSpec = std::ranges::any_of(specs, [type](TriggerConditionSpec const & spec) {
            return spec.type == type;
        });
        if (!hasTypedSpec) {
            return;
        }
        m_manager->recordEngineEvent(*this, type, actor, cell);
    }

    void Trigger::addTriggerCondition(TriggerCondition type)
    {
        auto it = std::ranges::find(m_triggerConditions, type);
        if (it != m_triggerConditions.end()) {
            return;
        }
        m_triggerConditions.push_back(type);

        // Legacy conditions become new-style specs so the manager can evaluate
        // them; the old listener path remains for backwards compatibility.
        TriggerConditionSpec spec;
        switch (type) {
        case CELL_TRIGGER_ENTER:
            spec.type = TriggerConditionType::CELL_ENTER;
            break;
        case CELL_TRIGGER_EXIT:
            spec.type = TriggerConditionType::CELL_EXIT;
            break;
        case CELL_TRIGGER_BLOCKING_CHANGE:
            spec.type = TriggerConditionType::CELL_BLOCKING_CHANGE;
            break;
        case INSTANCE_TRIGGER_DELETE:
            spec.type = TriggerConditionType::INSTANCE_DELETE;
            break;
        case INSTANCE_TRIGGER_LOCATION:
            spec.type       = TriggerConditionType::INSTANCE_CHANGE;
            spec.changeMask = static_cast<std::uint32_t>(ICHANGE_LOC);
            break;
        case INSTANCE_TRIGGER_ROTATION:
            spec.type       = TriggerConditionType::INSTANCE_CHANGE;
            spec.changeMask = static_cast<std::uint32_t>(ICHANGE_ROTATION);
            break;
        case INSTANCE_TRIGGER_SPEED:
            spec.type       = TriggerConditionType::INSTANCE_CHANGE;
            spec.changeMask = static_cast<std::uint32_t>(ICHANGE_SPEED);
            break;
        case INSTANCE_TRIGGER_ACTION:
            spec.type       = TriggerConditionType::INSTANCE_CHANGE;
            spec.changeMask = static_cast<std::uint32_t>(ICHANGE_ACTION);
            break;
        case INSTANCE_TRIGGER_TIME_MULTIPLIER:
            spec.type       = TriggerConditionType::INSTANCE_CHANGE;
            spec.changeMask = static_cast<std::uint32_t>(ICHANGE_TIME_MULTIPLIER);
            break;
        case INSTANCE_TRIGGER_SAYTEXT:
            spec.type       = TriggerConditionType::INSTANCE_CHANGE;
            spec.changeMask = static_cast<std::uint32_t>(ICHANGE_SAYTEXT);
            break;
        case INSTANCE_TRIGGER_BLOCK:
            spec.type       = TriggerConditionType::INSTANCE_CHANGE;
            spec.changeMask = static_cast<std::uint32_t>(ICHANGE_BLOCK);
            break;
        case INSTANCE_TRIGGER_CELL:
            spec.type       = TriggerConditionType::INSTANCE_CHANGE;
            spec.changeMask = static_cast<std::uint32_t>(ICHANGE_CELL);
            break;
        case INSTANCE_TRIGGER_TRANSPARENCY:
            spec.type       = TriggerConditionType::INSTANCE_CHANGE;
            spec.changeMask = static_cast<std::uint32_t>(ICHANGE_TRANSPARENCY);
            break;
        case INSTANCE_TRIGGER_VISIBLE:
            spec.type       = TriggerConditionType::INSTANCE_CHANGE;
            spec.changeMask = static_cast<std::uint32_t>(ICHANGE_VISIBLE);
            break;
        case INSTANCE_TRIGGER_STACKPOS:
            spec.type       = TriggerConditionType::INSTANCE_CHANGE;
            spec.changeMask = static_cast<std::uint32_t>(ICHANGE_STACKPOS);
            break;
        case INSTANCE_TRIGGER_VISUAL:
            spec.type       = TriggerConditionType::INSTANCE_CHANGE;
            spec.changeMask = static_cast<std::uint32_t>(ICHANGE_VISUAL);
            break;
        }
        addConditionSpec(spec);
    }

    std::vector<TriggerCondition> const & Trigger::getTriggerConditions()
    {
        return m_triggerConditions;
    }

    void Trigger::removeTriggerCondition(TriggerCondition type)
    {
        auto it = std::ranges::find(m_triggerConditions, type);
        if (it != m_triggerConditions.end()) {
            m_triggerConditions.erase(it);
        }
    }

    void Trigger::enableForInstance(Instance* instance)
    {
        auto it = std::ranges::find(m_enabledInstances, instance);
        if (it == m_enabledInstances.end()) {
            m_enabledInstances.push_back(instance);
        }
    }

    std::vector<Instance*> const & Trigger::getEnabledInstances()
    {
        return m_enabledInstances;
    }

    void Trigger::disableForInstance(Instance* instance)
    {
        auto it = std::ranges::find(m_enabledInstances, instance);
        if (it != m_enabledInstances.end()) {
            m_enabledInstances.erase(it);
        }
    }

    void Trigger::enableForAllInstances()
    {
        m_enabledAll = true;
    }

    bool Trigger::isEnabledForAllInstances() const
    {
        return m_enabledAll;
    }

    void Trigger::disableForAllInstances()
    {
        m_enabledAll = false;
    }

    void Trigger::assign(Layer* layer, ModelCoordinate const & pt)
    {
        // Interact layers have no CellCache; nothing to subscribe to there.
        if (layer == nullptr || layer->getCellCache() == nullptr) {
            return;
        }
        Cell* cell = layer->getCellCache()->getCell(pt);
        if (cell == nullptr) {
            return;
        }
        auto it = std::ranges::find(m_assigned, cell);
        if (it == m_assigned.end()) {
            m_assigned.push_back(cell);
            cell->addChangeListener(m_changeListener);
        }
    }

    void Trigger::remove(Layer* layer, ModelCoordinate const & pt)
    {
        Cell* cell = layer->getCellCache()->getCell(pt);
        if (cell == nullptr) {
            return;
        }
        auto it = std::ranges::find(m_assigned, cell);
        if (it != m_assigned.end()) {
            m_assigned.erase(it);
            cell->removeChangeListener(m_changeListener);
        }
    }

    void Trigger::assign(Cell* cell)
    {
        auto it = std::ranges::find(m_assigned, cell);
        if (it == m_assigned.end()) {
            m_assigned.push_back(cell);
            cell->addChangeListener(m_changeListener);
        }
    }

    void Trigger::remove(Cell* cell)
    {
        auto it = std::ranges::find(m_assigned, cell);
        if (it != m_assigned.end()) {
            m_assigned.erase(it);
            cell->removeChangeListener(m_changeListener);
        }
    }

    std::vector<Cell*> const & Trigger::getAssignedCells()
    {
        return m_assigned;
    }

    void Trigger::attach(Instance* instance)
    {
        if (instance == m_attached) {
            return;
        }

        if (m_attached != nullptr) {
            detach();
        }
        m_attached = instance;
        m_attached->addDeleteListener(m_changeListener);
        m_attached->addChangeListener(m_changeListener);
    }

    void Trigger::detach()
    {
        if (m_attached != nullptr) {
            m_attached->removeDeleteListener(m_changeListener);
            m_attached->removeChangeListener(m_changeListener);
            m_attached = nullptr;
        }
    }

    void Trigger::move()
    {
        if (m_assigned.empty()) {
            return;
        }
        ModelCoordinate const newPos = m_attached->getLocationRef().getLayerCoordinates();
        ModelCoordinate const oldPos = m_attached->getOldLocationRef().getLayerCoordinates();
        moveTo(newPos, oldPos);
    }

    void Trigger::moveTo(ModelCoordinate const & newPos, ModelCoordinate const & oldPos)
    {
        ModelCoordinate const mc(newPos.x - oldPos.x, newPos.y - oldPos.y);

        CellCache* cache = m_attached->getLocationRef().getLayer()->getCellCache();
        std::vector<Cell*> newCells;
        auto it = m_assigned.begin();
        for (; it != m_assigned.end(); ++it) {
            ModelCoordinate coord = (*it)->getLayerCoordinates();
            coord.x += mc.x;
            coord.y += mc.y;
            auto* c = cache->getCell(coord);
            if (c != nullptr) {
                newCells.push_back(c);
            }
        }
        for (it = newCells.begin(); it != newCells.end(); ++it) {
            auto found = std::ranges::find(m_assigned, *it);
            if (found != m_assigned.end()) {
                m_assigned.erase(found);
            } else {
                // add new
                (*it)->addChangeListener(m_changeListener);
            }
        }
        // remove old
        for (it = m_assigned.begin(); it != m_assigned.end(); ++it) {
            (*it)->removeChangeListener(m_changeListener);
        }
        m_assigned = newCells;
    }

    // TriggerEvent: read-only event-time context. Live references are resolved by
    // the manager at dispatch time; the snapshot itself is always available.

    TriggerEvent::TriggerEvent(
        Trigger* trigger,
        Map* map,
        Instance* actor,
        Instance* source,
        TriggerActivation activation,
        std::uint64_t executionTime) :
        m_trigger(trigger),
        m_map(map),
        m_actor(actor),
        m_source(source),
        m_activation(std::move(activation)),
        m_executionTime(executionTime)
    {
    }

    Trigger* TriggerEvent::getTrigger() const
    {
        return m_trigger;
    }

    std::string const & TriggerEvent::getTriggerName() const
    {
        return m_activation.triggerId;
    }

    std::string const & TriggerEvent::getMapName() const
    {
        return m_activation.mapId;
    }

    Instance* TriggerEvent::getActor() const
    {
        return m_actor;
    }

    Instance* TriggerEvent::getSource() const
    {
        return m_source;
    }

    Map* TriggerEvent::getMap() const
    {
        return m_map;
    }

    EntityRef TriggerEvent::getActorRef() const
    {
        return m_activation.actor;
    }

    EntityRef TriggerEvent::getSourceRef() const
    {
        return m_activation.source;
    }

    std::string const & TriggerEvent::getActorName() const
    {
        return m_activation.actorName;
    }

    std::string const & TriggerEvent::getSourceName() const
    {
        return m_activation.sourceName;
    }

    ExactModelCoordinate const & TriggerEvent::getEventPosition() const
    {
        return m_activation.eventPosition;
    }

    ModelCoordinate const & TriggerEvent::getEventCell() const
    {
        return m_activation.eventCell;
    }

    std::string const & TriggerEvent::getEventLayerName() const
    {
        return m_activation.eventLayerName;
    }

    TriggerConditionType TriggerEvent::getReason() const
    {
        return m_activation.reason;
    }

    std::uint32_t TriggerEvent::getConditionIndex() const
    {
        return m_activation.conditionIndex;
    }

    std::uint64_t TriggerEvent::getActivationTime() const
    {
        return m_activation.activationTime;
    }

    std::uint64_t TriggerEvent::getExecutionTime() const
    {
        return m_executionTime;
    }

    // Definition / runtime state access. The legacy listener path is untouched.

    TriggerDefinition const & Trigger::getDefinition() const
    {
        return m_definition;
    }

    TriggerDefinition& Trigger::getDefinition()
    {
        return m_definition;
    }

    TriggerRuntimeState const & Trigger::getRuntimeState() const
    {
        return m_runtimeState;
    }

    TriggerRuntimeState& Trigger::getRuntimeState()
    {
        return m_runtimeState;
    }

    std::uint32_t Trigger::getFireCount() const
    {
        return m_runtimeState.fireCount;
    }

    bool Trigger::isPending() const
    {
        return m_runtimeState.state == TriggerExecutionState::PENDING;
    }

    TriggerExecutionState Trigger::getExecutionState() const
    {
        return m_runtimeState.state;
    }

    void Trigger::setFirePolicy(TriggerFirePolicy policy)
    {
        m_definition.policy.firePolicy = policy;
    }

    TriggerFirePolicy Trigger::getFirePolicy() const
    {
        return m_definition.policy.firePolicy;
    }

    void Trigger::setDelayMs(std::uint32_t delayMs)
    {
        m_definition.policy.delayMs = delayMs;
    }

    std::uint32_t Trigger::getDelayMs() const
    {
        return m_definition.policy.delayMs;
    }

    void Trigger::setCooldownMs(std::uint32_t cooldownMs)
    {
        m_definition.policy.cooldownMs = cooldownMs;
    }

    std::uint32_t Trigger::getCooldownMs() const
    {
        return m_definition.policy.cooldownMs;
    }

    void Trigger::setMaxFires(std::uint32_t maxFires)
    {
        m_definition.policy.maxFires = maxFires == 0 ? std::nullopt : std::optional<std::uint32_t>(maxFires);
    }

    std::uint32_t Trigger::getMaxFires() const
    {
        return m_definition.policy.maxFires.value_or(0);
    }

    void Trigger::setStartEnabled(bool enabled)
    {
        m_definition.startEnabled = enabled;
    }

    bool Trigger::isStartEnabled() const
    {
        return m_definition.startEnabled;
    }

    void Trigger::addConditionSpec(TriggerConditionSpec const & spec)
    {
        m_definition.conditions.push_back(spec);
    }

    namespace
    {
        EntityRef refFor(Instance const * instance)
        {
            EntityRef ref;
            if (instance != nullptr) {
                ref.id = instance->getId();
                // The manager assigns the real generation when an activation is
                // captured; specs are serializable descriptors, not snapshots.
                ref.generation = 1;
            }
            return ref;
        }
    } // namespace

    void Trigger::addCellEnterCondition(Instance* instance)
    {
        TriggerConditionSpec spec;
        spec.type        = TriggerConditionType::CELL_ENTER;
        spec.subject     = refFor(instance);
        spec.subjectName = instance != nullptr ? instance->getName() : std::string{};
        addConditionSpec(spec);
    }

    void Trigger::addCellExitCondition(Instance* instance)
    {
        TriggerConditionSpec spec;
        spec.type        = TriggerConditionType::CELL_EXIT;
        spec.subject     = refFor(instance);
        spec.subjectName = instance != nullptr ? instance->getName() : std::string{};
        addConditionSpec(spec);
    }

    void Trigger::addBlockingChangeCondition()
    {
        TriggerConditionSpec spec;
        spec.type = TriggerConditionType::CELL_BLOCKING_CHANGE;
        addConditionSpec(spec);
    }

    void Trigger::addInstanceChangeCondition(Instance* instance, std::uint32_t changeMask)
    {
        TriggerConditionSpec spec;
        spec.type        = TriggerConditionType::INSTANCE_CHANGE;
        spec.subject     = refFor(instance);
        spec.subjectName = instance != nullptr ? instance->getName() : std::string{};
        spec.changeMask  = changeMask;
        addConditionSpec(spec);
    }

    void Trigger::addInstanceDeleteCondition(Instance* instance)
    {
        TriggerConditionSpec spec;
        spec.type        = TriggerConditionType::INSTANCE_DELETE;
        spec.subject     = refFor(instance);
        spec.subjectName = instance != nullptr ? instance->getName() : std::string{};
        addConditionSpec(spec);
    }

    void Trigger::addDistanceCondition(Instance* subject, Instance* target, double radius)
    {
        if (subject == nullptr || target == nullptr) {
            throw NotSet("Distance trigger conditions require both subject and target instances");
        }
        TriggerConditionSpec spec;
        spec.type        = TriggerConditionType::DISTANCE;
        spec.subject     = refFor(subject);
        spec.subjectName = subject->getName();
        spec.target      = refFor(target);
        spec.targetName  = target->getName();
        spec.radius      = radius;
        addConditionSpec(spec);
    }

    void Trigger::addDistanceToPointCondition(
        Instance* subject, Layer const * layer, ExactModelCoordinate const & point, double radius)
    {
        if (subject == nullptr) {
            throw NotSet("Distance trigger conditions require a subject instance");
        }
        TriggerConditionSpec spec;
        spec.type        = TriggerConditionType::DISTANCE;
        spec.subject     = refFor(subject);
        spec.subjectName = subject->getName();
        spec.usePoint    = true;
        spec.layerName   = layer != nullptr ? layer->getName() : std::string{};
        spec.point       = point;
        spec.radius      = radius;
        addConditionSpec(spec);
    }

    void Trigger::addTimerCondition(std::uint32_t intervalMs, bool repeat)
    {
        TriggerConditionSpec spec;
        spec.type        = TriggerConditionType::TIMER;
        spec.intervalMs  = intervalMs;
        spec.timerRepeat = repeat;
        addConditionSpec(spec);
    }

    void Trigger::addScriptCondition(std::string const & handler)
    {
        TriggerConditionSpec spec;
        spec.type          = TriggerConditionType::SCRIPT;
        spec.scriptHandler = handler;
        addConditionSpec(spec);
    }

    std::vector<TriggerConditionSpec> const & Trigger::getConditionSpecs() const
    {
        return m_definition.conditions;
    }

    void Trigger::clearConditionSpecs()
    {
        m_definition.conditions.clear();
    }

    void Trigger::addActionSpec(TriggerActionSpec const & spec)
    {
        // Duplicate handlers are allowed: one action may intentionally run twice.
        m_definition.actions.push_back(spec);
    }

    std::vector<TriggerActionSpec> const & Trigger::getActionSpecs() const
    {
        return m_definition.actions;
    }

    void Trigger::clearActionSpecs()
    {
        m_definition.actions.clear();
    }

    void Trigger::setRuntimeAction(ITriggerAction* action)
    {
        m_runtimeAction = action;
    }

    ITriggerAction* Trigger::getRuntimeAction() const
    {
        return m_runtimeAction;
    }
} // namespace FIFE
