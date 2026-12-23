# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Smoothed, hysteretic parameters for audio state selection."""

from __future__ import annotations


class MoodParameter:
    """A bounded scalar that moves smoothly towards a target.

    ``is_above`` and ``is_below`` latch around a threshold with a hysteresis
    band, so a value hovering on the boundary cannot flap.
    """

    def __init__(
        self,
        name: str,
        value: float = 0.0,
        minimum: float = 0.0,
        maximum: float = 1.0,
        smoothing_seconds: float = 0.0,
        hysteresis: float = 0.0,
    ) -> None:
        if maximum < minimum:
            raise ValueError("maximum must not be smaller than minimum")
        self._name = name
        self._minimum = minimum
        self._maximum = maximum
        self._smoothing = max(0.0, smoothing_seconds)
        self._hysteresis = max(0.0, hysteresis)
        self._value = self._clamp(value)
        self._target = self._value
        self._latches: dict[tuple[float, str], bool] = {}

    def _clamp(self, value: float) -> float:
        return min(self._maximum, max(self._minimum, value))

    def set_target(self, value: float) -> None:
        """Set the target value, clamped to the configured bounds."""
        self._target = self._clamp(value)

    def update(self, delta_seconds: float) -> float:
        """Advance the value towards the target.

        Returns
        -------
            The updated value.
        """
        if delta_seconds <= 0.0:
            return self._value
        if self._smoothing <= 0.0:
            self._value = self._target
        else:
            alpha = min(1.0, delta_seconds / self._smoothing)
            self._value += (self._target - self._value) * alpha
        return self._value

    def is_above(self, threshold: float) -> bool:
        """Return True while the value is latched above a threshold.

        Returns
        -------
            The latched state for this threshold.
        """
        band = self._hysteresis / 2.0
        key = (threshold, "above")
        state = self._latches.get(key, self._value >= threshold)
        if state and self._value < threshold - band:
            state = False
        elif not state and self._value >= threshold + band:
            state = True
        self._latches[key] = state
        return state

    def is_below(self, threshold: float) -> bool:
        """Return True while the value is latched below a threshold.

        Returns
        -------
            The latched state for this threshold.
        """
        band = self._hysteresis / 2.0
        key = (threshold, "below")
        state = self._latches.get(key, self._value <= threshold)
        if state and self._value > threshold + band:
            state = False
        elif not state and self._value <= threshold - band:
            state = True
        self._latches[key] = state
        return state

    @property
    def name(self) -> str:
        """The parameter name.

        Returns
        -------
            The parameter name.
        """
        return self._name

    @property
    def value(self) -> float:
        """The current smoothed value.

        Returns
        -------
            The current value.
        """
        return self._value

    @property
    def target(self) -> float:
        """The target value.

        Returns
        -------
            The target value.
        """
        return self._target

    @property
    def hysteresis(self) -> float:
        """The hysteresis band.

        Returns
        -------
            The hysteresis band.
        """
        return self._hysteresis
