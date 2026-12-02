# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Python ergonomics for the C++ trigger system.

The C++ side borrows action and condition pointers.  This module owns the
Python directors while they are registered, and provides small builders for
the common cases.  Map XML refers to handlers by name; :func:`bind` connects
those names to Python callables.
"""

import uuid

from fife import fife

__all__ = ["bind", "unbind", "when_within", "after", "TriggerBuilder"]


class _CallableAction(fife.ITriggerAction):
    """Director that forwards a trigger activation to a Python callable."""

    def __init__(self, handler):
        super().__init__()
        self._handler = handler

    def onTrigger(self, event):
        self._handler(event)


class _CallableCondition(fife.IScriptCondition):
    """Director that evaluates a Python predicate (opt-in polling)."""

    def __init__(self, predicate):
        super().__init__()
        self._predicate = predicate

    def poll(self, trigger):
        return bool(self._predicate(trigger))

    def reset(self):
        reset = getattr(self._predicate, "reset", None)
        if reset is not None:
            reset()


class _Registry:
    def __init__(self):
        self.actions = {}
        self.conditions = {}

    def unbind(self, manager):
        for name in list(self.actions):
            manager.unregisterAction(name)
        for name in list(self.conditions):
            manager.unregisterCondition(name)
        self.actions.clear()
        self.conditions.clear()


# Keyed by manager id; keeps directors alive for as long as C++ borrows them.
_REGISTRIES: dict[int, list] = {}


def _manager(map_obj):
    return map_obj.getTriggerManager()


def _registry(map_obj, create=False):
    manager = _manager(map_obj)
    key = manager.getId()
    if create and key not in _REGISTRIES:
        _REGISTRIES[key] = _Registry()
    return manager, _REGISTRIES.get(key)


def bind(map_obj, actions=None, conditions=None):
    """Register named Python handlers for a map.

    ``actions`` maps handler names to callables taking a ``TriggerEvent``.
    ``conditions`` maps handler names to predicates taking a ``Trigger``;
    these are polled only by triggers that explicitly reference them.
    """
    manager, registry = _registry(map_obj, create=True)
    for name, handler in (actions or {}).items():
        director = _CallableAction(handler)
        manager.registerAction(name, director)
        registry.actions[name] = director
    for name, predicate in (conditions or {}).items():
        director = _CallableCondition(predicate)
        manager.registerCondition(name, director)
        registry.conditions[name] = director


def unbind(map_obj):
    """Unregister all handlers bound to this map and release Python refs."""
    manager, registry = _registry(map_obj)
    if registry is not None:
        registry.unbind(manager)
        _REGISTRIES.pop(manager.getId(), None)


def _find_instance(map_obj, name):
    for layer in map_obj.getLayers():
        instance = layer.getInstance(name)
        if instance is not None:
            return instance
    raise KeyError(f"no instance named {name!r} on map {map_obj.getName()!r}")


class TriggerBuilder:
    """Small fluent wrapper around a manager-owned ``Trigger``."""

    def __init__(self, map_obj, trigger):
        self._map = map_obj
        self.trigger = trigger

    def delay(self, milliseconds):
        """Set the trigger delay in milliseconds.

        Args:
            milliseconds: The delay duration in milliseconds.

        Returns
        -------
            self, for method chaining.
        """
        self.trigger.setDelayMs(int(milliseconds))
        return self

    def cooldown(self, milliseconds):
        """Set the trigger cooldown in milliseconds.

        Args:
            milliseconds: The cooldown duration in milliseconds.

        Returns
        -------
            self, for method chaining.
        """
        self.trigger.setCooldownMs(int(milliseconds))
        return self

    def max_fires(self, count):
        """Set the maximum number of times the trigger can fire.

        Args:
            count: The maximum number of fires allowed.

        Returns
        -------
            self, for method chaining.
        """
        self.trigger.setMaxFires(int(count))
        return self

    def then(self, handler):
        """Attach an action by registered name or Python callable.

        Args:
            handler: A Python callable or a registered action name.

        Returns
        -------
            self, for method chaining.
        """
        if callable(handler):
            name = f"py_action_{uuid.uuid4().hex}"
            bind(self._map, actions={name: handler})
        else:
            name = handler
        spec = fife.TriggerActionSpec()
        spec.handler = name
        self.trigger.addActionSpec(spec)
        return self


def when_within(map_obj, subject, target, radius, name=None):
    """Build a trigger that fires when ``subject`` is within ``radius`` of ``target``.

    Args:
        map_obj: The map object.
        subject: The subject instance.
        target: The target instance.
        radius: The radius within which the subject must be.
        name: Optional trigger name.

    Returns
    -------
        A TriggerBuilder instance configured with a distance condition.
    """
    trigger = _manager(map_obj).createTrigger(name or f"distance_{uuid.uuid4().hex}")
    subject_instance = _find_instance(map_obj, subject)
    target_instance = _find_instance(map_obj, target)
    trigger.addDistanceCondition(subject_instance, target_instance, float(radius))
    return TriggerBuilder(map_obj, trigger)


def after(map_obj, interval_ms, name=None):
    """Build a trigger that fires once after ``interval_ms`` of map game time.

    Args:
        map_obj: The map object.
        interval_ms: The interval in milliseconds after which the trigger fires.
        name: Optional trigger name.

    Returns
    -------
        A TriggerBuilder instance configured with a timer condition.
    """
    trigger = _manager(map_obj).createTrigger(name or f"timer_{uuid.uuid4().hex}")
    trigger.addTimerCondition(int(interval_ms), False)
    return TriggerBuilder(map_obj, trigger)
