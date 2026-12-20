# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import pytest
from fife.extensions.audio.director import AudioDirector, MusicState
from fife.extensions.audio.mood import MoodParameter
from fife.extensions.audio.playlist import Playlist, Track


class FakePlayer:
    def __init__(self):
        self.calls = []
        self.playing = False
        self.stop_calls = 0

    def play(self, clips, fade_seconds, loop=False):
        self.calls.append((clips, fade_seconds, loop))
        self.playing = True

    def is_playing(self):
        return self.playing

    def stop(self):
        self.playing = False
        self.stop_calls += 1


def _state(name, priority, predicate, track_id):
    return MusicState(
        name=name,
        playlist=Playlist([Track(id=track_id, clips=[track_id])]),
        priority=priority,
        predicate=predicate,
        fade_seconds=0.0,
    )


def test_highest_priority_matching_state_wins():
    player = FakePlayer()
    danger = MoodParameter("danger")
    director = AudioDirector(
        player,
        [
            _state("calm", 0, lambda p: p["danger"] < 0.5, "calm"),
            _state("battle", 10, lambda p: p["danger"] >= 0.5, "battle"),
        ],
        [danger],
    )
    director.set_parameter("danger", 0.8)
    director.update(0.1)
    assert director.active_state == "battle"
    assert player.calls[-1][0] == ["battle"]


def test_state_change_starts_new_track():
    player = FakePlayer()
    danger = MoodParameter("danger")
    director = AudioDirector(
        player,
        [
            _state("calm", 0, lambda p: p["danger"] < 0.5, "calm"),
            _state("battle", 10, lambda p: p["danger"] >= 0.5, "battle"),
        ],
        [danger],
    )
    director.update(0.1)
    assert director.active_state == "calm"
    director.set_parameter("danger", 1.0)
    director.update(0.1)
    assert director.active_state == "battle"
    assert len(player.calls) == 2


def test_finished_track_advances_playlist():
    player = FakePlayer()
    director = AudioDirector(player, [_state("calm", 0, lambda _: True, "calm")])
    director.update(0.1)
    assert len(player.calls) == 1
    player.playing = False
    director.update(0.1)
    assert len(player.calls) == 2


def test_stinger_goes_through_the_injected_player():
    played = []
    director = AudioDirector(
        FakePlayer(), [], stinger_player=lambda clip, bus: played.append((clip, bus))
    )
    director.trigger_stinger("victory")
    assert played == [("victory", "stinger")]


def test_loop_flag_is_forwarded():
    player = FakePlayer()
    director = AudioDirector(player, [_state("calm", 0, lambda _: True, "calm")])
    director.loop = True
    director.update(0.1)
    assert player.calls[-1][2] is True


def test_state_with_empty_playlist_is_safe():
    player = FakePlayer()
    director = AudioDirector(player, [MusicState(name="silent", playlist=Playlist())])
    director.update(0.1)
    assert director.active_state == "silent"
    assert player.calls == []
    assert player.stop_calls == 1


def test_stop_prevents_resurrection():
    player = FakePlayer()
    director = AudioDirector(player, [_state("calm", 0, lambda _: True, "calm")])
    director.update(0.1)
    assert len(player.calls) == 1

    director.stop()
    assert not player.playing

    director.update(0.1)
    assert len(player.calls) == 1


def test_play_next_resumes_after_stop():
    player = FakePlayer()
    director = AudioDirector(player, [_state("calm", 0, lambda _: True, "calm")])
    director.update(0.1)
    director.stop()
    director.play_next()
    assert len(player.calls) == 2


def test_detach_stops_director_activity():
    player = FakePlayer()
    stingers = []
    director = AudioDirector(
        player,
        [_state("calm", 0, lambda _: True, "calm")],
        stinger_player=lambda clip, bus: stingers.append(clip),
    )
    director.update(0.1)
    director.detach()
    director.update(0.1)
    director.trigger_stinger("victory")

    assert len(player.calls) == 1
    assert stingers == []


def test_unknown_parameter_raises():
    director = AudioDirector(FakePlayer(), [], [MoodParameter("danger")])
    with pytest.raises(KeyError):
        director.set_parameter("missing", 1.0)
    with pytest.raises(KeyError):
        director.get_parameter("missing")


def test_priority_ties_keep_the_first_state():
    player = FakePlayer()
    director = AudioDirector(
        player,
        [
            _state("first", 5, lambda _: True, "first"),
            _state("second", 5, lambda _: True, "second"),
        ],
    )
    director.update(0.1)
    assert director.active_state == "first"


def test_no_matching_state_stops_the_player():
    player = FakePlayer()
    director = AudioDirector(player, [_state("calm", 0, lambda _: False, "calm")])
    director.update(0.1)
    assert director.active_state is None
    assert player.stop_calls == 1


def test_director_without_player_is_inert():
    director = AudioDirector(None, [_state("calm", 0, lambda _: True, "calm")])
    director.update(0.1)
    director.stop()  # must not crash


def test_stinger_without_player_is_a_noop():
    director = AudioDirector(FakePlayer(), [])
    director.trigger_stinger("victory")  # no injected stinger player, no crash


def test_get_parameter_returns_the_smoothed_value():
    director = AudioDirector(
        FakePlayer(), [], [MoodParameter("danger", smoothing_seconds=1.0)]
    )
    director.set_parameter("danger", 1.0)
    director.update(0.5)
    assert director.get_parameter("danger") == pytest.approx(0.5)
