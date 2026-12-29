# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Map change-listener dispatch must be safe when listeners mutate the list."""

import contextlib

import pytest

from fife import fife


class _RecordingMapListener(fife.MapChangeListener):
    def __init__(self):
        super().__init__()
        self.created = []
        self.deleted = []
        self.changed = []

    def onMapChanged(self, m, changedLayers):
        self.changed.append(m.getName())

    def onLayerCreate(self, m, layer):
        self.created.append(layer.getName())

    def onLayerDelete(self, m, layer):
        self.deleted.append(layer.getName())


@pytest.fixture(scope="module")
def engine(shared_engine):
    shared_engine.initializePumping()
    yield shared_engine
    with contextlib.suppress(Exception):
        shared_engine.finalizePumping()


@pytest.fixture()
def model_map(engine):
    model = engine.getModel()
    m = model.createMap("test_map_listener")
    yield model, m
    model.deleteMaps()


def test_layer_create_self_remove_does_not_skip_others(engine, model_map):
    model, m = model_map
    grid = model.getCellGrid("square")

    class SelfRemoving(fife.MapChangeListener):
        def __init__(self):
            super().__init__()
            self.calls = 0

        def onMapChanged(self, mm, changedLayers):
            pass

        def onLayerCreate(self, mm, layer):
            self.calls += 1
            mm.removeChangeListener(self)

        def onLayerDelete(self, mm, layer):
            pass

    self_removing = SelfRemoving()
    trailing = _RecordingMapListener()
    m.addChangeListener(self_removing)
    m.addChangeListener(trailing)

    m.createLayer("layer_a", grid)

    assert self_removing.calls == 1
    assert trailing.created == ["layer_a"]

    m.createLayer("layer_b", grid)
    assert self_removing.calls == 1
    assert trailing.created == ["layer_a", "layer_b"]


def test_layer_delete_self_remove_does_not_skip_others(engine, model_map):
    model, m = model_map
    grid = model.getCellGrid("square")
    layer = m.createLayer("layer_del", grid)

    class SelfRemoving(fife.MapChangeListener):
        def __init__(self):
            super().__init__()
            self.calls = 0

        def onMapChanged(self, mm, changedLayers):
            pass

        def onLayerCreate(self, mm, layer):
            pass

        def onLayerDelete(self, mm, layer):
            self.calls += 1
            mm.removeChangeListener(self)

    self_removing = SelfRemoving()
    trailing = _RecordingMapListener()
    m.addChangeListener(self_removing)
    m.addChangeListener(trailing)

    m.deleteLayer(layer)

    assert self_removing.calls == 1
    assert trailing.deleted == ["layer_del"]
