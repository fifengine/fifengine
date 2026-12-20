#!/usr/bin/env python

# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""FIFE audio playground."""

import functools
import time

from fife import fife, fifechan
from fife.extensions import pychan
from fife.extensions.audio.director import AudioDirector, MusicState
from fife.extensions.audio.mood import MoodParameter
from fife.extensions.audio.player import CrossfadeAudioPlayer
from fife.extensions.audio.playlist import Playlist, Track
from fife.extensions.pychan import pychanbasicapplication
from fife.extensions.pychan.dialogs import yesNo
from fife.extensions.pychan.widgets import Button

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

    DISPLAY_NAMES = {
        "calm": "Calm Harbour",
        "calm_b": "Calm Harbour II",
        "tense": "Tense Waters",
        "tense_b": "Tense Waters II",
        "battle": "Sea Battle",
        "victory": "Victory",
    }

    SHORT_NAMES = {
        "calm": "Calm",
        "calm_b": "Calm II",
        "tense": "Tense",
        "tense_b": "Tense II",
        "battle": "Battle",
        "victory": "Victory",
    }

    def __init__(self, auto_quit_seconds=None, screenshot_path=None):
        super().__init__()
        pychan.manager.hook.guimanager.setDefaultFont("FreeSans", 12)

        self.soundmanager = self.engine.getSoundManager()
        self.soundmanager.init()
        self.clips = self.engine.getSoundClipManager()
        self.audio_ok = self.soundmanager.isActive()
        print("audio:", "ok" if self.audio_ok else "unavailable")

        self._last_time = time.perf_counter()
        self._auto_quit_at = (
            time.perf_counter() + auto_quit_seconds
            if auto_quit_seconds is not None
            else None
        )
        self._screenshot_path = screenshot_path
        self._screenshot_at = (
            time.perf_counter() + 0.75 if screenshot_path is not None else None
        )
        self._audio_shutdown = True
        self._loop = False
        self._muted = False
        self._deck_tracks = {0: "-", 1: "-"}
        self._selected_track_id = "calm"
        self._playlist_buttons = {}
        self._reverb_effect = None
        self._lowpass_filter = None
        self._reverb_on = False
        self._lowpass_on = False
        self._log_lines = []
        self._meter_handlers = {}
        self._meter_scales = {}
        self._start_time = time.perf_counter()
        self._last_state = None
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
            "calm_b": Track("calm_b", ["track:calm_b:0"], mood_range=(0.0, 0.45)),
            "tense": Track("tense", ["track:tense:0"], mood_range=(0.3, 0.8)),
            "tense_b": Track("tense_b", ["track:tense_b:0"], mood_range=(0.3, 0.8)),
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
                f"effect:{name}",
                pcm,
                fife.MEMORY_AUDIO_PCM_S16LE,
                content.SAMPLE_RATE,
                False,
            )
        for name, pcm in self._voice_pcm.items():
            self.clips.loadFromMemory(
                f"voice:{name}",
                pcm,
                fife.MEMORY_AUDIO_PCM_S16LE,
                content.SAMPLE_RATE,
                False,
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
            Playlist([self._tracks["calm"], self._tracks["calm_b"]]),
            priority=0,
            predicate=lambda _: not self.danger.is_above(0.33),
            fade_seconds=2.0,
        )
        tense = MusicState(
            "tense",
            Playlist([self._tracks["tense"], self._tracks["tense_b"]]),
            priority=10,
            predicate=lambda _: self.danger.is_above(0.33)
            and not self.danger.is_above(0.66),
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
            "quitButton": self._confirm_quit,
            "mix_a": self._mix_a,
            "mix_b": self._mix_b,
            "mood_down": lambda: self._nudge_meter("mood", -0.05),
            "mood_up": lambda: self._nudge_meter("mood", 0.05),
            "music_volume_down": lambda: self._nudge_meter("music_volume", -0.05),
            "music_volume_up": lambda: self._nudge_meter("music_volume", 0.05),
            "sfx_volume_down": lambda: self._nudge_meter("sfx_volume", -0.05),
            "sfx_volume_up": lambda: self._nudge_meter("sfx_volume", 0.05),
            "master_volume_down": lambda: self._nudge_meter("master_volume", -0.05),
            "master_volume_up": lambda: self._nudge_meter("master_volume", 0.05),
            "play_a": lambda: self._play_selected(0),
            "play_b": lambda: self._play_selected(1),
            "play_selected": self._play_selected_track,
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
            "mute": self._toggle_mute,
            "reverb": self._toggle_reverb,
            "lowpass": self._toggle_lowpass,
        }
        self.gui.mapEvents(events)
        self._bind_meter("crossfader", (0.0, 1.0), self._crossfader_changed, invert=True)
        self._bind_meter("mood", (0.0, 1.0), self._mood_changed)
        self._bind_meter("music_volume", (0.0, 1.0), self._music_volume_changed)
        self._bind_meter("sfx_volume", (0.0, 1.0), self._sfx_volume_changed)
        self._bind_meter("master_volume", (0.0, 1.0), self._master_volume_changed)

        self._populate_playlist()
        self.gui.show()

        self.gui.findChild(name="crossfader").value = 100
        self._update_crossfade_label()
        self.gui.findChild(name="music_volume").value = 80
        self.gui.findChild(name="sfx_volume").value = 80
        self.gui.findChild(name="master_volume").value = 50
        self._music_volume_changed(0.8)
        self._sfx_volume_changed(0.8)
        self._master_volume_changed(0.5)
        self._log_event("Audio ready" if self.audio_ok else "Audio unavailable")
        if self.audio_ok:
            self._log_event("5 tracks loaded")
            self._log_event(f"Music bus {int(self.music_bus.getGain() * 100)}%")
            self._log_event("Director ready")
        self._refresh_ui()

    def _populate_playlist(self):
        self._playlist_items = ["calm", "calm_b", "tense", "tense_b", "battle"]
        container = self.gui.findChild(name="playlist")
        container.removeAllChildren()
        self._playlist_buttons = {}

        for track_id in self._playlist_items:
            button = Button(
                text=self._display_name(track_id),
                min_size=(0, 26),
                max_size=(100000, 30),
            )
            button.font = "Mono"
            button.hexpand = True
            button.real_widget.setAlignment(fifechan.Graphics.Alignment_Left)
            button.capture(
                lambda event=None, widget=None, tid=track_id: self._select_track(tid),
                "action",
            )
            container.addChild(button)
            self._playlist_buttons[track_id] = button

        self._refresh_playlist()

    def _refresh_playlist(self):
        active = self.raw_player.getActiveDeck() if self.audio_ok else -1
        playing = self._deck_tracks.get(active, "-") if active != -1 else "-"
        for track_id, button in self._playlist_buttons.items():
            marker = "> " if track_id == playing else "  "
            button.text = marker + self._display_name(track_id)
            button.base_color = (
                (60, 90, 130) if track_id == self._selected_track_id else (52, 56, 66)
            )

    def _select_track(self, track_id):
        self._selected_track_id = track_id
        self._refresh_playlist()
        self._log_event(f"Selected {self._display_name(track_id)}")

    def _selected_track(self):
        return self._track_lookup.get(self._selected_track_id)

    def _idle_deck(self):
        return 0 if self.raw_player.getActiveDeck() != 0 else 1

    def _bind_meter(self, name, scale, callback, invert=False):
        widget = self.gui.findChild(name=name)
        self._meter_handlers[name] = callback
        self._meter_scales[name] = (scale, invert)

        def apply(fraction, meter=widget, limits=scale, handler=callback, flip=invert):
            fraction = min(1.0, max(0.0, fraction))
            meter.value = int((1.0 - fraction if flip else fraction) * 100)
            handler(limits[0] + fraction * (limits[1] - limits[0]))

        def drag(event, meter=widget):
            meter.requestFocus()
            self._focus_meter(name)
            apply(event.getX() / max(1, meter.width))

        def key(event):
            key_value = event.getKey().getValue()
            if key_value == fife.Key.LEFT:
                self._focus_meter(name)
                self._nudge_meter(name, -0.05)
            elif key_value == fife.Key.RIGHT:
                self._focus_meter(name)
                self._nudge_meter(name, 0.05)
            else:
                return
            event.consume()

        widget.is_focusable = True
        widget.capture(drag, "mousePressed")
        widget.capture(drag, "mouseDragged")
        widget.capture(key, "keyPressed")

    def _focus_meter(self, name):
        for meter_name in self._meter_scales:
            meter = self.gui.findChild(name=meter_name)
            if meter is not None and meter.parent is not None:
                meter.parent.border_color = (
                    (235, 180, 70) if meter_name == name else (130, 136, 150)
                )

    def _nudge_meter(self, name, step):
        meter = self.gui.findChild(name=name)
        scale, invert = self._meter_scales[name]
        display = meter.value / 100.0
        fraction = 1.0 - display if invert else display
        fraction = min(1.0, max(0.0, fraction + step))
        meter.value = int((1.0 - fraction if invert else fraction) * 100)
        self._meter_handlers[name](scale[0] + fraction * (scale[1] - scale[0]))

    def _set_meter_display(self, name, display):
        meter = self.gui.findChild(name=name)
        scale, invert = self._meter_scales[name]
        meter.value = int(min(1.0, max(0.0, display)) * 100)
        fraction = 1.0 - meter.value / 100.0 if invert else meter.value / 100.0
        self._meter_handlers[name](scale[0] + fraction * (scale[1] - scale[0]))

    def _mix_a(self):
        self._set_meter_display("crossfader", 1.0)

    def _mix_b(self):
        self._set_meter_display("crossfader", 0.0)

    def _deck_emitters(self):
        emitters = []
        for deck in (0, 1):
            for index in range(self.raw_player.getDeckEmitterCount(deck)):
                emitter = self.raw_player.getDeckEmitter(deck, index)
                if emitter is not None:
                    emitters.append(emitter)
        return emitters

    # ------------------------------------------------------------- callbacks
    def _log_event(self, message):
        elapsed = time.perf_counter() - self._start_time
        self._log_lines.append(f"[{elapsed:.1f}s] {message}")
        self._log_lines = self._log_lines[-50:]
        log = self.gui.findChild(name="event_log")
        if log is not None:
            log.text = "\n".join(self._log_lines)

    def _display_name(self, track_id):
        return self.DISPLAY_NAMES.get(track_id, track_id)

    def _short_name(self, track_id):
        return self.SHORT_NAMES.get(track_id, track_id)

    @audio_action
    def _play_selected(self, deck):
        track = self._selected_track()
        if track is None:
            self._log_event("Select a track first")
            return
        self.player.play_on_deck(deck, track.clips, 1.5, self._loop)
        self._deck_tracks[deck] = track.id
        self._refresh_playlist()
        self._log_event(
            f"Playing {self._display_name(track.id)} on Deck {'A' if deck == 0 else 'B'}"
        )

    @audio_action
    def _play_selected_track(self):
        track = self._selected_track()
        if track is None:
            self._log_event("Select a track first")
            return
        deck = self._idle_deck()
        self.player.play_on_deck(deck, track.clips, 1.5, self._loop)
        self._deck_tracks[deck] = track.id
        self._refresh_playlist()
        self._log_event(
            f"Playing {self._display_name(track.id)} on Deck {'A' if deck == 0 else 'B'}"
        )

    @audio_action
    def _next_track(self):
        track = self.director.play_next()
        if track is not None:
            deck = self.raw_player.getActiveDeck()
            if deck != -1:
                self._deck_tracks[deck] = track.id
            self._refresh_playlist()
            self._log_event(f"Next: {self._display_name(track.id)}")

    @audio_action
    def _stop(self):
        self.player.stop()
        self._clear_short_sounds()
        self._deck_tracks = {0: "-", 1: "-"}
        self._refresh_playlist()
        self._log_event("Stopped")

    @audio_action
    def _play_effect(self, name):
        self.soundmanager.queueSound(self.clips.get(f"effect:{name}"), "sfx", 5)
        self._log_event(f"Effect: {name}")

    @audio_action
    def _queue_voice(self, name):
        self.soundmanager.queueSound(self.clips.get(f"voice:{name}"), "speech", 5)
        self._log_event(f"Voice queued: {name}")

    @audio_action
    def _play_victory(self):
        self.director.trigger_stinger("track:victory:0")
        self._log_event("Victory stinger")

    def _play_stinger(self, clip, bus):
        self.soundmanager.queueSound(self.clips.get(clip), bus, 100, True)

    def _clear_short_sounds(self):
        for group in ("speech", "sfx", "stinger"):
            self.soundmanager.clearQueuedSounds(group)

    @audio_action
    def _mood_changed(self, value):
        self.director.set_parameter("danger", value)

    @audio_action
    def _music_volume_changed(self, value):
        self.music_bus.setGain(value)
        self.gui.findChild(name="music_volume_value").text = f"{int(value * 100)}%"

    @audio_action
    def _sfx_volume_changed(self, value):
        self.sfx_bus.setGain(value)
        self.gui.findChild(name="sfx_volume_value").text = f"{int(value * 100)}%"

    @audio_action
    def _master_volume_changed(self, value):
        self.soundmanager.setVolume(value)
        self.gui.findChild(name="master_volume_value").text = f"{int(value * 100)}%"

    def _style_toggle(self, name, enabled, enabled_color):
        self.gui.findChild(name=name).base_color = (
            enabled_color if enabled else (60, 64, 76)
        )

    @audio_action
    def _toggle_mute(self):
        self._muted = not self._muted
        if self._muted:
            self.soundmanager.mute()
        else:
            self.soundmanager.unmute()
        self.gui.findChild(name="mute").text = f"Mute: {'on' if self._muted else 'off'}"
        self._style_toggle("mute", self._muted, (150, 60, 60))
        self._log_event(f"Master {'muted' if self._muted else 'unmuted'}")

    @audio_action
    def _toggle_loop(self):
        self._loop = not self._loop
        self.director.loop = self._loop
        self.gui.findChild(name="loop").text = f"Loop: {'on' if self._loop else 'off'}"
        self._style_toggle("loop", self._loop, (140, 105, 40))
        self._log_event(f"Loop {'on' if self._loop else 'off'} for the next cue")

    @audio_action
    def _crossfader_changed(self, value):
        self.raw_player.setDeckGain(0, 1.0 - value)
        self.raw_player.setDeckGain(1, value)
        self._update_crossfade_label()

    def _update_crossfade_label(self):
        value_a = self.gui.findChild(name="crossfader").value
        self.gui.findChild(name="crossfade_value").text = (
            f"A {value_a}% / B {100 - value_a}%"
        )

    @audio_action
    def _toggle_reverb(self):
        self._reverb_on = not self._reverb_on
        if self._reverb_on and self._reverb_effect is None:
            self._reverb_effect = self.soundmanager.createSoundEffectPreset(
                fife.SE_PRESET_ARENA
            )
            self.soundmanager.enableSoundEffect(self._reverb_effect)
        if not self._reverb_on and self._reverb_effect is not None:
            for emitter in self._deck_emitters():
                self.soundmanager.removeEmitterFromSoundEffect(
                    self._reverb_effect, emitter
                )
        self.gui.findChild(name="reverb").text = (
            f"Reverb: {'on' if self._reverb_on else 'off'}"
        )
        self._style_toggle("reverb", self._reverb_on, (140, 105, 40))
        self._log_event(f"Reverb {'on' if self._reverb_on else 'off'}")

    @audio_action
    def _toggle_lowpass(self):
        self._lowpass_on = not self._lowpass_on
        if self._lowpass_on and self._lowpass_filter is None:
            self._lowpass_filter = self.soundmanager.createSoundFilter(
                fife.SF_FILTER_LOWPASS
            )
            self._lowpass_filter.setGain(0.8)
            self._lowpass_filter.setGainHf(0.2)
            self.soundmanager.enableDirectSoundFilter(self._lowpass_filter)
        if not self._lowpass_on and self._lowpass_filter is not None:
            for emitter in self._deck_emitters():
                self.soundmanager.removeEmitterFromDirectSoundFilter(
                    self._lowpass_filter, emitter
                )
        self.gui.findChild(name="lowpass").text = (
            f"Low-pass: {'on' if self._lowpass_on else 'off'}"
        )
        self._style_toggle("lowpass", self._lowpass_on, (70, 100, 140))
        self._log_event(f"Low-pass {'on' if self._lowpass_on else 'off'}")

    def _sync_effects(self):
        if not self._reverb_on and not self._lowpass_on:
            return
        for emitter in self._deck_emitters():
            # startDeck() resets emitters, so reconcile against their real state.
            if self._reverb_on and emitter.getEffectCount() == 0:
                self.soundmanager.addEmitterToSoundEffect(self._reverb_effect, emitter)
            if self._lowpass_on and emitter.getDirectFilter() is None:
                self.soundmanager.addEmitterToDirectSoundFilter(
                    self._lowpass_filter, emitter
                )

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
                    self._selected_track_id = after.id
                elif after is None:
                    self._deck_tracks = {0: "-", 1: "-"}
                self._refresh_playlist()
            if self.director.active_state != self._last_state:
                self._last_state = self.director.active_state
                self._log_event(f"State: {self._last_state}")
            self.raw_player.update()
            self._sync_effects()

        self._refresh_ui()

        if self._screenshot_path is not None and now >= self._screenshot_at:
            self.engine.getRenderBackend().captureScreen(self._screenshot_path)
            print("screenshot:", self._screenshot_path)
            self._screenshot_path = None
            self.quit()

        if self._auto_quit_at is not None and now >= self._auto_quit_at:
            self._auto_quit_at = None
            self.quit()

    def _refresh_ui(self):
        status = self.gui.findChild(name="status")
        if not self.audio_ok or self._audio_shutdown:
            status.text = "Audio unavailable"
            return

        active = self.raw_player.getActiveDeck()
        if active == -1:
            status.text = "Idle"
        else:
            deck = "A" if active == 0 else "B"
            track = self._deck_tracks.get(active, "-")
            track_name = self._display_name(track) if track != "-" else "No track"
            status.text = f"Playing: {track_name} on Deck {deck}"

        for deck, prefix in ((0, "deck_a"), (1, "deck_b")):
            title = self._deck_tracks[deck]
            self.gui.findChild(name=f"{prefix}_title").text = (
                "No track" if title == "-" else self._display_name(title)
            )
            state_label = self.gui.findChild(name=f"{prefix}_state")
            state_label.text = "Active" if deck == active else "Idle"
            state_label.foreground_color = (
                (235, 180, 70) if deck == active else (168, 175, 185)
            )
            gain = int(self.raw_player.getDeckGain(deck) * 100)
            self.gui.findChild(name=f"{prefix}_gain").value = gain
            self.gui.findChild(name=f"{prefix}_gain_value").text = f"Gain {gain}%"
            layers = (
                len(self._track_lookup[title].clips) if title in self._track_lookup else 0
            )
            layer_word = "layer" if layers == 1 else "layers"
            self.gui.findChild(name=f"{prefix}_layers").text = f"{layers} {layer_word}"

            duration = (
                len(self._track_pcm[title][0]) / (content.SAMPLE_RATE * 2)
                if title in self._track_pcm and self._track_pcm[title]
                else 0.0
            )
            position = 0.0
            if (
                title != "-"
                and duration > 0.0
                and self.raw_player.getDeckEmitterCount(deck) > 0
            ):
                position = min(
                    duration,
                    self.raw_player.getDeckEmitter(deck, 0).getCursor(fife.SD_TIME_POS),
                )
            progress_label = self.gui.findChild(name=f"{prefix}_progress_value")
            if duration > 0.0:
                progress_label.text = f"Progress {int(position)}s / {int(duration)}s"
                progress_label.show()
            else:
                progress_label.text = ""
                progress_label.hide()

        selected = self._selected_track()
        if selected is None:
            self.gui.findChild(name="selected_info").text = "Select a track"
            self.gui.findChild(name="play_selected").text = "Play selected"
            self.gui.findChild(name="play_a").text = "Play on A"
            self.gui.findChild(name="play_b").text = "Play on B"
        else:
            count = len(selected.clips)
            layer_word = "layer" if count == 1 else "layers"
            mood = (
                f"{selected.mood_range[0]:.0%}-{selected.mood_range[1]:.0%}"
                if selected.mood_range is not None
                else "any"
            )
            self.gui.findChild(name="selected_info").text = (
                f"{self._display_name(selected.id)} | {count} {layer_word} | mood {mood}"
            )
            short = self._short_name(selected.id)
            self.gui.findChild(name="play_selected").text = f"Play '{short}'"
            self.gui.findChild(name="play_a").text = f"Play '{short}' on A"
            self.gui.findChild(name="play_b").text = f"Play '{short}' on B"

        for name in ("play_selected", "play_a", "play_b"):
            widget = self.gui.findChild(name=name)
            if selected is None:
                widget.hide()
            else:
                widget.show()

        value = self.danger.value
        zone = "Calm" if value < 0.33 else "Tense" if value < 0.66 else "Battle"
        self.gui.findChild(name="mood_value").text = (
            f"Tension {int(value * 100)}% - {zone}"
        )
        self._update_crossfade_label()

    def _confirm_quit(self):
        if yesNo("Quit the audio playground?", "Quit"):
            self.quit()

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
    screenshot = None
    if "--screenshot" in sys.argv:
        index = sys.argv.index("--screenshot")
        screenshot = sys.argv[index + 1]
    AudioDemoApplication(auto_quit, screenshot).run()
