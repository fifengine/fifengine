// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

%module fife
%{
#include "model/structures/trigger.h"
#include "model/structures/triggercontroller.h"
%}

namespace FIFE {
	class Map;
	class Layer;
	class Instance;
	class Trigger;

	enum TriggerCondition {
		CELL_TRIGGER_ENTER = 0,
		CELL_TRIGGER_EXIT,
		CELL_TRIGGER_BLOCKING_CHANGE,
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

	enum class TriggerConditionType {
		CELL_ENTER = 0,
		CELL_EXIT,
		CELL_BLOCKING_CHANGE,
		INSTANCE_CHANGE,
		INSTANCE_DELETE,
		DISTANCE,
		TIMER,
		SCRIPT
	};

	class TriggerEvent;

	%feature("director") ITriggerAction;
	class ITriggerAction {
	public:
		virtual ~ITriggerAction() {};
		virtual void onTrigger(TriggerEvent& event) = 0;
	};

	%nodefaultctor TriggerEvent;
	class TriggerEvent {
	public:
		Trigger* getTrigger() const;
		const std::string& getTriggerName() const;
		const std::string& getMapName() const;
		Instance* getActor() const;
		Instance* getSource() const;
		const std::string& getActorName() const;
		const std::string& getSourceName() const;
		const std::string& getEventLayerName() const;
		TriggerConditionType getReason() const;
		unsigned int getConditionIndex() const;
		unsigned long long getActivationTime() const;
		unsigned long long getExecutionTime() const;
	};

	%feature("director") ITriggerListener;
	class ITriggerListener {
	public:
		virtual ~ITriggerListener() {};

		virtual void onTriggered() = 0;
	};

	enum class TriggerExecutionState {
		ARMED = 0,
		PENDING,
		EXECUTING,
		COOLDOWN,
		DISABLED
	};

	struct TriggerRuntimeSnapshot {
		std::string id;
		TriggerExecutionState state;
		unsigned int fireCount;
		unsigned long long nextEligibleTime;
		unsigned long long pendingExecuteTime;
		bool previousAllTrue;
	};

	struct TriggerActionSpec {
		std::string handler;
	};

	struct TriggerConditionSpec {
		TriggerConditionType type;
		std::string subjectName;
		std::string targetName;
		std::string layerName;
		std::vector<ModelCoordinate> cells;
		bool usePoint;
		double radius;
		unsigned int changeMask;
		unsigned int intervalMs;
		bool timerRepeat;
		std::string scriptHandler;
	};

	class Trigger : public FifeClass {
	public:
		virtual ~Trigger();

		void addTriggerListener(ITriggerListener* listener);
		void removeTriggerListener(ITriggerListener* listener);
		void reset();
		const std::string& getName() const;
		bool isTriggered();
		void setTriggered();
		void addTriggerCondition(TriggerCondition type);
		const std::vector<TriggerCondition>& getTriggerConditions();
		void addConditionSpec(const TriggerConditionSpec& spec);
		void addCellEnterCondition(Instance* instance = 0);
		void addCellExitCondition(Instance* instance = 0);
		void addBlockingChangeCondition();
		void addInstanceChangeCondition(Instance* instance, unsigned int changeMask);
		void addInstanceDeleteCondition(Instance* instance);
		void addDistanceCondition(Instance* subject, Instance* target, double radius);
		void addDistanceToPointCondition(Instance* subject, Layer* layer, const ExactModelCoordinate& point, double radius);
		void addTimerCondition(unsigned int intervalMs, bool repeat = false);
		void addScriptCondition(const std::string& handler);
		const std::vector<TriggerConditionSpec>& getConditionSpecs();
		void addActionSpec(const TriggerActionSpec& spec);
		const std::vector<TriggerActionSpec>& getActionSpecs();
		void clearConditionSpecs();
		unsigned int getFireCount() const;
		bool isPending() const;
		void setRuntimeAction(ITriggerAction* action);
		void setDelayMs(unsigned int delayMs);
		void setCooldownMs(unsigned int cooldownMs);
		void removeTriggerCondition(TriggerCondition type);
		void enableForInstance(Instance* instance);
		const std::vector<Instance*>& getEnabledInstances();
		void disableForInstance(Instance* instance);
		void enableForAllInstances();
		bool isEnabledForAllInstances();
		void disableForAllInstances();
		void assign(Layer* layer, const ModelCoordinate& pt);
		void remove(Layer* layer, const ModelCoordinate& pt);
		void assign(Cell* cell);
		void remove(Cell* cell);
		void attach(Instance* instance);
		void detach();
		Instance* getAttached();
		void moveTo(const ModelCoordinate& newPos, const ModelCoordinate& oldPos);
		const std::vector<Cell*>& getAssignedCells();
	private:
		Trigger();
		Trigger(const std::string& name);
	};

	class TriggerManager : public FifeClass {
	public:
		virtual ~TriggerManager();

		Trigger* createTrigger(const std::string& triggerName);
		Trigger* createTriggerOnCoordinate(const std::string& triggerName, Layer* layer, const ModelCoordinate& pt);
		Trigger* createTriggerOnCoordinates(const std::string& triggerName, Layer* layer, const std::vector<ModelCoordinate>& coords);
		Trigger* createTriggerOnRect(const std::string& triggerName, Layer* layer, const Rect& rec);
		Trigger* createTriggerOnLocation(const std::string& triggerName, const Location& loc);
		Trigger* createTriggerOnLocations(const std::string& triggerName, const std::vector<Location>& locs);
		Trigger* createTriggerOnCell(const std::string& triggerName, Cell* cell);
		Trigger* createTriggerOnCells(const std::string& triggerName, const std::vector<Cell*>& cells);
		Trigger* createTriggerOnInstance(const std::string& triggerName, Instance* instance);
		Trigger* getTrigger(const std::string& triggerName);
		void deleteTrigger(const std::string& triggerName);
		void removeTriggerFromCoordinate(const std::string& triggerName, Layer* layer, const ModelCoordinate& pt);
		void removeTriggerFromCoordinates(const std::string& triggerName, Layer* layer, const std::vector<ModelCoordinate>& coords);
		void removeTriggerFromRect(const std::string& triggerName, Layer* layer, const Rect& rec);
		void removeTriggerFromLocation(const std::string& triggerName, const Location& loc);
		void removeTriggerFromLocations(const std::string& triggerName, const std::vector<Location>& locs);
		void removeTriggerFromCell(const std::string& triggerName, Cell* cell);
		void removeTriggerFromCells(const std::string& triggerName, const std::vector<Cell*>& cells);
		void removeTriggerFromInstance(const std::string& triggerName, Instance* instance);
		std::vector<Trigger*> getAllTriggers();
		std::vector<std::string> getAllTriggerNames();
		void update();
		void recordEvent(const std::string& triggerId, TriggerConditionType type, const std::string& actorName, const ModelCoordinate& cell);
		size_t getEventBatchCount() const;
		void clearEventBatch();
		std::vector<TriggerRuntimeSnapshot> exportRuntimeState() const;
		void importRuntimeState(const std::vector<TriggerRuntimeSnapshot>& snapshots);
	private:
		TriggerManager(Map* map);
	};
} //FIFE

%template(TriggerConditionVector) std::vector<FIFE::TriggerCondition>;
%template(TriggerConditionSpecVector) std::vector<FIFE::TriggerConditionSpec>;
%template(TriggerActionSpecVector) std::vector<FIFE::TriggerActionSpec>;
%template(TriggerRuntimeSnapshotVector) std::vector<FIFE::TriggerRuntimeSnapshot>;
%template(TriggerVector) std::vector<FIFE::Trigger*>;

%init %{
FIFE::TriggerManager::setErrorClearHook([]() { PyErr_Clear(); });
%}

%pythoncode %{
TriggerController = TriggerManager

CELL_ENTER = TriggerConditionType_CELL_ENTER
CELL_EXIT = TriggerConditionType_CELL_EXIT
CELL_BLOCKING_CHANGE = TriggerConditionType_CELL_BLOCKING_CHANGE
INSTANCE_CHANGE = TriggerConditionType_INSTANCE_CHANGE
INSTANCE_DELETE = TriggerConditionType_INSTANCE_DELETE
DISTANCE = TriggerConditionType_DISTANCE
TIMER = TriggerConditionType_TIMER
SCRIPT = TriggerConditionType_SCRIPT
%}