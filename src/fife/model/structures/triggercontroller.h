// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_TRIGGER_CONTROLLER_H
#define FIFE_TRIGGER_CONTROLLER_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

// 3rd party library includes

// FIFE includes
#include "instance.h"
#include "model/metamodel/modelcoords.h"
#include "trigger.h"
#include "util/base/fifeclass.h"
#include "util/structures/rect.h"

namespace FIFE
{
    class Trigger;
    class Map;
    class Layer;
    class Location;
    class Instance;
    class Cell;

    //! Serializable runtime state of one trigger (save-game side of the split).
    //! The full state is filled in by later trigger tasks; this is the minimal
    //! value-type shape used by the manager skeleton.
    struct FIFE_API TriggerRuntimeSnapshot
    {
            TriggerId id;
            TriggerExecutionState state      = TriggerExecutionState::ARMED;
            std::uint32_t fireCount          = 0;
            std::uint64_t nextEligibleTime   = 0;
            std::uint64_t pendingExecuteTime = 0;
            bool previousAllTrue             = false;
            TriggerActivation pending;
    };

    /** This class serves as a central place to manage triggers for a Map.
     *
     *  You should never instantiate this class directly as Map does it
     *  when you create a new map.
     */
    class FIFE_API TriggerManager : public FifeClass, public InstanceDeleteListener, public InstanceChangeListener
    {
        public:
            /** Constructor.
             *
             * @param map A pointer to the map that the manager will interact with.
             */
            explicit TriggerManager(Map* map);

            // Non-copyable: owns Trigger instances via unique_ptr
            TriggerManager(TriggerManager const &)            = delete;
            TriggerManager& operator=(TriggerManager const &) = delete;
            // Allow move
            TriggerManager(TriggerManager&&) noexcept            = default;
            TriggerManager& operator=(TriggerManager&&) noexcept = default;

            /** Destructor.
             */
            ~TriggerManager() override;

            //! InstanceDeleteListener: retire a tracked instance without
            //! resetting its generation counter.
            void onInstanceDeleted(Instance* instance) override;

            //! InstanceChangeListener: mark cached DISTANCE checks dirty when a
            //! watched subject or target moves (ICHANGE_LOC/ICHANGE_CELL).
            void onInstanceChanged(Instance* instance, InstanceChangeInfo info) override;

            /** Creates a trigger.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             */
            Trigger* createTrigger(std::string const & triggerName);

            /** Creates and adds a trigger to the cell on the specified layer and coordinate.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param layer A pointer to the layer in which to add the Trigger to
             * @param pt The ModelCoordinate where the Trigger should be added.
             */
            Trigger* createTriggerOnCoordinate(
                std::string const & triggerName, Layer* layer, ModelCoordinate const & pt);

            /** Creates and adds a trigger to the cells on the specified layer and coordinates.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param layer A pointer to the layer in which to add the Trigger to
             * @param coords Vector with ModelCoordinates where the Trigger should be added.
             */
            Trigger* createTriggerOnCoordinates(
                std::string const & triggerName, Layer* layer, std::vector<ModelCoordinate> const & coords);

            /** Creates and adds a trigger to the cells on the specified layer and rect.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param layer A pointer to the layer in which to add the Trigger to
             * @param rec a Rect with ModelCoordinates where the Trigger should be added.
             */
            Trigger* createTriggerOnRect(std::string const & triggerName, Layer* layer, Rect const & rec);

            /** Creates and adds a trigger to the cell on the specified location.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param loc The Location where the Trigger should be added.
             */
            Trigger* createTriggerOnLocation(std::string const & triggerName, Location const & loc);

            /** Creates and adds a trigger to the cell on the specified locations.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param locs Vector with Locations where the Trigger should be added.
             */
            Trigger* createTriggerOnLocations(std::string const & triggerName, std::vector<Location> const & locs);

            /** Creates and adds a trigger to the specified cell.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param cell The Cell where the Trigger should be added.
             */
            Trigger* createTriggerOnCell(std::string const & triggerName, Cell* cell);

            /** Creates and adds a trigger to the specified cells.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param cells Vector with Cell pointers where the Trigger should be added.
             */
            Trigger* createTriggerOnCells(std::string const & triggerName, std::vector<Cell*> const & cells);

            /** Creates and attach a trigger to the specified instance. But not to the underlaying cell.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param instance The Instance where the Trigger is attached to.
             */
            Trigger* createTriggerOnInstance(std::string const & triggerName, Instance* instance);

            /** Returns a pointer to the trigger with the given name.
             * Note: Returns Null if the trigger does not exists.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             */
            Trigger* getTrigger(std::string const & triggerName);

            /** Deletes a trigger with the given name.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             */
            void deleteTrigger(std::string const & triggerName);

            /** Removes a trigger from the cell on the specified layer and coordinate.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param layer A pointer to the layer in which to remove the Trigger from.
             * @param pt The ModelCoordinate where the Trigger should be removed.
             */
            void removeTriggerFromCoordinate(std::string const & triggerName, Layer* layer, ModelCoordinate const & pt);

            /** Removes a trigger from the cell on the specified layer and coordinates.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param layer A pointer to the layer in which to remove the Trigger from.
             * @param coords Vector with ModelCoordinates where the Trigger should be removed.
             */
            void removeTriggerFromCoordinates(
                std::string const & triggerName, Layer* layer, std::vector<ModelCoordinate> const & coords);

            /** Removes a trigger from the cell on the specified layer and coordinates.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param layer A pointer to the layer in which to remove the Trigger from.
             * @param rec Rect with ModelCoordinates where the Trigger should be removed.
             */
            void removeTriggerFromRect(std::string const & triggerName, Layer* layer, Rect const & rec);

            /** Removes a trigger from the cell on the specified location.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param loc Location where the Trigger should be removed.
             */
            void removeTriggerFromLocation(std::string const & triggerName, Location const & loc);

            /** Removes a trigger from the cell on the specified locations.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param locs Vector with Locations where the Trigger should be removed.
             */
            void removeTriggerFromLocations(std::string const & triggerName, std::vector<Location> const & locs);

            /** Removes a trigger from the specified cell.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param cell The Cell pointer where the Trigger should be removed.
             */
            void removeTriggerFromCell(std::string const & triggerName, Cell* cell);

            /** Removes a trigger from the specified cells.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param cells Vector with Cell pointers where the Trigger should be removed.
             */
            void removeTriggerFromCells(std::string const & triggerName, std::vector<Cell*> const & cells);

            /** Detach a trigger from the specified instance.
             *
             * @param triggerName The name of the trigger.  This must be unique per map.
             * @param instance The instance pointer where the Trigger is detached from.
             */
            void removeTriggerFromInstance(std::string const & triggerName, Instance const * instance);

            /** Returns a vector with all trigger pointers.
             */
            std::vector<Trigger*> getAllTriggers();

            /** Returns a vector with all trigger names.
             */
            std::vector<std::string> getAllTriggerNames();

            /** Evaluates triggers once per simulation step and dispatches ready
             *  activations. Safe to call with no triggers. A nonzero token makes
             *  repeated calls for the same simulation step idempotent.
             *
             * @param simulationStep Token for the current simulation step; 0
             *        lets the manager generate its own token.
             */
            void update(std::uint64_t simulationStep = 0);

            //! Binding layer installs a hook to clear a pending script error
            //! after a director callback throws (Python error indicator).
            using ErrorClearHook = void (*)();
            static void setErrorClearHook(ErrorClearHook hook);

            //! Current simulation-step token seen by update().
            std::uint64_t getSimulationStep() const;

            //! Number of queued activations, for diagnostics.
            std::size_t getPendingActivationCount() const;

            /** Records a trigger-relevant event observed during gameplay. The
             *  manager batches records and evaluates them on the next update().
             *  Used by built-in listeners and available for script-side injection.
             */
            void recordEvent(TriggerEventRecord const & event);

            //! Convenience for script-side injection/tests; actor is identified by name.
            void recordEvent(
                TriggerId const & triggerId,
                TriggerConditionType type,
                std::string const & actorName,
                ModelCoordinate const & cell);

            //! Records a real cell/instance event observed by Trigger's built-in
            //! listener for a new-style (typed) event condition.
            void recordEngineEvent(Trigger const & trigger, TriggerConditionType type, Instance* actor, Cell* cell);

            //! Events collected for the current evaluation cycle.
            std::size_t getEventBatchCount() const;

            //! Number of DISTANCE narrow-phase evaluations performed so far.
            //! Stays flat while watched instances do not move; useful for
            //! profiling and deterministic performance tests.
            std::uint64_t getDistanceEvaluationCount() const;

            //! Drops all recorded events (tests and map teardown helpers).
            void clearEventBatch();

            /** Evaluates a trigger's condition specs against the current event
             *  batch. Exposed for deterministic tests; update() uses the same path.
             */
            bool evaluateConditions(Trigger& trigger, std::uint64_t now);

            /** Registers a named script action. The manager borrows the pointer;
             *  the caller keeps ownership.
             */
            void registerAction(std::string const & name, ITriggerAction* action);
            void unregisterAction(std::string const & name);

            /** Registers a named script condition. The manager borrows the pointer;
             *  the caller keeps ownership.
             */
            void registerCondition(std::string const & name, IScriptCondition* condition);
            void unregisterCondition(std::string const & name);

            /** Runtime-state API (minimal skeleton; filled in by later tasks).
             *  Only value data crosses this boundary; no raw pointers are stored.
             */
            std::vector<TriggerRuntimeSnapshot> exportRuntimeState() const;
            void importRuntimeState(std::vector<TriggerRuntimeSnapshot> const & snapshots);

        private:
            using DistanceWatchKey  = std::pair<std::string, std::size_t>;
            using DistancePointCell = std::tuple<Layer*, std::int32_t, std::int32_t, std::int32_t>;

            //! Endpoints of a distance watch; target == nullptr means a static point.
            struct DistanceWatchInfo
            {
                    Instance* subject = nullptr;
                    Instance* target  = nullptr;
                    Layer* layer      = nullptr; //!< subject layer (or the point's layer)
                    ExactModelCoordinate point{};
                    ModelCoordinate pointCell{}; //!< cached at registration (safe at teardown)
                    double radius   = 0.0;
                    bool crossLayer = false;
            };

            void dispatchReadyBatch();
            void dispatchDueTriggers(std::uint64_t now);
            bool captureActivation(Trigger& trigger, TriggerActivation& activation);
            Instance* resolveInstance(std::string const & name) const;
            Instance* resolveEntity(EntityRef const & ref, std::string const & name) const;
            EntityRef entityRefFor(Instance* instance);
            void deferredDelete(std::string const & triggerName);

            //! DISTANCE change-driven evaluation helpers.
            void subscribeDistanceInstance(Instance* instance, DistanceWatchKey const & key, bool isSubject);
            void registerDistanceWatchInfo(DistanceWatchKey const & key, DistanceWatchInfo const & info);
            void unregisterDistanceWatchInfo(DistanceWatchKey const & key);
            void markAllSubjectWatchesDirty(Instance* subject);
            void discoverNearbyDistanceWatches();
            void markWatchInside(DistanceWatchKey const & key, bool inside);
            void removeDistanceWatch(DistanceWatchKey const & key);
            void purgeDistanceWatches(std::string const & triggerName);
            void clearDistanceWatches();
            void invalidateDistanceCaches();
            void ensureDistanceWatch(
                Trigger const & trigger,
                TriggerConditionSpec const & spec,
                std::size_t index,
                ConditionRuntime& condState);

            static bool conditionMatches(
                TriggerId const & triggerId,
                TriggerConditionSpec const & spec,
                std::vector<TriggerEventRecord> const & batch);
            static bool sameActor(TriggerEventRecord const & a, TriggerEventRecord const & b);

            //! Pointer to the map this manager is associated with.
            Map* m_map [[maybe_unused]]; // TODO: implement map-level trigger operations

            using TriggerNameMap              = std::map<std::string, std::unique_ptr<Trigger, void (*)(Trigger*)>>;
            using TriggerNameMapIterator      = TriggerNameMap::iterator;
            using TriggerNameMapConstIterator = TriggerNameMap::const_iterator;
            using TriggerNameMapPair          = std::pair<std::string, std::unique_ptr<Trigger, void (*)(Trigger*)>>;
            //! Trigger name map
            TriggerNameMap m_triggerNameMap;

            //! Events observed during gameplay, awaiting the next evaluation cycle.
            std::vector<TriggerEventRecord> m_recordedEvents;
            //! Event batch consumed by the current evaluation cycle.
            std::vector<TriggerEventRecord> m_eventBatch;

            //! Immutable activation snapshots ready for the next dispatch boundary.
            std::vector<TriggerActivation> m_readyBatch;
            //! Activations waiting for their due time (delays and timers).
            std::vector<TriggerActivation> m_dueQueue;

            //! Named, borrowed script handlers.
            std::map<std::string, ITriggerAction*> m_actions;
            std::map<std::string, IScriptCondition*> m_conditions;

            //! Trigger deletions requested while dispatching are applied after the batch.
            std::vector<std::string> m_pendingDeletions;

            //! Generational identity for instances seen by the manager.
            struct TrackedEntity
            {
                    Instance* instance  = nullptr;
                    uint32_t generation = 0;
            };
            std::unordered_map<fifeid_t, TrackedEntity> m_entityGenerations;

            //! Watched instances split by role: a subject movement triggers a
            //! spatial discovery, while a target movement dirties its watches.
            std::unordered_map<Instance*, std::vector<DistanceWatchKey>> m_subjectWatches;
            std::unordered_map<Instance*, std::vector<DistanceWatchKey>> m_targetWatches;
            //! Static point targets indexed by cell so subject movement discovers them.
            std::map<DistancePointCell, std::vector<DistanceWatchKey>> m_pointWatchCells;
            //! Endpoints of each active watch (also tracks point/cross-layer cases).
            std::map<DistanceWatchKey, DistanceWatchInfo> m_distanceWatchInfo;
            //! Widest radius seen per subject; bounds the spatial query.
            std::unordered_map<Instance*, double> m_subjectMaxRadius;
            //! Subjects that moved since the last update (spatial discovery deferred
            //! until after Layer::update() finishes).
            std::unordered_set<Instance*> m_movedSubjects;
            //! Watches currently satisfied: small set, always checked on movement.
            std::set<DistanceWatchKey> m_insideDistanceWatches;
            //! Watches whose target/point lives on another layer (no spatial query).
            std::set<DistanceWatchKey> m_crossLayerWatches;
            //! Dirty (trigger, spec index) keys set by movement callbacks.
            std::set<DistanceWatchKey> m_dirtyDistances;
            //! Count of actual DISTANCE narrow-phase evaluations (tests/profiling).
            std::uint64_t m_distanceEvaluations = 0;
            //! A listener callback observed movement since the last update().
            bool m_listenerDrivenCycle = false;
            //! Coordinate safety net; disabled for listener-driven cycles so the
            //! spatial discovery can leave distant watches untouched.
            bool m_coordinateFallbackEnabled = true;

            //! Dispatch is never re-entered.
            bool m_dispatching = false;
            //! Token of the last processed simulation step.
            std::uint64_t m_simulationStep = 0;
    };

    //! Compatibility alias: the concept is TriggerManager, older code uses this name.
    using TriggerController = TriggerManager;
} // namespace FIFE

#endif
