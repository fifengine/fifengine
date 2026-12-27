# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import weakref

import pytest

from fife.extensions import pychan
from fife.extensions.pychan.internal import Manager
from fife.extensions.pychan.widgets import Button, Container, ScrollArea
from fife.extensions.pychan import events


class _Hook:
    def add_widget(self, widget):
        pass

    def remove_widget(self, widget):
        pass


@pytest.fixture
def fake_manager():
    manager = Manager.__new__(Manager)
    manager.debug = False
    manager.compat_layout = False
    manager.allWidgets = set()
    manager.allTopHierachyWidgets = weakref.WeakKeyDictionary()
    manager.hook = type(
        "Hook",
        (),
        {
            "add_widget": lambda self, w: None,
            "remove_widget": lambda self, w: None,
        },
    )()
    manager.can_execute = False
    manager.placeWidget = lambda widget, technique: None
    manager.styles = {"default": {}}
    manager.stylize = lambda widget, style, **kw: None
    manager.getFont = lambda font: None
    old_manager = Manager.manager
    old_pychan_manager = pychan.manager
    Manager.manager = manager
    pychan.manager = manager
    try:
        yield manager
    finally:
        Manager.manager = old_manager
        pychan.manager = old_pychan_manager


class TestWidgetDestroy:
    def test_destroy_detaches_captured_listener_and_removes_from_manager(
        self, fake_manager
    ):
        widget = Button(name="b", text="ok")
        calls = []
        widget.capture(lambda: calls.append(True), event_name="action")
        widget.show()

        assert widget in fake_manager.allWidgets
        listener = widget.event_mapper.listener[events.ACTION_EVENT]
        assert listener.is_attached is True

        widget.destroy()

        assert widget not in fake_manager.allWidgets
        assert listener.is_attached is False
        assert listener.events == {}
        # dispatch mock: should not invoke callback
        listener._redirectEvent("action", object())
        assert calls == []

    def test_destroy_removes_child_widgets_from_manager(self, fake_manager):
        root = Container(name="root")
        child = Button(name="child", text="x")
        grandchild = Button(name="grand", text="y")
        nested = Container(name="nested")
        nested.addChild(grandchild)
        root.addChild(child)
        root.addChild(nested)

        assert root in fake_manager.allWidgets
        assert child in fake_manager.allWidgets
        assert nested in fake_manager.allWidgets
        assert grandchild in fake_manager.allWidgets

        root.destroy()

        assert root not in fake_manager.allWidgets
        assert child not in fake_manager.allWidgets
        assert nested not in fake_manager.allWidgets
        assert grandchild not in fake_manager.allWidgets
        assert root.children == []

    def test_destroy_is_idempotent(self, fake_manager):
        widget = Button(name="b", text="ok")
        widget.capture(lambda: None, event_name="action")
        widget.destroy()
        widget.destroy()  # should not raise
        assert widget not in fake_manager.allWidgets

    def test_destroy_scrollarea_content(self, fake_manager):
        content = Button(name="content", text="inside")
        area = ScrollArea(name="area")
        area.content = content
        content.parent = area

        assert content in fake_manager.allWidgets
        area.destroy()

        assert content not in fake_manager.allWidgets
        assert area._content is None
