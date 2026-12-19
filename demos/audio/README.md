# FIFE Audio Playground

A PyChan playground for the FIFE audio layer.

## Run

From the repository root:

```sh
demos/run_demo_audio.sh
```

Or, from this directory with the FIFE Python bindings on `PYTHONPATH`:

```sh
python run.py
```

The first run copies `settings-dist.xml` to `settings.xml`.

## What it demonstrates

- Deck A on the left and Deck B on the right of the playlist.
- Equal-power crossfades between decks.
- Multi-stem cues started synchronously.
- Mix buses with gain, mute and fades.
- Ducking music while speech or a stinger plays.
- Effect and filter buttons (reverb, low-pass, pitch).
- A mood control that selects calm, tense or battle music.
- A speech queue with per-character voices.

## Controls

| Control | Action |
|---|---|
| Mood slider | Moves between calm, tense and battle music |
| Playlist | Starts the selected track on the idle deck |
| Play A / Play B | Starts the selected track on that deck |
| Next | Lets the director choose the next track |
| Stop | Stops both decks and clears short sounds |
| Loop | Keeps the current cue looping |
| Effects | Bell, Error, Success, Click, Build |
| Victory stinger | Plays on the stinger bus and ducks music |
| Voices | Queues Advisor, Treasurer, Captain or Trader speech |
| Music / SFX | Bus volumes |
| Master | OpenAL listener volume |
| Mute | Mutes the master output |
| Reverb / Low-pass | Applies an effect to the active deck emitters |
| Quit | Releases audio and exits |

If no audio device is available the window still opens and the status line says
`audio unavailable`.

All demo audio is generated in memory at startup, so no music files are
shipped with the demo.
