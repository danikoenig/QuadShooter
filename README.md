# Quad Shooter

**Manual (PDF):** [English](https://github.com/danikoenig/QuadShooter/releases/latest/download/QuadShooter-Manual-EN.pdf) | [Deutsch](https://github.com/danikoenig/quadshooter/releases/latest/download/QuadShooter-Manual-DE.pdf)

Free 4-slot sample player for macOS (Apple Silicon), VST3, CLAP and Audio Unit.
By Dani Koenig. Sister plugin of [One Shooter](https://github.com/danikoenig/OneShooter).

![Quad Shooter](docs/screenshot.png)

## Features

- **4 sample slots A, B, C, D**, each with its own colour, waveform, Mute and a fine Pitch slider (±12 semitones in 1-cent steps, Shift = 0.2 cent) and a TIME slider (play the slot up to 40 ms earlier or later, for loose, human layers)
- **Edit row** for the selected slot (like XLN XO): Sample Start/End, Level, Pan, Envelope Hold/Decay, Pitch, Tone, Cut Low/High, VelSens
- **XY Mix** in the middle: blend the four slots with one dot. Corner = one slot, centre = all four equal (equal power)
- **Root detection** on every sample: the key in the file name first (e.g. `Chord_Hit_Dm`, `Kick_F`), otherwise the sound is analysed. Claps, hats and noise are recognised as "no pitch"
- **Key Lock**: choose a key in the header and every tonal slot is tuned to it. Swap samples while your track runs and the layer stays in key
- **Key Sync**: pick a lead slot, the other tonal slots are pitched to its note
  - *Nearest*: same note in the closest octave (keeps the character of each sample)
  - *Exact*: exactly the same note
  - Click the note under a waveform for the root menu, double-click to type it (e.g. F#2, Eb1)
- **Chromatic mode**: play all slots across the keyboard (C3 = original pitch), polyphonic
- **Amp**: Attack, Decay and Release for all slots (Release Off = pure one-shot)
- **FX chain after the amp, order freely with the arrows**:
  - **Delay**: Mono or Ping-Pong, tempo synced (1/64 to 1/1, dotted, triplets) or free in ms, Feedback, Mix
  - **Reverb**: Size from a tight drum room to a big space for pads, Damp, Mix
  - **Clipper** in the style of Knack (soft / hard, 4x oversampling) with **Auto Gain** (loudness matched, so you hear the saturation, not just more level)
- **Output**: Gain into a **Limiter** (ceiling -1 dB) with GR meter
- **Library**: drop a folder, all one-shots are indexed (files stay where they are). Click = listen, drag a sample onto a slot = load, double-click = load into the selected slot. Prev / Next per slot. Takes over the One Shooter index on first start.
  - **Analysis**: every one-shot gets a category (Kick, Snare, Clap, Hat, Perc, Bass, Tonal, Vox, FX) and a root note while scanning
  - **Category filter per slot** (A on Kick, B on Clap, C on Tonal). Prev / Next in a slot stays in its category
  - **PREVIEW** switch: while your DAW is playing, a click swaps the sample in the selected slot without playing it
  - **Rescan** button, right-click a folder to rescan or remove it

## Install

Download the latest release: [Releases](https://github.com/danikoenig/QuadShooter/releases).
`QuadShooter-Installer.pkg` installs VST3, AU and CLAP. See [INSTALL.txt](INSTALL.txt).

## Build

```
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build --config Release --target QuadShooter_VST3 QuadShooter_AU
```

JUCE 8.0.4 is downloaded automatically. GitHub Actions builds every push on `main`; a tag `v*` creates a release.

Local engine test (pitch detection, Key Sync, XY Mix, state):

```
cmake -B build -DSHOOTER_TEST_SRC=tests/EngineTest.cpp
cmake --build build --target ShooterTest && ./build/ShooterTest
```
