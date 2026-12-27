<p align="center"><img src="docs/logo/undertow-logo.svg" alt="Undertow" width="520"></p>

# Undertow 1.5

Turn your **M-VAVE FM-1** into a six-track groovebox. Create beats and melodies, shape your sounds, and perform live variations with the keyboard and four knobs.

Software and firmware by **MCopper**. Based on **[skiff-atlatl](https://github.com/LIkst4/skiff-atlatl)** by LIkst4.

## What you can do

- Make grooves with polyphonic synths, drum kits, sequencing and effects.
- PHYS works on all six tracks. Each track has one dedicated physical modelling voice. Four more are shared, up to three per track. New notes reuse a local voice when the pool is full.
- Save up to **20 projects**, or import ready-to-play [grooves](projects/).
- Perform intros, builds, drops, fills, breaks and fading outros.
- Choose SYNTH R for acoustic instruments or SYNTH C for evolving CLOUD textures. The original SY presets are in SYNTH.
- Edit sounds, manage projects and back up your music with the [web editor](web/editor.html).
- Connect through USB MIDI and USB audio, mirror the screen, or use the [DAW plugin](plugin/).

## Start playing

1. Load a project from **SAV**, or create a groove with the instrument and sequencer screens.
2. Tap **PLAY** to enter Performance. Tap it again to start or stop the groove, or press **F3 / INTRO** to start with an introduction.
3. Choose **RHYTHM, MELODY, DYNAMICS or SPACE** on the keyboard, then turn the four knobs to vary the groove. Use the cue keys for builds, drops, fills, breaks and outros.

**SELECT** adjusts tempo and **ALGORITHM** selects a track. **OCT− / OCT+** shows the Performance guides.

Turn **PRESETS** to open the sound browser. Turn **SELECT** to choose a category and **PRESETS** to preview a sound. **ALGORITHM** also changes category while browsing and returns to track selection when the browser closes. Play the keys to audition it, including in Performance. Press **OCT+** or leave both knobs alone for three seconds to load it. **OCT−** restores the original sound. Inside the browser, K1 previews sounds, K2 filters engines, K3 marks or removes favourites and K4 filters the list. Changing filters or favourites pauses automatic loading. Set K2 and K4 to ALL to clear filters.

**SELECT** moves between rows on grouped editors. The white edge marks the row controlled by the four coloured knobs. Tap the family button to skip to the next page. See the [panel guide](docs/FM1-UI.md) for the control locations. On a DRUM track, choose **PULSE CURRENT** to use your edited kit or **PULSE RESET** to restore the factory kit.

Open **FX, SAV, SEQ** or another screen to edit while performing; tap **PLAY** to return to Performance. Hold PLAY outside Performance to start or stop playback without changing screens. Performance variations leave your saved project intact.

Hold **HOME**, open **Diagnostics** and turn **PRESETS** to **TRACK BLOCK US** to compare sampled average and peak render times for T1–T6. Press **OCT+** to reset the readings before replaying a busy section.

## Install and learn more

Use **M-Flasher** for the first installation of this expanded FM-1 firmware; older Undertow updaters reject it. Back up projects, sounds and settings first. See [storage and migration](docs/shared-storage.md).

- [Setup and installation](BUILDING.md)
- [Performance controls](docs/generative-performance.md)
- [Quick reference](docs/PERFORMANCE.md) · [Español](docs/PERFORMANCE.es.md)
- [Source repository](https://github.com/MJCopper/Undertow-FM1)

## Credits

Undertow stands on these projects; thank you. The full list, with every licence, is in [LICENSING.md](LICENSING.md).

- [skiff-atlatl](https://github.com/LIkst4/skiff-atlatl) by LIkst4: upstream firmware (GPL-3.0).
- [Skiff](https://github.com/illuminus5/skiff) by illuminus5, and [Felucca](https://github.com/hugelton/Felucca) by
  Leo Kuroshita (Hügelton Instruments), the firmware this fork is built on (GPL-3.0).
- [OberVave](https://github.com/zvenson/obervave) by zvenson: the 63 factory programs brought over as SYNTH presets,
  and the ideas behind X-MOD and DRIFT (GPL-3.0).
- [fm1-mirror](https://github.com/pfkellogg/fm1-mirror) by Patrick F. Kellogg: `screen_mirror.c` / `.h`, the screen
  mirror over USB, and its protocol for the sound playing (MIT).
- [FMini-1](https://github.com/ruppert/fmini-1) by Guilherme Ruppert: the FMINI engine and factory patches
  (GPL-3.0).
- Kitten Synths by Black Kitten Devices: the 8-channel USB audio (its fix-17).
- [X0X](https://github.com/charlesvestal/fm1-x0x) by Charles Vestal: the SYNTH acid oscillator and filter (GPL-3.0), based on Robin Schmidt’s Open303 (MIT).
- [Hortator](https://github.com/deadactive/hortator) by DEADACTIVE: the MD kits' drum models (GPL-3.0; its ports of
  Plaits' drums MIT, Emilie Gillet).
- [JIANT FM](https://github.com/juanjiant-bit/JIANT) by juanjiant-bit: the synthesis behind the PULSE and PULSE+ kits
  (GPL-3.0).
- [Mutable Instruments' eurorack](https://github.com/pichenettes/eurorack) by Emilie Gillet: Plaits and Rings, the
  models FOLD, CHORD, SWARM and MODAL are written after (MIT).
- [Melodee](https://github.com/keremimo/melodee) by Kerem Kilic: the POLY MOD layout (GPL-3.0;
  no code taken).
- [Airwindows](https://github.com/airwindows/airwindows) by Chris Johnson: Density, Console7 and ToTape, the INSERT's
  DENS and CONS and DRIVE's TAPE are written after (MIT; no code copied).

Hardware names identify compatibility. Upstream model references are recorded in [LICENSING.md](LICENSING.md).

## License

[GPL-3.0-only](LICENSE). Third-party notices and source attribution are
preserved in [LICENSING.md](LICENSING.md) and [LICENSES/](LICENSES/).

Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments (Felucca)<br>
Copyright (C) 2026 illuminus5 (Skiff)
