# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

from fife import fife


def test_trigger_legacy_surface(engine_minimized):
    model = engine_minimized.getModel()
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


def test_trigger_manager_alias(engine_minimized):
    assert fife.TriggerController is fife.TriggerManager
    model = engine_minimized.getModel()
    m = model.createMap("m")
    tm = m.getTriggerManager()
    tc = m.getTriggerController()
    assert tm == tc  # SWIG creates distinct proxies for the same C++ object
    t = tm.createTrigger("a")
    assert tm.getTrigger("a").getName() == "a"
    tm.deleteTrigger("a")
    assert tm.getTrigger("a") is None
    model.deleteMap(m)
