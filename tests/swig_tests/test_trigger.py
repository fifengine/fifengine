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
