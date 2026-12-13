# Building Undertow

The build makes three files in `build/`:

| File | What |
| --- | --- |
| `undertow.bin` | the firmware app |
| `loader/ota.bin` | the update loader |
| `undertow.fwsc` | the installable package (app + loader) |

## Prerequisites (macOS)

- Python 3 with Pillow and fontTools: `pip3 install Pillow fonttools` (the UI font and icons are
  rasterised at build time)
- Docker Desktop. The JieLi toolchain is Linux x86-64 only; the build runs each tool in a
  `linux/amd64` `debian:bookworm-slim` container (Rosetta on Apple silicon). Keep the source
  tree in a folder Docker can share, e.g. under `/Users`.
- The JieLi Linux toolchain (clang 4.0.1 for pi32v2, from JieLi's package server):

  ```
  tools/get_toolchain.sh            # installs to ~/.jieli/toolchain
  ```

- The JieLi AC79 SDK (Apache-2.0). The package uses three of its files
  (`cpu/wl82/tools/uboot.boot`, `cfg_tool.bin`, `cfg/eq_cfg_hw.bin`); they are not part of this tree.

  ```
  git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
      https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
  ```

- Node.js (optional, for the web tests).
- Emscripten (optional, `emcc`: the browser emulator, `web/emu/`).

On Linux x86-64 the toolchain runs natively and Docker is not needed.

## Build

```
./build.sh
```

`JIELI_TOOLCHAIN` and `AC79_SDK` override the default locations
(`~/.jieli/toolchain`, `~/fw-AC79_AIoT_SDK`).

`./build.sh --release 1.2` makes a release build: the package identity becomes `FM-1_74212`
(the product's 742XY identity) and the version string `v1.2`; the package is `build/undertow-1.2.fwsc`, and
`build/release-1.2/` holds what a release ships: the package, the app
(`undertow-1.2-app.bin`), `SHA256SUMS`, the samples' attributions (`ATTRIBUTION.txt` for the CC0 sets,
`ATTRIBUTION-BREAKS.txt` for SLICE's BREAK and FUNK), `LICENSE`, `LICENSING.md` and
`LICENSES/` (the package contains Apache-2.0 SDK files, so the licence texts travel with it).
`web/make_site.py build/undertow-1.2.fwsc 1.2 OUT` makes the GitHub Pages site from it: the browser installer, the
editor and the package with its licences.

No build has the USB serial console (MENU > SYSTEM > USB SERIAL), a developer tool: the unit is a plain audio + MIDI
device, as a release (before 2.7 every build but `--release` had it). `./build.sh --console` builds it in, and leaves
out the cast behind the Undertow Editor's Screen tab (`UNDERTOW_CAST=0`), so the FM-1's app still fits its flash. Run the
tests on a default build: a console build's TIMER5 interrupt polls the console too, past its target budget.

`BOARD=smk37 ./build.sh` builds for the M-VAVE SMK-37 Pro instead ([SMK37.md](SMK37.md)): `build/undertow-smk37.fwsc`,
identity `SMK-37 Pro_700` (a release `SMK-37 Pro_7XY`, `undertow-smk37-X.Y.fwsc`). `MODEL=elite`, `MODEL=mke` or
`MODEL=starry` makes the same firmware under the SMK-37 Elite's, the MKE-P37's or the STARRYKEY-37 PLAY's model name
(`undertow-smk37-elite.fwsc`, `undertow-smk37-mke.fwsc`, `undertow-smk37-starry.fwsc`; the Starrykey's package identity drops
its hyphen, the package's marker string keeps 20 characters),
so each unit's stock updater still takes its factory package later. The FM-1 build is unchanged by it, byte for byte.
Both boards write the same files in `build/`: build the SMK first, copy its package out, build the FM-1 last, then
run the tests (they read the FM-1's binaries; the SMK packages left in `build/` are checked too).

Build options (environment, `0` or `1`; defaults in `firmware/src/undertow.c`, `core.h` and `icons.c`, `UNDERTOW_CDC`'s
in `tools/build.py`: the host tests build the console in):

| Flag | Default | |
| --- | --- | --- |
| `UNDERTOW_FLASH` | 1 | settings, presets and projects in flash |
| `UNDERTOW_OTA` | 1 | update entry (needs `UNDERTOW_FLASH`) |
| `UNDERTOW_CDC` | 0 | USB serial console and MENU > SYSTEM > USB SERIAL (`--console`; `1` keeps the cast too, if it fits) |
| `UNDERTOW_CDC_DEFAULT` | 1 | `0`: the console is built in but left out of USB from boot (as MENU > USB SERIAL OFF) |
| `UNDERTOW_CAST` | 1 | the FM-1's cast, the Undertow Editor's Screen tab (`--console`: 0; the SMK-37 has none) |
| `UNDERTOW_UAC` | 1 | USB audio input (the master output, stereo, 44.1 or 48 kHz) |
| `UNDERTOW_UAC_48K` | 0 | Optional `1`: also offer 48 kHz through the stereo resampler; production remains 44.1 kHz without resampling. USB audio is always two-channel 16-bit PCM. |
| `UNDERTOW_UART` | 1 | TRS MIDI IN |
| `UNDERTOW_SLICE` | 1 | the SLICE engine |
| `UNDERTOW_ICONS` | 1 | parameter icons on the knob cards |
| `UNDERTOW_THEME_ART` | FM-1: 0; SMK: 1 | decorative theme renderers; all six colour palettes remain when off |

`UNDERTOW_USB_LAYOUT` (`0` to `3`, default `0`) picks other USB descriptor layouts for testing; see
`firmware/src/usb.c`.

**(undertow) Where the flash goes:** `python tools/size_report.py build/undertow.elf` lists the image's sections and
its largest functions and tables (CI prints it after every build, so it can be read without the toolchain). The fork
fills the FM-1's flash closely: a change that grows it can check the report against the last CI run. `tools/emu_gaps.py`
(run by CI on the emulator build) lists instructions the FM-1 emulator cannot decode, by function.

## Samples

The CC0 instrument samples that the SAMPLE engine uses are in `assets/samples-cc0/`
(Versilian Studios, see `ATTRIBUTION.txt` there). `tools/fetch_cc0.py` downloads them
again from the source repositories. Without that folder the build still works, with no
instrument sets in the SAMPLE engine and no PIANO in SLICE (the PIANO set's middle C): they play a plain sine
at the note's pitch instead, and the screen says NO SAMPLE.

## Browser emulator

```
./build.sh
web/emu/build.sh
python3 -m http.server -d build 8790        # open http://localhost:8790/emu/ (the page loads ../panel.js)
```

`web/emu/undertow_web.c` builds the firmware's sources as the host tests do, against a simulated FM-1, and
Emscripten compiles it to WebAssembly (`build/emu/undertow.wasm`, with `index.html`, `worklet.js` and the font in `fonts/`). The page
keeps the flash's storage sectors (projects, user presets, settings) in the browser. Not emulated: USB (audio,
MIDI out, the editor, updates), TRS MIDI and Practice lesson storage. The site has it at
<https://illuminus5.github.io/skiff/try/> (`web/make_site.py` copies `build/emu` there: build it with `EMU_PREVIEW=0` after
the release build). The upstream reference, after X0X, is: <https://hugelton.github.io/Felucca/webapp/try/> runs the original upstream firmware.

## Tests

```
tests/run_tests.sh
```

Run after `./build.sh` to check current settings, presets, projects, atomic flash storage, input, MIDI,
editor transfers, practice storage, UI and audio. Node checks the current web protocol, MIDI conversion and bundle.
`EXTENDED=1 tests/run_tests.sh` additionally checks screen goldens and runs sanitizers with bounded fuzzing.
The retired-engine, old-format conversion and duplicate build matrices are removed.

The standalone DSP tools (`tests/regress.c`, `tests/cpu_baseline.txt`) remain available for sound changes.
`tests/target_budget.py` checks target interrupt costs against `tests/target_budget.txt`.
`UI_GOLDEN_UPDATE=1 EXTENDED=1 tests/run_tests.sh` updates screen hashes after reviewed visual changes.

What a change costs in flash and RAM: build the commit before it in a folder of its own (`git archive`), then
`python3 tools/size_diff.py OLD/build/undertow.elf build/undertow.elf` lists the sections, symbols and source files
that grew or shrank.

## Install

Use the web installer in Chrome or Edge:
<https://hugelton.github.io/Felucca/webapp/installer/>. It installs the released package.

From the command line (needs `pip3 install mido python-rtmidi`):

```
python3 tools/fm1_install.py build/undertow.fwsc
python3 tools/fm1_install.py --info          # identity of the connected FM-1
```

Or, to install your own build from the web installer, make a local copy of the site and open it from `localhost`
(Web MIDI needs a secure context):

```
python3 web/make_site.py build/undertow.fwsc dev /tmp/undertow-site
cd /tmp/undertow-site && python3 -m http.server 8000
# open http://localhost:8000/webapp/installer/
```

Installing firmware is at your own risk. If an install fails and the FM-1 no longer
starts, recovery needs [FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter).

### Web bundle and built-in Practice scores

`python tools/bundle_editor.py` embeds binary helpers, backups and portable projects
in `web/editor.html` for offline use. `--check` verifies the generated copy and
`--output PATH` creates a separate editor copy for the desktop plugin.

Practice uses 36 built-in songs only. Uploaded songs, their flash allocator, web
Practice UI, MIDI import and lesson transfers are removed. `tools/practice_format.mjs`
is an offline build-time codec for the bundled source scores, not a shipped web
module. `node tools/test_practice_format.mjs` verifies it. The normal suite checks
all built-in songs, 20 project slots, retired command rejection and the unallocated
112 KiB window. See [notation](docs/practice-format.md) and [storage](docs/shared-storage.md).

### Current-format cleanup

`tests/run_tests.sh` runs current firmware and web regression checks once. `EXTENDED=1` adds UI goldens and
sanitizer fuzzing. Migration matrices and retired DIGITAL/converter builds have been removed. Settings use SKS1,
projects SKF5, presets SID version 6, patterns version 3 with current parameter IDs, and built-in Practice SKL2 scores.
Older incompatible data is ignored and can be replaced; there is no automatic conversion or save-on-boot.

The desktop plugin builds its own current editor bundle with Python 3; it no longer embeds the removed archive
converter. `tools/bundle_editor.py --output PATH` generates a standalone editor copy without changing the source
HTML. Both site generators use the same installer libraries. Project archives are validated for the destination before restore. Obsolete uploaded
Practice data is ignored; removed user samples are rejected.

FM-1 practice lessons are generated from `firmware/practice/catalog.json` and its SKL2 files and embedded
in the application. The app slot is `0x91FBC` bytes and `flash.bin` ends at `0x97000`; all 36 songs are
covered by the application checksum and included in a normal M-Flasher installation. No separate factory
song payload is needed. Shared sample/song data occupies `0xA0000..0xDBFFF`, including two catalog sectors.
The first installation of this enlarged layout needs M-Flasher because older in-app updaters only accept
the old image size. Back up shared files before installing and restore them into the new pool afterwards.

## LED refresh during flash writes

On FM-1, programming or erasing flash disables interrupts and XIP reads. The RAM-only
`fm1_led_scan_tick` now maintains the normal column scan, dim pulses, breathing and mid
levels from both program and erase busy waits. Normal TIMER5 uses the same LED kernel;
key debounce, encoder handling, boot animation and USB processing remain in the normal ISR.
The breathing constants are in RAM. The build rejects unresolved calls or calls outside
flash-safe RAM from `.ram_text`.

Run `tests/input_test.c` normally and with `-DTEST_FLASH_LED_SCAN=1` for the normal and
flash-time PWM paths, then `python3 tests/flash_led_target_test.py` for target RAM placement
and call checks. The flash variant also checks a half-second refresh across timer wrap,
no spurious input events, and preservation of PA2 (LCD backlight / matrix enable).

For device confirmation, change a sound while stopped and wait for autosave, save a project,
and change a setting that is persisted. Steady keys should retain brightness during these
writes. This fixes a software scan interruption; simultaneous LCD dimming still needs
hardware observation. No storage format or saved data changes are involved.

## RAM allocation and settings-write budgets

The take log (2,048 bytes, still 256 entries) and drum preview state (528 bytes)
now live in `.pool` rather than `.ramx`. Undo history, recording capacity, engine
state, effects buffers and stack guards retain their sizes. This frees 2,576 bytes
in RAMTEXT without copying or allocating memory during playback.

Run `python3 tools/memory_report.py --check --output build/memory-report.json`
after a firmware build. `--baseline path/to/previous.elf` adds allocation deltas
and verifies unchanged recording, undo, effects capacities and stack boundaries.
The current FM-1 checks require at least 2 KiB free in RAMTEXT, 1 KiB in general RAM
and 8 KiB in the buffer pool. The report lists large allocations and separates
code from `.ramx` data. Stack capacities are reported, not runtime high-water marks.

The scratch-buffer audit deliberately keeps these allocations independent:

| Buffers | Reason |
| --- | --- |
| `st_buf` and `proj_wire_u` | Storage validation/loading uses scratch while serialized project/transfer data must remain intact; editor backup already shares the project wire union under existing ownership rules. |
| `proj_scratch` and `proj_wire_u` | Decoded and serialized projects coexist during import/export and restore. |
| `ed_out`, `sm_buffer` and `cv_px` | Editor replies, legacy screen-mirror queues and LCD DMA can have overlapping lifetimes. Sharing needs an ownership protocol and would risk display or USB corruption. |
| Audio engine/effects buffers | Audio interrupt and worker lifetimes overlap; preserving all six tracks and effect tails requires independent state. |

`tests/ram_audio_profile.c` runs normal playback, neutral/active Generative
Performance and performance effects on six tracks, exercising both worker branches
synchronously with the device voice budget. It reports native host time, active
voices and PCM hashes; normal and neutral hashes must match. Target instruction
budgets complement these timings. These tests do not model the AC79 XIP cache or
parallel-core wall time. Per-block mixing, modulation and performance effects are
already in `.ram_hot`; the LED/flash kernel is in flash-safe `.ram_text`. Additional
engine/sequence relocation is deferred until on-device cache/load measurements
justify consuming the recovered headroom. No speedup is claimed from buffer relocation.

Ordinary settings saves now coalesce until one second after the latest request,
while stopped, with keys/buttons released, no sounding voices and no project transfer. Unchanged or reverted settings require no write. CPU/core and clock
changes bypass coalescing while stopped, since the menu immediately instructs a
restart; all failed writes retain the one-second retry interval. Explicit project
saves retain their immediate commit. Autosave retains its existing change detection,
quiet/stopped checks and write-rate limits. Editor result 4 means the setting is
applied and queued; power loss before its deferred commit can lose that setting.

Device validation remains: exercise maximum voices/effects, record and commit takes,
undo edits, transfer projects while using the screen, adjust settings rapidly, then
confirm persistence after the quiet interval and after restart. Check audio underrun
counters, stack high-water/guards and LED brightness during writes.

Cue envelopes use 12 additional bytes of transient per-track BREAK phase state.
Font kerning deltas are now packed losslessly in five or six bits, with the
width recorded in bit 7 of the sparse-row count; the low seven bits retain the
row count. Generation verifies every decoded delta against the original.
Host-only reference arrays independently check all 262,144 pair lookups and
300 rendered strings across faces/palettes. Glyph metrics and pixels are unchanged.
`tests/generative_impact_test.c` checks half-second BREAK ramps, side channels,
DROP filter restoration and kick exclusion from snare rolls for both drum encodings.
`CUE_IMPACT_DEMO=1` on the portable-groove renderer produces a short cue audition
without manual macro changes; its usual integration schedule remains the default.

Kerning second-character keys are packed in seven bits. Value 127 represents
U+00FC; unsupported characters return zero kerning, and generation rejects any
new key that the encoding cannot represent. Original uncompressed reference
keys/deltas remain host-test-only. Full pair/renderer comparisons must pass
after font format changes. The shared fixed-point formatter retains leading
zeroes below one and is checked against standard formatting across signed
values and precisions. Percentage label markers are composed from immutable
labels into the existing draw buffer; Repeat uses tenths of a percent in both
its probability test and low-range readout. No project storage format changes.


Undertow branding uses `UndertowLogo.png` as its master. Regenerate the web,
README, installer, plugin/icon and firmware logo assets with
`python tools/make_logo.py` (Pillow, NumPy and opencv-python-headless required
for this asset-generation command; ordinary firmware builds use the checked-in
header and do not require OpenCV). The LCD version traces the resized master
with a 2.5-pixel contour tolerance and the eight-colour device palette; it uses
the existing canvas and adds no persistent RAM. All logo asset filenames use
the Undertow name. The boot display retains its
400 ms input/audio settling period. `tests/branding_test.c` checks contour
bounds, crossings, all six track colours, white text and black margins, and
can export the actual 240x240 screen.
