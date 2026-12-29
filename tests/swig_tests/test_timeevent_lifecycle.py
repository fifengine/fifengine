# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import gc

from fife import fife


class _TickEvent(fife.TimeEvent):
    def __init__(self, period=0):
        fife.TimeEvent.__init__(self, period)
        self.count = 0

    def updateEvent(self, dt):
        self.count += 1


def test_dropped_timeevent_does_not_dangle_on_update(shared_engine):
    tm = shared_engine.getTimeManager()

    event = _TickEvent(0)
    tm.registerEvent(event)
    tm.update()  # confirm the event was live

    # Drop the only Python reference while TimeManager still holds the C++ pointer.
    del event
    gc.collect()

    # Before the fix this calls into a destroyed director object.
    for _ in range(5):
        tm.update()


def test_timeevent_can_register_new_event_during_update(shared_engine):
    tm = shared_engine.getTimeManager()
    seen = {"created": 0}

    class _Spawner(_TickEvent):
        def updateEvent(self, dt):
            _TickEvent.updateEvent(self, dt)
            if self.count == 1:
                child = _TickEvent(0)
                # Keep child alive on the instance so GC does not race the test.
                self.child = child
                seen["created"] += 1
                tm.registerEvent(child)

    spawner = _Spawner(0)
    tm.registerEvent(spawner)

    for _ in range(5):
        tm.update()

    tm.unregisterEvent(spawner)
    if hasattr(spawner, "child"):
        tm.unregisterEvent(spawner.child)

    assert seen["created"] == 1
    assert spawner.count >= 1
    assert spawner.child.count >= 1
