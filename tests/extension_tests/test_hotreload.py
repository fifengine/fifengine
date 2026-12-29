# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import importlib.util
import sys
from pathlib import Path


def _load_scripthost():
    """Load ScriptHost without importing the fife SWIG package.

    Returns
    -------
    type
        The ScriptHost class.
    """
    try:
        from fife.extensions.hotreload.scripthost import ScriptHost

        return ScriptHost
    except Exception:
        root = Path(__file__).resolve().parents[2]
        module_path = root / "src/python/fife/extensions/hotreload/scripthost.py"
        spec = importlib.util.spec_from_file_location(
            "fife_extensions_hotreload_scripthost_test", module_path
        )
        module = importlib.util.module_from_spec(spec)
        assert spec.loader is not None
        sys.modules[spec.name] = module
        spec.loader.exec_module(module)
        return module.ScriptHost


ScriptHost = _load_scripthost()


class TestScriptHostOwnership:
    def test_own_returns_object_and_release_calls_callback_once(self):
        host = ScriptHost()
        events = []

        obj = object()
        got = host.own(
            obj, key="listener", release=lambda o: events.append(("release", o))
        )
        assert got is obj

        released = host.release("listener")
        assert released is True
        assert events == [("release", obj)]

        # second release is a no-op
        released_again = host.release("listener")
        assert released_again is False
        assert events == [("release", obj)]

    def test_own_replaces_key_and_releases_old_entry(self):
        host = ScriptHost()
        events = []
        old = object()
        new = object()
        host.own(old, key="k", release=lambda o: events.append(("old", o)))
        got = host.own(new, key="k", release=lambda o: events.append(("new", o)))

        assert got is new
        assert events == [("old", old)]
        assert host.release("k") is True
        assert events == [("old", old), ("new", new)]

    def test_release_accepts_object_identity(self):
        host = ScriptHost()
        events = []
        obj = object()
        host.own(obj, release=lambda o: events.append(o))

        assert host.release(obj) is True
        assert events == [obj]
        assert host.release(obj) is False

    def test_release_all_calls_callbacks_once_and_clears(self):
        host = ScriptHost()
        events = []
        a = object()
        b = object()
        host.own(a, key="a", release=lambda o: events.append(("a", o)))
        host.own(b, key="b", release=lambda o: events.append(("b", o)))

        host.release_all()

        assert ("a", a) in events
        assert ("b", b) in events
        assert len(events) == 2

        # cleared
        host.release_all()
        assert len(events) == 2


class TestScriptHostScheduling:
    def test_schedule_runs_only_on_explicit_process(self):
        host = ScriptHost()
        calls = []

        host.schedule(lambda value: calls.append(value), 42)
        assert calls == []

        results = host.process()
        assert calls == [42]
        assert isinstance(results, list)
        assert len(results) == 1
        assert results[0]["ok"] is True

    def test_process_captures_exception_and_continues(self):
        host = ScriptHost()
        calls = []

        def boom():
            raise ValueError("boom")

        host.schedule(boom)
        host.schedule(lambda: calls.append("after"))

        results = host.process()

        assert calls == ["after"]
        assert len(results) == 2
        assert results[0]["ok"] is False
        assert "boom" in results[0]["error"]
        assert results[0]["exception_type"] == "ValueError"
        assert results[1]["ok"] is True

    def test_process_captures_base_exception_and_continues(self):
        class MyBase(BaseException):
            pass

        host = ScriptHost()
        calls = []

        def boom():
            raise MyBase("stop")

        host.schedule(boom)
        host.schedule(lambda: calls.append("after"))

        results = host.process()

        assert calls == ["after"]
        assert len(results) == 2
        assert results[0]["ok"] is False
        assert "stop" in results[0]["error"]
        assert results[0]["exception_type"] == "MyBase"
        assert results[1]["ok"] is True


class TestScriptHostExecuteReload:
    def test_execute_captures_exception(self):
        host = ScriptHost()
        result = host.execute("raise RuntimeError('bad exec')", namespace={})
        assert result["ok"] is False
        assert "bad exec" in result["error"]
        assert result["exception_type"] == "RuntimeError"

    def test_execute_runs_code_in_namespace(self):
        host = ScriptHost()
        ns = {}
        result = host.execute("x = 1 + 1", namespace=ns)
        assert result["ok"] is True
        assert ns["x"] == 2

    def test_reload_modules_success_for_temp_module(self, tmp_path, monkeypatch):
        host = ScriptHost()
        mod_dir = tmp_path / "hotreload_tempmod"
        mod_dir.mkdir()
        mod_file = mod_dir / "mod.py"
        mod_file.write_text("VALUE = 1\n", encoding="utf-8")

        monkeypatch.syspath_prepend(str(tmp_path))
        mod_name = "hotreload_tempmod.mod"
        # ensure clean import state
        for name in list(sys.modules):
            if name == "hotreload_tempmod" or name.startswith("hotreload_tempmod."):
                del sys.modules[name]

        import importlib

        mod = importlib.import_module(mod_name)
        assert mod.VALUE == 1

        mod_file.write_text("VALUE = 2\n", encoding="utf-8")
        result = host.reload_modules(mod_name)

        assert result["ok"] is True
        assert mod_name in result["reloaded"]
        assert sys.modules[mod_name].VALUE == 2

    def test_reload_modules_returns_structured_error_on_bad_module(
        self, tmp_path, monkeypatch
    ):
        host = ScriptHost()
        mod_dir = tmp_path / "hotreload_badmod"
        mod_dir.mkdir()
        mod_file = mod_dir / "mod.py"
        mod_file.write_text("VALUE = 1\n", encoding="utf-8")

        monkeypatch.syspath_prepend(str(tmp_path))
        mod_name = "hotreload_badmod.mod"
        for name in list(sys.modules):
            if name == "hotreload_badmod" or name.startswith("hotreload_badmod."):
                del sys.modules[name]

        import importlib

        importlib.import_module(mod_name)
        mod_file.write_text("VALUE = (\n", encoding="utf-8")  # syntax error

        result = host.reload_modules(mod_name)

        assert result["ok"] is False
        assert mod_name in result["failed"]
        assert "error" in result
        assert "SyntaxError" in result["error"] or "syntax" in result["error"].lower()

    def test_reload_modules_refuses_swig_binding_modules(self):
        host = ScriptHost()
        result = host.reload_modules("fife.fife")
        assert result["ok"] is False
        assert (
            "fife.fife" in result.get("failed", [])
            or "refused" in result.get("error", "").lower()
        )

        result2 = host.reload_modules("fife.fifechan")
        assert result2["ok"] is False


def _load_console_registry():
    """Load ConsoleCommandRegistry without importing the fife SWIG package.

    Returns
    -------
    type
        The ConsoleCommandRegistry class.
    """
    try:
        from fife.extensions.hotreload.console import ConsoleCommandRegistry

        return ConsoleCommandRegistry
    except Exception:
        root = Path(__file__).resolve().parents[2]
        module_path = root / "src/python/fife/extensions/hotreload/console.py"
        spec = importlib.util.spec_from_file_location(
            "fife_extensions_hotreload_console_test", module_path
        )
        module = importlib.util.module_from_spec(spec)
        assert spec.loader is not None
        sys.modules[spec.name] = module
        spec.loader.exec_module(module)
        return module.ConsoleCommandRegistry


ConsoleCommandRegistry = _load_console_registry()


class TestConsoleCommandRegistry:
    def test_register_and_dispatch_command(self):
        reg = ConsoleCommandRegistry()
        calls = []
        reg.register_console_command(
            "reload", lambda arg: calls.append(arg) or "reloaded:" + arg
        )

        result = reg.dispatch("reload ui")
        assert result == "reloaded:ui"
        assert calls == ["ui"]

    def test_dispatch_unknown_command_returns_error_string(self):
        reg = ConsoleCommandRegistry()
        result = reg.dispatch("nope")
        assert "unknown" in result.lower() or "nope" in result.lower()

    def test_unregister_console_command(self):
        reg = ConsoleCommandRegistry()
        reg.register_console_command("ping", lambda arg: "pong")
        assert reg.unregister_console_command("ping") is True
        assert reg.unregister_console_command("ping") is False
        result = reg.dispatch("ping")
        assert "unknown" in result.lower() or "ping" in result.lower()

    def test_clear_console_commands(self):
        reg = ConsoleCommandRegistry()
        reg.register_console_command("a", lambda arg: "a")
        reg.register_console_command("b", lambda arg: "b")
        reg.clear_console_commands()
        assert "unknown" in reg.dispatch("a").lower()
        assert "unknown" in reg.dispatch("b").lower()

    def test_register_replaces_existing_command(self):
        reg = ConsoleCommandRegistry()
        reg.register_console_command("cmd", lambda arg: "old")
        reg.register_console_command("cmd", lambda arg: "new")
        assert reg.dispatch("cmd") == "new"

    def test_dispatch_empty_command(self):
        reg = ConsoleCommandRegistry()
        result = reg.dispatch("")
        assert isinstance(result, str)

    def test_dispatch_exception_is_captured(self):
        reg = ConsoleCommandRegistry()

        def boom(arg):
            raise RuntimeError("boom")

        reg.register_console_command("boom", boom)
        result = reg.dispatch("boom now")
        assert "boom" in result.lower() or "error" in result.lower()


class TestScriptHostReentrancy:
    def test_process_rejects_nested_call(self):
        host = ScriptHost()
        inner = {}

        def nested():
            inner["result"] = host.process()
            return "outer"

        host.schedule(nested)
        results = host.process()

        assert results[0]["ok"] is True
        assert results[0]["value"] == "outer"
        # nested process() must be rejected, not re-enter
        assert inner["result"] is not None
        # it should indicate rejection - either an error result or an empty/guard result
        # Accept either a structured error dict-list or a list with ok False
        if isinstance(inner["result"], list):
            assert len(inner["result"]) >= 1
            assert inner["result"][0]["ok"] is False
            assert (
                "reent" in str(inner["result"][0].get("error", "")).lower()
                or "nested" in str(inner["result"][0].get("error", "")).lower()
                or "process" in str(inner["result"][0].get("error", "")).lower()
            )
        else:
            # should not happen, but fail clearly
            raise AssertionError("nested process() should return structured result")

    def test_process_flag_resets_after_exception(self):
        host = ScriptHost()

        def boom():
            raise ValueError("boom")

        host.schedule(boom)
        results = host.process()
        assert results[0]["ok"] is False

        # must be usable after exception
        calls = []
        host.schedule(lambda: calls.append(1))
        results2 = host.process()
        assert calls == [1]
        assert results2[0]["ok"] is True


class TestKeyFilterHelper:
    def test_bind_key_filter_keeps_ref_and_clears(self):
        try:
            from fife.extensions.hotreload.console import bind_key_filter
        except Exception:
            root = Path(__file__).resolve().parents[2]
            module_path = root / "src/python/fife/extensions/hotreload/console.py"
            spec = importlib.util.spec_from_file_location(
                "fife_extensions_hotreload_console_test_kf", module_path
            )
            module = importlib.util.module_from_spec(spec)
            assert spec.loader is not None
            sys.modules[spec.name] = module
            spec.loader.exec_module(module)
            bind_key_filter = module.bind_key_filter

        class FakeEventManager:
            def __init__(self):
                self.key_filter = "sentinel"

            def setKeyFilter(self, f):
                self.key_filter = f

            def getKeyFilter(self):
                return self.key_filter

        host = ScriptHost()
        em = FakeEventManager()
        filt = object()

        got = bind_key_filter(em, filt, host=host, key="kf")
        assert got is filt
        assert em.getKeyFilter() is filt
        # host should be keeping it alive
        assert host.release("kf") is True
        # release callback should have cleared filter
        assert em.getKeyFilter() is None

    def test_clear_key_filter_without_host(self):
        try:
            from fife.extensions.hotreload.console import (
                bind_key_filter,
                clear_key_filter,
            )
        except Exception:
            root = Path(__file__).resolve().parents[2]
            module_path = root / "src/python/fife/extensions/hotreload/console.py"
            spec = importlib.util.spec_from_file_location(
                "fife_extensions_hotreload_console_test_kf2", module_path
            )
            module = importlib.util.module_from_spec(spec)
            assert spec.loader is not None
            sys.modules[spec.name] = module
            spec.loader.exec_module(module)
            bind_key_filter = module.bind_key_filter
            clear_key_filter = module.clear_key_filter

        class FakeEventManager:
            def __init__(self):
                self.key_filter = None

            def setKeyFilter(self, f):
                self.key_filter = f

            def getKeyFilter(self):
                return self.key_filter

        em = FakeEventManager()
        filt = object()
        bind_key_filter(em, filt)
        assert em.getKeyFilter() is filt
        clear_key_filter(em)
        assert em.getKeyFilter() is None
