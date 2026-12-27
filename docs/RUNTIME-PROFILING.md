# Runtime profiling on an FM-1

Use the same groove, tempo, clock setting, core setting and effects for before/after measurements. Desktop timings do not establish FM-1 deadline margin. Preserve projects and samples as usual; these runtime changes do not migrate or clear storage.

## Build and capture

The normal firmware contains no sampled profiling code. Build a diagnostic version with:

```sh
UNDERTOW_PROFILE=1 UNDERTOW_CAST=0 UNDERTOW_PEAK_TRACE=0 PYTHON=/path/to/pillow-enabled/python ./build.sh --release 1.5-profile
```

The diagnostic package is `build/undertow.1.5-profile.fwsc`. The normal release uses the same 360 MHz clock and 1,024-frame audio half. Do not add `--console`: that larger developer configuration currently exceeds this build's memory/flash budgets. The profiling build uses the existing USB MIDI connection and original USB device name.

After installing a profiling build, close other MIDI editors using the device. The capture tool needs `mido` and `python-rtmidi`. Choose the FM-1's exact MIDI input/output port name:

```sh
python3 tools/runtime_report.py --midi-port 'YOUR FM-1 MIDI PORT' --reset
# Run the chosen test passage on the FM-1.
python3 tools/runtime_report.py --midi-port 'YOUR FM-1 MIDI PORT' --tracks > optimized-status.json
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
- `t1_render_peak_us` through `t6_render_peak_us`: the peak single-block engine render time per track. The associated `rendered_voices` and `releasing_voices` describe that track at its peak. These timings exclude the downstream track mix and shared effects.

Stage maxima can occur in different blocks: do not add their maxima and call that a measured worst audio half. Timed stages are the usual mixer path; effect-tail cleanup takes a separate path. `audio_max_us` and `audio_late` remain the full audio-half checks. Instrumentation adds overhead; compare an instrumented run with normal-build audio counters before drawing close-to-deadline conclusions.

At 44.1 kHz the current 1,024-frame half lasts about 23,220 microseconds. For older 128-, 256-, 384-, 448-, 512- or 768-frame captures, pass the matching `--half-frames` or `--baseline-half-frames` value. The report calculates peak deadline usage and flags late buffers. Aim for useful headroom, rather than only an average CPU figure.

Overload shedding now starts after two consecutive halves above 90% of the
deadline (about 20,897 us, including nested TIMER5 interrupts). This leaves
about 2.32 ms of headroom. Compare the same device workload against the 85%
build and record shedding, late halves, USB glitches and audible changes;
the new threshold's safety is not established by host tests.

## Repeatable checks

Capture each workload separately after resetting counters:

1. Eight voices on one core, then the same eight-voice workload on two cores.
2. The normal sixteen-voice two-core workload; include overlapping releases and unison.
3. All Dynamics, Build/Drop, long reverb/delay and rapid macro changes.
4. Fully muted tracks, notes during mute, fade reversal and unmute.
5. Fast UI edits, screen changes and maximum note-marker activity.
6. USB audio and screen mirror separately, then together.
7. Change projects and drum kits between stopped passages.
8. PHASE with one and two lines, FMINI saw/pulse chords, FM6 algorithms with
   feedback, SYNTH C density changes and SYNTH R retriggers.

The engine optimization corpus checks exact PCM and voice state against the
pre-optimization host baseline. The acoustic tests cover all 11 profiles.
These checks do not replace measurements of peak render time on the FM-1.

The 44.1 kHz optimization pass also covers FMINI's white/pink noise setup,
SYNTH's modal brightness, PHYS membrane coefficients, LOFI wavetable DC
removal. The generated coefficient and
decoder tables trade approximately 3.7 KiB of application flash for less
repeated work; they do not narrow the internal audio signal. Host comparisons
of all 417 factory presets and four mixed-engine workloads matched the prior
PCM and tested voice state exactly. Individual host timings and target
instruction counts are profiling aids, not FM-1 cycle measurements.
SWARM also skips center-oscillator edge correction for blocks that cannot
reach an edge, retaining the original correction on other blocks.

The shared voice renderer computes track-wide LFO and tuning terms once per
block. SYNTH and FMINI use edge-free saw and pulse paths while a block can
safely skip polyBLEP correction. SYNTH also looks up exact SWARM gains and
the scheduler estimates its active oscillators and filters separately.
VOICE skips the second vowel lookup when there is no blend. DRUM caches
the gain for steady clean hits. The held-note sweep covers all 417 factory presets.

For each supported heavy-engine and mixed-engine workload, reset diagnostics
and play the identical passage for at least five minutes including loop
crossings. Repeat while recording USB audio and on headphones. Record both
core peaks, AUDIO PEAK US, late halves, voices shed, USB underruns, overruns
and missed packets; listen for changes, including release tails. A useful
target is below 20,000 us with no late halves, shed voices or USB underruns.
This is a target to verify on hardware, not a result established by host tests.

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

Core 1 and Core 2 show independent peak audio loads over the last 10 seconds,
tracked in 100 ms buckets. Each percentage uses one audio buffer deadline. Core 1 includes interrupt time during the render and
excludes time waiting for Core 2. Core 2 measures the track jobs it runs.
AUDIO PEAK US measures the entire render interval, including the wait and
interrupt work. Compare this with the roughly 23,220 us audio deadline.

## Comparing selectable sounds on the host

After building the host tests, run `build/host/engine_workload_profile --selectable`.
This loads each unique factory sound through the preset loader, including its
kit mapping. Each line contains total render nanoseconds, the word `preset`,
bank and slot numbers, the sound name, a PCM hash and the slowest 32-block
window in nanoseconds. Compare hashes before timing. Alternate two builds
five times under the same conditions and compare median times per sound.
Keep clock settings and compiler flags identical across builds.

## Adaptive scheduling on FM-1

The standard dual-core build includes the worst-buffer trace. Hold HOME, open
Diagnostics and turn PRESETS to cycle through counters, worst-buffer timings, the scheduler and per-track timings.
OCT+ clears the displayed counters and peak snapshot while retaining the
current bias. Reload the project to start learning again at 80. OCT− returns
to the menu. No learning state is saved to flash.

The first page shows peak headroom as a percentage of the audio deadline.
A negative value means a render exceeded that deadline. The six timings on
the second page are from the same worst buffer. Track rendering overlaps,
and interrupts can overlap any stage. The total includes other work such as
sequencing and output. Adding the rows won't give the total.

The lower half shows the live bias, number of adjustments, latest worker
wait in microseconds and the bias used for the worst buffer. NOW and PEAK
show track numbers on Core 1 and Core 2, separated by a slash. The split can
change within one buffer. Each row represents the longest parallel track
block in that buffer. With no worker jobs the display assigns all tracks to
Core 1. A fixed comparison build shows FIXED BIAS.

The scheduler page reports current bias, adjustments, rollbacks and worker
wait in microseconds. AVG WAIT is the most recent complete observation window.
PEAK WAIT is the largest valid wait since reset. The lower half shows each
track’s estimated cost and learned multiplier. One block in 32 is timed
on both cores. At least two active tracks are needed to compare measured
time shares with cost shares. Multipliers move one eighth of the way toward
the measured ratio, bounded between 0.50× and 2.00×. Changing the engine,
preset or user slot resets that track’s calibration.

TRACK BLOCK US uses the scheduler’s existing timing sample from the final
control block of each buffer half. Each row reports elapsed microseconds
for one track, including its insert processing. Shared effects and final
mixing are measured separately. AVG weights the newest active reading by
one eighth. PEAK holds the highest valid sample. Idle tracks retain their
readings. OCT+ clears all readings. Changing a track’s engine, preset or
user slot clears its own readings.

To compare presets, keep the MIDI notes, tempo, insert effects and voice
mode fixed. Reset counters, run the same loop for at least 30 seconds and
record the track readings, late halves and voices shed. Repeat three times.
The two cores can render tracks simultaneously, and a brief spike between
samples can escape this view. Use WORST BUFFER US to check the full deadline.

The scheduler checks both orientations of each viable split. Positive bias
favours sending more work to Core 2. Negative bias favours Core 1. Bias
ranges from −320 to 640. Alternating six and five buffer halves gives an
average observation interval of 128 ms. Two agreeing windows are required
for a 16, 32 or 64 unit change. Average waits from 250 µs inhibit increases.
At 750 µs and 1,500 µs the controller requests a reduction of 32 and 64
units respectively. A sustained increase over 5% in total render time
immediately after an adjustment triggers rollback and a cooldown.
Shared effects contribute to total time but run after the parallel work.
Focus on buffer headroom and late halves even if the CPU peaks differ.

For fixed comparisons, substitute 160, 240 or 320 in the following command.
Save the resulting package separately before building the next variant.

```sh
UNDERTOW_ADAPTIVE=0 UNDERTOW_EXTRA_CFLAGS=-DC1_PRIMARY_BIAS=240 ./build.sh --release 1.5
```

Use the same groove and effects for each build. Reset counters, play several
loops including the busy transitions, then capture all three pages. Repeat with
USB disconnected on headphones and while recording via USB. Prioritise late
halves, voice shedding, USB underruns and peak time over matching CPU peaks.
Use the regular release command without overrides to restore automatic mode.

The SYNTH scheduler estimate also considers oscillator models, whether oscillator B
is used, and the two filters. These are relative heuristics, not target timings;
the last rendered block supplies the estimate, while new notes refresh the voice
count before the split. Edits and modulation without new notes can therefore take
one block to affect the split. SYNTH keeps its normal release tails: envelope gain
alone does not establish that a modulated or unison voice is inaudible.

For Neon Tides, compare the same project and SWARM PAD on T4 before and after the
change, with Performance effects off. Reset Diagnostics and play through several
loop boundaries; record both core peaks, AUDIO PEAK US, late halves, voices shed,
and USB underruns. Repeat with USB recording and, separately, on headphones. A
host render or a lower average load does not prove that the target meets its
deadline; the peak needs to stay below 23,220 us with useful margin and the glitch
counters should not increase.

## Undertow 1.5 engine comparison

Neon Tides ships with SYNTH SWARM PAD on T4. Test that patch first with all
Performance effects cleared. Repeat with T4 muted and with the replacement
patch that stopped the stutter on the affected device. INIT SYNTH is the
reproducible lighter reference used in the host regression. Use an identical
tempo and run duration for each pass, and reset diagnostics between passes.
A mute comparison isolates the audible part and can retain voice work.

The host regression imports the checked-in project and compares PCM through
four passes in all three configurations. It also compares repeated note,
chord, release and retrigger output against the prior renderer for all
417 factory presets. To rank factory presets by host render cost, set
`REPORT_PRESETS=build/host/preset-costs.json` when running `tests/run_tests.sh`.
The ranking uses the most expensive 32-control-block window of each preset.
Host timing varies with the machine and load. It is useful for choosing
patches to inspect further and does not measure target deadline margin.

1.5 shares exact filter setup coefficients and specializes the MORPH 12 and FM6
inner loops. FM6 routing and feedback, cloud voices and release voices inform
the two-core split. Factory settings and the project sound data retain their
original values. Verify the final release on the FM-1 over repeated loop
boundaries, then repeat with heavy Performance effects enabled. Compare
headphones and USB with the previous build using the acceptance criteria above.
