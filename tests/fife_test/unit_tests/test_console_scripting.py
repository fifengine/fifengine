# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import importlib
import importlib.util
import sys
import threading
from pathlib import Path


def _repo_root():
    return Path(__file__).resolve().parents[3]


def _load_scripthost():
    try:
        from fife.extensions.hotreload.scripthost import ScriptHost

        return ScriptHost
    except Exception:
        root = _repo_root()
        module_path = root / "src/python/fife/extensions/hotreload/scripthost.py"
        spec = importlib.util.spec_from_file_location(
            "fife_extensions_hotreload_scripthost_test", module_path
        )
        module = importlib.util.module_from_spec(spec)
        assert spec.loader is not None
        sys.modules[spec.name] = module
        spec.loader.exec_module(module)
        return module.ScriptHost


def _load_console_scripting():
    try:
        from tests.fife_test.scripts.console_scripting import (
            ConsoleScripting,
            ScriptingResult,
        )

        return ConsoleScripting, ScriptingResult
    except Exception:
        root = _repo_root()
        module_path = root / "tests/fife_test/scripts/console_scripting.py"
        spec = importlib.util.spec_from_file_location(
            "fife_test_console_scripting_test", module_path
        )
        module = importlib.util.module_from_spec(spec)
        assert spec.loader is not None
        sys.modules[spec.name] = module
        spec.loader.exec_module(module)
        return module.ConsoleScripting, module.ScriptingResult


ScriptHost = _load_scripthost()


def _make(curated=None, provider=None, main_thread_ident=None):
    ConsoleScripting, _ScriptingResult = _load_console_scripting()
    host = ScriptHost()
    if provider is None:
        curated = {} if curated is None else curated

        def provider():
            return dict(curated)

    return ConsoleScripting(host, provider, main_thread_ident=main_thread_ident), host


def test_unknown_command_not_handled():
    cs, _host = _make()
    result = cs.handle("something_else 1 2")
    assert result.handled is False
    assert result.ok is False
    assert result.text == ""


def test_bare_command_returns_usage():
    cs, _host = _make()
    for cmd in ("py", "pye", "reloadmod"):
        result = cs.handle(cmd)
        assert result.handled is True
        assert result.ok is False
        assert "usage" in result.text.lower()
        assert cmd in result.text.lower()


def test_py_persists_user_state_across_calls():
    # provider returns fresh curated dict each time
    calls = []

    def provider():
        calls.append("called")
        return {"curated_value": 10}

    cs, _host = _make(provider=provider)

    r1 = cs.handle("py x = 41")
    assert r1.handled is True
    assert r1.ok is True
    assert r1.text == ""

    r2 = cs.handle("pye x + 1")
    assert r2.handled is True
    assert r2.ok is True
    assert r2.text == "42"
    assert len(calls) == 2


def test_curated_namespace_refreshes_each_call():
    state = {"running_test": "A"}

    def provider():
        return {"running_test": state["running_test"]}

    cs, _host = _make(provider=provider)

    r1 = cs.handle("pye running_test")
    assert r1.ok is True
    assert r1.text == repr("A")

    state["running_test"] = "B"
    r2 = cs.handle("pye running_test")
    assert r2.ok is True
    assert r2.text == repr("B")


def test_curated_keys_not_overridden_by_user_persistence():
    state = {"value": 1}

    def provider():
        return {"value": state["value"]}

    cs, _host = _make(provider=provider)

    # try to overwrite curated key; it should take effect in this exec context
    # but not be persisted as stale override over refreshed curated value
    r1 = cs.handle("py value = 999")
    assert r1.ok is True

    state["value"] = 2
    r2 = cs.handle("pye value")
    assert r2.ok is True
    assert r2.text == "2"


def test_py_error_contained_and_next_call_works():
    cs, _host = _make()
    r1 = cs.handle("py 1/0")
    assert r1.handled is True
    assert r1.ok is False
    assert "ZeroDivisionError" in r1.text

    r2 = cs.handle("py x = 1")
    assert r2.handled is True
    assert r2.ok is True
    assert r2.text == ""

    r3 = cs.handle("pye x")
    assert r3.ok is True
    assert r3.text == "1"


def test_pye_returns_repr_and_none_is_silent():
    cs, _host = _make()
    r1 = cs.handle("pye 1 + 1")
    assert r1.handled is True
    assert r1.ok is True
    assert r1.text == "2"

    r2 = cs.handle("pye None")
    assert r2.handled is True
    assert r2.ok is True
    assert r2.text == ""


def test_pye_falls_back_to_exec():
    cs, _host = _make()
    # assignment is not an eval expression; pye should fallback to exec
    r = cs.handle("pye y = 7")
    assert r.handled is True
    assert r.ok is True
    r2 = cs.handle("pye y")
    assert r2.text == "7"


def test_reloadmod_refuses_swig_and_invalid_name():
    cs, _host = _make()

    r1 = cs.handle("reloadmod fife.fife")
    assert r1.handled is True
    assert r1.ok is False
    assert "fife.fife" in r1.text
    assert "refus" in r1.text.lower() or "swig" in r1.text.lower()

    r2 = cs.handle("reloadmod bad-name")
    assert r2.handled is True
    assert r2.ok is False
    assert "invalid" in r2.text.lower() or "name" in r2.text.lower()

    r3 = cs.handle("reloadmod ../evil")
    assert r3.handled is True
    assert r3.ok is False


def test_reloadmod_missing_module_reports_failure():
    cs, _host = _make()
    name = "no_such_module_console_scripting_test_xyz"
    sys.modules.pop(name, None)

    r = cs.handle(f"reloadmod {name}")

    assert r.handled is True
    assert r.ok is False
    assert name in r.text
    assert "reloadmod failed" in r.text.lower()
    lowered = r.text.lower()
    assert "no module" in lowered or "not found" in lowered or "error" in lowered


def test_systemexit_contained():
    cs, _host = _make()
    r = cs.handle("py raise SystemExit(2)")
    assert r.handled is True
    assert r.ok is False
    assert "SystemExit" in r.text

    # handler still usable
    r2 = cs.handle("pye 1")
    assert r2.ok is True
    assert r2.text == "1"


def test_keyboardinterrupt_contained():
    cs, _host = _make()
    r = cs.handle("py raise KeyboardInterrupt()")
    assert r.handled is True
    assert r.ok is False
    assert "KeyboardInterrupt" in r.text


def test_stdout_captured():
    cs, _host = _make()
    r = cs.handle("py print('hello')")
    assert r.handled is True
    assert r.ok is True
    assert "hello" in r.text


def test_off_thread_call_rejected():
    cs, _host = _make(main_thread_ident=threading.get_ident())
    results = {}

    def worker():
        results["r"] = cs.handle("pye 1")

    t = threading.Thread(target=worker)
    t.start()
    t.join()
    r = results["r"]
    assert r.handled is True
    assert r.ok is False
    assert "thread" in r.text.lower() or "main" in r.text.lower()


def test_reloadmod_success_reports_module(tmp_path, monkeypatch):
    mod_dir = tmp_path / "console_scripting_tmpmod"
    mod_dir.mkdir()
    mod_file = mod_dir / "mod.py"
    mod_file.write_text("VALUE = 1\n", encoding="utf-8")
    monkeypatch.syspath_prepend(str(tmp_path))
    mod_name = "console_scripting_tmpmod.mod"
    for name in list(sys.modules):
        if name == "console_scripting_tmpmod" or name.startswith(
            "console_scripting_tmpmod."
        ):
            del sys.modules[name]

    mod = importlib.import_module(mod_name)
    assert mod.VALUE == 1
    mod_file.write_text("VALUE = 2\n", encoding="utf-8")

    cs, _host = _make()
    r = cs.handle(f"reloadmod {mod_name}")
    assert r.handled is True
    assert r.ok is True
    assert mod_name in r.text
    # should mention file/path info when available
    assert "__file__" in r.text or "mod.py" in r.text


def test_py_preserves_user_deletions():
    cs, _host = _make()
    r1 = cs.handle("py temp = 5")
    assert r1.ok is True

    r2 = cs.handle("py del temp")
    assert r2.ok is True

    # Deleted user names must not be persisted into later commands.
    r3 = cs.handle("pye 'temp' in globals()")
    assert r3.handled is True
    assert r3.ok is True
    assert r3.text == "False"

    r4 = cs.handle("pye temp")
    assert r4.ok is False
    assert "NameError" in r4.text


def test_stdout_and_repr_combined_for_pye():
    cs, _host = _make()
    # expression that prints and returns a non-None value
    r = cs.handle("pye print('side') or 99")
    assert r.ok is True
    assert "side" in r.text
    assert "99" in r.text


def test_output_is_capped():
    cs, _host = _make()
    r = cs.handle("py print('x' * 20000)")
    assert r.ok is True
    assert len(r.text) <= 17000
    assert "truncat" in r.text.lower()
