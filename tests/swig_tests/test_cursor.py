# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import pytest

from fife import fife


def _load_cursor_image(engine):
    return engine.getImageManager().load("tests/data/crate/full_s_000.png")


def test_hotspot_explicit_wins_over_image_shifts(engine):
    image = _load_cursor_image(engine)
    image.setXShift(0)
    image.setYShift(0)
    cursor = engine.getCursor()
    cursor.set(image)
    cursor.setHotspot(3, 4)
    assert cursor.hasHotspot() is True
    assert cursor.getEffectiveHotspot() == (3, 4)


def test_clear_hotspot_restores_legacy_shift(engine):
    image = _load_cursor_image(engine)
    image.setXShift(-5)
    image.setYShift(-7)
    cursor = engine.getCursor()
    cursor.set(image)
    cursor.setHotspot(1, 1)
    assert cursor.getEffectiveHotspot() == (1, 1)
    cursor.clearHotspot()
    assert cursor.hasHotspot() is False
    assert cursor.getEffectiveHotspot() == (5, 7)


def test_invalid_hotspot_raises_and_keeps_previous_cursor(engine):
    img_mgr = engine.getImageManager()
    image = img_mgr.load("tests/data/crate/full_s_000.png")
    other = img_mgr.load("tests/data/crate/full_s_0001.png")
    cursor = engine.getCursor()
    cursor.set(image)
    previous_name = cursor.getImage().getName()
    with pytest.raises(fife.InvalidArgument):
        cursor.set(other, 99999, 99999)
    assert cursor.getImage().getName() == previous_name


def test_plain_set_clears_explicit_hotspot(engine):
    image = _load_cursor_image(engine)
    cursor = engine.getCursor()
    cursor.set(image, 3, 4)
    assert cursor.hasHotspot() is True
    cursor.set(image)
    assert cursor.hasHotspot() is False


def test_cursor_id_tracks_system_cursor(engine):
    cursor = engine.getCursor()
    cursor.set(fife.NC_CROSS)
    assert cursor.getId() == fife.NC_CROSS


def test_animated_cursor(engine):
    engine.getModel()
    img_mgr = engine.getImageManager()
    anim_mgr = engine.getAnimationManager()

    frame_delay = 100

    cursor_anim = anim_mgr.create("cursor_anim")

    imgs = []
    imgs.append(img_mgr.load("tests/data/crate/full_s_000.png"))
    imgs.append(img_mgr.load("tests/data/crate/full_s_0001.png"))
    imgs.append(img_mgr.load("tests/data/crate/full_s_0002.png"))
    imgs.append(img_mgr.load("tests/data/crate/full_s_0003.png"))
    imgs.append(img_mgr.load("tests/data/crate/full_s_0004.png"))
    imgs.append(img_mgr.load("tests/data/crate/full_s_0005.png"))
    imgs.append(img_mgr.load("tests/data/crate/full_s_0006.png"))
    imgs.append(img_mgr.load("tests/data/crate/full_s_0007.png"))
    imgs.append(img_mgr.load("tests/data/crate/full_s_0008.png"))

    for img in imgs:
        cursor_anim.addFrame(img, frame_delay)

    cursor_drag_anim = anim_mgr.create("cursor_drag_anim")

    imgs = []
    imgs.append(img_mgr.load("tests/data/wolf_walk/gfx/run_e_1.png"))
    imgs.append(img_mgr.load("tests/data/wolf_walk/gfx/run_e_2.png"))
    imgs.append(img_mgr.load("tests/data/wolf_walk/gfx/run_e_3.png"))
    imgs.append(img_mgr.load("tests/data/wolf_walk/gfx/run_e_4.png"))
    imgs.append(img_mgr.load("tests/data/wolf_walk/gfx/run_e_5.png"))

    for img in imgs:
        cursor_drag_anim.addFrame(img, frame_delay)

    cursor = engine.getCursor()
    cursor.set(cursor_anim)
    cursor.setDrag(cursor_drag_anim, 50, 50)

    engine.initializePumping()

    for _ in range(250):
        engine.pump()

    engine.finalizePumping()
