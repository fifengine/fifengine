# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

from array import array

from fife.extensions.audio.tones import SAMPLE_RATE, envelope, mix, noise, sine, to_pcm16


def test_sine_has_the_right_length_and_range():
    samples = sine(440.0, 0.1)
    assert len(samples) == int(SAMPLE_RATE * 0.1)
    assert max(samples) <= 0.3
    assert min(samples) >= -0.3


def test_noise_is_deterministic_with_a_seed():
    assert noise(0.05, seed=7) == noise(0.05, seed=7)
    assert noise(0.05, seed=7) != noise(0.05, seed=8)


def test_envelope_starts_and_ends_quietly():
    samples = envelope([1.0] * SAMPLE_RATE, attack=0.01, release=0.01)
    assert samples[0] < 0.2
    assert samples[-1] < 0.2


def test_mix_sums_and_pads():
    assert mix([1.0, 2.0], [0.5]) == [1.5, 2.0]


def test_to_pcm16_clamps_and_sizes():
    pcm = to_pcm16([2.0, -2.0, 0.0])
    values = array("h")
    values.frombytes(pcm)
    assert list(values) == [32767, -32768, 0]


def test_generators_accept_a_sample_rate_and_empty_durations():
    assert sine(440.0, 0.0) == []
    assert noise(0.0) == []
    assert len(sine(440.0, 0.1, sample_rate=8000)) == 800
    assert len(noise(0.1, sample_rate=8000)) == 800


def test_envelope_edge_cases():
    assert envelope([]) == []
    assert envelope([1.0, 1.0], attack=0.0, release=0.0) == [1.0, 1.0]


def test_mix_without_buffers_is_empty():
    assert mix() == []


def test_to_pcm16_is_little_endian():
    pcm = to_pcm16([1.0, -1.0])
    assert len(pcm) == 4
    values = array("h")
    values.frombytes(pcm)
    assert list(values) == [32767, -32768]
