Free 4-slot one-shot layering sampler for macOS (Apple Silicon), VST3, CLAP and Audio Unit. By Dani Koenig.

### New in v1.6.0
- **TIME slider per slot**: play each layer up to 40 ms earlier or later than the note. Stack 3 or 4 claps and let them land slightly apart, like a room full of people clapping, for a loose, human, J Dilla-style feel. Shift = fine steps, double-click = 0
- Keep one slot at 0 and move the others later: no extra latency. As soon as a slot is set earlier, Quad Shooter reports 40 ms latency and the DAW compensates it during playback (only live playing feels it)
- Manuals updated

### New in v1.5.1
- Manuals (EN and DE) now cover the melody preview

### New in v1.5.0
- **Melody preview**: with Chromatic on, a sample you select in the library now plays along with the incoming MIDI melody, transposed to the pitch of the Lead slot. Pick a sample, hear if it fits, then drag it into a slot
- Works while the DAW plays a sequence and with live keys. Without Chromatic nothing changes (click = preview, DAW running = sample swaps in the active slot)
- The preview does not touch the slots. Loading the sample into a slot ends the preview

### New in v1.0.1
- **Reverb fix**: switching the reverb on made the whole signal 6 dB louder (also the dry part), so the clipper and limiter worked much harder. The dry signal now passes at its original level, only the reverb is added

### New in v1.0.0
- **Automatic analysis**: every one-shot in the library gets a category (Kick, Snare, Clap, Hat, Perc, Bass, Tonal, Vox, FX) and a root note while scanning. The key in the file name is used first (e.g. `Chord_Hit_Dm`, `Kick_F`), otherwise the sound is analysed
- **Root from file name** also when you load a sample into a slot (shown as "name" under the waveform)
- **Key Lock**: choose a key in the header and every tonal slot plays in that key. Swap samples during playback and the layer stays in key. Overrides Key Sync
- **Category filter per slot**: chips above the library, remembered per slot (A on Kick, B on Clap, C on Tonal). Prev / Next in a slot stays in its category
- **Preview switch**: while the DAW is playing, a click in the library swaps the sample in the selected slot without playing it
- **Rescan**: rescans all folders (new files added, missing files removed). Right-click a folder to rescan or remove it
- Folders you scanned before are analysed automatically in the background on first start, nothing to delete

### New in v0.4.4
- **Frame**: the window now has the same 4 px orange frame as Gain, Dub Delay and Remember, so all plugins share one look

### New in v0.4.3
- **Manuals**: new PDF manuals in English and German, attached to this release (also linked on the download page)
- Manual covers quick start, every control, recipes and install

**Download `QuadShooter-Installer.pkg`** and double-click it. Full guide: see INSTALL.txt in the ZIP or in the repository.

### New in v0.4.2
- **CLAP format** (Bitwig, Reaper ...) in addition to VST3 and Audio Unit. The installer puts it in /Library/Audio/Plug-Ins/CLAP.

### New in v0.4.1
- **Uninstaller**: `QuadShooter-Uninstaller.pkg` removes Quad Shooter with a double-click (VST3, Audio Unit, Standalone app). Your projects and library stay untouched.

### Features
- 4 sample slots A, B, C, D with pitch detection and a fine pitch slider (1-cent steps)
- XY Mix to blend the four slots
- Key Sync: pitch all slots to the lead slot (Nearest / Exact), root note by menu or typed in
- Edit row per slot: Start/End, Level, Pan, Hold/Decay, Pitch, Tone, Low/High Cut, VelSens
- Chromatic mode (C3 = original pitch)
- Amp: Attack, Decay, Release
- FX chain in any order: Delay (Mono / Ping-Pong, tempo synced or free), Reverb (room to big), Clipper with Auto Gain
- Output Gain into a Limiter (-1 dB) with GR meter
- Library: drop a folder, click to listen, drag a sample onto a slot

Requirements: Apple Silicon Mac (M1 or newer), macOS 11 or newer.

---

Gratis 4-Slot-Sampler zum Layern von One-Shots, VST3 und Audio Unit für Apple-Silicon-Macs. **`QuadShooter-Installer.pkg`** herunterladen und doppelklicken. Anleitung: INSTALL.txt.
