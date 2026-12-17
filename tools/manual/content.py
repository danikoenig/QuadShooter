try:
    from lib import install_text
except ImportError:
    pass

CONTENT = {
"title": "QUAD SHOOTER", "file": "QuadShooter", "repo": "QuadShooter",
"accent": "#4fb8ee", "accent2": "#8a6cf0",
"en": {
 "subtitle": "4-slot sample player",
 "kind": "Instrument for macOS (Apple Silicon)  \xb7  VST3, Audio Unit and CLAP",
 "by": "by Dani Koenig",
 "intro": ("Quad Shooter holds four samples (A, B, C, D) and blends them with one dot on an XY pad. Each slot has its own colour, waveform, mute and fine pitch. "
           "Layer a kick, a sub, a click and a noise hit and move the dot to change the mix. Delay, reverb and clipper follow the amp, and a limiter guards the output. "
           "Sister plugin of One Shooter."),
 "note": "Key Sync pitches the tonal slots to one lead slot, so layered tones stay in tune.",
 "blocks": [],
 "quick_title": "Quick start",
 "quick": [
   ("1. Load", "Drag a sample onto a slot (A to D) or double-click a sample in the library to load it into the selected slot."),
   ("2. Blend", "Move the dot in the <b>XY Mix</b>. A corner plays one slot, the centre plays all four equally."),
   ("3. Edit", "Select a slot. The edit row below shows its start, end, level, pan, envelope, pitch, tone, cuts and velocity."),
   ("4. Tune", "Pick a lead slot and switch on <b>Key Sync</b>: the other tonal slots follow its note."),
 ],
 "first": "For a layered kick: A = kick, B = sub sine, C = click. XY Mix towards A and B, Key Sync on, clipper with Auto Gain.",
 "sections": [
  ("#4fb8ee", "SLOTS A, B, C, D", [
    ("Slot", "Own colour, waveform, MUTE and a fine PITCH slider (plus or minus 12 semitones in 1-cent steps, Shift = 0.2 cent)."),
    ("TIME", "Plays the slot up to 40 ms earlier (left) or later (right) than the note, like several people clapping not quite together. Double-click = 0. Keep one slot at 0 and push the others later: no extra latency. As soon as a slot is set earlier, Quad Shooter reports 40 ms latency and the DAW compensates it during playback; only live playing feels the 40 ms."),
    ("Root detection", "The key in the file name is used first (Chord_Hit_Dm, Kick_F), otherwise the sound is analysed. Claps, hats and noise are marked as no pitch."),
    ("Root note", "Click the note under a waveform for the root menu, double-click to type it (F#2, Eb1)."),
    ("Prev / Next", "Step through the library for the selected slot."),
  ]),
  ("#e0a800", "EDIT ROW (selected slot)", [
    ("Sample START / END", "Trim the sample."),
    ("LEVEL, PAN", "Volume and position of the slot."),
    ("HOLD, DECAY", "Envelope of the slot."),
    ("PITCH", "Pitch of the slot."),
    ("TONE", "Darker to brighter."),
    ("CUT LOW / HIGH", "High-pass and low-pass."),
    ("VELSENS", "How much key velocity changes the level."),
  ]),
  ("#1fb3c8", "XY MIX, KEY LOCK AND KEY SYNC", [
    ("XY Mix", "Blends four slots with one dot, equal power. Corner = one slot, centre = all four equal."),
    ("KEY LOCK", "Choose a key in the header and every tonal slot is tuned to it (closest octave). Swap samples while the track runs and the layer stays in key. Slots without pitch stay unchanged. Overrides Key Sync, off in chromatic mode."),
    ("Key Sync", "Lead slot sets the note. Nearest: same note in the closest octave (keeps each sample's character). Exact: exactly the same note."),
    ("Chromatic", "Plays all slots across the keyboard (C3 = original pitch), polyphonic."),
  ]),
  ("#8a6cf0", "AMP AND FX", [
    ("AMP", "ATTACK, DECAY and RELEASE for all slots. Release Off = pure one-shot."),
    ("DELAY", "Mono or Ping-Pong, synced (1/64 to 1/1, dotted, triplets) or free in ms, FEEDBACK, MIX."),
    ("REVERB", "SIZE from a tight drum room to a big space for pads, DAMP, MIX."),
    ("CLIPPER", "Knack-style, soft or hard, 4x oversampling, with AUTO GAIN so loudness stays matched."),
    ("Order", "The FX chain sits after the amp. Change the order with the arrows."),
    ("OUTPUT", "GAIN into a limiter (ceiling -1 dB) with gain reduction meter."),
  ]),
  ("#ff7a2f", "LIBRARY", [
    ("Add folders", "Drop a folder. All one-shots are indexed, the files stay where they are."),
    ("Analysis", "Every one-shot gets a category (Kick, Snare, Clap, Hat, Perc, Bass, Tonal, Vox, FX) and a root note while scanning. Each row shows both."),
    ("Filter per slot", "The category chips filter the list. The filter is remembered per slot: A on Kick, B on Clap, C on Tonal. Prev / Next in a slot stays in its category."),
    ("Use", "Click = listen. Drag a sample onto a slot = load. Double-click = load into the selected slot."),
    ("PREVIEW", "On: a click plays the sample. While your DAW is playing, a click loads the sample into the selected slot without playing it, so your pattern plays it in time."),
    ("Melody preview", "With Chromatic on, the sample you select in the library plays along with your MIDI melody (DAW sequence or live keys), in the pitch of the Lead slot. The slots stay as they are. Drag the sample into a slot to keep it."),
    ("Rescan", "Rescans all folders: new files added, missing ones removed, everything analysed again. Right-click a folder to rescan or remove only that folder."),
    ("Import", "Takes over the One Shooter index on first start."),
  ]),
 ],
 "recipes": [
   ("Stabs in key", "KEY LOCK on your track key. Slot C filtered to Tonal, step through the stabs with the arrows while the loop runs."),
   ("Layered kick", "A kick, B sub sine, C short click. Key Sync on, Nearest. XY Mix between A and B. Clipper 25 % with Auto Gain."),
   ("Snare stack", "A snare, B clap, C noise tail. XY Mix near the centre. Reverb small, MIX 15 %."),
   ("Morphing hit", "Four different hits, automate the XY Mix over a bar for a hit that changes."),
   ("Chord layer", "Chromatic on, load four chord tones with Key Sync Exact."),
 ],
 "tips": [
   "All parameters can be automated, including the XY position.",
   "Samples are stored by file path. If you move a file, load it again.",
   "With Release Off a slot plays out as a pure one-shot.",
   "One Shooter is the single-slot sister plugin with pitch envelope and sub.",
 ],
 "install": "",
},
"de": {
 "subtitle": "Sample-Player mit 4 Slots",
 "kind": "Instrument für macOS (Apple Silicon)  \xb7  VST3, Audio Unit und CLAP",
 "by": "von Dani Koenig",
 "intro": ("Quad Shooter hält vier Samples (A, B, C, D) und mischt sie mit einem Punkt auf einem XY-Pad. Jeder Slot hat eigene Farbe, Wellenform, Mute und Feinstimmung. "
           "Schichte Kick, Sub, Click und einen Noise-Hit und bewege den Punkt, um den Mix zu ändern. Delay, Reverb und Clipper folgen dem Amp, ein Limiter bewacht den Ausgang. "
           "Schwester-Plugin von One Shooter."),
 "note": "Key Sync stimmt die tonalen Slots auf einen Lead-Slot, damit geschichtete Töne zusammenpassen.",
 "blocks": [],
 "quick_title": "Schnellstart",
 "quick": [
   ("1. Laden", "Ein Sample auf einen Slot (A bis D) ziehen oder in der Library doppelklicken, um es in den gewählten Slot zu laden."),
   ("2. Mischen", "Den Punkt im <b>XY Mix</b> bewegen. Eine Ecke spielt einen Slot, die Mitte spielt alle vier gleich laut."),
   ("3. Bearbeiten", "Einen Slot wählen. Die Edit-Zeile darunter zeigt Start, Ende, Level, Pan, Hüllkurve, Pitch, Tone, Cuts und Velocity."),
   ("4. Stimmen", "Einen Lead-Slot wählen und <b>Key Sync</b> einschalten: Die anderen tonalen Slots folgen seiner Note."),
 ],
 "first": "Für eine geschichtete Kick: A = Kick, B = Sub-Sinus, C = Click. XY Mix Richtung A und B, Key Sync an, Clipper mit Auto Gain.",
 "sections": [
  ("#4fb8ee", "SLOTS A, B, C, D", [
    ("Slot", "Eigene Farbe, Wellenform, MUTE und ein PITCH-Feinregler (plus oder minus 12 Halbtöne in 1-Cent-Schritten, Shift = 0,2 Cent)."),
    ("TIME", "Spielt den Slot bis 40 ms früher (links) oder später (rechts) als die Note, wie mehrere Leute, die nicht ganz gleichzeitig klatschen. Doppelklick = 0. Einen Slot auf 0 lassen und die anderen später schieben: keine zusätzliche Latenz. Sobald ein Slot früher steht, meldet Quad Shooter 40 ms Latenz und die DAW gleicht sie beim Abspielen aus; nur beim Live-Einspielen spürt man die 40 ms."),
    ("Grundton", "Zuerst zählt die Tonart im Dateinamen (Chord_Hit_Dm, Kick_F), sonst wird der Klang analysiert. Claps, Hats und Rauschen werden als ohne Tonhöhe erkannt."),
    ("Root-Note", "Die Note unter der Wellenform anklicken für das Root-Menü, doppelklicken zum Eintippen (F#2, Eb1)."),
    ("Prev / Next", "Blättert durch die Library für den gewählten Slot."),
  ]),
  ("#e0a800", "EDIT-ZEILE (gewählter Slot)", [
    ("Sample START / END", "Sample zuschneiden."),
    ("LEVEL, PAN", "Lautstärke und Position des Slots."),
    ("HOLD, DECAY", "Hüllkurve des Slots."),
    ("PITCH", "Tonhöhe des Slots."),
    ("TONE", "Dunkler bis heller."),
    ("CUT LOW / HIGH", "Hochpass und Tiefpass."),
    ("VELSENS", "Wie stark die Anschlagstärke den Pegel verändert."),
  ]),
  ("#1fb3c8", "XY MIX, KEY LOCK UND KEY SYNC", [
    ("XY Mix", "Mischt vier Slots mit einem Punkt, gleiche Leistung. Ecke = ein Slot, Mitte = alle vier gleich."),
    ("KEY LOCK", "Tonart im Header wählen, und jeder tonale Slot wird darauf gestimmt (nächste Oktave). Samples wechseln, während der Track läuft, und der Layer bleibt in der Tonart. Slots ohne Tonhöhe bleiben unverändert. Hat Vorrang vor Key Sync, im Chromatic-Modus aus."),
    ("Key Sync", "Der Lead-Slot bestimmt die Note. Nearest: gleiche Note in der nächsten Oktave (erhält den Charakter jedes Samples). Exact: genau dieselbe Note."),
    ("Chromatic", "Spielt alle Slots über die Tastatur (C3 = Originaltonhöhe), polyphon."),
  ]),
  ("#8a6cf0", "AMP UND FX", [
    ("AMP", "ATTACK, DECAY und RELEASE für alle Slots. Release Off = reiner One-Shot."),
    ("DELAY", "Mono oder Ping-Pong, synchron (1/64 bis 1/1, punktiert, triolisch) oder frei in ms, FEEDBACK, MIX."),
    ("REVERB", "SIZE von engem Drum-Raum bis grossem Raum für Pads, DAMP, MIX."),
    ("CLIPPER", "Im Knack-Stil, soft oder hard, 4x Oversampling, mit AUTO GAIN, damit die Lautheit gleich bleibt."),
    ("Reihenfolge", "Die FX-Kette liegt nach dem Amp. Mit den Pfeilen änderst du die Reihenfolge."),
    ("OUTPUT", "GAIN in einen Limiter (Ceiling -1 dB) mit Gain-Reduction-Anzeige."),
  ]),
  ("#ff7a2f", "LIBRARY", [
    ("Ordner hinzufügen", "Ordner hineinziehen. Alle One-Shots werden indexiert, die Dateien bleiben wo sie sind."),
    ("Analyse", "Jeder One-Shot bekommt beim Scannen eine Kategorie (Kick, Snare, Clap, Hat, Perc, Bass, Tonal, Vox, FX) und einen Grundton. Jede Zeile zeigt beides."),
    ("Filter pro Slot", "Die Kategorie-Chips filtern die Liste. Der Filter wird pro Slot gespeichert: A auf Kick, B auf Clap, C auf Tonal. Prev / Next im Slot bleibt in seiner Kategorie."),
    ("Benutzen", "Klick = anhören. Sample auf einen Slot ziehen = laden. Doppelklick = in den gewählten Slot laden."),
    ("PREVIEW", "An: Ein Klick spielt das Sample. Während die DAW läuft, lädt ein Klick das Sample in den gewählten Slot, ohne es abzuspielen, und dein Pattern spielt es im Takt."),
    ("Melody Preview", "Mit Chromatic an spielt das in der Library gewählte Sample deine MIDI-Melodie mit (Sequenz der DAW oder live gespielt), in der Tonhöhe des Lead-Slots. Die Slots bleiben unverändert. Sample in einen Slot ziehen, um es zu behalten."),
    ("Rescan", "Scannt alle Ordner neu: neue Dateien kommen dazu, fehlende fallen weg, alles wird neu analysiert. Rechtsklick auf einen Ordner: nur diesen neu scannen oder entfernen."),
    ("Import", "Übernimmt beim ersten Start den Index von One Shooter."),
  ]),
 ],
 "recipes": [
   ("Stabs in Tonart", "KEY LOCK auf die Tonart des Tracks. Slot C auf Tonal filtern und mit den Pfeilen durch die Stabs klicken, während der Loop läuft."),
   ("Geschichtete Kick", "A Kick, B Sub-Sinus, C kurzer Click. Key Sync an, Nearest. XY Mix zwischen A und B. Clipper 25 % mit Auto Gain."),
   ("Snare-Stack", "A Snare, B Clap, C Noise-Tail. XY Mix nahe der Mitte. Reverb klein, MIX 15 %."),
   ("Morphender Hit", "Vier verschiedene Hits, XY Mix über einen Takt automatisieren: ein Hit, der sich verändert."),
   ("Akkord-Layer", "Chromatic an, vier Akkordtöne laden, Key Sync Exact."),
 ],
 "tips": [
   "Alle Parameter lassen sich automatisieren, auch die XY-Position.",
   "Samples werden per Dateipfad gespeichert. Wenn du eine Datei verschiebst, lade sie neu.",
   "Mit Release Off spielt ein Slot als reiner One-Shot aus.",
   "One Shooter ist das Schwester-Plugin mit einem Slot, Pitch-Hüllkurve und Sub.",
 ],
 "install": "",
},
}
for _l in ("en", "de"):
    CONTENT[_l]["install"] = install_text(_l, "QuadShooter", "QuadShooter", "Quad Shooter")
