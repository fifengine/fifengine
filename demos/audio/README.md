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

All demo audio is generated in memory at startup, so no music files are
shipped with the demo.
