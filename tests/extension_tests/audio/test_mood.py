# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import pytest

from fife.extensions.audio.mood import MoodParameter


def test_values_are_clamped():
    mood = MoodParameter("danger", value=2.0, minimum=0.0, maximum=1.0)
    assert mood.value == 1.0
    mood.set_target(-1.0)
    mood.update(1.0)
    assert mood.value == 0.0


def test_smoothing_moves_towards_target():
    mood = MoodParameter("danger", smoothing_seconds=1.0)
    mood.set_target(1.0)
    assert mood.update(0.5) == pytest.approx(0.5)
    assert mood.update(0.5) == pytest.approx(0.75)


def test_no_smoothing_jumps_to_target():
    mood = MoodParameter("danger")
    mood.set_target(0.7)
    assert mood.update(0.1) == pytest.approx(0.7)


def test_hysteresis_latches_above_and_below():
    mood = MoodParameter("danger", value=0.5, hysteresis=0.2)
    assert mood.is_above(0.5)

    mood.set_target(0.45)
    mood.update(1.0)
    assert mood.is_above(0.5)

    mood.set_target(0.39)
    mood.update(1.0)
    assert not mood.is_above(0.5)

    mood.set_target(0.55)
    mood.update(1.0)
    assert not mood.is_above(0.5)

    mood.set_target(0.61)
    mood.update(1.0)
    assert mood.is_above(0.5)
