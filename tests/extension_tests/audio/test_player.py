# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

from fife.extensions.audio.player import CrossfadeAudioPlayer


class FakeCrossfadePlayer:
    def __init__(self):
        self.active = -1
        self.prepared = []
        self.added = []
        self.played = []
        self.stopped = []

    def getActiveDeck(self):
        return self.active

    def prepareDeck(self, deck):
        self.prepared.append(deck)

    def addClipToDeck(self, deck, clip):
        self.added.append((deck, clip))

    def playDeck(self, deck, fade_seconds, loop=False):
        self.played.append((deck, fade_seconds, loop))
        self.active = deck

    def isPlaying(self):
        return self.active != -1

    def stop(self, fade_seconds=0.0):
        self.stopped.append(fade_seconds)
        self.active = -1


class FakeClipManager:
    def get(self, name):
        return f"clip:{name}"


def test_play_chooses_idle_deck_and_resolves_clips():
    raw = FakeCrossfadePlayer()
    player = CrossfadeAudioPlayer(raw, FakeClipManager())

    player.play(["a", "b"], 1.5, loop=True)

    assert raw.prepared == [0]
    assert raw.added == [(0, "clip:a"), (0, "clip:b")]
    assert raw.played == [(0, 1.5, True)]

    player.play(["c"], 0.0)
    assert raw.prepared[-1] == 1
    assert raw.played[-1] == (1, 0.0, False)


def test_play_on_deck_and_stop():
    raw = FakeCrossfadePlayer()
    player = CrossfadeAudioPlayer(raw, FakeClipManager())

    player.play_on_deck(1, ["a"], 0.5)
    assert raw.prepared == [1]
    assert raw.played == [(1, 0.5, False)]

    player.stop()
    assert raw.stopped == [0.0]


def test_empty_clip_list_does_nothing():
    raw = FakeCrossfadePlayer()
    player = CrossfadeAudioPlayer(raw, FakeClipManager())

    player.play([], 1.0)
    assert raw.prepared == []
    assert raw.played == []


def test_idle_deck_alternates():
    raw = FakeCrossfadePlayer()
    player = CrossfadeAudioPlayer(raw, FakeClipManager())
    assert player.active_deck == -1

    player.play(["a"], 0.0)
    assert player.active_deck == 0

    player.play(["b"], 0.0)
    assert player.active_deck == 1


def test_is_playing_follows_the_raw_player():
    raw = FakeCrossfadePlayer()
    player = CrossfadeAudioPlayer(raw, FakeClipManager())
    assert not player.is_playing()

    player.play(["a"], 0.0)
    assert player.is_playing()

    player.stop()
    assert not player.is_playing()
