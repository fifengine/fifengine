# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Director ownership contract for hot-reload primitives.

Covers:
- ``Model.adoptPather`` performs explicit ownership transfer (no silent
  double-delete path when the caller forgets to disown).
- ``fife.extensions.hotreload.detach_director`` restores Python ownership of a
  previously disowned director proxy so it can be GC'd after C++ no longer
  holds a reference.
"""

import gc
import os

import pytest

from fife import fife
from fife.extensions.hotreload import detach_director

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


def _start_walk(engine, pather):
    """Create a map with an in-flight walk action that uses ``pather``."""
    model = engine.getModel()
    map_obj = model.createMap("map001")
    grid = model.getCellGrid("square")
    layer = map_obj.createLayer("layer001", grid)
    layer.setWalkable(True)
    layer.createCellCache()

    ground = fife.Object("ground", "plaa")
    fife.ObjectVisual.create(ground)
    for y in range(-2, 3):
        for x in range(-2, 3):
            cell = layer.createInstance(ground, fife.ModelCoordinate(x, y))
            fife.InstanceVisual.create(cell)

    obj = fife.Object("walker", "plaa")
    fife.ObjectVisual.create(obj)
    obj.setPather(pather)
    action = obj.createAction("walk")
    fife.ActionVisual.create(action)

    inst = layer.createInstance(obj, fife.ModelCoordinate(-2, -2))
    fife.InstanceVisual.create(inst)

    camera = map_obj.addCamera("camera", fife.Rect(0, 0, 64, 64))
    renderer = fife.InstanceRenderer.getInstance(camera)
    renderer.activateAllLayers(map_obj)

    target = fife.Location(layer)
    target.setLayerCoordinates(fife.ModelCoordinate(2, 2))
    engine.initializePumping()
    inst.move("walk", target, 0.9)
    engine.finalizePumping()


def test_adoptPather_transfers_ownership_when_caller_forgets_disown():
    """adoptPather must not rely on caller remembering thisown=False.

    The wrapper performs the ownership transfer itself so there is no silent
    double-delete path.
    """
    engine = _make_engine()
    pather = fife.RoutePather()
    assert pather.thisown is True

    engine.getModel().adoptPather(pather)

    assert pather.thisown is False
    del pather
    gc.collect()
    del engine
    gc.collect()


def test_adoptPather_is_idempotent_when_already_disowned():
    """Existing manual-disown call style remains valid."""
    engine = _make_engine()
    pather = fife.RoutePather()
    pather.thisown = False
    engine.getModel().adoptPather(pather)
    assert pather.thisown is False

    # Keep pather in use through teardown to mirror real usage.
    _start_walk(engine, pather)
    del pather
    gc.collect()
    del engine
    gc.collect()


def test_adoptPather_rejects_none():
    engine = _make_engine()
    with pytest.raises((TypeError, ValueError)):
        engine.getModel().adoptPather(None)
    del engine
    gc.collect()


class _DummyDeleteListener(fife.InstanceDeleteListener):
    def __init__(self):
        super().__init__()
        self.deleted = []

    def onInstanceDeleted(self, instance):
        self.deleted.append(instance.getId())


def test_detach_director_restores_python_ownership_after_disown():
    """detach_director makes a disowned director GC-able after C++ detaches it."""
    listener = _DummyDeleteListener()
    # Simulate registration-time disown (C++ takes ownership / borrowed ref).
    if hasattr(listener, "__disown__"):
        listener.__disown__()
    else:
        listener.thisown = False
    assert listener.thisown is False

    result = detach_director(listener)

    assert result is listener
    assert listener.thisown is True


def test_detach_director_noop_for_owned_or_none():
    listener = _DummyDeleteListener()
    assert listener.thisown is True
    assert detach_director(listener) is listener
    assert listener.thisown is True
    assert detach_director(None) is None


def test_detach_director_returns_non_swig_object_unchanged():
    obj = object()
    assert detach_director(obj) is obj


def test_adopt_pather_restores_ownership_when_adoption_fails():
    class FakePather:
        def __init__(self):
            self.thisown = True
            self.disowned = False

        def __disown__(self):
            self.disowned = True
            self.thisown = False

    engine = _make_engine()
    fake = FakePather()
    try:
        with pytest.raises(TypeError):
            engine.getModel().adoptPather(fake)
        assert fake.disowned is True
        # adoption failed, so Python ownership must be restored to avoid orphan/leak
        assert fake.thisown is True
    finally:
        del engine
        gc.collect()
