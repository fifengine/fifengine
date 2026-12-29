# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import weakref

import pytest
from fife.extensions.pychan import events
from fife.extensions.pychan.events import EventListenerBase, EventMapper
from fife.extensions.pychan.internal import Manager

from fife import fifechan


class DummyWidget:
    def __init__(self, real_widget=None):
        self.real_widget = real_widget or fifechan.Button("x")


@pytest.fixture
def fake_manager():
    manager = Manager.__new__(Manager)
    manager.debug = False
    manager.allWidgets = set()
    manager.allTopHierachyWidgets = weakref.WeakKeyDictionary()
    old = Manager.manager
    Manager.manager = manager
    try:
        yield manager
    finally:
        Manager.manager = old


class TestEvents:
    def test_module_docstring(self):
        assert "event" in events.__doc__.lower()

    def test_event_mapper_exists(self):
        assert EventMapper is not None

    def test_event_listener_base_exists(self):
        assert EventListenerBase is not None


class TestEventMapperAttachDetach:
    def test_attach_passes_widget_to_listeners(self, fake_manager):
        widget = DummyWidget()
        mapper = EventMapper(widget)
        calls = []
        original = mapper.listener[events.ACTION_EVENT].attach

        def spy(w):
            calls.append(w)
            return original(w)

        mapper.listener[events.ACTION_EVENT].attach = spy
        mapper.capture("action", lambda: None, "default")
        assert calls == [widget]

    def test_mapper_attach_attaches_with_widget_ref(self, fake_manager):
        widget = DummyWidget()
        mapper = EventMapper(widget)

        class FakeListener:
            def __init__(self):
                self.attached = []

            def attach(self, widget_arg):
                self.attached.append(widget_arg)

            def detach(self):
                self.detached = True

        fake = FakeListener()
        mapper.listener[events.ACTION_EVENT] = fake
        mapper.attach()
        assert fake.attached == [widget]

    def test_reattach_is_idempotent(self, fake_manager):
        widget = DummyWidget()
        mapper = EventMapper(widget)
        mapper.capture("action", lambda: None, "default")
        listener = mapper.listener[events.ACTION_EVENT]
        assert listener.is_attached is True
        # second attach should not raise and should stay attached
        listener.attach(widget)
        mapper.attach()
        assert listener.is_attached is True

    def test_detach_calls_do_detach_when_attached(self, fake_manager):
        widget = DummyWidget()
        mapper = EventMapper(widget)
        calls = []
        mapper.capture("action", lambda: None, "default")
        listener = mapper.listener[events.ACTION_EVENT]

        original = listener.doDetach

        def spy(real_widget):
            calls.append(real_widget)
            return original(real_widget)

        listener.doDetach = spy
        listener.detach()
        assert calls == [widget.real_widget]
        assert listener.is_attached is False

    def test_detach_is_idempotent(self, fake_manager):
        widget = DummyWidget()
        mapper = EventMapper(widget)
        calls = []
        mapper.capture("action", lambda: None, "default")
        listener = mapper.listener[events.ACTION_EVENT]
        original = listener.doDetach

        def spy(real_widget):
            calls.append(real_widget)
            return original(real_widget)

        listener.doDetach = spy
        listener.detach()
        listener.detach()
        assert len(calls) == 1

    def test_detach_clears_callbacks(self, fake_manager):
        widget = DummyWidget()
        mapper = EventMapper(widget)
        mapper.capture("action", lambda: None, "default")
        mapper.detach()
        assert mapper.getCapturedEvents() == []
        # listeners should have no registered event callbacks
        for listener in mapper.listener.values():
            assert listener.events == {}
