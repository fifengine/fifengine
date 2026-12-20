# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Small PCM tone generators used by audio demos and tests."""

from __future__ import annotations

import math
import random
import sys
from array import array

SAMPLE_RATE = 22050


def sine(
    frequency: float,
    seconds: float,
    amplitude: float = 0.3,
    sample_rate: int = SAMPLE_RATE,
) -> list[float]:
    """Generate a sine wave.

    Returns
    -------
        The generated samples.
    """
    count = int(seconds * sample_rate)
    return [
        amplitude * math.sin(2.0 * math.pi * frequency * index / sample_rate)
        for index in range(count)
    ]


def noise(
    seconds: float,
    amplitude: float = 0.1,
    seed: int = 0,
    sample_rate: int = SAMPLE_RATE,
) -> list[float]:
    """Generate seeded white noise.

    Returns
    -------
        The generated samples.
    """
    rng = random.Random(seed)
    count = int(seconds * sample_rate)
    return [rng.uniform(-amplitude, amplitude) for _ in range(count)]


def envelope(
    samples: list[float],
    attack: float = 0.01,
    release: float = 0.1,
) -> list[float]:
    """Apply linear attack/release ramps; attack and release are seconds.

    Returns
    -------
        The enveloped samples.
    """
    count = len(samples)
    if count == 0:
        return []
    result = list(samples)
    attack_count = min(count, max(0, int(attack * SAMPLE_RATE)))
    release_count = min(count - attack_count, max(0, int(release * SAMPLE_RATE)))

    for index in range(attack_count):
        result[index] *= index / attack_count
    for index in range(release_count):
        result[count - 1 - index] *= index / release_count
    return result


def mix(*buffers: list[float]) -> list[float]:
    """Mix buffers, padding shorter ones with silence.

    Returns
    -------
        The mixed samples.
    """
    length = max((len(buffer) for buffer in buffers), default=0)
    result = [0.0] * length
    for buffer in buffers:
        for index, value in enumerate(buffer):
            result[index] += value
    return result


def to_pcm16(samples: list[float]) -> bytes:
    """Clamp to [-1, 1] and return little-endian signed 16-bit PCM.

    Returns
    -------
        The encoded PCM bytes.
    """
    values = array("h")
    for sample in samples:
        if sample >= 0.0:
            values.append(int(round(min(1.0, sample) * 32767)))
        else:
            values.append(int(round(max(-1.0, sample) * 32768)))
    if sys.byteorder != "little":
        values.byteswap()
    return values.tobytes()
