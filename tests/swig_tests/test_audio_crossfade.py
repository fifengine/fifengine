# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

from fife import fife


def test_crossfade_player_api(engine_minimized):
    soundmanager = engine_minimized.getSoundManager()
    soundmanager.init()
    clips = engine_minimized.getSoundClipManager()

    pcm = b"\x00\x00" * 4410
    clip = clips.loadFromMemory("cf", pcm, fife.MEMORY_AUDIO_PCM_S16LE, 44100, False)
    try:
        player = fife.CrossfadePlayer(soundmanager, "music")
        assert player.getActiveDeck() == -1

        player.play(clip, 0.0, False)
        assert player.getActiveDeck() == 0
        assert player.isPlaying()

        player.stop(0.0)
        assert player.getActiveDeck() == -1
    finally:
        del clip
