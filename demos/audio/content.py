# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Generated PCM content for the audio playground.

Everything is synthesized at startup, so the demo ships no music files.
"""

from __future__ import annotations

from fife.extensions.audio.tones import SAMPLE_RATE, envelope, mix, noise, sine, to_pcm16

C_MAJOR = (261.63, 329.63, 392.00)
A_MINOR = (220.00, 261.63, 329.63)
A_MINOR_LOW = (110.00, 164.81)
C_MINOR_STAB = (130.81, 155.56, 196.00)


def _silence(seconds: float) -> list[float]:
    return [0.0] * int(seconds * SAMPLE_RATE)


def _fit(buffer: list[float], seconds: float) -> list[float]:
    """Pads or trims to an exact sample count so stems stay aligned."""
    length = int(seconds * SAMPLE_RATE)
    return (buffer + [0.0] * length)[:length]


def _sequence(*buffers: list[float]) -> list[float]:
    result: list[float] = []
    for buffer in buffers:
        result.extend(buffer)
    return result


def _repeat(buffer: list[float], times: int) -> list[float]:
    return buffer * times


def _chord(frequencies: tuple[float, ...], seconds: float, amplitude: float = 0.12) -> list[float]:
    return mix(*(sine(frequency, seconds, amplitude) for frequency in frequencies))


def _calm() -> list[float]:
    pad = _sequence(
        _chord(C_MAJOR, 2.0),
        _chord(A_MINOR, 2.0),
        _chord(C_MAJOR, 2.0),
        _chord(A_MINOR, 2.0),
    )
    return envelope(pad, attack=0.5, release=0.8)


def _calm_b() -> list[float]:
    pad = _sequence(
        _chord(A_MINOR, 2.0),
        _chord(C_MAJOR, 2.0),
        _chord(A_MINOR, 2.0),
        _chord(C_MAJOR, 2.0),
    )
    return envelope(pad, attack=0.5, release=0.8)


def _tense() -> list[float]:
    drone = mix(sine(110.0, 8.0, 0.10), sine(164.81, 8.0, 0.05))
    pulse = envelope(mix(sine(220.0, 0.25, 0.08), sine(329.63, 0.25, 0.05)),
                     attack=0.01, release=0.20)
    return mix(drone, _repeat(pulse, 32))


def _tense_b() -> list[float]:
    drone = mix(sine(98.0, 8.0, 0.10), sine(146.83, 8.0, 0.05))
    pulse = envelope(mix(sine(196.0, 0.25, 0.08), sine(293.66, 0.25, 0.05)),
                     attack=0.01, release=0.20)
    return mix(drone, _repeat(pulse, 32))


def _battle_base() -> list[float]:
    note = envelope(sine(65.41, 0.25, 0.18), attack=0.01, release=0.20)
    fifth = envelope(sine(98.00, 0.25, 0.08), attack=0.01, release=0.20)
    return _repeat(_sequence(note, note, mix(note, fifth), note), 8)


def _battle_drums() -> list[float]:
    kick = envelope(sine(55.0, 0.20, 0.35), attack=0.005, release=0.15)
    snare = envelope(noise(0.20, 0.25, seed=3), attack=0.005, release=0.15)
    pattern = _sequence(kick, snare, kick, snare, _silence(0.20))
    return _repeat(pattern, 8)


def _battle_brass() -> list[float]:
    stab = envelope(_chord(C_MINOR_STAB, 0.5, 0.08), attack=0.02, release=0.40)
    return _repeat(_sequence(stab, _silence(1.5)), 4)


def _victory() -> list[float]:
    notes = _sequence(
        envelope(sine(523.25, 0.20, 0.20), attack=0.01, release=0.10),
        envelope(sine(659.25, 0.20, 0.20), attack=0.01, release=0.10),
        envelope(sine(783.99, 0.60, 0.20), attack=0.01, release=0.40),
    )
    return notes


def _voice(fundamental: float, formants: tuple[float, float], seconds: float = 0.6) -> bytes:
    samples = mix(
        sine(fundamental, seconds, 0.15),
        sine(formants[0], seconds, 0.08),
        sine(formants[1], seconds, 0.05),
    )
    return to_pcm16(envelope(samples, attack=0.03, release=0.25))


def build_tracks() -> dict[str, list[bytes]]:
    """Returns track name -> list of synchronized stem PCMs."""
    return {
        "calm": [to_pcm16(_fit(_calm(), 8.0))],
        "calm_b": [to_pcm16(_fit(_calm_b(), 8.0))],
        "tense": [to_pcm16(_fit(_tense(), 8.0))],
        "tense_b": [to_pcm16(_fit(_tense_b(), 8.0))],
        "battle": [
            to_pcm16(_fit(_battle_base(), 8.0)),
            to_pcm16(_fit(_battle_drums(), 8.0)),
            to_pcm16(_fit(_battle_brass(), 8.0)),
        ],
        "victory": [to_pcm16(_fit(_victory(), 1.0))],
    }


def build_effects() -> dict[str, bytes]:
    bell = envelope(mix(sine(880.0, 1.0, 0.25), sine(1320.0, 1.0, 0.10)),
                    attack=0.005, release=0.90)
    error = envelope(mix(sine(110.0, 0.4, 0.20), sine(130.0, 0.4, 0.20)),
                     attack=0.01, release=0.30)
    success = _sequence(
        envelope(sine(523.25, 0.15, 0.20), attack=0.01, release=0.10),
        envelope(sine(659.25, 0.15, 0.20), attack=0.01, release=0.10),
        envelope(sine(783.99, 0.25, 0.20), attack=0.01, release=0.15),
    )
    click = envelope(noise(0.05, 0.20, seed=1), attack=0.001, release=0.04)
    build = envelope(sine(220.0, 0.30, 0.25), attack=0.01, release=0.20)
    return {
        "bell": to_pcm16(bell),
        "error": to_pcm16(error),
        "success": to_pcm16(success),
        "click": to_pcm16(click),
        "build": to_pcm16(build),
    }


def build_voices() -> dict[str, bytes]:
    return {
        "advisor": _voice(140.0, (600.0, 1000.0)),
        "treasurer": _voice(120.0, (500.0, 900.0)),
        "captain": _voice(100.0, (450.0, 800.0)),
        "trader": _voice(160.0, (700.0, 1200.0)),
    }
