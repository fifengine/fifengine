# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Console command registry helpers for hot reload/dev tooling.

Provides a small Python-side command registry that can route console commands
through one stable ConsoleExecuter. This avoids replacing the ConsoleExecuter
object on every reload and keeps command registration policy in Python.
"""

from __future__ import annotations

import contextlib
import traceback


class ConsoleCommandRegistry:
    """Dispatch named console commands to registered callables.

    Commands are registered by name. ``dispatch()`` parses the first token as
    the command name and passes the remainder (string, possibly empty) to the
    handler.
    """

    def __init__(self):
        self._commands = {}
        self._executer = None

    @property
    def executer(self):
        """The stable ConsoleExecuter, if one was created."""
        return self._executer

    def register_console_command(self, name, fn):
        """Register *fn* as handler for *name*. Replaces existing handler.

        Returns
        -------
        callable
            The registered handler.

        Raises
        ------
        ValueError
            If *name* is not a non-empty string.
        """
        if not isinstance(name, str) or not name:
            raise ValueError("command name must be a non-empty string")
        self._commands[name] = fn
        return fn

    def unregister_console_command(self, name):
        """Remove handler for *name*.

        Returns
        -------
        bool
            True if a handler existed and was removed.
        """
        return self._commands.pop(name, None) is not None

    def clear_console_commands(self):
        """Remove all registered command handlers."""
        self._commands.clear()

    def dispatch(self, command_line):
        """Dispatch a raw console command line.

        Returns
        -------
        str
            The command response string.
        """
        if command_line is None:
            command_line = ""
        if not isinstance(command_line, str):
            command_line = str(command_line)
        line = command_line.strip()
        if not line:
            return ""
        parts = line.split(None, 1)
        name = parts[0]
        arg = parts[1] if len(parts) > 1 else ""
        handler = self._commands.get(name)
        if handler is None:
            return f"Unknown command: {name}"
        try:
            result = handler(arg)
        except BaseException as err:
            # Console should remain usable after handler errors.
            tb = "".join(traceback.format_exception(err)).rstrip()
            return f"Error: {tb}"
        if result is None:
            return ""
        return str(result)

    def create_executer(self, on_tools_click=None):
        """Create (or return) a stable FIFE ConsoleExecuter for this registry.

        The executer delegates onConsoleCommand() to ``dispatch()``. It is kept
        on the registry so callers can retain a single stable object across
        reloads.

        Returns
        -------
        fife.ConsoleExecuter
            The stable executer instance.
        """
        if self._executer is not None:
            return self._executer

        from fife import fife as _fife

        registry = self

        class _RegistryExecuter(_fife.ConsoleExecuter):
            def __init__(self):
                _fife.ConsoleExecuter.__init__(self)
                self._on_tools_click = on_tools_click

            def onToolsClick(self):
                callback = self._on_tools_click
                if callback is None:
                    return
                try:
                    callback()
                except Exception:
                    # Keep console alive; tool-click errors are non-fatal.
                    return

            def onConsoleCommand(self, command):
                return registry.dispatch(command)

        self._executer = _RegistryExecuter()
        # keep reference on fife module side? not needed - python owns it
        return self._executer

    def attach(self, console, on_tools_click=None):
        """Install this registry's stable executer on *console*.

        Returns
        -------
        fife.ConsoleExecuter
            The stable executer instance.
        """
        executer = self.create_executer(on_tools_click=on_tools_click)
        console.setConsoleExecuter(executer)
        return executer


_default_registry = ConsoleCommandRegistry()


def register_console_command(name, fn):
    """Register command on the default console command registry.

    Returns
    -------
    callable
        The registered handler.
    """
    return _default_registry.register_console_command(name, fn)


def unregister_console_command(name):
    """Unregister command from the default console command registry.

    Returns
    -------
    bool
        True if a handler existed and was removed.
    """
    return _default_registry.unregister_console_command(name)


def clear_console_commands():
    """Clear the default console command registry."""
    _default_registry.clear_console_commands()


def get_default_console_command_registry():
    """Return the module-default ConsoleCommandRegistry.

    Returns
    -------
    ConsoleCommandRegistry
        The shared default registry.
    """
    return _default_registry


def bind_key_filter(event_manager, key_filter, host=None, key="__key_filter__"):
    """Set a key filter and optionally keep it alive on a ScriptHost.

    When *host* is provided, the filter is owned under *key* and its release
    callback clears the event manager's key filter. This prevents Python from
    garbage-collecting a disowned director filter while C++ still uses it.

    Returns
    -------
    object
        The key filter that was installed.
    """
    if host is not None:
        # release callback clears the installed filter
        def _release(_obj):
            with contextlib.suppress(Exception):
                event_manager.setKeyFilter(None)

        host.own(key_filter, key=key, release=_release)
    event_manager.setKeyFilter(key_filter)
    return key_filter


def clear_key_filter(event_manager, host=None, key="__key_filter__"):
    """Clear key filter and release host-owned reference if present."""
    with contextlib.suppress(Exception):
        event_manager.setKeyFilter(None)
    if host is not None:
        host.release(key)
