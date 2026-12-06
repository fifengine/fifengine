# Triggers (issue #239)

FIFE triggers fire an ordered list of actions when a set of conditions is
satisfied. The implementation is split into a serializable
`TriggerDefinition` and mutable `TriggerRuntimeState`, owned by a per-map
`TriggerManager` (`TriggerController` remains as a compatibility alias).

## Lifecycle

```
TimeManager::update()
Model::update()          gameplay simulation, always (no camera required)
Model::updateTriggers()  evaluate conditions, promote delays, dispatch actions
render cameras/offscreen
GUI turn
```

Gameplay simulation and trigger event generation are camera-independent.
`Model::update()` runs every simulation step; only camera update/render depends
on an active camera.

The trigger update runs once per simulation step. Event conditions match
against the event batch collected during that step; they are never latched
into later steps. State conditions (`distance`, script predicates) evaluate
against current model state. All conditions are ANDed. Event conditions must
share a correlation context (the default is the actor instance), so unrelated
events in the same step do not satisfy an AND trigger.

## Execution state machine

```
ARMED -> PENDING -> EXECUTING -> COOLDOWN -> ARMED
                              \-> DISABLED
```

- `firePolicy` is `ONCE` (default) or `REPEAT`. `maxFires` implies repeat.
- `delay` is map game time between activation and execution.
- `cooldown` is map game time from completion of the full action list to next
  eligibility; it starts even if individual actions failed.
- `fireCount` increments when dispatch starts, not when all actions succeed.
- A pending activation suppresses duplicates; activations are not buffered.
- Actions are snapshotted before execution and run at a safe boundary, never
  inside layer/cell-cache traversal. An exception in one action is logged and
  the remaining actions still run.
- Activations generated during dispatch run in a later batch, never
  recursively. Deleting a trigger while pending discards its activation;
  deleting it during its actions lets the current snapshot finish.

## Built-in conditions

| Condition | Evaluation |
|---|---|
| `cell_enter`, `cell_exit`, `blocking_change` | existing cell change events |
| `instance_change`, `instance_delete` | existing instance change/delete events |
| `distance` | C++ squared-distance check, cached and recomputed only when a watched instance moves |
| `timer` | map game time due-time check; respects pause and time multiplier |
| `script` | opt-in `IScriptCondition::poll()` once per trigger per step |

Script conditions are the only path that calls Python every step. The manager
exposes `getEventBatchCount()` and `getPendingActivationCount()` for
profiling. For C++ profiling, `getDistanceEvaluationCount()` counts actual
distance narrow-phase evaluations; it stays flat while watched subjects and
targets do not move. Distance conditions subscribe to instance change
notifications, so a movement is visible to the same update cycle. A subject
movement is resolved with one spatial query (the layer's `InstanceTree`, plus a
cell map for static points) that discovers only nearby watches; watches already
inside the radius are always rechecked so leaving it is detected. Callers that
invoke `update()` directly without an engine pump remain correct via a
coordinate check.

## Map XML

Map XML stores the definition only; runtime state belongs in save-game data.

```xml
<triggers version="1">
  <trigger name="guard_greeting" once="1" cooldown="2000" delay="0">
    <condition type="distance" subject="player" target="guard" radius="2.5"/>
    <condition type="timer" interval="500" repeat="0"/>
    <action type="script" handler="guard_greeting"/>
  </trigger>
</triggers>
```

Legacy `<condition id="N"/>` values are still accepted. The saver writes the
new string form. Multiple `<condition>` elements are ANDed; multiple
`<action>` elements run in document order.

`<triggers version="1">` identifies the current trigger schema. A missing
`version` is treated as the original schema; a newer version is loaded with a
warning and unknown fields are ignored.

## Save-game state

`TriggerManager::exportRuntimeState()` and `importRuntimeState()` exchange
value snapshots (state, fire count, next eligible time, pending activation).
Map re-entry does not reset a trigger by default. `reset_on_map_load="1"` or an
explicit `reset()` re-arms it.

## SWIG / Python

Directors are used only for extension points: `ITriggerAction`,
`IScriptCondition` and the legacy `ITriggerListener`. `TriggerEvent` is a
read-only context exposing both the immutable activation snapshot and resolved
live instances (which may be `None`). The manager borrows handler pointers;
keep directors alive while registered.

`fife.extensions.triggers` handles that lifetime:

```python
from fife.extensions import triggers

triggers.bind(map_obj, actions={"guard_greeting": start_dialog})
triggers.when_within(map_obj, "player", "guard", 2.5, name="guard") \
        .then("guard_greeting")
triggers.after(map_obj, 3000, name="intro_done").then(start_dialog)
# ...
triggers.unbind(map_obj)
```

`TriggerController` remains available as a Python alias of `TriggerManager`.
