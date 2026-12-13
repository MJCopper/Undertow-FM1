<p align="center"><img src="docs/logo/undertow-logo.svg" alt="Undertow" width="520"></p>

# Undertow 1.1

A six-track groovebox firmware for the M-VAVE FM-1, with a web editor,
project import/export, and a hands-on Generative Performance mode.

Software and firmware by **MCopper**.

## Play and perform

Tap **PLAY** outside Performance to enter it without changing playback.
Hold PLAY outside Performance to start/stop the sequence while staying on
that screen. Inside Performance, PLAY starts directly in MAIN or stops;
**F3 / INTRO** starts the separate introduction cue. Normal screen buttons,
including FX and SAV, open their usual pages while Performance continues.
Shape rhythm, melody, dynamics and space with the four knobs; queue builds,
drops, fills, breaks and outros from the keyboard. Transformations are
temporary and preserve the source project.

- Six instrument tracks, polyphonic synth engines, independent drum kits,
  modulation, effects and a multiband compressor.
- Twenty project slots with project-owned pattern pools.
- Projects can be imported, exported and cleared in the web editor.
- Built-in practice songs with keyboard lighting.
- USB MIDI, stereo/multichannel USB audio, screen mirroring and a DAW plugin.

See the [Generative Performance guide](docs/generative-performance.md),
[performance reference](docs/PERFORMANCE.md),
[Spanish reference](docs/PERFORMANCE.es.md), and [web protocol](web/EDITOR_PROTOCOL.md).

## Build and install

See [BUILDING.md](BUILDING.md) for the JieLi toolchain and Python dependencies.

```sh
./build.sh
```

The installable firmware is `build/undertow.fwsc`; the application and
analysis outputs are `build/undertow.bin`, `.elf` and `.dis`.
Build options use the `UNDERTOW_` prefix. The source entry point is
`firmware/src/undertow.c`.

Use the web installer or `tools/fm1_install.py` to install the package.
The hardware package identity remains `FM-1_74200` for development builds.
See [SMK37.md](SMK37.md) for the related keyboard targets.

Source repository: [MJCopper/Undertow-FM1](https://github.com/MJCopper/Undertow-FM1).
Importable example grooves are in [projects/](projects/).
Building the source does not publish firmware or deploy the web tools.

## Web tools and plugin

- `web/editor.html`: editor, project transfer and screen mirror.
- `web/index_pkg.html`: installer template.
- `web/make_installer.py`: package a local installer/site.
- `web/emu/`: browser emulator, built as `undertow.wasm`.
- `plugin/`: Undertow FM-1 plugin and standalone application.

New downloads use Undertow filenames. Project, backup, patch and library
exports use `undertow-` archive tags. Existing archives remain readable;
checksums, binary project payloads, hardware identifiers, plugin identity
and browser library storage remain compatible.

## Development

```sh
./tests/run_tests.sh
```

The host tests cover storage, project transfer, synthesis, input, UI,
USB, web tools and installer behavior. [LICENSING.md](LICENSING.md) records
the original authors and the licenses of the upstream components.

## Credits

Undertow stands on these projects; thank you. The full list, with every licence, is in [LICENSING.md](LICENSING.md).

- [Skiff](https://github.com/illuminus5/skiff) by illuminus5, and [Felucca](https://github.com/hugelton/Felucca) by
  Leo Kuroshita (Hügelton Instruments), the firmware this fork is built on (GPL-3.0).
- [OberVave](https://github.com/zvenson/obervave) by zvenson: the 63 factory programs brought over as SYNTH presets,
  and the ideas behind X-MOD and DRIFT (GPL-3.0).
- [fm1-mirror](https://github.com/pfkellogg/fm1-mirror) by Patrick F. Kellogg: `screen_mirror.c` / `.h`, the screen
  mirror over USB, and its protocol for the sound playing (MIT).
- [FMini-1](https://github.com/ruppert/fmini-1) by Guilherme Ruppert: the FMINI engine, its Minimoog voice
  (GPL-3.0).
- Kitten Synths by Black Kitten Devices: the 8-channel USB audio (its fix-17).
- [X0X](https://github.com/charlesvestal/fm1-x0x) by Charles Vestal: its TB-303 (after Open303 by Robin Schmidt,
  MIT), the SYNTH's 303 oscillator and ACID filter (GPL-3.0).
- [Hortator](https://github.com/deadactive/hortator) by DEADACTIVE: the MD kits' drum models (GPL-3.0; its ports of
  Plaits' drums MIT, Emilie Gillet).
- [JIANT FM](https://github.com/juanjiant-bit/JIANT) by juanjiant-bit: the DRUM-X engine, now the DX and DX+ kits
  (GPL-3.0).
- [Mutable Instruments' eurorack](https://github.com/pichenettes/eurorack) by Emilie Gillet: Plaits and Rings, the
  models FOLD, CHORD, SWARM and MODAL are written after (MIT).
- [Melodee](https://github.com/keremimo/melodee) by Kerem Kilic: its Prophet panel, the layout of POLY MOD (GPL-3.0;
  no code taken).
- [Airwindows](https://github.com/airwindows/airwindows) by Chris Johnson: Density, Console7 and ToTape, the INSERT's
  DENS and CONS and DRIVE's TAPE are written after (MIT; no code copied).

The master logo is `UndertowLogo.png`. Run `tools/make_logo.py` to regenerate the product artwork.

<sub>Prophet-5, Sequential, Oberheim, Xpander, Mutable Instruments, Plaits, Rings, Roland, JP-8000, Juno, TR-808, TR-909, TR-626, TB-303, Devil Fish, Moog, Minimoog, Access, Virus, Vital, Pocket Operator and Volca are trademarks or names of their respective owners. They are named only to describe what a feature was modelled on; undertow is not affiliated with, endorsed or supported by them.</sub>



## License

[GPL-3.0-only](LICENSE). Third-party notices and source attribution are
preserved in [LICENSING.md](LICENSING.md) and [LICENSES/](LICENSES/).

Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments (Felucca)<br>
Copyright (C) 2026 illuminus5 (Skiff)
