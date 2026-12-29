# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""In-game Python scripting console command handler for fife_test.

Pure-Python, testable handler that parses console commands and delegates
execution/reload to a ScriptHost on the main thread.

Note: this is a developer convenience, not a sandbox. The handler contains
Exception/SystemExit/KeyboardInterrupt at the boundary, but os._exit is
uncontainable.
"""

from __future__ import annotations

import io
import re
import sys
import threading
import traceback
from contextlib import redirect_stderr, redirect_stdout
from typing import Callable, NamedTuple

ScriptingResult = NamedTuple(
    "ScriptingResult",
    [("handled", bool), ("ok", bool), ("text", str)],
)

_MAX_OUTPUT_CHARS = 16 * 1024
_TRUNCATION_MARKER = "\n... [output truncated]"
_VALID_MODULE_NAME = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*(\.[A-Za-z_][A-Za-z0-9_]*)*$")


def _truncate(text: str, limit: int = _MAX_OUTPUT_CHARS) -> str:
    if len(text) <= limit:
        return text
    return text[:limit] + _TRUNCATION_MARKER


def _format_exception(err: BaseException) -> str:
    return "".join(traceback.format_exception(err)).rstrip()


def _safe_repr(value: object) -> str:
    try:
        return repr(value)
    except Exception as err:
        return f"<repr failed: {type(err).__name__}: {err}>"


class ConsoleScripting:
    """Parse and execute scripting console commands.

    Commands are executed on the main thread only. A persistent user namespace
    is layered under a refreshed curated namespace so user values persist across
    commands while curated bindings (engine/test state) stay fresh.
    """

    def __init__(
        self, host, namespace_provider: Callable[[], dict], *, main_thread_ident=None
    ):
        self._host = host
        self._namespace_provider = namespace_provider
        self._main_thread_ident = (
            threading.get_ident() if main_thread_ident is None else main_thread_ident
        )
        self._user_ns: dict = {}

    def handle(self, command: str) -> ScriptingResult:
        """Handle a console command line.

        Returns ScriptingResult(handled=False, ...) when the command is not a
        scripting command so the caller can fall through.
        """
        try:
            return self._handle_inner(command)
        except BaseException as err:
            # Boundary containment: never let scripting errors escape to the console.
            return ScriptingResult(True, False, _truncate(_format_exception(err)))

    def _handle_inner(self, command: str) -> ScriptingResult:
        if threading.get_ident() != self._main_thread_ident:
            return ScriptingResult(
                True,
                False,
                "Scripting commands must run on the main thread "
                f"(current={threading.get_ident()}, main={self._main_thread_ident}).",
            )

        if command is None:
            command = ""
        if not isinstance(command, str):
            command = str(command)

        stripped = command.strip()
        if not stripped:
            return ScriptingResult(False, False, "")

        parts = stripped.split(None, 1)
        name = parts[0].lower()
        arg = parts[1] if len(parts) > 1 else ""

        if name == "py":
            return self._handle_py(arg)
        if name == "pye":
            return self._handle_pye(arg)
        if name == "reloadmod":
            return self._handle_reloadmod(arg)

        return ScriptingResult(False, False, "")

    def _build_namespace(self) -> tuple[dict, dict]:
        curated = self._namespace_provider()
        if curated is None:
            curated = {}
        if not isinstance(curated, dict):
            curated = dict(curated)
        # Curated wins for curated keys; user keys remain otherwise.
        ns = {**self._user_ns, **curated}
        return ns, curated

    def _persist_user_namespace(self, ns: dict, curated: dict) -> None:
        # Persist non-curated keys/updated values; curated keys refresh next call.
        # Exclude __builtins__ which exec/eval may inject into the namespace.
        self._user_ns = {
            k: v for k, v in ns.items() if k not in curated and k != "__builtins__"
        }

    def _capture_exec(self, source: str, ns: dict):
        """Execute source in ns, capturing stdout/stderr.

        Returns (result_dict, captured_output).
        result_dict is either ScriptHost-style {"ok": True, "namespace": ns}
        or {"ok": False, "error": ..., "exception_type": ...}.
        """
        out = io.StringIO()
        err = io.StringIO()
        try:
            with redirect_stdout(out), redirect_stderr(err):
                result = self._host.execute(source, namespace=ns)
        except BaseException as exc:
            # ScriptHost.execute catches Exception but not SystemExit/KeyboardInterrupt.
            captured = out.getvalue() + err.getvalue()
            return (
                {
                    "ok": False,
                    "error": _format_exception(exc),
                    "exception_type": type(exc).__name__,
                },
                captured,
            )
        captured = out.getvalue() + err.getvalue()
        return result, captured

    def _handle_py(self, arg: str) -> ScriptingResult:
        source = arg
        if not source.strip():
            return ScriptingResult(True, False, "Usage: py <python code>")

        try:
            ns, curated = self._build_namespace()
        except BaseException as err:
            return ScriptingResult(True, False, _truncate(_format_exception(err)))

        result, captured = self._capture_exec(source, ns)
        if result.get("ok"):
            self._persist_user_namespace(ns, curated)
            text = _truncate(captured) if captured else ""
            return ScriptingResult(True, True, text)

        error_text = result.get("error", "Unknown error")
        if captured:
            error_text = captured + error_text
        return ScriptingResult(True, False, _truncate(error_text))

    def _handle_pye(self, arg: str) -> ScriptingResult:
        source = arg
        if not source.strip():
            return ScriptingResult(True, False, "Usage: pye <python expression>")

        try:
            ns, curated = self._build_namespace()
        except BaseException as err:
            return ScriptingResult(True, False, _truncate(_format_exception(err)))

        out = io.StringIO()
        errbuf = io.StringIO()
        try:
            with redirect_stdout(out), redirect_stderr(errbuf):
                try:
                    code = compile(source, "<console>", "eval")
                except SyntaxError:
                    # Fallback to exec (e.g. assignments).
                    result = self._host.execute(source, namespace=ns)
                    mode = "exec"
                    value = None
                else:
                    value = eval(code, ns, ns)
                    result = {"ok": True, "namespace": ns}
                    mode = "eval"
        except BaseException as exc:
            captured = out.getvalue() + errbuf.getvalue()
            error_text = _format_exception(exc)
            if captured:
                error_text = captured + error_text
            return ScriptingResult(True, False, _truncate(error_text))

        captured = out.getvalue() + errbuf.getvalue()

        if not result.get("ok"):
            error_text = result.get("error", "Unknown error")
            if captured:
                error_text = captured + error_text
            return ScriptingResult(True, False, _truncate(error_text))

        self._persist_user_namespace(ns, curated)

        if mode == "exec":
            text = _truncate(captured) if captured else ""
            return ScriptingResult(True, True, text)

        # eval mode: repr(result) unless None and no stdout
        if value is None and not captured:
            return ScriptingResult(True, True, "")

        if value is None:
            text = captured
        elif captured:
            sep = "" if captured.endswith("\n") else "\n"
            text = captured + sep + _safe_repr(value)
        else:
            text = _safe_repr(value)
        return ScriptingResult(True, True, _truncate(text))

    def _handle_reloadmod(self, arg: str) -> ScriptingResult:
        name = arg.strip()
        if not name:
            return ScriptingResult(True, False, "Usage: reloadmod <module.name>")

        # Validate dotted identifier (no whitespace, no slashes, no semicolons).
        if not _VALID_MODULE_NAME.match(name):
            return ScriptingResult(
                True,
                False,
                f"Invalid module name {name!r}. Expected a dotted Python identifier "
                "(e.g. mypackage.mymodule).",
            )

        try:
            result = self._host.reload_modules(name)
        except BaseException as err:
            return ScriptingResult(True, False, _truncate(_format_exception(err)))

        if not isinstance(result, dict):
            return ScriptingResult(
                True, False, f"reloadmod: unexpected result: {result!r}"
            )

        if result.get("ok"):
            module_file = None
            module_obj = sys.modules.get(name)
            if module_obj is not None:
                module_file = getattr(module_obj, "__file__", None)
            text = f"Reloaded module: {name}"
            if module_file:
                text += f"\n__file__: {module_file}"
            return ScriptingResult(True, True, _truncate(text))

        # Normalize failure text
        error = result.get("error") or "Unknown reload error"
        failed = result.get("failed")
        exc_type = result.get("exception_type")
        lines = [f"reloadmod failed for {name}:"]
        if failed:
            lines.append(f"failed: {failed}")
        if exc_type:
            lines.append(f"type: {exc_type}")
        lines.append(str(error))
        return ScriptingResult(True, False, _truncate("\n".join(lines)))
