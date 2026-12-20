# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Adapter from the SWIG CrossfadePlayer to the director's player protocol."""

from __future__ import annotations


class CrossfadeAudioPlayer:
    """Resolves clip names and drives a ``fife.CrossfadePlayer``.

    The SWIG player deals in ``SoundClip`` objects and single calls; this
    adapter accepts a list of clip names and hides the
    prepare/add/playDeck sequence.
    """

    def __init__(self, player, clip_manager) -> None:
        self._player = player
        self._clips = clip_manager

    @property
    def active_deck(self) -> int:
        """The active deck index, or -1 when idle.

        Returns
        -------
            The active deck index.
        """
        return self._player.getActiveDeck()

    def _idle_deck(self) -> int:
        return 0 if self._player.getActiveDeck() != 0 else 1

    def play(self, clips: list[str], fade_seconds: float, loop: bool = False) -> None:
        """Play clips on the idle deck."""
        self.play_on_deck(self._idle_deck(), clips, fade_seconds, loop)

    def play_on_deck(
        self,
        deck: int,
        clips: list[str],
        fade_seconds: float,
        loop: bool = False,
    ) -> None:
        """Play clips on a specific deck."""
        if not clips:
            return
        self._player.prepareDeck(deck)
        for name in clips:
            self._player.addClipToDeck(deck, self._clips.get(name))
        self._player.playDeck(deck, fade_seconds, loop)

    def is_playing(self) -> bool:
        """Return whether a deck is playing.

        Returns
        -------
            True while a deck is active.
        """
        return self._player.isPlaying()

    def stop(self) -> None:
        """Stop both decks."""
        self._player.stop(0.0)
