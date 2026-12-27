#!/usr/bin/env python
# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Real-renderbackend Python integration test for live in-process hot reload.

Runs inside the normal fife_test application loop (real engine pump/render).
It reloads a Python module from disk during frames, exercises ScriptHost
execution/scheduling/error containment, and exercises the real console
scripting command path (py/pye/reloadmod) owned by the listener.
Auto-quits with pass/fail.
"""

import os
import sys
import tempfile

import scripts.test as test
from fife import fife
from fife.extensions.hotreload.scripthost import ScriptHost


class HotReloadTest(test.Test):
    def create(self, engine, application):
        self._engine = engine
        self._application = application
        self._running = False
        self._map = None
        self._camera = None
        self._layer = None
        self._frame = 0
        self._tmpdir = None
        self._module_name = "hotreload_testmod_live"
        self._module = None
        self._host = None
        self._scheduled = []
        self._errors = []
        self._done = False
        self._ok = False

    def run(self):
        self._running = True
        self._setup_world()
        self._setup_module()
        self._host = ScriptHost()

    def _setup_world(self):
        # Real map/camera gives the real renderbackend something to draw.
        model = self._engine.getModel()
        self._map = model.createMap("hotreload_test_map")
        grid = model.getCellGrid("square")
        self._layer = self._map.createLayer("ground", grid)

        backend = self._engine.getRenderBackend()
        self._camera = self._map.addCamera(
            "hotreload_cam",
            fife.Rect(0, 0, backend.getWidth(), backend.getHeight()),
        )
        self._camera.setCellImageDimensions(64, 32)
        self._camera.setRotation(35.264)
        self._camera.setTilt(45)
        self._camera.setLocation(fife.Location(self._layer))

    def _setup_module(self):
        self._tmpdir = tempfile.TemporaryDirectory()
        mod_path = os.path.join(self._tmpdir.name, self._module_name + ".py")
        # Size-changing writes matter for reload/cache invalidation proof.
        with open(mod_path, "w", encoding="utf-8") as fh:
            fh.write("VALUE = 1\n")
        if self._tmpdir.name not in sys.path:
            sys.path.insert(0, self._tmpdir.name)
        self._module = __import__(self._module_name)

    def _write_module(self, value):
        mod_path = os.path.join(self._tmpdir.name, self._module_name + ".py")
        # Pad to make the on-disk size change across rewrites (bounded).
        pad = "#" * (int(value) * 64)
        with open(mod_path, "w", encoding="utf-8") as fh:
            fh.write("VALUE = %s\n%s\n" % (value, pad))

    def _console(self, command):
        """Call the real listener console command callback."""
        listener = self._application._listener
        return listener.onConsoleCommand(command)

    def _assert_console_scripting_wired(self):
        listener = getattr(self._application, "_listener", None)
        assert listener is not None, "application listener missing"
        assert getattr(listener, "_console_scripting", None) is not None, (
            "console scripting not wired; run with --dev-console"
        )

    def pump(self):
        if not self._running or self._done:
            return

        self._frame += 1
        try:
            self._step(self._frame)
        except Exception as err:
            self._errors.append("frame %s: %r" % (self._frame, err))
            self._finish(False)

    def _step(self, frame):
        # Frame 1: baseline before reload and confirm real console wiring.
        if frame == 1:
            assert self._module.VALUE == 1
            self._assert_console_scripting_wired()

        # Frame 2: change module on disk and reload in-process during render loop.
        # (Direct ScriptHost call kept as baseline coverage alongside console-path proof.)
        elif frame == 2:
            self._write_module(2222)
            result = self._host.reload_modules(self._module_name)
            assert result["ok"] is True
            assert result["reloaded"] == [self._module_name]
            assert self._module.VALUE == 2222

        # Frame 3: real console command path sets/reads state (persistence).
        elif frame == 3:
            out = self._console("py console_value = 321")
            # py returns captured output or empty string on success.
            assert not str(out).startswith("Traceback"), out
            out2 = self._console("pye console_value")
            assert str(out2).strip() == "321", out2
            # Persistence across calls: new command sees previous value.
            out3 = self._console("py console_value = console_value + 1")
            assert not str(out3).startswith("Traceback"), out3
            out4 = self._console("pye console_value")
            assert str(out4).strip() == "322", out4

        # Frame 4: reload temp module via console reloadmod command path (live).
        elif frame == 4:
            self._write_module(333333)
            out = self._console("reloadmod " + self._module_name)
            assert "Reloaded module:" in str(out), out
            assert self._module_name in str(out), out
            assert self._module.VALUE == 333333
            # Console can observe reloaded module value.
            out2 = self._console(
                "pye __import__('%s').VALUE" % (self._module_name,)
            )
            assert str(out2).strip() == "333333", out2

        # Frame 5: bad command is contained; next command succeeds.
        elif frame == 5:
            bad = self._console("py 1/0")
            assert "ZeroDivisionError" in str(bad), bad
            # Recovery: next command works and prior state persists.
            recovered = self._console("pye console_value")
            assert str(recovered).strip() == "322", recovered
            good = self._console("py recovered = 'ok'")
            assert not str(good).startswith("Traceback"), good
            good2 = self._console("pye recovered")
            assert str(good2).strip() == "'ok'", good2

        # Frame 6: schedule/process on pump boundary (ScriptHost path).
        elif frame == 6:
            self._host.schedule(lambda: self._scheduled.append("tick"))
            ran = self._host.process()
            assert len(ran) == 1
            assert ran[0]["ok"] is True
            assert self._scheduled == ["tick"]

        # Frame 7: second reload via console proves repeated live reload works.
        elif frame == 7:
            self._write_module(5555)
            out = self._console("reloadmod " + self._module_name)
            assert "Reloaded module:" in str(out), out
            assert self._module.VALUE == 5555
            # App still pumping/rendering after all console/script activity.
            self._finish(True)

    def _finish(self, ok):
        self._done = True
        self._ok = ok and not self._errors
        if self._ok:
            print("HOTRELOAD_TEST_PASS")
            # Auto-quit when used as an integration test loop.
            self._application.requestQuit()
            return

        for err in self._errors:
            print("HOTRELOAD_TEST_ERROR:", err)
        print("HOTRELOAD_TEST_FAIL")
        # Nonzero exit on failure (including mid-run failures).
        raise SystemExit(1)

    def finalize(self):
        if not getattr(self, "_ok", False):
            raise SystemExit(1)

    def stop(self):
        self._running = False

    def destroy(self):
        self._host = None
        self._module = None
        if self._module_name in sys.modules:
            del sys.modules[self._module_name]
        if self._tmpdir is not None:
            try:
                # tmpdir may not be on sys.path anymore; be defensive.
                if self._tmpdir.name in sys.path:
                    sys.path.remove(self._tmpdir.name)
            except ValueError:
                pass
            self._tmpdir.cleanup()
            self._tmpdir = None

        self._camera = None
        self._layer = None
        if self._map is not None:
            # model owns map lifetime in this harness; drop reference.
            self._map = None

    def isRunning(self):
        return self._running

    def getName(self):
        return "HotReloadTest"

    def getAuthor(self):
        return "fifengine contributors"

    def getDescription(self):
        return "Live in-process Python hot reload/render loop on a real renderbackend."

    def getHelp(self):
        return "run HotReloadTest (or --run-test HotReloadTest --max-frames 120)"
