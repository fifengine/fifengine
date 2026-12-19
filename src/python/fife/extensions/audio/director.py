# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Selects music states from mood parameters and drives a crossfade player."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Callable, Iterable

from fife.extensions.audio.mood import MoodParameter
from fife.extensions.audio.playlist import Playlist, Track


@dataclass
class MusicState:
    """A named playlist selected by a predicate over smoothed parameters."""

    name: str
    playlist: Playlist
    priority: int = 0
    predicate: Callable[[dict[str, float]], bool] = lambda _: True
    fade_seconds: float = 2.0


class AudioDirector:
    """Chooses the active music state and keeps the player fed.

    The player is duck-typed: it needs ``play(clips, fade_seconds)``,
    ``is_playing()`` and ``stop()``. That keeps the director testable
    without an audio device.
    """

    def __init__(
        self,
        player,
        states: Iterable[MusicState],
        parameters: Iterable[MoodParameter] = (),
        stinger_player: Callable[[str, str], None] | None = None,
    ) -> None:
        self._player = player
        self._states = list(states)
        self._parameters = {parameter.name: parameter for parameter in parameters}
        self._stinger_player = stinger_player
        self._active_state: MusicState | None = None
        self._current_track: Track | None = None
        self._loop = False
        self._stopped = False

    def set_parameter(self, name: str, value: float) -> None:
        if name not in self._parameters:
            raise KeyError(name)
        self._parameters[name].set_target(value)

    def get_parameter(self, name: str) -> float:
        return self._parameters[name].value

    def update(self, delta_seconds: float) -> None:
        if self._player is None:
            return

        values = {
            name: parameter.update(delta_seconds)
            for name, parameter in self._parameters.items()
        }
        state = self._select_state(values)
        if state is not self._active_state:
            self._active_state = state
            self._current_track = None
            if not self._stopped:
                self._advance()
        elif not self._stopped and not self._player.is_playing():
            self._advance()

    def _select_state(self, values: dict[str, float]) -> MusicState | None:
        best = None
        for state in self._states:
            if state.predicate(values) and (best is None or state.priority > best.priority):
                best = state
        return best

    def _advance(self) -> Track | None:
        if self._active_state is None:
            self._player.stop()
            self._current_track = None
            return None

        mood = (
            self._parameters["danger"].value
            if "danger" in self._parameters
            else None
        )
        track = self._active_state.playlist.choose(mood)
        if track is None:
            self._player.stop()
            self._current_track = None
            return None

        self._active_state.playlist.mark_played(track)
        self._player.play(track.clips, self._active_state.fade_seconds, loop=self._loop)
        self._current_track = track
        return track

    def play_next(self) -> Track | None:
        """Resumes playback and advances to the next track."""
        self._stopped = False
        return self._advance()

    def stop(self) -> None:
        """Stops playback until play_next() is called."""
        self._stopped = True
        self._current_track = None
        if self._player is not None:
            self._player.stop()

    def detach(self) -> None:
        """Releases the player and stinger references (for teardown)."""
        self._stopped = True
        self._player = None
        self._stinger_player = None
        self._active_state = None
        self._current_track = None

    def trigger_stinger(self, clip: str, bus: str = "stinger") -> None:
        if self._stinger_player is not None:
            self._stinger_player(clip, bus)

    @property
    def loop(self) -> bool:
        return self._loop

    @loop.setter
    def loop(self, value: bool) -> None:
        self._loop = bool(value)

    @property
    def active_state(self) -> str | None:
        return self._active_state.name if self._active_state is not None else None

    @property
    def current_track(self) -> Track | None:
        return self._current_track
