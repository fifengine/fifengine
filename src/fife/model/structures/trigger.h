// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_TRIGGER_H
#define FIFE_TRIGGER_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// 3rd party library includes

// FIFE includes
#include "model/metamodel/modelcoords.h"
#include "util/base/fifeclass.h"

namespace FIFE
{
    class Cell;
    class Layer;
    class Instance;
    class Map;
    class Trigger;
    class TriggerEvent;
    class TriggerChangeListener;
    class TriggerManager;

    class FIFE_API ITriggerListener
    {
        public:
            virtual ~ITriggerListener() = default;

            virtual void onTriggered() = 0;
    };

    enum TriggerCondition : std::uint8_t
    {
        // cell conditions
        CELL_TRIGGER_ENTER = 0,
        CELL_TRIGGER_EXIT,
        CELL_TRIGGER_BLOCKING_CHANGE,
        // instance conditions
        INSTANCE_TRIGGER_LOCATION,
        INSTANCE_TRIGGER_ROTATION,
        INSTANCE_TRIGGER_SPEED,
        INSTANCE_TRIGGER_ACTION,
        INSTANCE_TRIGGER_TIME_MULTIPLIER,
        INSTANCE_TRIGGER_SAYTEXT,
        INSTANCE_TRIGGER_BLOCK,
        INSTANCE_TRIGGER_CELL,
        INSTANCE_TRIGGER_TRANSPARENCY,
        INSTANCE_TRIGGER_VISIBLE,
        INSTANCE_TRIGGER_STACKPOS,
        INSTANCE_TRIGGER_VISUAL,
        INSTANCE_TRIGGER_DELETE
    };

    // Trigger system types. These keep the serializable definition separate from the
    // mutable runtime state (trigger design sections 5.1, 5.4 and 5.9).
    // The legacy enum and ITriggerListener above remain the compatibility surface.

    enum class TriggerFirePolicy : std::uint8_t
    {
        ONCE,  ///< At most one execution (default).
        REPEAT ///< Eligible for subsequent executions.
    };

    enum class TriggerExecutionState : std::uint8_t
    {
        ARMED,     ///< Conditions may activate the trigger.
        PENDING,   ///< Activation captured; delay not elapsed; duplicates suppressed.
        EXECUTING, ///< Ordered action list is running.
        COOLDOWN,  ///< Actions finished; waiting for next eligibility.
        DISABLED   ///< Once fired or maxFires reached.
    };

    enum class TriggerConditionType : std::uint8_t
    {
        CELL_ENTER,
        CELL_EXIT,
        CELL_BLOCKING_CHANGE,
        INSTANCE_CHANGE,
        INSTANCE_DELETE,
        DISTANCE,
        TIMER,
        SCRIPT
    };

    enum class TriggerActionType : std::uint8_t
    {
        SCRIPT,
        COMMAND
    };

    using TriggerId = std::string;
    using MapId     = std::string;

    //! Stable runtime identity; generation guards against numeric id reuse.
    struct EntityRef
    {
            fifeid_t id              = 0;
            std::uint32_t generation = 0;

            bool valid() const
            {
                return id != 0;
            }
    };

    struct ActivationPolicy
    {
            TriggerFirePolicy firePolicy = TriggerFirePolicy::ONCE;
            std::uint32_t delayMs        = 0;      ///< activation -> execution, map game time
            std::uint32_t cooldownMs     = 0;      ///< completion -> next eligibility, map game time
            std::optional<std::uint32_t> maxFires; ///< unset = unlimited; 0 normalizes to unset
    };

    struct TriggerConditionSpec
    {
            TriggerConditionType type = TriggerConditionType::CELL_ENTER;

            EntityRef subject; //!< invalid handle means "not set"
            std::string subjectName;
            EntityRef target;
            std::string targetName;

            std::string layerName;
            std::vector<ModelCoordinate> cells;
            ExactModelCoordinate point{};
            bool usePoint = false;

            double radius            = 0.0;
            std::uint32_t changeMask = 0; //!< InstanceChangeInfo mask
            std::uint32_t intervalMs = 0;
            bool timerRepeat         = false;
            std::string scriptHandler; //!< used when type == SCRIPT
    };

    struct TriggerActionSpec
    {
            TriggerActionType type = TriggerActionType::SCRIPT;
            std::string handler; //!< registered action name
    };

    struct TriggerDefinition
    {
            TriggerId id;
            bool startEnabled   = true;
            bool resetOnMapLoad = false;
            ActivationPolicy policy;
            std::vector<TriggerConditionSpec> conditions; //!< combined with AND in v1
            std::vector<TriggerActionSpec> actions;       //!< executed in order
    };

    //! Value-type activation snapshot. Never holds raw pointers to map objects.
    struct TriggerActivation
    {
            TriggerId triggerId;
            MapId mapId;

            EntityRef actor;
            std::string actorName;
            std::string actorLayerName;

            EntityRef source;
            std::string sourceName;
            std::string sourceLayerName;

            TriggerConditionType reason  = TriggerConditionType::CELL_ENTER;
            std::uint32_t conditionIndex = 0;

            std::uint64_t activationTime = 0;
            std::uint64_t executeAt      = 0;

            ExactModelCoordinate eventPosition{};
            ModelCoordinate eventCell{};
            std::string eventLayerName;
    };

    //! One trigger-relevant event observed during a gameplay update. Values only;
    //! the manager batches these for the evaluation cycle that follows.
    struct TriggerEventRecord
    {
            TriggerId triggerId;
            TriggerConditionType type = TriggerConditionType::CELL_ENTER;
            EntityRef actor;
            std::string actorName;
            EntityRef source;
            std::string sourceName;
            std::string layerName;
            ModelCoordinate cell{};
            ExactModelCoordinate position{};
            std::uint64_t gameTime = 0;
    };

    //! Rebuilt from TriggerDefinition; holds resolved pointers and edge state.
    struct ConditionRuntime
    {
            Instance* subject     = nullptr;
            Instance* target      = nullptr;
            Cell* cell            = nullptr;
            bool inside           = false;
            bool matchedThisTick  = false;
            bool timerConsumed    = false;
            bool timerInitialized = false;
            std::uint64_t nextDue = 0;

            //! Cached DISTANCE evaluation: recompute only when the spec or a
            //! watched instance actually changes (see TriggerManager's change
            //! listener). subject/target above double as the resolved pointers.
            bool distanceInitialized = false;
            std::string distanceSubjectName;
            std::string distanceTargetName;
            bool distanceUsePoint = false;
            double distanceRadius = 0.0;
            ExactModelCoordinate distancePoint{};
            ExactModelCoordinate lastSubjectCoords{};
            ExactModelCoordinate lastTargetCoords{};
            Layer* lastSubjectLayer = nullptr;
    };

    struct TriggerRuntimeState
    {
            TriggerExecutionState state      = TriggerExecutionState::ARMED;
            std::uint32_t fireCount          = 0; //!< incremented when dispatch starts
            std::uint64_t nextEligibleTime   = 0;
            std::uint64_t pendingExecuteTime = 0;
            bool previousAllTrue             = false;
            TriggerActivation pending;
            std::vector<ConditionRuntime> conditionState;
    };

    class FIFE_API ITriggerAction
    {
        public:
            virtual ~ITriggerAction() = default;

            virtual void onTrigger(TriggerEvent& event) = 0;
    };

    class FIFE_API IScriptCondition
    {
        public:
            virtual ~IScriptCondition() = default;

            virtual bool poll(Trigger& owner) = 0;
            virtual void reset()
            {
            }
    };

    //! Read-only context handed to actions at the safe dispatch boundary.
    class FIFE_API TriggerEvent
    {
        public:
            TriggerEvent(
                Trigger* trigger,
                Map* map,
                Instance* actor,
                Instance* source,
                TriggerActivation const & activation,
                std::uint64_t executionTime);
            ~TriggerEvent() = default;

            Trigger* getTrigger() const;
            std::string const & getTriggerName() const;
            std::string const & getMapName() const;

            Instance* getActor() const;
            Instance* getSource() const;
            Map* getMap() const;

            EntityRef getActorRef() const;
            EntityRef getSourceRef() const;
            std::string const & getActorName() const;
            std::string const & getSourceName() const;
            ExactModelCoordinate const & getEventPosition() const;
            ModelCoordinate const & getEventCell() const;
            std::string const & getEventLayerName() const;

            TriggerConditionType getReason() const;
            std::uint32_t getConditionIndex() const;
            std::uint64_t getActivationTime() const;
            std::uint64_t getExecutionTime() const;

        private:
            Trigger* m_trigger;
            Map* m_map;
            Instance* m_actor;
            Instance* m_source;
            TriggerActivation m_activation;
            std::uint64_t m_executionTime;
    };

    /**  Trigger get triggered when a specific set of criteria are met.
     *
     * Currently these can be added directly to Layers.  In order to extend
     * their use we might consider abstracting them from the Layer and adding
     * a trigger manager of some sort which will then add the appropriate
     * listeners to the layer and any other object that might need to
     * trip a trigger.
     *
     * @see Layer
     */
    class FIFE_API Trigger : public FifeClass
    {
        public:
            // LIFECYCLE

            /** Default constructor.
             *
             * TODO (fixme)
             * I'm not sure if I actually want to be able to call the default constructor.
             * Triggers should always be given a name.
             * The maps trigger controller should guarantee the uniqueness of the name.
             */
            Trigger(Trigger const &)            = delete;
            Trigger& operator=(Trigger const &) = delete;

            Trigger();

            /** Constructor with name
             *
             * Triggers should be created with a name as that is how they will
             * be referred to in the map file.
             *
             */
            explicit Trigger(std::string name);

            /** Destructor.
             */
            ~Trigger() override;

            /** Add a listener to the trigger.
             *
             * When a trigger gets triggered it will call the onTriggered()
             * function of the listener.
             *
             * The Trigger does NOT take ownership of the listener so clients
             * must be sure to free their memory after the trigger has been
             * deleted.
             *
             * @see ITriggerListener
             */
            void addTriggerListener(ITriggerListener* listener);

            /** Removes a listener from the trigger.
             *
             * This listener will no longer get called.  The Trigger does
             * NOT free the listener so you must be sure to do this.
             */
            void removeTriggerListener(ITriggerListener const * listener);

            /** Reset trigger
             *
             * Resets the status of the trigger so it can be triggered again.
             *
             */
            void reset();

            /** Gets the name of the trigger.
             *
             * @return name of the trigger.
             */
            std::string const & getName() const
            {
                return m_name;
            };

            /** Returns if the trigger has been triggered
             *
             *  Triggers will only trigger once unless they are reset.
             * @return bool true if the trigger has been triggered, false
             * otherwise.
             */
            bool isTriggered() const
            {
                return m_triggered;
            };

            /** Sets the trigger to triggered and calls ITriggerListener->onTriggered()
             */
            void setTriggered();

            //! Sets the latched flag without dispatching listeners (manager use).
            void markTriggered();

            //! Calls all legacy ITriggerListener callbacks (manager use).
            void notifyListeners();

            //! The owning manager is set by TriggerManager::createTrigger().
            void setManager(TriggerManager* manager);

            //! Forwards engine cell/instance events to the manager's new-style
            //! event path when this trigger has typed event specs (and no legacy
            //! conditions, which keep their direct-latch behavior).
            void recordEngineEvent(TriggerConditionType type, Instance* actor, Cell* cell);

            /** Adds trigger condition.
             *
             * @param type The trigger condition.
             */
            void addTriggerCondition(TriggerCondition type);

            /** Returns trigger conditions in an vector.
             */
            std::vector<TriggerCondition> const & getTriggerConditions();

            /** Removes trigger condition.
             *
             * @param type The trigger condition.
             */
            void removeTriggerCondition(TriggerCondition type);

            /** Enables trigger for given instance.
             *
             * @param instance The instance which is enabled for the trigger.
             */
            void enableForInstance(Instance* instance);

            /** Returns instance which the trigger is enabled for.
             */
            std::vector<Instance*> const & getEnabledInstances();

            /** Disables trigger for given instance.
             *
             * @param instance The instance which is disabled for the trigger.
             */
            void disableForInstance(Instance* instance);

            /** Enables trigger for all instances.
             */
            void enableForAllInstances();

            /** Returns if trigger is enabled for all instances.
             */
            bool isEnabledForAllInstances() const;

            /** Disables trigger for all instances.
             */
            void disableForAllInstances();

            /** Assigns trigger on given layer and position.
             *
             * @param layer A pointer to the layer in which to add the Trigger to.
             * @param pt The ModelCoordinate where the Trigger should be added.
             */
            void assign(Layer* layer, ModelCoordinate const & pt);

            /** Removes trigger from given layer and position.
             *
             * @param layer A pointer to the layer in which to remove the Trigger from.
             * @param pt The ModelCoordinate where the Trigger should be removed.
             */
            void remove(Layer* layer, ModelCoordinate const & pt);

            /** Assigns trigger on given cell.
             *
             * @param cell A pointer to the cell in which to add the Trigger to.
             */
            void assign(Cell* cell);

            /** Removes trigger from given cell.
             *
             * @param cell A pointer to the cell in which to remove the Trigger from.
             */
            void remove(Cell* cell);

            /** Returns vector with the cells where the trigger is assigned to.
             */
            std::vector<Cell*> const & getAssignedCells();

            /** Attaches the trigger to the given instance. So the trigger moves with the instance.
             *
             * @param instance A pointer to the instance which the Trigger is attached to.
             */
            void attach(Instance* instance);

            /** Detaches trigger from instance.
             */
            void detach();

            /** Returns pointer to instance where the trigger is attached to.
             * Note: Returns Null if no instance is attached.
             */
            Instance* getAttached()
            {
                return m_attached;
            }

            /** Callback for TriggerChangeListener.
             */
            void move();

            /** Moves the trigger from the old position to the new position.
             *
             * @param newPos The old position as ModelCoordinate.
             * @param oldPos The old position as ModelCoordinate.
             */
            void moveTo(ModelCoordinate const & newPos, ModelCoordinate const & oldPos);

            // Definition / runtime state access (new trigger system).

            TriggerDefinition const & getDefinition() const;
            TriggerDefinition& getDefinition();
            TriggerRuntimeState const & getRuntimeState() const;
            TriggerRuntimeState& getRuntimeState();

            std::uint32_t getFireCount() const;
            bool isPending() const;
            TriggerExecutionState getExecutionState() const;

            void setFirePolicy(TriggerFirePolicy policy);
            TriggerFirePolicy getFirePolicy() const;
            void setDelayMs(std::uint32_t delayMs);
            std::uint32_t getDelayMs() const;
            void setCooldownMs(std::uint32_t cooldownMs);
            std::uint32_t getCooldownMs() const;
            //! 0 means unlimited and maps to an unset maxFires internally.
            void setMaxFires(std::uint32_t maxFires);
            //! Returns 0 when unlimited.
            std::uint32_t getMaxFires() const;

            void setStartEnabled(bool enabled);
            bool isStartEnabled() const;

            void addConditionSpec(TriggerConditionSpec const & spec);

            // Built-in condition convenience API (no Python polling).
            void addCellEnterCondition(Instance* instance = nullptr);
            void addCellExitCondition(Instance* instance = nullptr);
            void addBlockingChangeCondition();
            void addInstanceChangeCondition(Instance* instance, std::uint32_t changeMask);
            void addInstanceDeleteCondition(Instance* instance);
            //! Throws InvalidArgument when subject is null.
            void addDistanceCondition(Instance* subject, Instance* target, double radius);
            void addDistanceToPointCondition(
                Instance* subject, Layer* layer, ExactModelCoordinate const & point, double radius);
            void addTimerCondition(std::uint32_t intervalMs, bool repeat = false);
            void addScriptCondition(std::string const & handler);

            std::vector<TriggerConditionSpec> const & getConditionSpecs() const;
            void clearConditionSpecs();

            void addActionSpec(TriggerActionSpec const & spec);
            std::vector<TriggerActionSpec> const & getActionSpecs() const;
            void clearActionSpecs();

            //! Runtime-only action, not part of the serialized definition.
            void setRuntimeAction(ITriggerAction* action);
            ITriggerAction* getRuntimeAction() const;

        private:
            //! name of the trigger.  This should be unique per Map.
            std::string m_name;

            //! true if this trigger has been triggered
            bool m_triggered;

            //! true if the trigger is enabled for all instances
            bool m_enabledAll;

            //! Vector of the listeners that get called
            std::vector<ITriggerListener*> m_triggerListeners;

            //! main change listener (cell and instance listener)
            TriggerChangeListener* m_changeListener;

            //! owning manager (set by TriggerManager::createTrigger)
            TriggerManager* m_manager = nullptr;

            //! cells in which the trigger is assigned
            std::vector<Cell*> m_assigned;

            //! all trigger conditions
            std::vector<TriggerCondition> m_triggerConditions;

            //! all enabled instances
            std::vector<Instance*> m_enabledInstances;

            //! instance where the trigger is attached to
            Instance* m_attached;

            //! serializable definition and mutable runtime state
            TriggerDefinition m_definition;
            TriggerRuntimeState m_runtimeState;
            ITriggerAction* m_runtimeAction;
    };
} // namespace FIFE

#endif
