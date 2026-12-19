# Crossfade Player

Status: implemented on `feat/audio-playground`.

## Overview

`CrossfadePlayer` plays music cues on two decks and crossfades between them.
A deck is a set of emitters that always start together, which is what layered
stems need. Deck gain is the emitter's base gain; bus and duck gains apply on
top.

## Equal-power curve

For `t` in `[0, 1]`:

```
outgoing = cos(t * pi / 2)
incoming = sin(t * pi / 2)
```

At `t = 0.5` both are about 0.707, so perceived loudness stays constant. The
endpoints are exact: the outgoing gain is 0 and the incoming gain is 1.

## C++ API

```cpp
class FIFE_API CrossfadePlayer
{
    public:
        explicit CrossfadePlayer(SoundManager* manager, std::string bus = "music");
        ~CrossfadePlayer();

        void play(SoundClipPtr const & clip, float fadeSeconds, bool loop = false);
        void play(std::vector<SoundClipPtr> const & clips, float fadeSeconds, bool loop = false);
        void playOnDeck(uint32_t deck, std::vector<SoundClipPtr> const & clips,
                        float fadeSeconds, bool loop = false);

        void prepareDeck(uint32_t deck);
        void addClipToDeck(uint32_t deck, SoundClipPtr const & clip);
        void playDeck(uint32_t deck, float fadeSeconds, bool loop = false);

        void stop(float fadeSeconds = 0.0F);
        void update();

        void setFadeSeconds(float seconds);
        float getFadeSeconds() const;

        int32_t getActiveDeck() const;
        std::vector<SoundEmitter*> const & getDeckEmitters(uint32_t deck) const;
        uint32_t getDeckEmitterCount(uint32_t deck) const;
        SoundEmitter* getDeckEmitter(uint32_t deck, uint32_t index) const;
        float getDeckGain(uint32_t deck) const;
        bool isPlaying() const;
};
```

## Semantics

- `getActiveDeck()` returns 0, 1, or -1 when idle.
- `play` chooses the idle deck.
- `playOnDeck` targets a deck. If it is idle, it crossfades from the active
  deck. If it is already active, it stops it immediately and fades the new
  content in (no crossfade, so a restart can click).
- Tracks play once by default. `loop = true` keeps the deck active until it
  is stopped or replaced, so `isPlaying()` stays true.
- A new `play` during a fade first finishes the running fade.
- A zero-length fade applies immediately.
- `stop(fadeSeconds)` fades the active deck out; 0 stops both decks at once.
- `update()` advances fades and clears a finished deck. It uses the FIFE
  `TimeManager`, so the game loop must pump the time manager.
- If the `SoundManager` is inactive, playback methods are no-ops and
  `getActiveDeck()` stays -1.

## Pending clips (used by Python)

`prepareDeck`, `addClipToDeck` and `playDeck` exist so bindings can pass clips
one at a time without a `std::vector<SoundClipPtr>` typemap:

```python
player.prepareDeck(1)
player.addClipToDeck(1, base_clip)
player.addClipToDeck(1, drum_clip)
player.playDeck(1, 2.0, False)
```

## Python adapter

`fife.extensions.audio.player.CrossfadeAudioPlayer` wraps the SWIG player and
accepts clip **names** instead of `SoundClip` objects:

```python
adapter = CrossfadeAudioPlayer(player, soundclipmanager)
adapter.play(["track:battle:0", "track:battle:1"], 2.0, loop=False)
adapter.play_on_deck(0, ["track:calm:0"], 1.5)
adapter.stop()
```

## Lifetime

- `SoundManager` must outlive the player.
- The player owns its deck emitters and releases them in its destructor.
- Main thread only.
