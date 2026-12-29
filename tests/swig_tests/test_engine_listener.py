# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Engine change-listener callbacks.

``IEngineChangeListener`` is how applications (Unknown Horizons, see WP-08)
observe window size/mode/DPI changes.  ``onWindowResized`` exists in the C++
interface (``engine.h``) but must also be declared in the SWIG director
interface (``engine.i``), otherwise Python overrides are silently ignored.
"""

import contextlib

import pytest

from fife import fife

_WINDOWED = fife.WindowMode_Windowed


class _RecordingListener(fife.IEngineChangeListener):
    def __init__(self):
        super().__init__()
        self.resized = []
        self.modes = []

    def onWindowModeChanged(self, newmode):
        self.modes.append(newmode.windowMode)

    def onWindowResized(self, width, height):
        self.resized.append((width, height))

    def onDPIScaleChanged(self, scale):
        pass


@pytest.fixture(scope="module")
def engine(shared_engine):
    shared_engine.initializePumping()
    yield shared_engine
    with contextlib.suppress(Exception):
        shared_engine.finalizePumping()


def test_resize_notifies_listener(engine):
    listener = _RecordingListener()
    engine.addChangeListener(listener)
    window = engine.getWindow()
    original = (window.getWidthInPoints(), window.getHeightInPoints())
    try:
        window.setSize(900, 700)
        assert listener.resized, "onWindowResized was not called"
        assert listener.resized[-1] == (900, 700)
    finally:
        window.setSize(*original)
        engine.removeChangeListener(listener)


def test_mode_change_notifies_listener(engine):
    listener = _RecordingListener()
    engine.addChangeListener(listener)
    window = engine.getWindow()
    try:
        engine.toggleFullscreen()
        assert listener.modes, "onWindowModeChanged was not called"
        assert window.getFullscreenMode() != _WINDOWED
    finally:
        if window.getFullscreenMode() != _WINDOWED:
            engine.toggleFullscreen()
        engine.removeChangeListener(listener)


def test_resize_listener_self_remove_does_not_skip_others(engine):
    class SelfRemoving(fife.IEngineChangeListener):
        def __init__(self):
            super().__init__()
            self.calls = 0

        def onWindowModeChanged(self, newmode):
            pass

        def onWindowResized(self, width, height):
            self.calls += 1
            engine.removeChangeListener(self)

        def onDPIScaleChanged(self, scale):
            pass

    self_removing = SelfRemoving()
    trailing = _RecordingListener()
    engine.addChangeListener(self_removing)
    engine.addChangeListener(trailing)
    window = engine.getWindow()
    original = (window.getWidthInPoints(), window.getHeightInPoints())
    try:
        window.setSize(901, 701)
        assert self_removing.calls == 1
        assert trailing.resized, "trailing listener was skipped during self-removal"
        assert trailing.resized[-1] == (901, 701)

        window.setSize(902, 702)
        assert self_removing.calls == 1
        assert trailing.resized[-1] == (902, 702)
    finally:
        window.setSize(*original)
        engine.removeChangeListener(self_removing)
        engine.removeChangeListener(trailing)


def test_remove_all_change_listeners(engine):
    a = _RecordingListener()
    b = _RecordingListener()
    engine.addChangeListener(a)
    engine.addChangeListener(b)
    window = engine.getWindow()
    original = (window.getWidthInPoints(), window.getHeightInPoints())
    try:
        assert len(engine.getChangeListeners()) >= 2
        engine.removeAllChangeListeners()
        assert len(engine.getChangeListeners()) == 0
        window.setSize(903, 703)
        assert a.resized == []
        assert b.resized == []
    finally:
        window.setSize(*original)
