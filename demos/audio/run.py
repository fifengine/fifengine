#!/usr/bin/env python

# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""FIFE audio playground."""

import functools
import time

from fife import fife
from fife.extensions import pychan
from fife.extensions.audio.director import AudioDirector, MusicState
from fife.extensions.audio.mood import MoodParameter
from fife.extensions.audio.player import CrossfadeAudioPlayer
from fife.extensions.audio.playlist import Playlist, Track
from fife.extensions.pychan import pychanbasicapplication

import content


def audio_action(method):
    """Skips an audio callback when the engine has no audio."""

    @functools.wraps(method)
    def wrapper(self, *args, **kwargs):
        # PyChan injects the widget and event; explicit arguments are kept.
        kwargs.pop("widget", None)
        kwargs.pop("event", None)
        if not self.audio_ok or self._audio_shutdown:
            return None
        return method(self, *args, **kwargs)

    return wrapper


class WindowMover(fife.IKeyListener):
    """Moves the SDL window with Ctrl+arrow keys (useful without a window manager)."""

    STEP = 32

    def __init__(self, engine, position):
        self._engine = engine
        self._position = position
        fife.IKeyListener.__init__(self)
        engine.getEventManager().addKeyListener(self)

    def keyPressed(self, event):
        if not event.isControlPressed():
            return
        deltas = {
            fife.Key.LEFT: (-self.STEP, 0),
            fife.Key.RIGHT: (self.STEP, 0),
            fife.Key.UP: (0, -self.STEP),
            fife.Key.DOWN: (0, self.STEP),
        }
        delta = deltas.get(event.getKey().getValue())
        if delta is None:
            return
        self._position[0] = max(0, self._position[0] + delta[0])
        self._position[1] = max(0, self._position[1] + delta[1])
        self._engine.getWindow().setPosition(*self._position)
        event.consume()

    def keyReleased(self, event):
        pass


class AudioDemoApplication(pychanbasicapplication.PychanApplicationBase):
    """Playground window for the FIFE audio layer."""

    def __init__(self, auto_quit_seconds=None):
        super().__init__()
        pychan.manager.hook.guimanager.setDefaultFont("FreeSans", 12)

        self.soundmanager = self.engine.getSoundManager()
        self.soundmanager.init()
        self.clips = self.engine.getSoundClipManager()
        self.audio_ok = self.soundmanager.isActive()
        print("audio:", "ok" if self.audio_ok else "unavailable")

        self._last_time = time.perf_counter()
        self._auto_quit_at = (
            time.perf_counter() + auto_quit_seconds if auto_quit_seconds is not None else None
        )
        self._audio_shutdown = True
        self._loop = False
        self._deck_tracks = {0: "-", 1: "-"}
        self._reverb_effect = None
        self._lowpass_filter = None
        self._reverb_on = False
        self._lowpass_on = False
        self._window_position = self._initial_window_position()

        self._build_catalogue()
        if self.audio_ok:
            self._load_content()
            self._build_audio()
            self._audio_shutdown = False

        self._build_gui()
        self._window_mover = WindowMover(self.engine, self._window_position)

    def _initial_window_position(self):
        x = int(self._finalSetting.get("WindowPositionX", 200))
        y = int(self._finalSetting.get("WindowPositionY", 100))
        return [x if x >= 0 else 200, y if y >= 0 else 100]

    def _build_catalogue(self):
        self._tracks = {
            "calm": Track("calm", ["track:calm:0"], mood_range=(0.0, 0.45)),
            "tense": Track("tense", ["track:tense:0"], mood_range=(0.3, 0.8)),
            "battle": Track(
                "battle",
                ["track:battle:0", "track:battle:1", "track:battle:2"],
                mood_range=(0.6, 1.0),
            ),
            "victory": Track("victory", ["track:victory:0"]),
        }
        self._track_lookup = {track.id: track for track in self._tracks.values()}

    def _load_content(self):
        self._track_pcm = content.build_tracks()
        self._effect_pcm = content.build_effects()
        self._voice_pcm = content.build_voices()

        for name, stems in self._track_pcm.items():
            for index, pcm in enumerate(stems):
                self.clips.loadFromMemory(
                    f"track:{name}:{index}",
                    pcm,
                    fife.MEMORY_AUDIO_PCM_S16LE,
                    content.SAMPLE_RATE,
                    False,
                )
        for name, pcm in self._effect_pcm.items():
            self.clips.loadFromMemory(
                f"effect:{name}", pcm, fife.MEMORY_AUDIO_PCM_S16LE, content.SAMPLE_RATE, False
            )
        for name, pcm in self._voice_pcm.items():
            self.clips.loadFromMemory(
                f"voice:{name}", pcm, fife.MEMORY_AUDIO_PCM_S16LE, content.SAMPLE_RATE, False
            )

    def _build_audio(self):
        self.music_bus = self.soundmanager.createBus("music")
        self.sfx_bus = self.soundmanager.createBus("sfx")
        self.speech_bus = self.soundmanager.createBus("speech")
        self.stinger_bus = self.soundmanager.createBus("stinger")
        self.music_bus.setGain(0.8)
        self.sfx_bus.setGain(0.8)
        self.speech_bus.setGain(0.9)
        self.stinger_bus.setGain(0.8)

        self.raw_player = fife.CrossfadePlayer(self.soundmanager, "music")
        self.player = CrossfadeAudioPlayer(self.raw_player, self.clips)
        self.soundmanager.duck("music", "speech", -12.0, 0.1, 0.4)
        self.soundmanager.duck("music", "stinger", -12.0, 0.1, 0.4)

        self.danger = MoodParameter("danger", smoothing_seconds=1.0, hysteresis=0.1)
        calm = MusicState(
            "calm",
            Playlist([self._tracks["calm"]]),
            priority=0,
            predicate=lambda _: not self.danger.is_above(0.33),
            fade_seconds=2.0,
        )
        tense = MusicState(
            "tense",
            Playlist([self._tracks["tense"]]),
            priority=10,
            predicate=lambda _: self.danger.is_above(0.33) and not self.danger.is_above(0.66),
            fade_seconds=1.5,
        )
        battle = MusicState(
            "battle",
            Playlist([self._tracks["battle"]]),
            priority=20,
            predicate=lambda _: self.danger.is_above(0.66),
            fade_seconds=1.0,
        )
        self.director = AudioDirector(
            self.player,
            [calm, tense, battle],
            [self.danger],
            stinger_player=self._play_stinger,
        )

    def _build_gui(self):
        self.gui = pychan.loadXML("gui/audio_demo.xml")
        backend = self.engine.getRenderBackend()
        self.gui.min_size = (backend.getScreenWidth(), backend.getScreenHeight())
        events = {
            "quitButton": self.quit,
            "play_a": lambda: self._play_selected(0),
            "play_b": lambda: self._play_selected(1),
            "next": self._next_track,
            "stop": self._stop,
            "loop": self._toggle_loop,
            "bell": lambda: self._play_effect("bell"),
            "error": lambda: self._play_effect("error"),
            "success": lambda: self._play_effect("success"),
            "click": lambda: self._play_effect("click"),
            "build": lambda: self._play_effect("build"),
            "victory": self._play_victory,
            "advisor": lambda: self._queue_voice("advisor"),
            "treasurer": lambda: self._queue_voice("treasurer"),
            "captain": lambda: self._queue_voice("captain"),
            "trader": lambda: self._queue_voice("trader"),
            "mood": self._mood_changed,
            "music_volume": self._music_volume_changed,
            "sfx_volume": self._sfx_volume_changed,
            "master_volume": self._master_volume_changed,
            "mute": self._toggle_mute,
            "reverb": self._toggle_reverb,
            "lowpass": self._toggle_lowpass,
            "playlist": self._playlist_selected,
        }
        self.gui.mapEvents(events)
        self._populate_playlist()
        self.gui.show()

        self.gui.findChild(name="music_volume").value = 0.8
        self.gui.findChild(name="sfx_volume").value = 0.8
        self.gui.findChild(name="master_volume").value = 0.5
        self._refresh_ui()

    def _populate_playlist(self):
        self._playlist_items = ["calm", "tense", "battle"]
        self.gui.findChild(name="playlist").items = self._playlist_items

    def _selected_track(self):
        selected = self.gui.findChild(name="playlist").selected_item
        return self._track_lookup.get(selected) if selected is not None else None

    def _idle_deck(self):
        return 0 if self.raw_player.getActiveDeck() != 0 else 1

    def _deck_emitters(self):
        emitters = []
        for deck in (0, 1):
            for index in range(self.raw_player.getDeckEmitterCount(deck)):
                emitter = self.raw_player.getDeckEmitter(deck, index)
                if emitter is not None:
                    emitters.append(emitter)
        return emitters

    # ------------------------------------------------------------- callbacks
    @audio_action
    def _play_selected(self, deck):
        track = self._selected_track() or self.director.current_track or self._tracks["calm"]
        self.player.play_on_deck(deck, track.clips, 1.5, self._loop)
        self._deck_tracks[deck] = track.id

    @audio_action
    def _next_track(self):
        track = self.director.play_next()
        if track is not None:
            deck = self.raw_player.getActiveDeck()
            if deck != -1:
                self._deck_tracks[deck] = track.id

    @audio_action
    def _stop(self):
        self.player.stop()
        self._clear_short_sounds()
        self._deck_tracks = {0: "-", 1: "-"}

    @audio_action
    def _play_effect(self, name):
        self.soundmanager.queueSound(self.clips.get(f"effect:{name}"), "sfx", 5)

    @audio_action
    def _queue_voice(self, name):
        self.soundmanager.queueSound(self.clips.get(f"voice:{name}"), "speech", 5)

    @audio_action
    def _play_victory(self):
        self.director.trigger_stinger("track:victory:0")

    def _play_stinger(self, clip, bus):
        self.soundmanager.queueSound(self.clips.get(clip), bus, 100, True)

    def _clear_short_sounds(self):
        for group in ("speech", "sfx", "stinger"):
            self.soundmanager.clearQueuedSounds(group)

    @audio_action
    def _mood_changed(self):
        self.director.set_parameter("danger", float(self.gui.findChild(name="mood").value))

    @audio_action
    def _music_volume_changed(self):
        self.music_bus.setGain(float(self.gui.findChild(name="music_volume").value))

    @audio_action
    def _sfx_volume_changed(self):
        self.sfx_bus.setGain(float(self.gui.findChild(name="sfx_volume").value))

    @audio_action
    def _master_volume_changed(self):
        self.soundmanager.setVolume(float(self.gui.findChild(name="master_volume").value))

    @audio_action
    def _toggle_mute(self):
        if self.gui.findChild(name="mute").marked:
            self.soundmanager.mute()
        else:
            self.soundmanager.unmute()

    @audio_action
    def _toggle_loop(self):
        self._loop = self.gui.findChild(name="loop").marked
        self.director.loop = self._loop

    @audio_action
    def _playlist_selected(self):
        track = self._selected_track()
        if track is not None:
            deck = self._idle_deck()
            self.player.play_on_deck(deck, track.clips, 1.5, self._loop)
            self._deck_tracks[deck] = track.id

    @audio_action
    def _toggle_reverb(self):
        self._reverb_on = not self._reverb_on
        if self._reverb_on and self._reverb_effect is None:
            self._reverb_effect = self.soundmanager.createSoundEffectPreset(fife.SE_PRESET_ARENA)
            self.soundmanager.enableSoundEffect(self._reverb_effect)
        if not self._reverb_on and self._reverb_effect is not None:
            for emitter in self._deck_emitters():
                self.soundmanager.removeEmitterFromSoundEffect(self._reverb_effect, emitter)

    @audio_action
    def _toggle_lowpass(self):
        self._lowpass_on = not self._lowpass_on
        if self._lowpass_on and self._lowpass_filter is None:
            self._lowpass_filter = self.soundmanager.createSoundFilter(fife.SF_FILTER_LOWPASS)
            self._lowpass_filter.setGain(0.8)
            self._lowpass_filter.setGainHf(0.2)
            self.soundmanager.enableDirectSoundFilter(self._lowpass_filter)
        if not self._lowpass_on and self._lowpass_filter is not None:
            for emitter in self._deck_emitters():
                self.soundmanager.removeEmitterFromDirectSoundFilter(self._lowpass_filter, emitter)

    def _sync_effects(self):
        if not self._reverb_on and not self._lowpass_on:
            return
        for emitter in self._deck_emitters():
            # startDeck() resets emitters, so reconcile against their real state.
            if self._reverb_on and emitter.getEffectCount() == 0:
                self.soundmanager.addEmitterToSoundEffect(self._reverb_effect, emitter)
            if self._lowpass_on and emitter.getDirectFilter() is None:
                self.soundmanager.addEmitterToDirectSoundFilter(self._lowpass_filter, emitter)

    # ------------------------------------------------------------- main loop
    def _pump(self):
        now = time.perf_counter()
        delta = now - self._last_time
        self._last_time = now

        if self.audio_ok and not self._audio_shutdown:
            before = self.director.current_track
            self.director.update(delta)
            after = self.director.current_track
            if after is not before:
                deck = self.raw_player.getActiveDeck()
                if after is not None and deck != -1:
                    self._deck_tracks[deck] = after.id
                elif after is None:
                    self._deck_tracks = {0: "-", 1: "-"}
            self.raw_player.update()
            self._sync_effects()

        self._refresh_ui()

        if self._auto_quit_at is not None and now >= self._auto_quit_at:
            self._auto_quit_at = None
            self.quit()

    def _refresh_ui(self):
        status = self.gui.findChild(name="status")
        if not self.audio_ok or self._audio_shutdown:
            status.text = "state: - | active: - (audio unavailable)"
            return

        active = self.raw_player.getActiveDeck()

        for deck, prefix in ((0, "deck_a"), (1, "deck_b")):
            self.gui.findChild(name=f"{prefix}_title").text = self._deck_tracks[deck]
            self.gui.findChild(name=f"{prefix}_state").text = "active" if deck == active else "idle"
            self.gui.findChild(name=f"{prefix}_gain").value = int(self.raw_player.getDeckGain(deck) * 100)

        self.gui.findChild(name="mood_value").text = f"{self.danger.value:.2f}"
        state = self.director.active_state or "-"
        status.text = f"state: {state} | active: {active if active != -1 else '-'}"

    def _shutdown_audio(self):
        if self._audio_shutdown:
            return
        self._audio_shutdown = True
        if self.director is not None:
            self.director.stop()
            self.director.detach()
            self.director = None
        # Drop every reference to the C++ player before engine.destroy().
        self.player = None
        self.raw_player = None
        self._clear_short_sounds()

    def run(self):
        # Same as the base run(), but audio is released before engine.destroy().
        self._eventlistener = self.createListener()
        self.engine.initializePumping()
        try:
            return self.mainLoop()
        finally:
            self._shutdown_audio()
            self.engine.finalizePumping()
            self.engine.destroy()


if __name__ == "__main__":
    import sys

    auto_quit = None
    if "--auto-quit" in sys.argv:
        index = sys.argv.index("--auto-quit")
        auto_quit = float(sys.argv[index + 1])
    AudioDemoApplication(auto_quit).run()
