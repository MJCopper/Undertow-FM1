# Undertow licensing

Undertow software and firmware development: **MCopper**.

Based on **[skiff-atlatl](https://github.com/LIkst4/skiff-atlatl)** by LIkst4 (GPL-3.0-only), including the restored user-sample functionality.

Undertow is free software, licensed under the GNU General Public License, version 3 only
(`GPL-3.0-only`, full text in `LICENSE`). See the component and asset notices below for
other terms and attributions. Their licence texts are in `LICENSES/`.

Undertow retains the original authors' notices and the upstream provenance below.
These historical names identify the source components, not the current product.

Skiff is a fork of Felucca 1.1.5 by Hügelton Instruments (<https://github.com/hugelton/Felucca>),
under the same licence. Felucca's files keep their copyright notices; Skiff's changes are marked
(Skiff) in the original sources. Product identifiers have since been renamed to Undertow.

Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments (Felucca)
Copyright (C) 2026 illuminus5 (Skiff's changes and additions)

## What is GPL-3.0-only

Every file in this tree that carries an `SPDX-License-Identifier: GPL-3.0-only` header:

- the firmware: `firmware/` (app, HAL, update loader)
- the build script and tools: `build.sh`, `tools/`
- the web pages (installer, editor, the browser emulator `web/emu/`) and their tests: `web/` (not the Fukiai and DotGothic16 fonts, below)
- the host tests: `tests/`

Three source files are ports and keep the licence of their originals:
`firmware/src/phys_dsp.c` (DaisySP, MIT), `firmware/src/phys_symp.c` (Rings, MIT) and
`firmware/src/fm6_core.c` (msfa, Apache-2.0); two are another project's, unchanged, under its
licence: `firmware/hal/fm1_clk320.h` and `firmware/hal/fm1_clk320_probe.h` (fm1-clk320-probe,
MIT). The firmware built with them is GPL-3.0-only as a whole.

You may use, study, change and share Undertow under the GPL. If you distribute Undertow, or
firmware derived from it, you must also give your recipients its complete corresponding
source under the same licence. That includes devices that ship with modified Undertow inside.

## Hügelton Instruments' own work

All by Hügelton Instruments (Leo Kuroshita), in this tree:

| What | Licence | Where |
| --- | --- | --- |
| Felucca: firmware, tools, web pages, tests | GPL-3.0-only | `LICENSE` |
| The INSERT's DENS, CONS and TAPE types: fixed-point curves written after Airwindows' Density, Console7 and ToTape (Chris Johnson, <https://github.com/airwindows/airwindows>), no code copied | MIT (Airwindows); this code GPL-3.0-only | `firmware/src/fx.c` (`aw_*`, `ins_aw`) |
| The screen mirror's messages and queue: `screen_mirror.c` / `.h` by Patrick F. Kellogg (<https://github.com/pfkellogg/fm1-mirror>), as OberVave carries them; its use here (`mirror.c` with the sound playing, the web editor's Mirror tab) this project's | MIT (screen_mirror); the rest GPL-3.0-only | `firmware/src/screen_mirror/`, `firmware/src/mirror.c` |
| The PHASE engine's waveforms: a C port of the oscillator of CrispyZebra (<https://github.com/hugelton/CrispyZebra>) | GPL-3.0 | `firmware/src/eng_phase.c` |
| The DRUM voices and kit | GPL-3.0-only | `firmware/src/drum_voice.c`, `firmware/src/eng_drum.c` |
| The Hügelton Sample Pack: Felucca's drum sounds, made by `tools/gen_waves.py` (not CC0; the SLICE engine's BREAK was built from them through Skiff 1.1, the SLICE test's loop still is) | GPL-3.0-only | `tools/gen_waves.py` |
| The Fukiai icon font (<https://github.com/hugelton/Fukiai>): the firmware's icons (rasterised at build time by `tools/gen_aa_icons.py`) and the web editor's | MIT | `web/fukiai.ttf`, `LICENSES/MIT-Fukiai.txt`, `web/FUKIAI-LICENSE.txt` |

Skiff's changes to Felucca, marked (Skiff) in the sources, and its pictures (`docs/undertow.png` from the firmware's
screen renders, `docs/controls.jpg` and `docs/keystrip.pdf` drawn by `tools/gen_panel_diagram.py`) are GPL-3.0-only
too. SLICE's BREAK and FUNK are original drum arrangements generated from the GPL-3.0-only
voices in `tools/gen_waves.py`. Their editable source is `tools/gen_breaks.py`.
The default firmware includes the Versilian flute and sax material for GRAIN. The full sample generator also supports the documented Versilian piano material and Undertow's synthesized
BREAK and FUNK loops. Current firmware builds disable the SLICE engine.
All 11 bundled Versilian WAV excerpts match the corresponding upstream WAV prefixes.
See [sample provenance](assets/samples-cc0/ATTRIBUTION.txt) and [loop provenance](assets/breaks/ATTRIBUTION.txt).
Earlier releases used output from [Multimodal Art Projection’s YuE2](https://github.com/multimodal-art-projection/YuE/blob/main/MODEL_LICENSE) for these loops.
The source trees for releases [1.3](https://github.com/MJCopper/Undertow-FM1/blob/1.3/assets/breaks/ATTRIBUTION.txt)
and [1.4](https://github.com/MJCopper/Undertow-FM1/blob/1.4/assets/breaks/ATTRIBUTION.txt) have their own loop
attribution. Those tags describe the files in their source trees. The standard build configuration for those
versions omits the SLICE loops; the tagged notices apply to builds that included them.

Factory sound and model labels describe the sound. The upstream credits below record the origin of imported
patch banks, synthesis code and measurements. Preset slots and parameter values retain their original numbering.

The upstream [FMini-1 bank source](https://github.com/ruppert/fmini-1/blob/193f47f39cccb9e6f3b45ba98399faa5031bc9a3/tools/fmini_bank.py)
defines the patches as oscillator, envelope, and modulation parameters. The
[OberVave bank source](https://github.com/zvenson/obervave/blob/230af04fdd4b14d275f154dc1bf30ed9d0bed1b3/firmware/src/obv_patches.h)
defines its programs as parameter overrides. [Hortator's licensing notes](https://github.com/DEADACTIVE/hortator/blob/44c9ad4aa57bebf63f412bd552e57143c30b4065/LICENSING.md)
describe the drum model measurements and their source. [JIANT's voice source](https://github.com/juanjiant-bit/JIANT/blob/main/firmware/src/drumx_voice.c)
contains the synthesis code. The links identify sources reviewed for this catalog; the imported versions
and modifications are described in the credits below.

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Barlow Condensed font (Medium, Bold) by The Barlow Project Authors (<https://github.com/jpt/barlow>): Skiff's UI text, rasterised into the firmware at build time (`tools/gen_aa_font.py --preset barlow-condensed`; the generated tables are not offered as a font, and the font declares no Reserved Font Name); (Skiff 1.0) also the web editor's headings, labels and values, served with it from `web/fonts/` (its OFL text beside it) | SIL OFL 1.1 | `assets/fonts/BarlowCondensed-Medium.ttf`, `assets/fonts/BarlowCondensed-Bold.ttf`, `web/fonts/`, `LICENSES/OFL-BarlowCondensed.txt` |
| Inter Tight font by The Inter Project Authors: Felucca's UI text (the `inter-tight` preset, kept in the tree) | SIL OFL 1.1 | `assets/fonts/InterTight[wght].ttf`, `LICENSES/OFL-InterTight.txt` (also `assets/fonts/OFL.txt`) |
| Instrument samples (Versilian Studios VSCO-2 Community Edition, VCSL): the SAMPLE sets, also the SLICE engine's PIANO (the PIANO set's middle C) | CC0 1.0 | `assets/samples-cc0/`, provenance in `ATTRIBUTION.txt` there |
| DaisySP by Electrosmith, Corp and Emilie Gillet (<https://github.com/electro-smith/DaisySP>): the PHYS engine's modal and string models and the resonator, ported to fixed point | MIT | `firmware/src/phys_dsp.c`, `LICENSES/MIT-DaisySP.txt` |
| Rings by Emilie Gillet (<https://github.com/pichenettes/eurorack>): the PHYS engine's sympathetic strings, ported to fixed point | MIT | `firmware/src/phys_symp.c`, `LICENSES/MIT-Rings.txt` |
| msfa by Google Inc. and Pascal Gauthier, from Dexed (<https://github.com/asb2m10/dexed>): the FM6 engine's synthesis, ported to integer C (Dexed itself is GPL-3.0; only msfa is used; the FM6 factory patches are Felucca's own) | Apache-2.0 | `firmware/src/fm6_core.c`, `LICENSES/Apache-2.0-msfa.txt` |
| JIANT FM by juanjiant-bit (<https://github.com/juanjiant-bit/JIANT>), a Felucca fork: the synthesis now used for PULSE and PULSE+ (upstream DRUM-X; its voice and factory kit as written; its engine wrapper, kit pages and test adapted to Skiff, modified 2026-10-10). DRUM-X follows the idea of Sonic Charge's Microtonic; no Microtonic code is involved | GPL-3.0-only | `firmware/src/drumx_voice.c`, `firmware/src/eng_drumx.c`, `firmware/src/ui_dx.c`, `tests/drumx_test.c` |
| Hortator by DEADACTIVE (<https://github.com/deadactive/hortator>), a Felucca fork: the MD kits' drum models (808 / 909 voices, the TRX and E-FM families measured from an emulator of a classic digital drum machine, measurements only; the M1-C integer ports of Mutable Instruments' Plaits drums, MIT, Emilie Gillet), as written but for `dm_state.h` (the SAMPLE model's state left out of the union, 2026-11-03); the shim and the kits are this project's | GPL-3.0-only (the Plaits ports: MIT, their notice in `dm_dsp.c`) | `firmware/src/md/`, `tests/md_test.c` |
| FLT, the track FILTER (custom, 2026-11-03): original implementations of well-known filter topologies (ladder, state variable, Sallen-Key, OTA cascade, diode ladder, comb, formant); no code from any product | GPL-3.0-only | `firmware/src/flt.c`, `firmware/src/flt_tables.h`, `tools/gen_flt_tables.py`, `tests/flt_test.c` |
| SYNTH (custom, 2026-11-03): the engine and its wavetable / additive tables, this project's own; ORGAN's registrations are WHEEL's (Felucca, retired); X-MOD and DRIFT follow the ideas of OBERVAVE by zvenson (<https://github.com/zvenson/obervave>, GPL-3.0-only: its X-MOD and VINTAGE; no code taken), 63 presets are its factory programs brought over by `tools/obv_presets.py` (Copyright (C) 2026 zvenson, GPL-3.0-only: `firmware/src/synth_obv.h`), the 303 page the Devil Fish's (accent sweep, accent decay, muffler); POLY MOD and B LOW the Prophet-5's (as Melodee's Prophet panel by Kerem Kilic lays them out, <https://github.com/keremimo/melodee>, GPL-3.0-only: no code or programs taken); FOLD, CHORD and SWARM after Mutable Instruments' Plaits (Emilie Gillet, MIT, <https://github.com/pichenettes/eurorack>: its waveshaper, chord and swarm engines; the chord intervals as Plaits' table, no code taken) | GPL-3.0-only | `firmware/src/eng_synth.c`, `firmware/src/synth_obv.h`, `tools/obv_presets.py`, `firmware/src/synth_tables.h`, `tools/gen_synth_tables.py`, `tests/synth_test.c` |
| FMini-1 by Guilherme Ruppert (<https://github.com/ruppert/fmini-1>), built on Felucca: the FMINI engine's voice (oscillators, the Minimoog ladder after the CA-72 project's measurements, the contour) and its 200 factory patches and presets; ported 2026-11-03 (SLOT picks a factory patch, 192 of them; the presets' patterns became types, ten renamed) | GPL-3.0-only | `firmware/src/eng_fmini.c`, `firmware/src/fmini/`, `tests/fmini_test.c` |
| Kitten Synths by Black Kitten Devices (<https://thefirmwarehub.com/>), built on SLOOP and Felucca: the 8-channel USB audio input (its fix-17: the multichannel UAC1 descriptors, the ring of 8-channel frames, the track stems taken from the dry mix); ported 2026-11-03 to Skiff's six tracks (channels 3-8: T1..T6, mono, before the shared effects) | GPL-3.0-only | `firmware/src/usb.c`, `firmware/src/fx.c` (`uac_stem`), `tests/stems_test.c` |
| klattsch by Tony Gies (<https://github.com/tgies/klattsch>): design reference for the VOICE engine; no code copied. Formant data from Klatt (1980) / Hillenbrand et al. (1995) | MIT (klattsch) | credit only |
| X0X by charlesvestal (<https://github.com/charlesvestal/fm1-x0x>), a Felucca fork: the design of the browser emulator (the worklet, the device clock driven by its audio, the exports); its files credit it in their headers | GPL-3.0 | `web/emu/` |
| Undertow master logo, supplied by the project owner; resized and embedded without redesign | Owner-supplied artwork; no separate artwork reuse terms recorded | `UndertowLogo.png`, `docs/logo/undertow-*`, generated Undertow logo variants, `docs/card.png` |
| (custom, 2026-11-05) The SYNTH's 303 oscillator and the ACID filter: after X0X's TB-303 (`firmware/src/dsp/bass303.c`, charlesvestal/fm1-x0x ca2d377, GPL-3.0-only), itself a port of Open303 by Robin Schmidt (MIT): the saw and the transistor-shaped square (its tanh formula and mean), the TeeBeeFilter in its TB_303 mode (the coefficient polynomials, the feedback high-pass, the 44.5 / 24 Hz high-passes, the resonance skew), rewritten here in fixed point at 1x; the tables made by `tools/gen_flt_tables.py` and `tools/gen_synth_tables.py`. ANLG and the SQR / TRI / PWM models: Felucca's ANALOG engine (`firmware/src/eng_analog.c`, retired) | GPL-3.0-only (Open303's parts MIT) | `firmware/src/flt.c` (`fl_acid`, `fl_anlg`), `firmware/src/eng_synth.c` (`sy_anlg`), `firmware/src/flt_tables.h`, `firmware/src/synth_tables.h` |
| The second core (Skiff 1.3), as Felucca 1.6.1 has it (<https://github.com/hugelton/Felucca>, commit a53ecf4, by Leo Kuroshita and gospodindilly-ops): its start, mailbox and hold from X0X by charlesvestal (`hal/fm1_cpu1.h`, `hal/fm1_cpu1.S`, unchanged), after Melodee by Kerem Kilic (<https://github.com/keremimo/melodee>) and with Jangada's measurements and hardening by zednaked (<https://github.com/zednaked/jangada>); the render split and its host tests adapted to Skiff's six tracks | GPL-3.0-only (X0X, Melodee, Jangada: GPL-3.0) | `firmware/hal/fm1_cpu1.h`, `firmware/hal/fm1_cpu1.S`, `firmware/src/fx.c`, `tests/c1_host.h`, `tests/dualcore_test.c` |
| THEME CUSTOM (Skiff #27) after Felucca 1.6's CUSTOM palette by Leo Kuroshita (<https://github.com/hugelton/Felucca>, commit 1727537: `editor_palette.c`, the editor's palette card): its show / store / remove / drop ops, the live preview and the readability warning; widened to the six tracks' colours and a look, one command (39) with the colours in pack7, written for Skiff | GPL-3.0-only | `firmware/src/editor_preferences.c`, `firmware/src/ui.c`, `web/editor.html` |
| DotGothic16 font by The DotGothic16 Project Authors (<https://github.com/fontworks-fonts/DotGothic16>): the browser emulator's knob labels, served with its page (cut to printable ASCII; the font declares no Reserved Font Name) | SIL OFL 1.1 | `web/emu/fonts/DotGothic16-subset.woff`, `LICENSES/OFL-DotGothic16.txt` (also `web/emu/fonts/OFL.txt`) |
| fm1-clk320-probe by curist (<https://github.com/curist/fm1-clk320-probe>): the switch from the FM-1's 360 MHz to JieLi's rated 320 MHz behind MENU > SYSTEM > CPU CLOCK (the check of the clock registers, the switch, its reason codes and a crystal-timed clock loop), unchanged; its sequence after the JieLi AC79 SDK's `sys_clock_update` (Apache-2.0) | MIT | `firmware/hal/fm1_clk320.h`, `firmware/hal/fm1_clk320_probe.h`, `LICENSES/MIT-fm1-clk320.txt` |
| The SMK-37 board layer by genkigenki (M. Geisler) for Felucca (<https://github.com/genkigenki/Felucca>, branch `smk37`, commit b67312c; hugelton/Felucca#237): the M-VAVE SMK-37 Pro build target behind `BOARD_SMK37` (the input HAL, its velocity and pads, the LCD pins and the pad LEDs, the SMK flash map and its guards, the store's owner tag and the stock mapping's marker, the update staging and loader windows, the per-model identities, the package's region table, the installers' model rule and their tests), adapted to Skiff (its detent decoder on the SMK knobs, its store and pattern pool, its LED picture), modified 2026-10-18 | GPL-3.0-only | `firmware/hal/smk_input.h`, `firmware/hal/smk_compat.h`, `firmware/hal/fm1_flash_map.h`, `firmware/hal/fm1_lcd_hw.h`, `BOARD_SMK37` blocks in `firmware/`, `tools/build.py`, `tools/fm1pkg_make.py`, `tools/fm1_install.py`, `web/fm1ota.js`, `web/fm1pkg.js`, `tests/smk_*`, `tests/ldr_test.c`, `tests/ota_test.c`, `tests/install_test.py`, `web/test_web.mjs` |
| fm1-to-smk37 by genkigenki (<https://github.com/genkigenki/fm1-to-smk37>): the SMK-37 hardware notes (pins, matrix, flash map, update) the SMK-37 build was checked against; no text of it is in this tree | CC BY-NC 4.0 | credit only |
| JieLi AC79 SDK by JieLi Technology: three of its files go into every `.fwsc` package (below); none are in this tree | Apache-2.0 | `LICENSES/Apache-2.0.txt` |
| (custom, 2026-11-18) The FM-1 plugin (`plugin/`), this project's; built with, fetched at configure time and none of it in this tree: CLAP by free-audio (<https://github.com/free-audio/clap>, MIT), clap-wrapper by free-audio (<https://github.com/free-audio/clap-wrapper>, MIT) with Steinberg's VST3 SDK (3.8, MIT) and Apple's AudioUnit SDK (Apache-2.0) through it, CHOC by Tracktion (<https://github.com/Tracktion/choc>, ISC; its WebView embeds Microsoft's WebView2Loader, under Microsoft's redistributable licence), RtMidi by Gary P. Scavone (<https://github.com/thestk/rtmidi>, MIT-style), miniaudio by David Reid (<https://github.com/mackron/miniaudio>, public domain or MIT-0); a built plugin carries them compiled in | GPL-3.0-only (the plugin); MIT, ISC, Apache-2.0, MIT-0 (those) | `plugin/` |

On the device, HOME held > ABOUT opens the information screen; turning PRESETS scrolls on into
CREDITS, a short list of these authors, licences and source URLs.

## JieLi SDK files in the packages (Apache-2.0)

A `.fwsc` package made by `tools/build.py` (with `tools/fm1pkg_make.py`; this is the package the
web installer installs) holds three unmodified files from the JieLi AC79 SDK
(<https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK>, `cpu/wl82/tools/`). They are read from your SDK
checkout at build time (see BUILDING.md); no SDK files are in this tree.

| File in the package | What it is |
| --- | --- |
| `uboot.boot` | the first-stage boot loader (SPL) |
| `cfg_tool.bin` | the chip configuration block |
| `eq_cfg_hw.bin` | the default hardware EQ table |

They are licensed under the Apache License, Version 2.0 (`LICENSES/Apache-2.0.txt`), not under
the GPL, and their copyright stays with JieLi Technology. The SDK has no NOTICE file. Apache-2.0
files may be distributed together with GPL-3.0 code; Skiff itself stays GPL-3.0-only.

Every distribution of a package carries the licence texts with it: the release folder
(`tools/build.py --release`) and the site (`web/make_site.py`, next to the package in
`firmware/` and linked from the installer page).

## No vendor material

The firmware contains no M-VAVE code or sound data. The packages hold Undertow and the
three JieLi SDK files listed above. The installer's
"Return to official V15" holds only the official file's size and SHA-256: you select the
official firmware file you downloaded yourself, and it is checked and installed in your browser,
never uploaded or redistributed.

## Name and logo

Undertow is the name of this firmware project. The logo credit above records the source of the artwork.
The repository has no separate trademark policy or artwork permission from a named rights holder.
Open-source code permissions are documented in [LICENSE](LICENSE).

## Contributions

Contributions are welcome under GPL-3.0-only.

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments. Skiff is not Felucca,
and is not made, endorsed or supported by Hügelton Instruments.

"M-VAVE" and "FM-1" are trademarks of their respective owners. Skiff is independent
firmware that runs on FM-1 hardware. It is not affiliated with, endorsed by or supported
by those owners.

Prophet-5, Sequential, Oberheim, Mutable Instruments, Plaits, Rings, Roland, TR-808, TR-909, TR-626, TB-303 and Devil Fish are trademarks or names of their respective owners. They are named only to describe what a feature was modelled on; Undertow is an independent project.

## Radio

Undertow never enables the Bluetooth / Wi-Fi radio of the hardware.

## Practice melody sources

The current FM‑1 build has no Practice mode. In the legacy practice branch, see `docs/practice-songs.md` for the traditional melodies and public-domain transcriptions.
