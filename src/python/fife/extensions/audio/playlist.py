# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Weighted, no-repeat playlists for music cues."""

from __future__ import annotations

import random
from collections import deque
from collections.abc import Iterable
from dataclasses import dataclass, field


@dataclass
class Track:
    """One playable cue.

    ``clips`` holds clip names; the sound layer resolves them. A track may
    describe several synchronized stems. ``mood_range`` is an inclusive
    ``(minimum, maximum)`` filter used by Playlist.choose().
    """

    id: str
    clips: list[str]
    tags: set[str] = field(default_factory=set)
    weight: float = 1.0
    mood_range: tuple[float, float] | None = None


class Playlist:
    """Chooses tracks by weight while avoiding recent repeats."""

    def __init__(
        self,
        tracks: Iterable[Track] = (),
        avoid_repeat: int = 1,
        rng: random.Random | None = None,
    ) -> None:
        self._tracks = list(tracks)
        self._avoid_repeat = max(0, int(avoid_repeat))
        self._rng = rng or random.Random()
        self._history: deque[str] = deque(maxlen=self._avoid_repeat)

    def add(self, track: Track) -> None:
        """Add a track to the playlist."""
        self._tracks.append(track)

    def choose(self, mood: float | None = None) -> Track | None:
        """Choose a weighted track, optionally filtered by mood.

        Returns
        -------
            The chosen track, or None when the playlist is empty.
        """
        candidates = list(self._tracks)
        if mood is not None:
            candidates = [
                track
                for track in candidates
                if track.mood_range is None
                or track.mood_range[0] <= mood <= track.mood_range[1]
            ]
        if not candidates:
            return None

        recent = set(self._history)
        fresh = [track for track in candidates if track.id not in recent]
        pool = fresh or candidates

        weights = [max(0.0, track.weight) for track in pool]
        if sum(weights) <= 0.0:
            return self._rng.choice(pool)
        return self._rng.choices(pool, weights=weights, k=1)[0]

    def mark_played(self, track: Track) -> None:
        """Remember a played track so it is avoided next time."""
        self._history.append(track.id)

    @property
    def history(self) -> tuple[str, ...]:
        """The recently played track ids.

        Returns
        -------
            The ids still in the no-repeat window.
        """
        return tuple(self._history)
