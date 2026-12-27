# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""ScriptHost: small, dependency-free reload/orchestration helper.

This module provides mechanism only. It does not watch files, select modules,
or implement game/editor policy. It helps Python integrations keep strong
references to C++-registered director objects, schedule work to an explicit
pump boundary, execute source safely, and reload pure-Python modules.
"""

from __future__ import annotations

import contextlib
import importlib
import os
import sys
import traceback
from collections import deque

_SWIG_BINDING_MODULES = frozenset(
    {
        "fife.fife",
        "fife.fifechan",
        "fife._fife",
        "fife._fifechan",
        "_fife",
        "_fifechan",
        "_fife_swig",
        "_fifechan_swig",
    }
)


class ScriptHost:
    """Owns director refs and runs deferred/reload work at a safe boundary."""

    def __init__(self):
        self._owners_by_key = {}
        self._owners_by_id = {}
        self._queue = deque()
        self._processing = False

    def own(self, obj, *, key=None, release=None):
        """Keep a strong reference to *obj* until released.

        Parameters
        ----------
        obj : object
            Object to keep alive (typically a SWIG director registered with C++).
        key : hashable, optional
            Stable key for later release. If omitted, identity is used.
        release : callable, optional
            Callback called as ``release(obj)`` when this ownership is released.

        Returns
        -------
        object
            The same *obj* for convenient use at call sites.
        """
        entry = {"obj": obj, "release": release, "key": key}
        if key is not None:
            old = self._owners_by_key.get(key)
            if old is not None and old["obj"] is not obj:
                # Replacing a keyed owner: release the old entry best-effort so
                # C++ registrations/listener refs are not leaked silently.
                self._owners_by_key.pop(key, None)
                self._owners_by_id.pop(id(old["obj"]), None)
                callback = old.get("release")
                if callback is not None:
                    with contextlib.suppress(Exception):
                        callback(old["obj"])
            elif old is not None:
                # Same object, same key: drop stale id mapping before replacing.
                self._owners_by_id.pop(id(old["obj"]), None)
            self._owners_by_key[key] = entry
        self._owners_by_id[id(obj)] = entry
        return obj

    def release(self, key_or_obj):
        """Release one owned object by key or object identity.

        Returns
        -------
        bool
            True if an owned entry was found and released, False otherwise.
        """
        entry = None
        if key_or_obj in self._owners_by_key:
            entry = self._owners_by_key.pop(key_or_obj)
            self._owners_by_id.pop(id(entry["obj"]), None)
        else:
            entry = self._owners_by_id.pop(id(key_or_obj), None)
            if entry is not None:
                key = entry.get("key")
                if key is not None:
                    # only remove if it maps to this same entry
                    current = self._owners_by_key.get(key)
                    if current is entry:
                        self._owners_by_key.pop(key, None)

        if entry is None:
            return False

        callback = entry.get("release")
        if callback is not None:
            # Cleanup should continue; caller can use release_all/process for
            # structured reporting when needed.
            with contextlib.suppress(Exception):
                callback(entry["obj"])
        return True

    def release_all(self):
        """Release all owned objects.

        Release callbacks are called best-effort; errors are swallowed so cleanup
        continues for remaining objects.
        """
        entries = list(self._owners_by_id.values())
        self._owners_by_key.clear()
        self._owners_by_id.clear()

        seen = set()
        for entry in entries:
            ident = id(entry["obj"])
            if ident in seen:
                continue
            seen.add(ident)
            callback = entry.get("release")
            if callback is None:
                continue
            try:
                callback(entry["obj"])
            except Exception:
                # Continue releasing remaining entries.
                continue

    def schedule(self, fn, *args, **kwargs):
        """Queue a callable to run at the next explicit process() boundary."""
        self._queue.append((fn, args, kwargs))

    def process(self):
        """Run queued callables.

        Never raises; each item produces a structured result dict.
        Nested process() calls are rejected to prevent re-entrant reload/pump work.

        Returns
        -------
        list[dict]
            One result dict per processed callable (or one error dict when nested).
        """
        if self._processing:
            return [
                {
                    "ok": False,
                    "error": "nested ScriptHost.process() is not allowed",
                    "exception_type": "RuntimeError",
                }
            ]
        self._processing = True
        results = []
        try:
            while self._queue:
                fn, args, kwargs = self._queue.popleft()
                try:
                    value = fn(*args, **kwargs)
                    results.append({"ok": True, "value": value})
                except BaseException as err:
                    results.append(
                        {
                            "ok": False,
                            "error": "".join(traceback.format_exception(err)).rstrip(),
                            "exception_type": type(err).__name__,
                        }
                    )
        finally:
            self._processing = False
        return results

    def execute(self, source, namespace=None):
        """Execute Python source in *namespace* and capture errors.

        Returns
        -------
        dict
            Result dict with ``ok`` and either ``namespace`` or error details.
        """
        ns = {} if namespace is None else namespace
        try:
            exec(source, ns, ns)
            return {"ok": True, "namespace": ns}
        except Exception as err:
            return {
                "ok": False,
                "error": "".join(traceback.format_exception(err)).rstrip(),
                "exception_type": type(err).__name__,
            }

    def reload_modules(self, *modules):
        """Reload pure-Python modules in order.

        SWIG binding modules are refused. Errors are captured and returned as
        structured data; this method does not raise for reload failures.

        Returns
        -------
        dict
            Result dict with ``ok``, ``reloaded``, and ``failed`` information.
        """
        names = []
        for module in modules:
            if isinstance(module, str):
                names.append(module)
            else:
                name = getattr(module, "__name__", None)
                if not name:
                    return {
                        "ok": False,
                        "reloaded": [],
                        "failed": [repr(module)],
                        "error": f"Cannot determine module name for {module!r}",
                        "exception_type": "ValueError",
                    }
                names.append(name)

        reloaded = []
        for name in names:
            if name in _SWIG_BINDING_MODULES:
                return {
                    "ok": False,
                    "reloaded": reloaded,
                    "failed": [name],
                    "error": f"Refusing to reload SWIG binding module: {name}",
                    "exception_type": "ValueError",
                }

            try:
                module_obj = sys.modules.get(name)
                if module_obj is None:
                    module_obj = importlib.import_module(name)
                # Hot reload must pick up changed source files. Remove a stale
                # bytecode cache when present so reload does not reuse it.
                cached = getattr(module_obj, "__cached__", None)
                source = getattr(module_obj, "__file__", None)
                if cached and source and source.endswith(".py"):
                    with contextlib.suppress(OSError):
                        os.remove(cached)
                importlib.invalidate_caches()
                module_obj = importlib.reload(module_obj)
                reloaded.append(name)
            except Exception as err:
                return {
                    "ok": False,
                    "reloaded": reloaded,
                    "failed": [name],
                    "error": "".join(traceback.format_exception(err)).rstrip(),
                    "exception_type": type(err).__name__,
                }

        return {"ok": True, "reloaded": reloaded, "failed": []}
