# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import pytest

from fife import fife


def _pcm(duration_ms=50, sample_rate=44100):
    samples = sample_rate * duration_ms // 1000
    return b"\x00\x00" * samples


def test_load_pcm_from_memory(engine_minimized):
    soundmanager = engine_minimized.getSoundManager()
    soundmanager.init()
    clips = engine_minimized.getSoundClipManager()

    clip = clips.loadFromMemory("pcm", _pcm(), fife.MEMORY_AUDIO_PCM_S16LE, 44100, False)
    assert clip

    emitter = soundmanager.createEmitter()
    emitter.setSoundClip(clip)
    assert emitter.getDuration() > 0

    # Drop the proxies before the engine fixture tears the OpenAL context down.
    del emitter, clip


def test_load_ogg_from_memory(engine_minimized):
    soundmanager = engine_minimized.getSoundManager()
    soundmanager.init()
    clips = engine_minimized.getSoundClipManager()

    with open("tests/data/left_right_test.ogg", "rb") as handle:
        data = handle.read()

    clip = clips.loadFromMemory("ogg", data, fife.MEMORY_AUDIO_OGG)
    emitter = soundmanager.createEmitter()
    emitter.setSoundClip(clip)
    assert emitter.getDuration() > 0

    del emitter, clip


def test_load_empty_memory_rejected(engine_minimized):
    clips = engine_minimized.getSoundClipManager()
    with pytest.raises(fife.InvalidArgument):
        clips.loadFromMemory("empty", b"", fife.MEMORY_AUDIO_PCM_S16LE, 44100, False)
