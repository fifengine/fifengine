# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

from fife import fife


def test_trigger_legacy_surface(shared_engine):
    model = shared_engine.getModel()
    m = model.createMap("tmap")
    grid = model.getCellGrid("square")
    layer = m.createLayer("l", grid)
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
    tm.recordEvent("correlated", fife.CELL_ENTER, "actor_a", fife.ModelCoordinate(0, 0, 0))
    tm.recordEvent("correlated", fife.CELL_EXIT, "actor_b", fife.ModelCoordinate(1, 0, 0))
    tm.update()
    assert trig.isTriggered() is False

    # The same actor satisfying both event conditions does activate it.
    tm.recordEvent("correlated", fife.CELL_ENTER, "actor_a", fife.ModelCoordinate(0, 0, 0))
    tm.recordEvent("correlated", fife.CELL_EXIT, "actor_a", fife.ModelCoordinate(1, 0, 0))
    tm.update()
    assert trig.isTriggered() is True
    model.deleteMap(m)


def test_trigger_manager_alias(shared_engine):
    assert fife.TriggerController is fife.TriggerManager
    model = shared_engine.getModel()
    m = model.createMap("m")
    tm = m.getTriggerManager()
    tc = m.getTriggerController()
    assert tm == tc  # SWIG creates distinct proxies for the same C++ object
    t = tm.createTrigger("a")
    assert tm.getTrigger("a").getName() == "a"
    tm.deleteTrigger("a")
    assert tm.getTrigger("a") is None
    model.deleteMap(m)
