# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

from fife import fife


def test_queue_and_cancel(engine_minimized):
    soundmanager = engine_minimized.getSoundManager()
    soundmanager.init()
    clips = engine_minimized.getSoundClipManager()

    pcm = b"\x00\x00" * 4410
    clip = clips.loadFromMemory("queue", pcm, fife.MEMORY_AUDIO_PCM_S16LE, 44100, False)
    try:
        first = soundmanager.queueSound(clip, "speech")
        assert first != 0
        assert soundmanager.getCurrentQueuedSound("speech") == first

        second = soundmanager.queueSound(clip, "speech")
        assert soundmanager.getQueuedSoundCount("speech") == 1

        assert soundmanager.cancelQueuedSound(second)
        assert soundmanager.getQueuedSoundCount("speech") == 0
    finally:
        del clip
