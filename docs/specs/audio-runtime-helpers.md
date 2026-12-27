# Audio Runtime Helpers

Status: implemented in `feat/improve-soundsystem`.

This document specifies the FIFE audio primitives added to support runtime
speech synthesis: loading `SoundClip`s from memory, a priority playback queue,
and group-based ducking.

## 1. Purpose

A text-to-speech backend produces short PCM buffers at runtime. Playing them
through FIFE needs three things the engine did not have:

1. a way to turn an in-memory buffer into a `SoundClip` without writing a
   temporary file,
2. a queue so a new speech line does not cut off the previous one,
3. a way to lower music while speech is playing and restore it afterwards.

The APIs are generic audio helpers; they contain no speech or game logic.

## 2. In-memory clips

### C++

```cpp
enum MemoryAudioFormat : uint8_t
{
    MEMORY_AUDIO_OGG,
    MEMORY_AUDIO_PCM_S16LE,
    MEMORY_AUDIO_PCM_U8
};

SoundClipPtr SoundClipManager::loadFromMemory(
    std::string const & name,
    void const * data,
    size_t size,
    MemoryAudioFormat format,
    uint64_t sampleRate = 0,
    bool stereo = false);
```

### Python

```python
clip = soundclipmanager.loadFromMemory(
    "line-42", pcm_bytes, fife.MEMORY_AUDIO_PCM_S16LE, 44100, False
)
```

### Semantics

- **Formats.** `MEMORY_AUDIO_OGG` decodes Ogg Vorbis bytes with the existing
  OGG decoder. `MEMORY_AUDIO_PCM_S16LE` expects interleaved little-endian
  signed 16-bit samples. `MEMORY_AUDIO_PCM_U8` expects interleaved unsigned
  8-bit samples.
- **PCM parameters.** `sampleRate` is required for PCM formats and ignored
  for OGG. `stereo` selects interleaved stereo when true, mono otherwise.
- **Ownership.** The manager keeps the returned clip. The caller's buffer is
  copied and may be released immediately.
- **Caching.** If a clip with the same `name` already exists, the cached clip
  is returned and the new bytes are ignored.
- **Context.** Loading requires a current OpenAL context, i.e. an initialised
  `SoundManager`.
- **Streaming.** Clips whose decoded length exceeds `MAX_KEEP_IN_MEM`
  (3 MiB) use the existing streaming path instead of pre-decoded OpenAL
  buffers.
- **Errors.** `InvalidArgument` is raised for null or empty data, a missing
  PCM sample rate, or an unknown format.

`SoundClip::getSize()` now reports the decoded length, so
`SoundClipManager::getMemoryUsed()` accounts for memory-backed clips.

## 3. Queue

### C++

```cpp
uint32_t queueSound(SoundClipPtr const & clip, std::string const & group,
                    int priority = 0, bool interrupt = false);
bool cancelQueuedSound(uint32_t id);
size_t clearQueuedSounds(std::string const & group);
size_t getQueuedSoundCount(std::string const & group) const;
uint32_t getCurrentQueuedSound(std::string const & group) const;
```

### Semantics

- Each group name has its own queue channel and at most one current sound.
- Pending entries are ordered by **priority first, FIFO within equal
  priority**.
- When a channel is idle, the highest-priority pending entry starts.
- `interrupt = true` stops the current sound, clears pending entries of that
  group, then enqueues and starts the new sound.
- `cancelQueuedSound(id)`:
  - if `id` is current, stops it and starts the next pending entry;
  - if `id` is pending, removes it;
  - returns whether the id was found.
- `clearQueuedSounds(group)` removes pending entries only; the current sound
  keeps playing.
- Queue ids are unique across all groups.
- `queueSound` returns `0` when audio is inactive.
- Queued sounds are one-shot: `looping` is cleared when a queued clip starts.

## 4. Ducking

### C++

```cpp
void duck(std::string const & targetGroup, std::string const & sourceGroup,
          float amountDb, float attackSeconds = 0.1F, float releaseSeconds = 1.0F);
void removeDuck(std::string const & targetGroup, std::string const & sourceGroup);
void clearDucks();
float getDuckGainDb(std::string const & targetGroup) const;
```

### Semantics

- A rule attenuates `targetGroup` while `sourceGroup` is playing.
- Source activity means an emitter in the group is active and its state is
  `SD_PLAYING_STATE`. `isFinished()` is deliberately not used because it
  always returns false for looping emitters.
- Several rules may target one group; the **strongest attenuation wins**
  (their gains are not multiplied).
- Attack and release interpolate the gain in dB with a one-pole approach:
  `gain += (target - gain) * min(1, dt / seconds)`.
- `amountDb` must not be positive. Attack/release must not be negative.
- Rules are keyed by group name and remain when a group disappears; they apply
  again if the group is recreated. `clearDucks()` removes them explicitly.

## 5. Gain model

`SoundEmitter` has a base gain and a multiplier:

```
effective gain = base gain x gain multiplier
```

- `setGain(x)` / `getGain()` keep their previous meaning: the base gain.
- `setGainMultiplier(x)` sets the multiplier (negative values clamp to 0).
- `getEffectiveGain()` returns the product applied to OpenAL.
- Ducking sets the multiplier on every emitter of the target group.
- `SoundEmitter::reset()` restores the multiplier to 1.

This keeps existing volume code working while allowing ducking to ride on top
of it.

## 6. Python example

```python
from fife import fife

engine = ...                      # an initialised fife.Engine
sound = engine.getSoundManager()
clips = engine.getSoundClipManager()
sound.init()

# A PCM line produced by a TTS backend (mono, 44.1 kHz, 16-bit).
clip = clips.loadFromMemory("captain-line", pcm_bytes,
                            fife.MEMORY_AUDIO_PCM_S16LE, 44100, False)

# Lower the music bus while speech is audible.
sound.duck("music", "speech", -12.0, 0.1, 0.5)

line_id = sound.queueSound(clip, "speech", priority=10)
sound.queueSound(clip, "speech", priority=0)   # waits for the first line
sound.cancelQueuedSound(line_id)               # starts the pending line
sound.clearQueuedSounds("speech")              # drop pending lines
sound.clearDucks()
```

## 7. Threading and lifetime

- All APIs are main-thread only; there are no locks.
- `SoundClipPtr` keeps a clip alive. A Python proxy that outlives the OpenAL
  context can abort in `SoundClip::free()`; release proxies before engine
  teardown.
- `SoundManager` owns emitters and queue channels. Queue channels are cleared
  before the OpenAL context is destroyed, so pending clips are released while
  the context is still current.
