# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Regression coverage for SWIG proxy invalidation.

When the engine destroys a C++ object, any retained Python proxy must not
dangle. ``Layer::deleteInstance`` destroys the ``Instance`` and then
invalidates the proxy:

  * ``__swig_invalidated`` -> True
  * ``thisown`` -> False (still readable)
  * ``this`` -> a sentinel; SWIG cannot convert it to a valid C++ pointer
  * using the proxy raises (``TypeError``/``AttributeError``) instead of
    use-after-free / segfault; dropping it is safe.

C++ lifetime symmetric to this: ``FifeClass::lifetimeToken()`` returns a
``std::weak_ptr<void>`` that expires when the object is destroyed (already
used by ``Instance::ActionInfo`` for the non-owning pather; generalized from
``IPather::lifetimeToken``). ``IPather`` now inherits ``FifeClass``.
"""

import gc
import os

import pytest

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


def test_deleteInstance_invalidates_retained_proxy():
    engine = _make_engine()
    layer, obj = _make_layer(engine)

    inst = layer.createInstance(obj, fife.ModelCoordinate(0, 0), "inst1")
    kept = inst  # retained reference
    assert getattr(kept, "__swig_invalidated", False) is False
    assert kept.thisown is False  # engine-owned
    # stable FifeClass identity captured while the proxy is still valid:
    iid = kept.getId()
    assert isinstance(iid, int)  # fifeid_t (std::size_t)
    assert hash(kept) == iid  # FifeClass::__hash__ keyed on getId()

    layer.deleteInstance(inst)
    assert len(layer.getInstances()) == 0

    # proxy invalidated
    assert getattr(kept, "__swig_invalidated", False) is True
    assert kept.thisown is False
    # `this` no longer converts to a valid C++ pointer
    with pytest.raises((TypeError, AttributeError)):
        kept.getId()
    with pytest.raises((TypeError, AttributeError)):
        kept.getName()

    # dropping an invalidated proxy must not double-free / noisy teardown
    del inst, kept
    gc.collect()
    del engine
    gc.collect()


def test_invalidated_proxy_is_not_re_adoptable():
    """You cannot hand an invalidated proxy back to the engine."""
    engine = _make_engine()
    layer, obj = _make_layer(engine)

    inst = layer.createInstance(obj, fife.ModelCoordinate(0, 0), "inst1")
    layer.deleteInstance(inst)
    assert getattr(inst, "__swig_invalidated", False) is True

    with pytest.raises((TypeError, AttributeError)):
        layer.addInstance(inst, fife.ExactModelCoordinate(0, 0))

    del engine
    gc.collect()


def test_ipather_is_a_fifeclass():
    """IPather now inherits FifeClass (lifetimeToken generalized); getId works."""
    engine = _make_engine()
    pather = fife.RoutePather()
    assert isinstance(pather, fife.FifeClass)
    assert isinstance(pather.getId(), int)
    del pather
    gc.collect()
    del engine
    gc.collect()


def test_invalidated_proxy_eq_ne_hash_consistent():
    """Invalidated proxy: not equal to anything (incl. itself); __ne__ negates; unhashable."""
    engine = _make_engine()
    layer, obj = _make_layer(engine)

    inst = layer.createInstance(obj, fife.ModelCoordinate(0, 0), "inst1")

    # valid proxy: identity + id-based equality + __hash__ keyed on getId()
    assert inst == inst
    assert inst != obj
    assert hash(inst) == inst.getId()

    iid = inst.getId()
    layer.deleteInstance(inst)
    assert getattr(inst, "__swig_invalidated", False) is True
    assert fife.fife_is_valid(inst) is False

    # not equal to anything, including itself; __ne__ is its negation
    assert (inst == inst) is False
    assert (inst != inst) is True
    assert (inst == obj) is False
    assert (inst != obj) is True
    assert inst.__eq__(None) is False
    assert inst.__ne__(None) is True
    assert inst.__eq__(iid) is False  # a bare int id is not the proxy
    assert inst.__ne__(iid) is True

    # unhashable while invalidated (and proxy can't leak its id)
    with pytest.raises(TypeError):
        hash(inst)
    with pytest.raises(TypeError):
        {inst}  # noqa: B018
    with pytest.raises((TypeError, AttributeError)):
        inst.getId()

    del engine
    gc.collect()


def test_fifeclass_isValid_and_fife_is_valid():
    """FifeClass::isValid (C++) + fife.fife_is_valid (Python) + proxy invalidation."""
    engine = _make_engine()
    layer, obj = _make_layer(engine)

    inst = layer.createInstance(obj, fife.ModelCoordinate(0, 0), "inst1")
    assert inst.isValid() is True
    assert fife.fife_is_valid(inst) is True

    layer.deleteInstance(inst)
    assert fife.fife_is_valid(inst) is False
    # NOTE: `inst.isValid()` on an invalidated proxy raises (SWIG can't convert `this`);
    # use fife.fife_is_valid / getattr(inst, "__swig_invalidated", False).

    del engine
    gc.collect()


def test_map_deleteLayer_invalidates_layer_proxy():
    """Map::deleteLayer destroys the layer + invalidates its proxy."""
    engine = _make_engine()
    model = engine.getModel()
    map_obj = model.createMap("m")
    grid = model.getCellGrid("square")
    layer = map_obj.createLayer("l", grid)

    assert fife.fife_is_valid(layer) is True
    map_obj.deleteLayer(layer)
    assert getattr(layer, "__swig_invalidated", False) is True
    assert fife.fife_is_valid(layer) is False
    with pytest.raises((TypeError, AttributeError)):
        layer.getName()

    del engine
    gc.collect()


def test_model_deleteMap_invalidates_map_proxy():
    """Model::deleteMap destroys the map + invalidates its proxy."""
    engine = _make_engine()
    model = engine.getModel()
    map_obj = model.createMap("m")

    assert fife.fife_is_valid(map_obj) is True
    model.deleteMap(map_obj)
    assert getattr(map_obj, "__swig_invalidated", False) is True
    assert fife.fife_is_valid(map_obj) is False
    with pytest.raises((TypeError, AttributeError)):
        map_obj.getName()

    del engine
    gc.collect()
