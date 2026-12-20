# Audio Buses

Status: implemented on `feat/audio-playground`.

## Overview

An `AudioBus` is a named gain stage for the emitter group with the same name.
`SoundManager` owns the buses and applies, once per update:

```
emitter gain multiplier = bus current gain x duck gain
```

The emitter's own base gain is untouched.

## C++ API

```cpp
AudioBus* SoundManager::createBus(std::string const & name);
AudioBus* SoundManager::getBus(std::string const & name) const;
void SoundManager::removeBus(std::string const & name);

class AudioBus
{
    public:
        explicit AudioBus(std::string name);
        std::string const & getName() const;

        void setGain(float gain);
        float getGain() const;
        void setGainDb(float gainDb);
        float getGainDb() const;

        void setMuted(bool muted);
        bool isMuted() const;

        void fadeTo(float gain, float seconds);
        bool isFading() const;

        float getCurrentGain() const;
        void update(uint64_t deltaMs);
};
```

## Semantics

- `createBus` returns the existing bus when the name is already present.
  An empty name raises `InvalidArgument`.
- A bus affects only the group with the same name. No group means no effect.
- Gain is linear and clamped to `>= 0`. `getGainDb()` returns `-infinity`
  for gain 0.
- `setGain` cancels a running fade.
- `fadeTo` is linear in gain. `update(deltaMs)` consumes **elapsed
  milliseconds**, not an absolute clock, so the bus does not need a clock of
  its own. `SoundManager::update` passes its frame delta.
- `setMuted(true)` makes `getCurrentGain()` return 0 without losing the
  underlying gain.
- Removing a bus makes its group fall back to gain 1 on the next update.
- `SoundManager::update` advances every bus once per frame. Do not call
  `AudioBus.update` yourself on a bus owned by a pumping `SoundManager`, or its
  fades advance twice.

## Master volume

The master volume is not a bus. `SoundManager::setVolume`, `mute` and
`unmute` adjust the OpenAL listener gain and affect every emitter.

## Interaction with ducking

Bus gain and duck gain multiply. Two duck rules on the same target take the
strongest attenuation, not their product. See `audio-runtime-helpers.md`.

## Lifetime and threading

- Main thread only.
- `SoundManager` owns buses; the returned pointers are non-owning.
- Emitters keep their base gain when a bus is removed.

## Python example

```python
bus = soundmanager.createBus("music")
bus.setGain(0.8)
bus.fadeTo(0.2, 2.0)
# later, once per frame:
bus.update(16)  # 16 ms elapsed
soundmanager.removeBus("music")
```
