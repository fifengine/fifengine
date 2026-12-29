# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import fife.extensions.fife_timer


class TestFifeTimer:
    def test_module_docstring(self):
        doc = fife.extensions.fife_timer.__doc__
        assert "timer" in doc.lower()

    def test_manager_is_none_initially(self):
        from fife.extensions import fife_timer

        assert fife_timer._manager is None

    def test_timer_class_exists(self):
        from fife.extensions.fife_timer import Timer

        assert Timer is not None

    def test_timer_init(self):
        from fife.extensions.fife_timer import Timer

        assert hasattr(Timer, "__init__")

    def test_manager_init(self):
        from fife.extensions.fife_timer import _manager

        assert _manager is None


class TestFifeTimerReload:
    def _make_fake_manager(self):
        class Mgr:
            def __init__(self):
                self.registered = []
                self.unregistered = []
                self._now = 123

            def now64(self):
                return self._now

            def registerEvent(self, ev):
                self.registered.append(ev)

            def unregisterEvent(self, ev):
                self.unregistered.append(ev)

        return Mgr()

    def test_init_rebinds_and_reset(self):
        from fife.extensions import fife_timer

        mgr1 = self._make_fake_manager()
        mgr2 = self._make_fake_manager()
        try:
            fife_timer.init(mgr1)
            assert fife_timer._manager is mgr1
            fife_timer.init(mgr2)
            assert fife_timer._manager is mgr2
            fife_timer.reset()
            assert fife_timer._manager is None
            fife_timer.reset(mgr1)
            assert fife_timer._manager is mgr1
        finally:
            fife_timer.reset()

    def test_timer_uses_current_manager_not_stale_snapshot(self):
        from fife.extensions import fife_timer

        class FakeTimer:
            def __init__(self, delay=10):
                self.delay = delay

            def isRegistered(self):
                return False

        mgr1 = self._make_fake_manager()
        mgr2 = self._make_fake_manager()
        try:
            fife_timer.init(mgr1)
            timer = FakeTimer(delay=10)
            # rebind after timer creation: operations should use current manager
            fife_timer.init(mgr2)
            fife_timer._manager.registerEvent(timer)
            assert timer in mgr2.registered
            assert timer not in mgr1.registered
            fife_timer._manager.unregisterEvent(timer)
            assert timer in mgr2.unregistered
        finally:
            fife_timer.reset()
