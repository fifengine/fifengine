# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors


def test_duck_api(engine_minimized):
    soundmanager = engine_minimized.getSoundManager()
    soundmanager.init()

    soundmanager.duck("music", "speech", -12.0, 0.1, 0.5)
    assert soundmanager.getDuckGainDb("music") == 0.0

    soundmanager.removeDuck("music", "speech")
    soundmanager.clearDucks()
