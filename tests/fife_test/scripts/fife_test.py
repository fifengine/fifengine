#!/usr/bin/env python
# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import time

from fife import fife
from fife.extensions import *  # noqa: F403
from fife.extensions import pychan
from fife.extensions.pychan.internal import get_manager
from fife.extensions.pychan.pychanbasicapplication import PychanApplicationBase

from . import test


class KeyFilter(fife.IKeyFilter):
    """
    This is the implementation of the fife.IKeyFilter class.

    Prevents any filtered keys from being consumed by fifechan.
    """

    def __init__(self, keys):
        fife.IKeyFilter.__init__(self)
        self._keys = keys

    def isFiltered(self, event):
        return event.getKey().getValue() in self._keys


class ApplicationListener(fife.IKeyListener, fife.ICommandListener, fife.ConsoleExecuter):
    """
    Listens for window commands, console commands and keyboard input.

    """

    def __init__(self, application, testmanager, dev_console=False):
        """
        Initializes all listeners and registers itself with the eventmanager.
        """
        self._application = application

        self._engine = self._application.engine
        self._eventmanager = self._engine.getEventManager()

        self._testmanager = testmanager
        self._dev_console = dev_console
        self._console_scripting = None
        if self._dev_console:
            from fife.extensions.hotreload.scripthost import ScriptHost
            from .console_scripting import ConsoleScripting

            self._console_scripting = ConsoleScripting(
                ScriptHost(), self._build_console_namespace
            )

        fife.IKeyListener.__init__(self)
        self._eventmanager.addKeyListener(self)

        fife.ICommandListener.__init__(self)
        self._eventmanager.addCommandListener(self)

        self._console = get_manager().getConsole()

        fife.ConsoleExecuter.__init__(self)
        self._console.setConsoleExecuter(self)

        keyfilter = KeyFilter([fife.Key.ESCAPE, fife.Key.F10, fife.Key.PRINTSCREEN])
        keyfilter.__disown__()

        self._eventmanager.setKeyFilter(keyfilter)

        self.quit = False

        # Init Pychan
        # Font families come from config/fonts.xml, which the engine loads
        # automatically from the VFS root at startup.
        pychan.manager.setDefaultFont("FreeSans")
        pychan.setupModalExecution(
            self._application.mainLoop, self._application.breakFromMainLoop
        )

    def keyPressed(self, event):
        """
        Processes any non game related keyboard input.
        """
        if event.isConsumed():
            return

        keyval = event.getKey().getValue()

        if keyval == fife.Key.ESCAPE:
            self.quit = True
            event.consume()
        elif keyval == fife.Key.F10:
            get_manager().getConsole().toggleShowHide()
            event.consume()
        elif keyval == fife.Key.PRINTSCREEN:
            self._engine.getRenderBackend().captureScreen(
                time.strftime("%Y%m%d_%H%M%S", time.localtime()) + ".png"
            )
            event.consume()

    def keyReleased(self, event):
        pass

    def onCommand(self, command):
        if command.getCommandType() == fife.CMD_QUIT_GAME:
            self.quit = True
            command.consume()

    def _build_console_namespace(self):
        """Return refreshed curated bindings for console scripting."""
        app = self._application
        running_test = self._testmanager.runningtest
        settings = getattr(app, "settings", None)
        if settings is None:
            settings = getattr(app, "_settings", None)
        ns = {
            "engine": self._engine,
            "app": app,
            "testmanager": self._testmanager,
            "settings": settings,
            "fife": fife,
            "pychan": pychan,
            "running_test": running_test,
        }
        if running_test is not None:
            for name in ("map", "_map"):
                value = getattr(running_test, name, None)
                if value is not None:
                    ns["map"] = value
                    break
            for name in ("camera", "_camera"):
                value = getattr(running_test, name, None)
                if value is not None:
                    ns["camera"] = value
                    break
            for name in ("layer", "_layer"):
                value = getattr(running_test, name, None)
                if value is not None:
                    ns["layer"] = value
                    break
        return ns

    def onConsoleCommand(self, command):
        if self._console_scripting is not None:
            result = self._console_scripting.handle(command)
            if result.handled:
                return result.text

        result = "==OK=="

        args = command.split(" ")
        cmd = []

        for arg in args:
            arg = arg.strip()
            if arg != "":
                cmd.append(arg)

        if cmd[0].lower() in ("quit", "exit"):
            self.quit = True
            self._testmanager.stopTest()
            result = "quitting."

        elif cmd[0].lower() in ("help", "h"):
            if len(cmd) == 2:
                found = False
                for test in self._testmanager.tests:
                    if test.getName().lower() == cmd[1].lower():
                        self._console.println(test.getHelp())
                        found = True
                        break
                if not found:
                    result = "No help available for: " + cmd[1]

            else:
                self._console.println(open("data/help/fife_test.txt").read())

        elif cmd[0].lower() in ("clear", "cls"):
            self._console.clear()

        elif cmd[0].lower() in ("list", "ls"):
            self._console.println("List of test modules:")
            for test in self._testmanager.tests:
                self._console.println(
                    "'" + test.getName() + "' - " + test.getDescription()
                )

        elif cmd[0].lower() in ("run", "r"):
            runtest = None

            if len(cmd) != 2:
                result = "Invalid number of arguments!"
                return result

            if self._testmanager.runningtest:
                result = (
                    self._testmanager.runningtest.getName()
                    + " is currently running.  Please stop the test before running another one!"
                )
                return result

            for test in self._testmanager.tests:
                if test.getName().lower() == cmd[1].lower():
                    runtest = test

            if runtest:
                self._console.println("Running test " + runtest.getName())
                self._testmanager.runTest(runtest)
                get_manager().getConsole().toggleShowHide()
            else:
                result = "Test " + cmd[1] + " was not found!"

        elif cmd[0].lower() in ("stop", "st"):
            if self._testmanager.runningtest:
                self._console.println("Stopping running test..")
                self._testmanager.stopTest()
            else:
                result = "Nothing is running!"

        elif cmd[0].lower() in ("reset", "rst"):
            if self._testmanager.runningtest:
                self._console.println(
                    "Resetting test " + self._testmanager.runningtest.getName() + "..."
                )
                self._testmanager.resetTest()
                get_manager().getConsole().toggleShowHide()
            else:
                result = "Nothing is running!"

        elif cmd[0].lower() in ("lsrunning", "lsrun", "running"):
            if self._testmanager.runningtest:
                self._console.println(
                    "Current running test: " + self._testmanager.runningtest.getName()
                )
            else:
                self._console.println("No test currently running.")
        else:
            if self._testmanager.runningtest:
                result = self._testmanager.runningtest.onConsoleCommand(cmd)
            else:
                result = cmd[0] + ": not found."

        return result

    def onToolsClick(self):
        print("No tools set up yet")


class FifeTestApplication(PychanApplicationBase):
    """
    The main application.  It inherits fife.extensions.ApplicationBase.

    Implements ApplicationBase._pump().
    """

    def __init__(self, TDS, run_test=None, max_frames=0, dev_console=False):
        super().__init__(TDS)
        self._settings = TDS
        self._run_test = run_test
        self._max_frames = max_frames
        self._pump_count = 0
        self._auto_started = False
        self._dev_console = dev_console

        # initialize TestManager and load all test plugins
        self._testmanager = test.TestManager(self.engine, self, self._settings)

    def createListener(self):
        """
        @note: This function had to be overloaded otherwise the default
        listener would have been created.

        Returns
        -------
        ApplicationListener
            The created application listener instance.
        """
        self._listener = ApplicationListener(self, self._testmanager, self._dev_console)
        return self._listener

    def requestQuit(self):
        """
        Sends the quit command to the application's listener.  We could set
        self.quitRequested to true also but this is a good example on how
        to build and dispatch a fife.Command.
        """
        cmd = fife.Command()
        cmd.setSource(None)
        cmd.setCommandType(fife.CMD_QUIT_GAME)
        self.engine.getEventManager().dispatchCommand(cmd)

    def _pump(self):
        self._pump_count += 1

        if not self._auto_started and self._run_test:
            self._auto_started = True
            for candidate in self.testmanager.tests:
                if candidate.getName().lower() == self._run_test.lower():
                    self.testmanager.runTest(candidate)
                    break
            else:
                print("Requested test not found:", self._run_test)
                self.requestQuit()

        if self._listener.quit:
            self.quit()
            return

        if self.testmanager.runningtest:
            self.testmanager.runningtest.pump()

        if self._max_frames > 0 and self._pump_count >= self._max_frames:
            # Give the running test a chance to report before exit.
            if self.testmanager.runningtest and hasattr(
                self.testmanager.runningtest, "finalize"
            ):
                try:
                    self.testmanager.runningtest.finalize()
                except Exception as err:
                    print("Test finalize error:", err)
            self.requestQuit()

    def _getLogManager(self):
        return self._log

    def _getTestManager(self):
        return self._testmanager

    logger = property(_getLogManager)
    testmanager = property(_getTestManager)
