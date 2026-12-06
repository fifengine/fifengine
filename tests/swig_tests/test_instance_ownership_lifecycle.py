# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Regression coverage for ``Layer`` instance ownership.

``Layer::addInstance`` *adopts* ownership of a raw ``Instance*`` into the
layer (the layer destroys it in ``~Layer`` / ``deleteInstance``). The Python
proxy must NOT also own it: SWIG applies ``DISOWN`` so ``thisown`` is cleared
on the passed proxy. Otherwise a script-created ``fife.Instance`` is destroyed
both by Python and by the engine -> double free / use-after-free. Mirrors the
already-correct ``Model::adoptPather`` ownership transfer.

Symmetric ownership:
  * ``adoptInstance`` (alias) / ``addInstance`` : engine adopts; ``thisown=False``
  * ``removeInstance`` : NON-owning removal; caller regains ownership;
                         ``thisown`` restored; no delete
  * ``deleteInstance`` : removes + destroys; ``onInstanceDeleted`` fires;
                         the proxy must NOT be used afterwards (invalidation
                         is handled at a higher layer)

NOTE: proxy invalidation after engine-side destruction is intentionally NOT
asserted here (that is the next slice, ``FifeClass::lifetimeToken``); do not
touch a proxy after ``deleteInstance``.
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


def _make_layer(engine):
    model = engine.getModel()
    map_obj = model.createMap("m")
    grid = model.getCellGrid("square")
    layer = map_obj.createLayer("l", grid)
    obj = fife.Object("o", "n")
    fife.ObjectVisual.create(obj)
    return layer, obj


def test_addInstance_adopts_and_clears_thisown():
    """Script-created Instance passed to addInstance must not double-free."""
    engine = _make_engine()
    layer, obj = _make_layer(engine)

    inst = fife.Instance(obj, fife.Location(layer), "inst1")
    assert inst.thisown is True  # script-owned before handing over

    assert layer.addInstance(inst, fife.ExactModelCoordinate(0, 0)) is True
    assert inst.thisown is False  # DISOWN: engine adopted it
    assert len(layer.getInstances()) == 1

    del inst
    gc.collect()
    assert len(layer.getInstances()) == 1  # engine still owns it

    del engine
    gc.collect()  # ~Layer must not double-free


def test_adoptInstance_alias():
    """Explicit `adoptInstance` name adopts ownership like addInstance."""
    engine = _make_engine()
    layer, obj = _make_layer(engine)

    inst = fife.Instance(obj, fife.Location(layer), "inst1")
    assert layer.adoptInstance(inst, fife.ExactModelCoordinate(1, 1)) is True
    assert inst.thisown is False
    assert len(layer.getInstances()) == 1

    del inst
    gc.collect()
    del engine
    gc.collect()


def test_removeInstance_is_nonowning_and_restores_thisown():
    """removeInstance removes without deleting; ownership returns to caller."""
    engine = _make_engine()
    layer, obj = _make_layer(engine)

    inst = fife.Instance(obj, fife.Location(layer), "inst1")
    layer.adoptInstance(inst, fife.ExactModelCoordinate(0, 0))
    assert inst.thisown is False
    del inst
    gc.collect()

    got = layer.getInstance("inst1")
    assert got.thisown is False  # engine-owned proxy

    layer.removeInstance(got)
    assert len(layer.getInstances()) == 0
    assert got.thisown is True  # symmetric restoration; caller owns now

    # caller can re-adopt; nothing leaks, nothing double-frees
    assert layer.addInstance(got, fife.ExactModelCoordinate(2, 2)) is True
    assert got.thisown is False
    assert len(layer.getInstances()) == 1

    del got
    gc.collect()
    del engine
    gc.collect()


def test_deleteInstance_destroys_and_notifies():
    """deleteInstance removes + destroys + fires onInstanceDeleted; no double-free."""
    engine = _make_engine()
    layer, obj = _make_layer(engine)

    fired = []

    class _DeleteListener(fife.InstanceDeleteListener):
        def __init__(self):
            super().__init__()

        def onInstanceDeleted(self, instance):
            fired.append(instance.getId())

    listener = _DeleteListener()
    if hasattr(listener, "__disown__"):
        listener.__disown__()

    inst = layer.createInstance(obj, fife.ModelCoordinate(0, 0), "inst3")
    assert inst.thisown is False  # engine-owned
    inst.addDeleteListener(listener)
    iid = inst.getId()

    layer.deleteInstance(inst)
    assert len(layer.getInstances()) == 0
    assert fired == [iid]  # InstanceDeleteListener::onInstanceDeleted
    # do NOT touch `inst` afterwards (dangling proxy invalidation is next slice)

    del engine
    gc.collect()
