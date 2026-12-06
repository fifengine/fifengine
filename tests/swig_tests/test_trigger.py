# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import time

from fife.extensions import triggers

from fife import fife


def test_trigger_legacy_surface(shared_engine):
    model = shared_engine.getModel()
    m = model.createMap("tmap")
    grid = model.getCellGrid("square")
    layer = m.createLayer("l", grid)
    layer.setWalkable(True)
    tc = m.getTriggerController()
    trig = tc.createTrigger("t1")
    trig.addTriggerCondition(fife.CELL_TRIGGER_ENTER)
    trig.reset()
    assert trig.getName() == "t1"
    assert trig.isTriggered() is False
    model.deleteMap(m)


def test_cell_trigger_fires_without_active_camera(shared_engine):
    model = shared_engine.getModel()
    m = model.createMap("nocam")
    grid = model.getCellGrid("square")
    layer = m.createLayer("l", grid)
    layer.setWalkable(True)
    m.initializeCellCaches()
    cell = layer.getCellCache().createCell(fife.ModelCoordinate(1, 0, 0))

    tc = m.getTriggerController()
    trig = tc.createTrigger("enter")
    trig.addTriggerCondition(fife.CELL_TRIGGER_ENTER)
    trig.enableForAllInstances()
    trig.assign(cell)

    # No camera is active. Cell-enter notifications are produced by gameplay
    # updates, so they must reach triggers without any camera/render pass.
    obj = model.createObject("o", "ns")
    layer.createInstance(obj, fife.ExactModelCoordinate(1, 0, 0))
    for _ in range(5):
        model.update()
        model.updateTriggers()
    assert trig.isTriggered() is True
    model.deleteMap(m)


def test_and_does_not_match_unrelated_actors_same_cycle(shared_engine):
    model = shared_engine.getModel()
    m = model.createMap("corr")
    tm = m.getTriggerManager()
    trig = tm.createTrigger("correlated")

    enter = fife.TriggerConditionSpec()
    enter.type = fife.CELL_ENTER
    exit_spec = fife.TriggerConditionSpec()
    exit_spec.type = fife.CELL_EXIT
    trig.addConditionSpec(enter)
    trig.addConditionSpec(exit_spec)

    # Two different actors in the same cycle must not satisfy an AND trigger.
    tm.recordEvent(
        "correlated", fife.CELL_ENTER, "actor_a", fife.ModelCoordinate(0, 0, 0)
    )
    tm.recordEvent("correlated", fife.CELL_EXIT, "actor_b", fife.ModelCoordinate(1, 0, 0))
    tm.update()
    assert trig.isTriggered() is False

    # The same actor satisfying both event conditions does activate it.
    tm.recordEvent(
        "correlated", fife.CELL_ENTER, "actor_a", fife.ModelCoordinate(0, 0, 0)
    )
    tm.recordEvent("correlated", fife.CELL_EXIT, "actor_a", fife.ModelCoordinate(1, 0, 0))
    tm.update()
    assert trig.isTriggered() is True
    model.deleteMap(m)


class RecordingAction(fife.ITriggerAction):
    def __init__(self, raise_error=False):
        super().__init__()
        self.events = []
        self.raise_error = raise_error

    def onTrigger(self, event):
        if self.raise_error:
            raise RuntimeError("deliberate action failure")
        self.events.append(
            (event.getTriggerName(), event.getActorName(), event.getReason())
        )


class RecordingListener(fife.ITriggerListener):
    def __init__(self):
        super().__init__()
        self.calls = 0

    def onTriggered(self):
        self.calls += 1


def test_delay_uses_activation_snapshot(shared_engine):
    model = shared_engine.getModel()
    m = model.createMap("snapshot")
    tm = m.getTriggerManager()
    trig = tm.createTrigger("snap")
    spec = fife.TriggerConditionSpec()
    spec.type = fife.CELL_ENTER
    trig.addConditionSpec(spec)

    action = RecordingAction()
    trig.setRuntimeAction(action)

    # Injected actor has no live instance: the snapshot still carries its name.
    tm.recordEvent(
        "snap", fife.CELL_ENTER, "deleted_actor", fife.ModelCoordinate(3, 4, 0)
    )
    tm.update()

    assert trig.getFireCount() == 1
    assert len(action.events) == 1
    name, actor_name, reason = action.events[0]
    assert name == "snap"
    assert actor_name == "deleted_actor"
    assert reason == fife.CELL_ENTER
    model.deleteMap(m)


def test_action_exception_still_counts_and_continues(shared_engine):
    model = shared_engine.getModel()
    m = model.createMap("failure")
    tm = m.getTriggerManager()
    trig = tm.createTrigger("fail")
    spec = fife.TriggerConditionSpec()
    spec.type = fife.CELL_ENTER
    trig.addConditionSpec(spec)

    failing = RecordingAction(raise_error=True)
    listener = RecordingListener()
    trig.setRuntimeAction(failing)
    trig.addTriggerListener(listener)

    tm.recordEvent("fail", fife.CELL_ENTER, "actor", fife.ModelCoordinate(0, 0, 0))
    tm.update()

    # Fire count is incremented when dispatch starts, not on action success,
    # and the remaining listener still runs.
    assert trig.getFireCount() == 1
    assert listener.calls == 1
    model.deleteMap(m)


def test_distance_condition_edge_trigger(shared_engine):
    model = shared_engine.getModel()
    m = model.createMap("distance")
    grid = model.getCellGrid("square")
    layer = m.createLayer("l", grid)
    layer.setWalkable(True)
    m.initializeCellCaches()

    player_obj = model.createObject("player_obj", "ns")
    guard_obj = model.createObject("guard_obj", "ns")
    player = layer.createInstance(
        player_obj, fife.ExactModelCoordinate(0, 0, 0), "player"
    )
    guard = layer.createInstance(guard_obj, fife.ExactModelCoordinate(5, 0, 0), "guard")

    tm = m.getTriggerManager()
    trig = tm.createTrigger("near_guard")
    trig.addDistanceCondition(player, guard, 2.0)

    tm.update()
    assert trig.isTriggered() is False
    baseline = tm.getDistanceEvaluationCount()
    tm.update()
    assert tm.getDistanceEvaluationCount() == baseline

    loc = fife.Location(layer)
    loc.setExactLayerCoordinates(fife.ExactModelCoordinate(4, 0, 0))
    player.setLocation(loc)
    tm.update()
    assert trig.isTriggered() is True
    assert tm.getDistanceEvaluationCount() == baseline + 1
    model.deleteMap(m)


def test_timer_condition_uses_map_game_time(shared_engine):
    model = shared_engine.getModel()
    m = model.createMap("timer")
    tm = m.getTriggerManager()
    trig = tm.createTrigger("tick")
    trig.addTimerCondition(0, False)

    # First evaluation initializes nextDue; it must not fire immediately.
    tm.update()
    assert trig.isTriggered() is False
    model.setTimeMultiplier(2.0)
    tm.update()
    assert trig.isTriggered() is True
    model.setTimeMultiplier(1.0)
    model.deleteMap(m)


class TrueCondition(fife.IScriptCondition):
    def __init__(self):
        super().__init__()
        self.polls = 0

    def poll(self, trigger):
        self.polls += 1
        return True


def test_script_condition_is_opt_in(shared_engine):
    model = shared_engine.getModel()
    m = model.createMap("script_cond")
    tm = m.getTriggerManager()
    cond = TrueCondition()
    tm.registerCondition("quest_done", cond)

    plain = tm.createTrigger("plain")
    c1 = fife.TriggerConditionSpec()
    c1.type = fife.CELL_ENTER
    plain.addConditionSpec(c1)

    scripted = tm.createTrigger("scripted")
    c2 = fife.TriggerConditionSpec()
    c2.type = fife.SCRIPT
    c2.scriptHandler = "quest_done"
    scripted.addConditionSpec(c2)

    tm.update()
    assert cond.polls == 1  # only the opted-in trigger polls Python
    assert scripted.isTriggered() is True
    assert plain.isTriggered() is False
    model.deleteMap(m)


def test_named_action_handler_runs(shared_engine):
    model = shared_engine.getModel()
    m = model.createMap("named_action")
    tm = m.getTriggerManager()
    action = RecordingAction()
    tm.registerAction("on_near", action)

    trig = tm.createTrigger("named")
    spec = fife.TriggerConditionSpec()
    spec.type = fife.CELL_ENTER
    trig.addConditionSpec(spec)
    action_spec = fife.TriggerActionSpec()
    action_spec.handler = "on_near"
    trig.addActionSpec(action_spec)

    tm.recordEvent("named", fife.CELL_ENTER, "actor", fife.ModelCoordinate(0, 0, 0))
    tm.update()
    assert len(action.events) == 1
    model.deleteMap(m)


def test_extension_registers_callable_handler(shared_engine):
    model = shared_engine.getModel()
    m = model.createMap("extension")
    grid = model.getCellGrid("square")
    layer = m.createLayer("l", grid)
    layer.setWalkable(True)
    m.initializeCellCaches()
    player_obj = model.createObject("ext_player", "ns")
    guard_obj = model.createObject("ext_guard", "ns")
    layer.createInstance(player_obj, fife.ExactModelCoordinate(4, 0, 0), "player")
    layer.createInstance(guard_obj, fife.ExactModelCoordinate(5, 0, 0), "guard")

    calls = []
    triggers.bind(
        m, actions={"on_near": lambda event: calls.append(event.getTriggerName())}
    )
    builder = triggers.when_within(m, "player", "guard", 2.0, name="near")
    builder.then("on_near")

    m.getTriggerManager().recordEvent(
        "near", fife.CELL_ENTER, "player", fife.ModelCoordinate(0, 0, 0)
    )
    m.getTriggerManager().update()
    assert calls == ["near"]

    timer_calls = []
    triggers.after(m, 0, name="later").then(lambda event: timer_calls.append("timer"))
    m.getTriggerManager().update()
    m.getTriggerManager().update()
    assert timer_calls == ["timer"]

    triggers.unbind(m)
    model.deleteMap(m)


class ActorAction(fife.ITriggerAction):
    def __init__(self):
        super().__init__()
        self.entries = []

    def onTrigger(self, event):
        self.entries.append((event.getActorName(), event.getActor()))


def test_generational_ref_does_not_resolve_deleted_actor(shared_engine):
    model = shared_engine.getModel()
    m = model.createMap("generation")
    grid = model.getCellGrid("square")
    layer = m.createLayer("l", grid)
    layer.setWalkable(True)
    m.initializeCellCaches()
    obj = model.createObject("gen_obj", "ns")
    actor = layer.createInstance(obj, fife.ExactModelCoordinate(0, 0, 0), "actor")

    tm = m.getTriggerManager()
    trig = tm.createTrigger("delayed")
    spec = fife.TriggerConditionSpec()
    spec.type = fife.CELL_ENTER
    trig.addConditionSpec(spec)
    trig.setDelayMs(300)
    action = ActorAction()
    trig.setRuntimeAction(action)

    tm.recordEvent("delayed", fife.CELL_ENTER, "actor", fife.ModelCoordinate(0, 0, 0))
    tm.update()
    assert trig.getFireCount() == 0
    assert trig.isPending() is True

    layer.deleteInstance(actor)
    model.setTimeMultiplier(50.0)
    try:
        for _ in range(10):
            shared_engine.pump()
            time.sleep(0.01)
            if trig.getFireCount():
                break
    finally:
        model.setTimeMultiplier(1.0)

    assert len(action.entries) == 1
    assert action.entries[0][0] == "actor"  # immutable snapshot
    assert action.entries[0][1] is None  # no stale live reference
    model.deleteMap(m)


def test_trigger_manager_alias(shared_engine):
    assert fife.TriggerController is fife.TriggerManager
    model = shared_engine.getModel()
    m = model.createMap("m")
    tm = m.getTriggerManager()
    tc = m.getTriggerController()
    assert tm == tc  # SWIG creates distinct proxies for the same C++ object
    t = tm.createTrigger("a")
    assert t.getName() == "a"
    tm.deleteTrigger("a")
    assert tm.getTrigger("a") is None
    model.deleteMap(m)
