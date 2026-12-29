# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import contextlib

import pytest

from fife import fife


class _RecorderExec(fife.ConsoleExecuter):
    def __init__(self):
        super().__init__()
        self.commands = []
        self.tools_clicks = 0

    def onToolsClick(self):
        self.tools_clicks += 1

    def onConsoleCommand(self, command):
        self.commands.append(command)
        return "ok:" + command


class _RaisingExec(fife.ConsoleExecuter):
    def __init__(self):
        super().__init__()
        self.commands = 0

    def onToolsClick(self):
        pass

    def onConsoleCommand(self, command):
        self.commands += 1
        raise RuntimeError("boom from executer")


@pytest.fixture(scope="module")
def console_env():
    """A module-scoped engine with a FifechanManager/Console.

    Yields
    ------
    tuple
        ``(engine, gui_manager, console)`` for console reload tests.
    """
    engine = fife.Engine()
    settings = engine.getSettings()
    if hasattr(settings, "setRenderBackend"):
        settings.setRenderBackend("SDL")
    if hasattr(settings, "setDefaultFontPath"):
        settings.setDefaultFontPath("../data/FreeMono.ttf")
    if hasattr(settings, "setDefaultFontGlyphs"):
        settings.setDefaultFontGlyphs(
            " abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
            + ".,!?-+/:();%`'*#=[]"
        )
    if hasattr(settings, "setScreenWidth"):
        settings.setScreenWidth(1)
    if hasattr(settings, "setScreenHeight"):
        settings.setScreenHeight(1)
    if hasattr(settings, "setDefaultFontSize"):
        settings.setDefaultFontSize(12)
    engine.init()

    gm = fife.FifechanManager()
    gm.thisown = 0
    engine.setGuiManager(gm)
    gm.init(
        engine.getRenderBackend().getName(),
        engine.getRenderBackend().getScreenWidth(),
        engine.getRenderBackend().getScreenHeight(),
    )
    gm.setCursor(engine.getCursor())
    engine.getEventManager().addSdlEventListener(gm)

    console = gm.getConsole()
    assert console is not None
    yield engine, gm, console

    with contextlib.suppress(Exception):
        engine.destroy()


def test_console_executer_get_set_replace_and_detach(console_env):
    _, _, console = console_env
    first = _RecorderExec()
    console.setConsoleExecuter(first)
    assert console.getConsoleExecuter() is first

    console.execute("hello")
    assert first.commands == ["hello"]

    # Replacing with None detaches: no callback, no crash.
    console.setConsoleExecuter(None)
    assert console.getConsoleExecuter() is None
    console.execute("after-none")
    assert first.commands == ["hello"]

    # removeConsoleExecuter() is also safe when already detached.
    console.removeConsoleExecuter()
    assert console.getConsoleExecuter() is None
    console.execute("after-remove")
    assert first.commands == ["hello"]

    # Can attach a new executer after detach.
    second = _RecorderExec()
    console.setConsoleExecuter(second)
    assert console.getConsoleExecuter() is second
    console.execute("again")
    assert second.commands == ["again"]
    assert first.commands == ["hello"]

    console.removeConsoleExecuter()


def test_console_executer_exception_is_contained(console_env):
    _, _, console = console_env
    raising = _RaisingExec()
    console.setConsoleExecuter(raising)

    # Must not propagate to caller (would abort pump).
    console.execute("boom")
    assert raising.commands == 1

    # Console remains usable after a failing command.
    good = _RecorderExec()
    console.setConsoleExecuter(good)
    console.execute("ok")
    assert good.commands == ["ok"]

    console.removeConsoleExecuter()
