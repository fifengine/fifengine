# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors


def test_image_mipmap_level_cap(engine):
    img = engine.getImageManager().loadBlank(4, 4)
    assert img.getMipmapLevelCap() == 0xFFFFFFFF
    img.setMipmapLevelCap(2)
    assert img.getMipmapLevelCap() == 2
