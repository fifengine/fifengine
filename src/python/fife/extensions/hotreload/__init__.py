# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Hot-reload helpers for FIFE Python integrations.

This package provides mechanism only (no file watching, no module policy).
ScriptHost and deferred reload scheduling are built on top of these helpers.
"""

from .console import ConsoleCommandRegistry as ConsoleCommandRegistry
from .console import bind_key_filter as bind_key_filter
from .console import clear_console_commands as clear_console_commands
from .console import clear_key_filter as clear_key_filter
from .console import (
    get_default_console_command_registry as get_default_console_command_registry,
)
from .console import register_console_command as register_console_command
from .console import unregister_console_command as unregister_console_command
from .scripthost import ScriptHost as ScriptHost


def detach_director(obj):
    """Release a disowned director proxy for Python-side cleanup.

    Call only after C++ no longer holds a reference to *obj*.

    Hot reload needs a clear ownership contract for SWIG directors passed to
    C++: while C++ holds a reference, Python must keep the director alive
    (typically by storing it in a ``ScriptHost`` registry and disowning it via
    ``__disown__()`` / ``thisown = False`` before registration).  After C++ has
    been told to release/unregister that reference, this helper restores Python
    ownership so the proxy can be garbage-collected.

    The helper is intentionally narrow:
    - ``None`` is returned as ``None``.
    - Objects without a SWIG ``thisown`` attribute are returned unchanged.
    - If Python already owns the proxy (``thisown`` is True), it is a no-op.
    - If the proxy is disowned (``thisown`` is False), ownership is restored to
      Python.  **This is safe only when C++ no longer holds a reference.**

    Returns
    -------
    object or None
        The same object for convenient call-site use.
    """
    if obj is None:
        return None
    if not hasattr(obj, "thisown"):
        return obj
    if not obj.thisown:
        # Prefer SWIG's acquire() when present so the proxy's internal flags
        # stay consistent across SWIG versions.
        this = getattr(obj, "this", None)
        acquired = False
        if this is not None and hasattr(this, "acquire"):
            try:
                this.acquire()
                acquired = True
            except Exception:
                acquired = False
        if not acquired:
            try:
                obj.thisown = True
            except Exception:
                # Last-resort: leave object unchanged rather than crashing.
                return obj
    return obj
