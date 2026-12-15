# Runtime optimization results

15 December 2026 · Undertow 1.3 · local implementation, no publication or device flashing.

## Implemented

- Routine real-threaded eight-voice equivalence checks, a sixteen-voice threaded comparison at equal budgets, and explicit 8/16-voice capacity checks. The optional extended run now covers 77 current-engine scenes across eight split strategies. Missing factory sample material is reported as a fixture exclusion, rather than silently substituting a different sound. Empty scene filters fail and summaries report actual executed counts.
- Scheduler estimates include active insert/filter and stereo-processing allowances. Note starts invalidate estimates, which are refreshed before handoff instead of waiting for a render block. The cached partition, deterministic ties, mailbox validation and failure recovery remain intact. Feature allowances are estimates: target-specific calibration is pending.
- Multiband threshold, ratio and upward-limit coefficients are cached by effective parameter values. Automation invalidates the appropriate values; forced-recompute comparisons remain bit-exact. Envelopes and gains continue advancing normally.
- Neutral stereo macros avoid unnecessary random hashing. Fully silent gain ramps clear their output without per-sample multiply work. Fully faded mono parts skip pan/send arithmetic only after their processed buffer is exactly zero. Voices, envelopes, samples, inserts, filters, slicer state and effect tails still advance.
- Performance source pitches are copied into an unused byte of the private cell snapshot. Pitch arrows are derived after the IRQ guard. This avoids an additional 96-byte stack array and never overwrites the live history's gate data.
- Fresh note-only updates between complete lane refreshes transfer a 152 × 120 grid instead of the full 240 × 152 animated area: half the pixel transfer for those frames. Header, labels and fade meters still refresh on the ordinary path; full invalidations redraw controls. Tests compare incremental and complete grid output.
- Autosave checks quiet state before hashing the project. Quiet polling retains the complete hash, covering all existing mutation paths without relying on incomplete edit notifications. This removes autosave's scans during playback; the separate project-dirty indicator can still hash when its UI requests it.
- Optional sampled audio-stage profiling and Performance IRQ/draw timing, with a profiling-only MIDI read/reset command and a capture/comparison tool. Normal firmware contains no timing calls or profiling command. Reset affects diagnostic counters only.
- Lossless nibble-dictionary compression of the splash's run stream: encoded pixel data plus dictionary shrinks from 3,143 to 2,787 bytes. Native rendering matches the generated reference exactly; the artwork is unchanged.
- Corrected stale one-core-default comments and narrowed the branding audit's exception for required original USB-name tests.

## Validation

The normal regression groups completed through storage, settings, persistence, project slots, bank/editor, generative controls and cues, transport, audio, DSP, filters, synths, MIDI and ties. The runner was edited while its initial invocation was in progress; the remaining groups were executed from fixed copies. The final branding check was repeated after replacing a documentation port-name example with a placeholder.

Additional/final checks:

- Threaded equivalence: 77 executed scenes × eight split strategies at an equal eight-voice budget, no differing scene.
- Sixteen-voice threaded mixed scene × eight split strategies, no differing output; separate voice-budget and unison capacity checks passed.
- Scheduler exhaustive/cached choices and interrupted-job recovery passed.
- Muted output equivalence: 20 engine/stereo configurations matched the fast-path-disabled reference through fades, notes during mute and unmute.
- Four six-track before/after PCM hashes matched:

  | Workload | PCM hash before and after |
  | --- | --- |
  | Normal | `dda7cc3d04f853d3` |
  | Generative neutral | `dda7cc3d04f853d3` |
  | Generative active | `69c7791d54f5659b` |
  | Performance FX | `a7a83941e2f910cb` |

- Multiband live automation/forced-recompute equivalence passed.
- Note-only grid/full redraw equivalence, all columns/meters, pitch arrows and preserved update races passed.
- Runtime profiler sampling and 32-bit MIDI codec/read/reset/malformed-message checks passed.
- Uploaded-sample integrity/rendering tests, USB audio/descriptors, project import/export/web/backup checks, font/spacing/noinit checks, installer simulation and loader checks passed.
- Normal target build, RAM placement, memory ceilings and unchanged instruction-budget thresholds passed. `gen_audio` remains at its original loop budget of 14; the cold clear is outlined separately.
- Profiling target build also fits. See [capture instructions](RUNTIME-PROFILING.md).

## Resource limits

Normal build:

| Region | Before | After | Free after |
| --- | ---: | ---: | ---: |
| Application flash | 580,544 | 580,728 / 581,564 B | 836 B |
| General RAM | 92,792 | 92,824 / 94,208 B | 1,384 B |
| Buffer pool | 352,168 | 352,168 / 360,448 B | 8,280 B |
| RAM code/data | 29,844 | 29,908 / 32,512 B | 2,604 B |

Compression recovers space, but the combined caches/scheduler/partial-render code still adds a net 184 application bytes and 32 general-RAM bytes. No linker memory ceiling, reserved stack size, voice budget, project capacity, sample capacity or storage layout was changed. These regions are not interchangeable free memory.

## Deliberate limits and outstanding device qualification

- No second shared-effects worker job was introduced. Current buses write shared wet/stereo state after the track join; a safe additional split needs measured benefit and an explicit buffer/fault-recovery design. There is too little measured spare memory to add speculative workspaces.
- No generic engine suspension was introduced for muted tracks. Exact phase/envelope/sample-position continuation is preserved by advancing their state. Savings apply to proven redundant output work, not all muted DSP.
- A broad edit-generation replacement for autosave was not introduced: incomplete mutation hooks could miss saved work. The quiet-state short circuit provides the safe benefit while retaining full hash coverage.
- No stack shrinking, clock increase or quality/polyphony reduction was used to claim a gain.
- Desktop timings were small/noisy changes in either direction, not evidence of a general CPU speedup on the FM-1. The PCM equivalence results establish correctness, not target utilization.
- Hardware timing, workload calibration, maximum stack usage, real display latency, listening, flash/install/recovery and long soaks remain pending. No physical-device performance percentage is claimed.
- ThreadSanitizer could not link because `libtsan.so.2.0.0` is missing. Address/Undefined sanitizers likewise lack `libasan.so.8.0.0` and `libubsan.so.1.0.0`. These checks are not reported as passed; explicit test switches remain available for a supported host.
- Browser WebAssembly binaries were not rebuilt: `emcc` is unavailable. Shared source changes are covered by native tests; browser audio performance is unqualified.

## Plan status

Host implementation and checks are complete for the safe changes above. Phases requiring FM-1 measurements remain open: stage-2 baseline capture, target calibration of scheduler costs, measured evaluation of further shared-DSP parallelism, and final hardware qualification. This is not a claim that those measurement-dependent gates have passed.

The deliverable is the normal versioned firmware, with the existing USB flashing identity retained. The current profiling image and original pre-optimization firmware were kept outside `build` during validation. No GitHub release, push, Hub submission or device flash was performed.

Subsequent USB-only buffering update: startup reserve increased from 104 to 192 frames (about 4.35 ms), with a 160–224 drift band; 48 kHz equivalents are 209 / 174–244. The 512-frame ring and 128-frame I2S half are unchanged. USB streaming, four-millisecond reserve-gap and descriptor tests passed. This adds four application bytes (580,732 used / 832 free) and no RAM.
