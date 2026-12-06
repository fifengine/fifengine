# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Regression coverage for ``Window::getDisplay`` ownership.

``Window::getDisplay`` returns ``Display const&`` referring to a member owned
by ``Window`` (and ``Display`` is a stateless, static-only utility). The Python
proxy must NOT take ownership (``thisown == False``); otherwise dropping the
proxy would ``delete`` the member inside ``Window`` and double-free it again
when ``Window`` is destroyed.

This guards against regressing the SWIG ``%newobject`` mis-annotation that
previously emitted ``SWIG_POINTER_OWN`` for this non-owning member reference.
"""

import gc
import os

from fife import fife

os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
os.environ.setdefault("SDL_AUDIODRIVER", "dummy")
os.environ.setdefault("ALSOFT_DRIVERS", "null")


def _make_engine():
    engine = fife.Engine()
    settings = engine.getSettings()
    settings.setRenderBackend("SDL")
    settings.setFullScreen(False)
    settings.setScreenWidth(64)
    settings.setScreenHeight(64)
    engine.init()
    return engine


def test_get_display_proxy_is_non_owning():
    """The Display proxy does not own the C++ object."""
    engine = _make_engine()
    win = engine.getWindow()
    display = win.getDisplay()
    assert display.thisown is False


def test_get_display_does_not_double_free():
    """Dropping the Display proxy must not delete; engine teardown is clean."""
    engine = _make_engine()
    win = engine.getWindow()

    display = win.getDisplay()
    assert display.thisown is False
    # Stateless static-only utility; calling through is fine.
    assert display.getDisplayCount() >= 0

    del display
    gc.collect()
    # Window/m_display must still be intact after dropping a non-owning proxy.
    assert win.getDisplay().getDisplayCount() >= 0

    del win
    gc.collect()
    del engine
    gc.collect()
