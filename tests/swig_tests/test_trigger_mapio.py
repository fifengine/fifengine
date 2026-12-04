# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Map XML and runtime-state persistence tests for the trigger system."""

import uuid
from pathlib import Path

from fife import fife

BASE_MAP = Path("tests/fife_test/data/maps/grassland.xml")
IMPORTS = [
    "tests/fife_test/data/tilesets/grassland_tiles.xml",
    "tests/fife_test/data/objects/actors/player/skel/object.xml",
]


def _write_map(map_id, triggers_xml):
    text = BASE_MAP.read_text()
    text = text.replace("../tilesets/grassland_tiles.xml", IMPORTS[0])
    text = text.replace("../objects/actors/player/skel/object.xml", IMPORTS[1])
    text = text.replace('id="level1"', f'id="{map_id}"', 1)
    if triggers_xml:
        text = text.replace("</map>", f"{triggers_xml}\n</map>")
    path = Path(f"trigger_io_{uuid.uuid4().hex}.xml")
    path.write_text(text)
    return path


def _loader(shared_engine):
    return fife.MapLoader(
        shared_engine.getModel(),
        shared_engine.getVFS(),
        shared_engine.getImageManager(),
        shared_engine.getRenderBackend(),
    )


def test_trigger_map_round_trip(shared_engine):
    model = shared_engine.getModel()
    source = _write_map(
        "trigger_roundtrip",
        """<triggers version="1">
             <trigger name="guard" once="1" cooldown="1000" delay="0">
               <condition type="distance" subject="player" target="player" radius="2.5"/>
               <condition type="timer" interval="500" repeat="0"/>
               <action type="script" handler="on_near"/>
             </trigger>
           </triggers>""",
    )
    saved = Path(f"trigger_saved_{uuid.uuid4().hex}.xml")
    try:
        loader = _loader(shared_engine)
        m = loader.load(str(source))
        trigger = m.getTriggerManager().getTrigger("guard")
        specs = trigger.getConditionSpecs()
        assert [s.type for s in specs] == [fife.DISTANCE, fife.TIMER]
        assert specs[0].subjectName == "player"
        assert specs[0].radius == 2.5
        assert [a.handler for a in trigger.getActionSpecs()] == ["on_near"]

        saver = fife.createDefaultMapSaver(model, shared_engine.getImageManager())
        saver.save(m, str(saved), IMPORTS)
        saved_text = saved.read_text()
        assert '<triggers version="1"' in saved_text
        assert 'type="distance"' in saved_text
        assert 'type="timer"' in saved_text
        assert "<action " in saved.read_text()

        model.deleteMap(m)
        m2 = loader.load(str(saved))
        trigger2 = m2.getTriggerManager().getTrigger("guard")
        specs2 = trigger2.getConditionSpecs()
        assert [s.type for s in specs2] == [fife.DISTANCE, fife.TIMER]
        assert specs2[0].radius == 2.5
        assert [a.handler for a in trigger2.getActionSpecs()] == ["on_near"]
        model.deleteMap(m2)
    finally:
        source.unlink(missing_ok=True)
        saved.unlink(missing_ok=True)


def test_legacy_condition_id_loads(shared_engine):
    source = _write_map(
        "trigger_legacy",
        """<triggers>
             <trigger name="grass" triggered="0" all_instances="1">
               <condition id="0"/>
             </trigger>
           </triggers>""",
    )
    try:
        m = _loader(shared_engine).load(str(source))
        trigger = m.getTriggerManager().getTrigger("grass")
        assert [s.type for s in trigger.getConditionSpecs()] == [fife.CELL_ENTER]
        shared_engine.getModel().deleteMap(m)
    finally:
        source.unlink(missing_ok=True)


def test_map_loaded_typed_cell_event_uses_state_machine(shared_engine):
    source = _write_map(
        "trigger_typed_event",
        """<triggers version="1">
             <trigger name="typed_instance_change" once="1" delay="0">
               <condition type="instance_change"/>
             </trigger>
           </triggers>""",
    )
    try:
        model = shared_engine.getModel()
        m = _loader(shared_engine).load(str(source))
        manager = m.getTriggerManager()
        trigger = manager.getTrigger("typed_instance_change")
        assert [spec.type for spec in trigger.getConditionSpecs()] == [
            fife.INSTANCE_CHANGE
        ]

        layer = m.getLayer("item_layer")
        obj = model.createObject("typed_event_obj", "typed_event_ns")
        actor = layer.createInstance(
            obj, fife.ExactModelCoordinate(5, 5, 0), "typed_event_actor"
        )
        trigger.attach(actor)
        shared_engine.pump()
        assert trigger.getFireCount() == 0

        location = fife.Location(layer)
        location.setExactLayerCoordinates(fife.ExactModelCoordinate(20, 20, 0))
        actor.setLocation(location)
        shared_engine.pump()
        assert trigger.getFireCount() == 1
        model.deleteMap(m)
    finally:
        source.unlink(missing_ok=True)


def test_runtime_state_round_trip(shared_engine):
    model = shared_engine.getModel()
    m = model.createMap("trigger_state")
    tm = m.getTriggerManager()
    trigger = tm.createTrigger("once")
    spec = fife.TriggerConditionSpec()
    spec.type = fife.CELL_ENTER
    trigger.addConditionSpec(spec)

    tm.recordEvent("once", fife.CELL_ENTER, "actor", fife.ModelCoordinate(0, 0, 0))
    tm.update()
    assert trigger.getFireCount() == 1

    state = tm.exportRuntimeState()
    assert len(state) == 1
    assert state[0].id == "once"
    assert state[0].fireCount == 1
    assert state[0].state == fife.TriggerExecutionState_DISABLED

    trigger.reset()
    assert trigger.getFireCount() == 0
    assert trigger.isTriggered() is False

    tm.importRuntimeState(state)
    assert trigger.getFireCount() == 1
    assert trigger.isTriggered() is True
    assert trigger.isPending() is False
    model.deleteMap(m)
