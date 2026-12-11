# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import pytest

from fife import fife


def _load_cursor_image(engine):
    return engine.getImageManager().load("tests/data/crate/full_s_000.png")


def _make_animation(engine, name, image_paths, frame_delay=100):
    engine.getModel()
    img_mgr = engine.getImageManager()
    anim = engine.getAnimationManager().create(name)
    for path in image_paths:
        anim.addFrame(img_mgr.load(path), frame_delay)
    return anim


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


def test_set_hotspot_validated_against_base_image_not_variant(engine):
    cursor = engine.getCursor()
    cursor.setScale(1.5)
    cursor.set("tests/data/cursor_variants/cursor.png", 1, 1)
    # The 8x8 base is sharpened by the 16x16 @2x variant ...
    assert cursor.getImageScaleFactor() == 2.0
    assert cursor.getImage().getWidth() == 16
    # ... but the public hotspot contract is base-image pixels, so 10 is out of range.
    with pytest.raises(fife.InvalidArgument):
        cursor.setHotspot(10, 10)
    assert cursor.getEffectiveHotspot() == (1, 1)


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


def test_scale_is_clamped(engine):
    cursor = engine.getCursor()
    cursor.setScale(9.0)
    assert cursor.getScale() == 4.0
    cursor.setScale(0.1)
    assert cursor.getScale() == 0.5


def test_scale_rejects_nan(engine):
    cursor = engine.getCursor()
    cursor.setScale(2.0)
    cursor.setScale(float("nan"))
    # NaN cannot be clamped meaningfully; the previous scale is kept.
    assert cursor.getScale() == 2.0


def test_hotspot_unchanged_by_scale(engine):
    image = _load_cursor_image(engine)
    cursor = engine.getCursor()
    cursor.set(image, 3, 4)
    cursor.setScale(2.0)
    assert cursor.getEffectiveHotspot() == (3, 4)


def test_set_none_visual_raises_invalid_argument(engine):
    cursor = engine.getCursor()
    # None resolves to the AnimationPtr overload; it must be rejected, not dereferenced.
    with pytest.raises(fife.InvalidArgument):
        cursor.set(None, 0, 0)


def test_animation_forces_software_backend(engine):
    anim = _make_animation(
        engine,
        "cursor_anim_software",
        ["tests/data/crate/full_s_000.png", "tests/data/crate/full_s_0001.png"],
    )
    cursor = engine.getCursor()
    cursor.setNativeImageCursorEnabled(True)
    cursor.set(anim, 1, 1)
    assert cursor.getRenderingMode() == fife.CURSOR_BACKEND_SOFTWARE


def test_fallback_keeps_hotspot_and_scale(engine):
    image = _load_cursor_image(engine)
    cursor = engine.getCursor()
    cursor.setNativeImageCursorEnabled(False)
    cursor.set(image, 3, 4)
    cursor.setScale(2.0)
    assert cursor.getEffectiveHotspot() == (3, 4)
    assert cursor.getScale() == 2.0
    assert cursor.getRenderingMode() == fife.CURSOR_BACKEND_SOFTWARE


def test_cursor_scale_setting_default_and_set(engine):
    settings = engine.getSettings()
    assert settings.getCursorScale() == 1.0
    settings.setCursorScale(1.5)
    assert settings.getCursorScale() == 1.5


def test_gui_scale_toggle_does_not_change_cursor_scale(engine):
    cursor = engine.getCursor()
    cursor.setScale(2.0)
    assert cursor.getScale() == 2.0
    settings = engine.getSettings()
    settings.setGUIScalingEnabled(False)
    assert cursor.getScale() == 2.0
    settings.setGUIScalingEnabled(True)
    assert cursor.getScale() == 2.0


def test_native_backend_transition_clears_and_reinstalls_cursor(engine):
    image = _load_cursor_image(engine)
    anim = _make_animation(
        engine,
        "cursor_anim_backend_transition",
        ["tests/data/crate/full_s_000.png", "tests/data/crate/full_s_0001.png"],
    )
    cursor = engine.getCursor()
    cursor.setNativeImageCursorEnabled(True)

    cursor.set(image, 3, 4)
    assert cursor.getRenderingMode() == fife.CURSOR_BACKEND_NATIVE
    assert cursor.isNativeImageCursorActive() is True
    assert cursor.getEffectiveHotspot() == (3, 4)

    # A multi-frame animation switches to software rendering; the native image
    # cursor is released and native support stays enabled for later images.
    cursor.set(anim, 1, 1)
    assert cursor.getRenderingMode() == fife.CURSOR_BACKEND_SOFTWARE
    assert cursor.isNativeImageCursorActive() is False
    assert cursor.isNativeImageCursorEnabled() is True

    # Returning to a single image reinstall the native cursor path.
    cursor.set(image, 3, 4)
    assert cursor.getRenderingMode() == fife.CURSOR_BACKEND_NATIVE
    assert cursor.isNativeImageCursorActive() is True
    assert cursor.getEffectiveHotspot() == (3, 4)


def test_hotspot_validated_against_smallest_animation_frame(engine):
    anim = _make_animation(
        engine,
        "cursor_anim_variants",
        [
            "tests/data/cursor_variants/cursor.png",
            "tests/data/cursor_variants/cursor@2x.png",
        ],
    )
    assert anim.getFrameCount() == 2
    assert [anim.getFrame(i).getWidth() for i in range(anim.getFrameCount())] == [8, 16]

    cursor = engine.getCursor()
    cursor.set(anim, 7, 7)
    assert cursor.getEffectiveHotspot() == (7, 7)

    with pytest.raises(fife.InvalidArgument):
        cursor.set(anim, 8, 8)


# Multi-resolution variants change only the source resolution: with variant
# factor f, the render scale is scale / f, so the final on-screen size is
# base_size * scale (never base_size * scale * f). The public hotspot getters
# always report base-image pixels; the factor is applied internally when
# rendering.
def test_variant_reprobed_on_scale_change(engine):
    cursor = engine.getCursor()
    cursor.setScale(1.0)
    cursor.set("tests/data/cursor_variants/cursor.png", 1, 1)
    assert cursor.getImageScaleFactor() == 1.0
    assert cursor.getImage().getWidth() == 8

    cursor.setScale(1.5)
    assert cursor.getImageScaleFactor() == 2.0
    assert cursor.getImage().getWidth() == 16
    assert cursor.getEffectiveHotspot() == (1, 1)


def test_variant_selection_thresholds(engine):
    cursor = engine.getCursor()
    cursor.set("tests/data/cursor_variants/cursor.png", 1, 1)
    # The smallest variant whose factor covers the scale is selected; the
    # variants are 8x8 (1x), 16x16 (2x) and 24x24 (3x).
    for scale, factor, width in [(1.0, 1.0, 8), (1.5, 2.0, 16), (2.5, 3.0, 24)]:
        cursor.setScale(scale)
        assert cursor.getImageScaleFactor() == factor, f"scale {scale}"
        assert cursor.getImage().getWidth() == width, f"scale {scale}"


def test_variant_selection_uses_best_available_without_2x(engine):
    cursor = engine.getCursor()
    cursor.set("tests/data/cursor_variants_no2x/cursor.png", 1, 1)
    # This directory only ships the 8x8 base and a 24x24 @3x, so a 1.5 scale
    # must fall forward to the best available factor (3x).
    cursor.setScale(1.5)
    assert cursor.getImageScaleFactor() == 3.0
    assert cursor.getImage().getWidth() == 24


def test_scale_beyond_variants_uses_best(engine):
    cursor = engine.getCursor()
    cursor.set("tests/data/cursor_variants/cursor.png", 1, 1)
    cursor.setScale(4.0)
    # The best available factor is 3 and the remaining 4.0 / 3.0 is applied
    # as the render scale.
    assert cursor.getImageScaleFactor() == 3.0
    assert cursor.getEffectiveHotspot() == (1, 1)


def test_clear_hotspot_keeps_base_hotspot_across_variant_reprobe(engine):
    base = engine.getImageManager().load("tests/data/cursor_variants/cursor.png")
    base.setXShift(-5)
    base.setYShift(-7)

    cursor = engine.getCursor()
    cursor.setScale(1.0)
    cursor.set("tests/data/cursor_variants/cursor.png", 1, 1)
    cursor.clearHotspot()
    assert cursor.hasHotspot() is False
    # The legacy shift fallback is a base-image property, not a variant one.
    assert cursor.getEffectiveHotspot() == (5, 7)

    cursor.setScale(1.5)
    assert cursor.getImageScaleFactor() == 2.0
    assert cursor.getImage().getWidth() == 16
    # Re-probing a sharper variant must not move the public hotspot.
    assert cursor.getEffectiveHotspot() == (5, 7)

    cursor.setScale(1.0)
    assert cursor.getImageScaleFactor() == 1.0
    assert cursor.getEffectiveHotspot() == (5, 7)


def test_plain_set_forgets_variant_name(engine):
    cursor = engine.getCursor()
    cursor.set("tests/data/cursor_variants/cursor.png", 1, 1)
    cursor.setScale(1.5)
    assert cursor.getImageScaleFactor() == 2.0

    cursor.set(_load_cursor_image(engine), 1, 1)
    cursor.setScale(3.0)
    assert cursor.getImageScaleFactor() == 1.0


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
