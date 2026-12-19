# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

from fife import fife


def test_bus_gain_and_fade(engine_minimized):
    soundmanager = engine_minimized.getSoundManager()
    soundmanager.init()

    bus = soundmanager.createBus("music")
    assert bus is not None
    bus.setGain(0.5)
    assert bus.getGain() == 0.5

    bus.fadeTo(0.0, 1.0)
    bus.update(500)
    assert abs(bus.getCurrentGain() - 0.25) < 0.01

    soundmanager.removeBus("music")
    assert soundmanager.getBus("music") is None
