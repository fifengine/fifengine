# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import random

from fife.extensions.audio.playlist import Playlist, Track


def _track(track_id, weight=1.0, mood_range=None):
    return Track(id=track_id, clips=[track_id], weight=weight, mood_range=mood_range)


def test_empty_playlist_returns_none():
    assert Playlist().choose() is None


def test_avoid_repeat_excludes_recent_tracks():
    playlist = Playlist([_track("a"), _track("b")], avoid_repeat=1, rng=random.Random(1))
    first = playlist.choose()
    playlist.mark_played(first)
    assert playlist.choose().id != first.id


def test_mood_range_filters_tracks():
    playlist = Playlist(
        [_track("calm", mood_range=(0.0, 0.3)), _track("battle", mood_range=(0.7, 1.0))],
        rng=random.Random(1),
    )
    assert playlist.choose(0.1).id == "calm"
    assert playlist.choose(0.9).id == "battle"


def test_weights_are_respected():
    playlist = Playlist(
        [_track("rare", weight=1.0), _track("common", weight=100.0)],
        avoid_repeat=0,
        rng=random.Random(1),
    )
    picks = [playlist.choose().id for _ in range(50)]
    assert picks.count("common") > picks.count("rare")


def test_history_is_trimmed():
    tracks = [_track("a"), _track("b"), _track("c")]
    playlist = Playlist(tracks, avoid_repeat=2)
    for track in tracks:
        playlist.mark_played(track)
    assert playlist.history == ("b", "c")


def test_all_zero_weights_fall_back_to_uniform_choice():
    playlist = Playlist(
        [_track("a", 0.0), _track("b", 0.0)], avoid_repeat=0, rng=random.Random(3)
    )
    picks = {playlist.choose().id for _ in range(20)}
    assert picks == {"a", "b"}


def test_negative_weights_are_clamped():
    playlist = Playlist(
        [_track("a", -5.0), _track("b", 1.0)], avoid_repeat=0, rng=random.Random(1)
    )
    assert {playlist.choose().id for _ in range(20)} == {"b"}


def test_mood_filter_without_candidates_returns_none():
    playlist = Playlist([_track("calm", mood_range=(0.0, 0.3))], rng=random.Random(1))
    assert playlist.choose(0.9) is None


def test_avoid_repeat_zero_keeps_no_history():
    playlist = Playlist([_track("a")], avoid_repeat=0)
    playlist.mark_played(_track("a"))
    assert playlist.history == ()


def test_add_appends_tracks():
    playlist = Playlist()
    playlist.add(_track("a"))
    assert playlist.choose().id == "a"


def test_recent_tracks_return_when_pool_is_exhausted():
    playlist = Playlist([_track("a")], avoid_repeat=1, rng=random.Random(1))
    track = playlist.choose()
    playlist.mark_played(track)
    assert playlist.choose().id == "a"
