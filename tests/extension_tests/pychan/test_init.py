# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors


import pytest


class TestPychanInit:
    def test_all_exports(self):
        from fife.extensions import pychan

        assert "loadXML" in pychan.__all__
        assert "loadFonts" in pychan.__all__
        assert "init" in pychan.__all__
        assert "manager" in pychan.__all__

    def test_exceptions_import(self):
        from fife.extensions.pychan import (
            GuiXMLError,
            InitializationError,
            PyChanException,
        )

        with pytest.raises(PyChanException):
            raise PyChanException("test")

        with pytest.raises(InitializationError):
            raise InitializationError("test")

        with pytest.raises(GuiXMLError):
            raise GuiXMLError("test")

    def test_manager_is_none_initially(self):
        from fife.extensions import pychan

        assert pychan.manager is None

    def test_traced_decorator(self):
        from fife.extensions.pychan import traced

        @traced
        def func_that_works():
            return "result"

        result = func_that_works()
        assert result == "result"

    def test_traced_decorator_raises(self):
        from fife.extensions.pychan import traced

        @traced
        def func_that_raises():
            raise ValueError("test error")

        with pytest.raises(ValueError):
            func_that_raises()

    def test_widgets_exported(self):
        from fife.extensions.pychan import WIDGETS, Widget

        assert Widget is not None
        assert isinstance(WIDGETS, dict)

    def test_tab_exported(self):
        from fife.extensions.pychan import Tab

        assert Tab is not None

    def test_init_is_idempotent_reuses_manager(self, monkeypatch):
        from fife.extensions import pychan
        from fife.extensions.pychan import internal
        from fife.extensions.pychan import compat

        created = []

        class FakeManager:
            manager = None

            def __init__(self, hook, debug=False, compat_layout=False):
                self.hook = hook
                self.debug = debug
                self.compat_layout = compat_layout
                self.styles = {}
                created.append(self)
                FakeManager.manager = self

        monkeypatch.setattr(internal, "Manager", FakeManager)
        monkeypatch.setattr(compat, "_munge_engine_hook", lambda engine: engine)
        monkeypatch.setattr(pychan, "manager", None)

        m1 = pychan.init(object(), debug=False, compat_layout=False)
        m2 = pychan.init(object(), debug=True, compat_layout=True)

        assert m1 is m2
        assert len(created) == 1
        assert pychan.manager is m1
        assert m1.debug is True
        assert m1.compat_layout is True

    def test_reload_style_and_styles_remap_stale_class_key(self, monkeypatch):
        from fife.extensions import pychan
        from fife.extensions.pychan import widgets as widgets_mod

        class FakeManager:
            def __init__(self):
                self.styles = {}

            def addStyle(self, name, style):
                self.styles[name] = style

        fake = FakeManager()
        monkeypatch.setattr(pychan, "manager", fake)

        OldLabel = type("Label", (), {})
        NewLabel = type("Label", (), {})

        old_widgets_label = widgets_mod.WIDGETS["Label"]
        monkeypatch.setitem(widgets_mod.WIDGETS, "Label", NewLabel)
        try:
            fake.styles["default"] = {OldLabel: {"font": "x"}}
            pychan.reload_styles()
            assert NewLabel in fake.styles["default"]
            assert OldLabel not in fake.styles["default"]
        finally:
            widgets_mod.WIDGETS["Label"] = old_widgets_label
