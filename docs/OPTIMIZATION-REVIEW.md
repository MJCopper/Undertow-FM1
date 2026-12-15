# Undertow 1.3 performance review

Reviewed 15 December 2026. This is a system-wide architecture and bottleneck review of the local working tree, with targeted execution tests. The source inventory contains 250 code files / 75,997 lines across firmware, HAL, loader, tools, web and plugin sources. That inventory is not a claim of a line-by-line audit. Detailed inspection focused on the runtime audio, worker, scheduler, display, storage, USB and diagnostics paths. Browser/plugin performance and physical-device timing were not measured.

## Assessment

The firmware already uses a substantial dual-core audio implementation. FM-1 builds enable the second core by default for fresh settings (`firmware/src/ui.c`, `CPU2_DEFAULT`). Existing settings and boot-fault recovery can select one core. Confirm the actual device's SYSTEM > CPU setting and diagnostics rather than relying on build flags or stale comments describing a one-core default.

Tracks render concurrently; primary-core code performs events, pre-processing, the join, shared effects and master processing (`firmware/src/fx.c`, `mix_block`). A cached exhaustive six-track partition uses previous-block cost estimates. The mailbox has separate writer cache lines, barriers, job validation, timeout and recovery. Audio hot code already uses RAM sections. These are useful optimizations worth retaining.

Two cores also increase the shared voice budget from 8 to 16. Increased polyphony consumes some of the parallel capacity; it does not imply twice the spare CPU for effects or display work.

## Findings and recommended order

1. **Establish actual device deadlines and stage timings.** Existing diagnostics expose `audio_max_us`, `audio_late`, `cpu2_blocks`, `cpu2_wait_max_us`, and worker stack use (`firmware/src/console.c`). Capture them on representative heavy projects, including Dynamics, Build/Drop, long reverb, USB audio, mirror and rapid edits. The 128-frame audio half has about 2.90 ms available. Add sampled timing for primary track work versus worker wait versus shared effects only if the existing counters cannot locate the bottleneck. Avoid large persistent profiling buffers.

2. **Make threaded dual-core coverage routine.** `tests/run_tests.sh` includes recovery tests but does not invoke `tests/dualcore_test.c`. The four-workload RAM/audio profile executes the worker synchronously, so it cannot demonstrate concurrent speedup or race freedom. Add an active-engine threaded smoke test to routine checks, with the larger split matrix and supported race-sanitizer runs as extended checks. Update legacy scene names/retired-engine references before treating the old all-engine suite as current coverage. Its filtered final count also reports the total scene count, rather than the number actually exercised.

3. **Improve the cost model before replacing the scheduler.** `part_cost` in `mix_part` is voices × a fixed engine weight plus a flat active/tail allowance. It does not distinguish expensive presets/models, insert/filter choices, spread or lane processing well. The cached partition algorithm is already economical. Calibrate the weights and effect allowances from target measurements; verify whether a small primary-core allowance improves handoff decisions. Keep scheduling predictable, and measure overhead before adding per-track timing to every block.

4. **Optimize primary-core shared DSP.** Chorus/delay/reverb, multiband compression, performance master effects and output conversion run after the track join. They limit scaling when both track renderers are balanced. Audit parameter-only coefficient calculation and exact-silence/tail bypass opportunities first. Any additional parallel effects need an explicit dependency and buffer-ownership design, with RAM reuse and audio-equivalence tests. Retain reverb/delay tails and feedback behavior.

5. **Treat fully muted tracks as a separate optimization candidate.** Generative mute applies its fade after `track_render`; muted tracks can therefore continue synthesizing and processing. The existing silent-track shortcut helps when voices/tails are actually finished, not merely inaudible. A quiescent path could reduce load, but must define envelope/phase progression, new notes, effect tails and unmute behavior. Do not cut active fades or discard tails as a shortcut. Validate mono, stereo spread, drum lane pan and uploaded samples.

6. **Reduce main-loop work and time with interrupts disabled.** The Performance snapshot copies runtime/history state and scans the six source pages while interrupts are disabled (`firmware/src/ui_generative_graph.c`). Measure and shorten that interval with bounded snapshots or revision checks. Extend partial redraws to avoid repainting unchanged labels and meters, while preserving latest-event display behavior. `autosave_poll` also hashes the project every 250 ms before checking quiet state (`firmware/src/project.c`); a reliable edit-generation counter could avoid repeated full scans during playback. Cover every edit/import/recording path before replacing the hash fallback.

7. **Recover space before adding larger features or buffers.** Current checked budgets:

   | Region | Used | Free |
   | --- | ---: | ---: |
   | Application flash | 580,544 / 581,564 B | 1,020 B |
   | General RAM | 92,792 / 94,208 B | 1,416 B |
   | Buffer pool | 352,168 / 360,448 B | 8,280 B |
   | RAM code/data region | 29,844 / 32,512 B | 2,668 B |

   These are separate constrained regions, not one interchangeable free-memory total. Inspect linker reachability, duplicate constants and mutually exclusive scratch lifetimes. Measure stack high-water marks before changing stack sizes. Preserve project/sample capacity and crash recovery.

## Behaviors already handled appropriately

- Settings writes are deferred while transport is busy and unchanged settings avoid writes.
- Autosave requires stopped/quiet operation and no active voices; flash wait code keeps LED scanning alive from RAM.
- Worker failure stops the worker and discards affected work instead of replaying partially rendered jobs.
- Master/bus state and shared randomness remain outside concurrent track writes.
- The overload path measures audio deadlines and sheds voices with fades.
- No general-purpose heap allocation was found in the firmware source scan.

## Checks executed

- Release 1.3 target build and RAM/code placement checks: passed.
- Memory budget and target instruction-budget checks: passed.
- Scheduler cache/exhaustive-choice and interrupted-worker recovery test: passed.
- Threaded one-core/two-core audio equivalence: one selected mixed PHYS/FM6/synth/drum/voice scene, eight split strategies including rotating and automatic masks, passed. This was not the entire legacy scene suite and was not run under ThreadSanitizer.
- Four six-track workloads (normal, neutral generative, active generative, performance FX): all produced audio with up to 16 voices. Normal and neutral-generative PCM hashes matched exactly. This profile uses synchronous worker calls; its desktop timings do not establish target dual-core utilization or deadline margin.
- No hardware was flashed or measured. No production-code optimization was applied during this review. The original current firmware artifact was preserved.

## Implementation sequence

Start with real-device counters and routine threaded tests. Then tune the scheduler's weights and reduce repeated UI/project bookkeeping. Follow with measured shared-DSP and muted-track optimizations, one at a time. After each change, require audio equivalence where behavior should be identical, bounded deadlines, clean fade/tail transitions and no memory-budget regression.
