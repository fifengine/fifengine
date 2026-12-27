# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Layer change-listener dispatch must be safe when listeners mutate the list."""

import contextlib

import pytest

from fife import fife


class _RecordingLayerListener(fife.LayerChangeListener):
    def __init__(self):
        super().__init__()
        self.created = []
        self.deleted = []
        self.changed = 0

    def onLayerChanged(self, layer, changedInstances):
        self.changed += 1

    def onInstanceCreate(self, layer, instance):
        self.created.append(instance.getId())

    def onInstanceDelete(self, layer, instance):
        self.deleted.append(instance.getId())


@pytest.fixture(scope="module")
def engine(shared_engine):
    shared_engine.initializePumping()
    yield shared_engine
    with contextlib.suppress(Exception):
        shared_engine.finalizePumping()


@pytest.fixture()
def layer_env(engine):
    model = engine.getModel()
    m = model.createMap("test_layer_listener")
    grid = model.getCellGrid("square")
    layer = m.createLayer("layer", grid)
    obj = model.createObject("obj", "ns")
    yield layer, obj
    model.deleteMaps()
    model.deleteObjects()


def test_instance_create_self_remove_does_not_skip_others(engine, layer_env):
    layer, obj = layer_env

    class SelfRemoving(fife.LayerChangeListener):
        def __init__(self):
            super().__init__()
            self.calls = 0

        def onLayerChanged(self, layer, changedInstances):
            pass

        def onInstanceCreate(self, layer, instance):
            self.calls += 1
            layer.removeChangeListener(self)

        def onInstanceDelete(self, layer, instance):
            pass

    self_removing = SelfRemoving()
    trailing = _RecordingLayerListener()
    layer.addChangeListener(self_removing)
    layer.addChangeListener(trailing)

    inst = layer.createInstance(obj, fife.ModelCoordinate(1, 2))

    assert self_removing.calls == 1
    assert trailing.created == [inst.getId()]

    inst2 = layer.createInstance(obj, fife.ModelCoordinate(2, 3))
    assert self_removing.calls == 1
    assert trailing.created == [inst.getId(), inst2.getId()]


def test_instance_delete_self_remove_does_not_skip_others(engine, layer_env):
    layer, obj = layer_env
    inst = layer.createInstance(obj, fife.ModelCoordinate(3, 4))

    class SelfRemoving(fife.LayerChangeListener):
        def __init__(self):
            super().__init__()
            self.calls = 0

        def onLayerChanged(self, layer, changedInstances):
            pass

        def onInstanceCreate(self, layer, instance):
            pass

        def onInstanceDelete(self, layer, instance):
            self.calls += 1
            layer.removeChangeListener(self)

    self_removing = SelfRemoving()
    trailing = _RecordingLayerListener()
    layer.addChangeListener(self_removing)
    layer.addChangeListener(trailing)

    inst_id = inst.getId()
    layer.deleteInstance(inst)

    assert self_removing.calls == 1
    assert trailing.deleted == [inst_id]
