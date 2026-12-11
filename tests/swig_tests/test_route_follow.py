# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Regression coverage for route following across re-issued actions."""

import os
import time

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


def _make_walker(engine):
    model = engine.getModel()
    map_obj = model.createMap("map")
    grid = model.getCellGrid("square")
    layer = map_obj.createLayer("layer", grid)
    layer.setWalkable(True)
    layer.createCellCache()

    obj = fife.Object("walker", "plaa")
    fife.ObjectVisual.create(obj)
    pather = fife.RoutePather()
    obj.setPather(pather)
    action = obj.createAction("walk")
    fife.ActionVisual.create(action)

    inst = layer.createInstance(obj, fife.ModelCoordinate(0, 0))
    fife.InstanceVisual.create(inst)
    return layer, inst, (obj, pather, action)


def _follow(inst, layer, target_x, speed=1.0):
    target = fife.Location(layer)
    target.setLayerCoordinates(fife.ModelCoordinate(target_x, 0))
    route = fife.Route(inst.getLocation(), target)
    route.setPath(fife.LocationList([target] * 5))
    inst.follow("walk", route, speed)
    return route


def test_reissued_follow_keeps_elapsed_time():
    engine = _make_engine()
    layer, inst, keepalive = _make_walker(engine)
    engine.initializePumping()

    route1 = _follow(inst, layer, 10)
    engine.pump()
    x0 = inst.getLocationRef().getExactLayerCoordinates().x

    time.sleep(0.2)
    route2 = _follow(inst, layer, 15)
    engine.pump()
    x1 = inst.getLocationRef().getExactLayerCoordinates().x

    engine.finalizePumping()
    assert 0.1 < (x1 - x0) < 0.5, (x0, x1)
    assert keepalive
    assert route1 and route2
