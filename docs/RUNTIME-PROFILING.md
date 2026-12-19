# Runtime profiling on an FM-1

Use the same groove, tempo, clock setting, core setting and effects for before/after measurements. Desktop timings do not establish FM-1 deadline margin. Preserve projects and samples as usual; these runtime changes do not migrate or clear storage.

## Build and capture

The normal firmware contains no sampled profiling code. Build a diagnostic version with:

```sh
UNDERTOW_PROFILE=1 PYTHON=/path/to/pillow-enabled/python ./build.sh --release 1.4
```

Copy the result outside `build` before making the normal release build again. Do not add `--console`: that larger developer configuration currently exceeds this build's memory/flash budgets. The profiling build uses the existing USB MIDI connection and original USB device name.

After installing a profiling build, close other MIDI editors using the device. The capture tool needs `mido` and `python-rtmidi`. Choose the FM-1's exact MIDI input/output port name:

```sh
python3 tools/runtime_report.py --midi-port 'YOUR FM-1 MIDI PORT' --reset
# Run the chosen test passage on the FM-1.
python3 tools/runtime_report.py --midi-port 'YOUR FM-1 MIDI PORT' > optimized-status.json
python3 tools/runtime_report.py optimized-status.json --baseline baseline-status.json
```

Replace the example with the actual complete port name reported by the host. The tool only opens the explicitly named port. `--reset` clears diagnostic counters, not notes, effects, projects, settings or the worker mailbox. Regular firmware rejects the profiling command; the tool reports a timeout instead of presenting empty counters as a measurement.

Saved serial `status` output from an existing compatible console build is also accepted as an input file. Missing required audio counters are errors.

## Counters and interpretation

- `audio_max_us`: worst measured audio-half processing time since reset.
- `audio_late`: audio buffers which missed their deadline.
- `voices_shed`: overload shedding since reset.
- `cpu2`: confirms whether the worker is actually active.
- `cpu2_wait_max_us`: longest worker wait since reset.
- `profile_samples`: audio blocks selected for timing, one in 64.
- `profile_prejoin_us`: sampled primary work up to the worker join, including sequencing and track work.
- `profile_join_us`: sampled worker join/mix-in time.
- `profile_shared_us`: sampled remaining primary work, including shared effects and output mixing.
- `profile_ui_irq_us`: maximum Performance snapshot protected interval.
- `profile_ui_draw_us`: maximum Performance draw call wall time, including any preempting audio interrupts and LCD waits.

Stage maxima can occur in different blocks: do not add their maxima and call that a measured worst audio half. Timed stages are the usual mixer path; effect-tail cleanup takes a separate path. `audio_max_us` and `audio_late` remain the full audio-half checks. Instrumentation adds overhead; compare an instrumented run with normal-build audio counters before drawing close-to-deadline conclusions.

At 44.1 kHz the current 1,024-frame half lasts about 23,220 microseconds. For older 128-, 256-, 384-, 448-, 512- or 768-frame captures, pass the matching `--half-frames` or `--baseline-half-frames` value. The report calculates peak deadline usage and flags late buffers. Aim for useful headroom, rather than only an average CPU figure.

## Repeatable checks

Capture each workload separately after resetting counters:

1. Eight voices on one core, then the same eight-voice workload on two cores.
2. The normal sixteen-voice two-core workload; include overlapping releases and unison.
3. All Dynamics, Build/Drop, long reverb/delay and rapid macro changes.
4. Fully muted tracks, notes during mute, fade reversal and unmute.
5. Fast UI edits, screen changes and maximum note-marker activity.
6. USB audio and screen mirror separately, then together.
7. Uploaded samples/drum kits and project changes between stopped passages.

Keep intentional overload/fault tests separate from supported steady-state workloads. Verify worker fallback and clean recovery rather than requiring an overloaded fault test to have no missed deadline.

## Profiling-only MIDI command

Command 91 is reserved for profiling builds only:

- Request: `F0 7D 46 4C 5B op F7`, where op 0 reads and op 1 resets counters then reads.
- Reply: same header/command, schema version 1, field count 17, then seventeen unsigned 32-bit words encoded as five little-endian seven-bit bytes each, ending in `F7`.
- Fields follow the order in `tools/runtime_report.py` (`PROFILE_FIELDS`).

This command is excluded from normal firmware and does not change INFO metadata, project compatibility signatures, storage layout or musical controls.

For crackling, compare `audio_elapsed_max_us` (including interrupt work) and
`audio_late` with `uac_underruns`, `uac_overruns`, `uac_missed` and
`uac_stalls`. Capture during playback before closing the recording stream.
An increasing missed-packet count can indicate a USB service issue even
when the audio ring has enough data.

## Read counters on the FM-1

Hold HOME, select SYSTEM, scroll to DIAGNOSTICS, and press OCT+. On that
page OCT+ resets the peak and glitch counters. OCT− returns to SYSTEM.
Start the groove and leave the page open or reopen it after hearing a crackle.

Core 1 and Core 2 show smoothed audio workload as a share of one audio
buffer interval. Core 1 includes interrupt time during the render and
excludes time waiting for Core 2. Core 2 measures the track jobs it runs.
AUDIO PEAK US measures the entire render interval, including the wait and
interrupt work. Compare this with the roughly 17,415 us audio deadline.

For the complex groove test, use the peak trace build
(`UNDERTOW_PEAK_TRACE=1 UNDERTOW_CAST=0 ./build.sh --release 1.4`).
It uses the FM-1 dual-core build and omits the Studio cast feature to
make room for the diagnostic screen. Use a regular build to benchmark
with Studio cast enabled.

In Diagnostics, press OCT+ to reset counters before each run. Replay the same
passage with the same effects first on headphones with USB disconnected,
then while recording via USB. Turn PRESETS to see the worst buffer breakdown.
Capture both pages after each run. All timings on the second page come from
the same peak render interval. Core 2 tracks can run concurrently with
Core 1 tracks. Interrupt time can overlap the other readings, so adding the
rows does not give the total. The total includes setup, sequencing and output
work that does not have a separate row. The trace adds timing reads to the
render path, so compare its total with the normal build's peak.

The revised track scheduler considers either orientation of every split.
It uses an initial Core 1 allowance of 160 cost-model units. These are
relative scheduling units, not microseconds. To calibrate the allowance,
build with `UNDERTOW_EXTRA_CFLAGS=-DC1_PRIMARY_BIAS=<units>` and repeat the
same passage. A handoff must still beat rendering the track work locally
after accounting for its overhead. Compare both peak and late-buffer counts.
