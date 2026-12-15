# Undertow dual-core and runtime optimization plan

Status: proposed implementation plan, 15 December 2026.
Based on [the 1.3 review](OPTIMIZATION-REVIEW.md). This document does not change the firmware.

## Outcome and boundaries

Improve audio deadline margin, display response and efficiency across normal sequencing and Generative Performance. Retain all current musical features, the existing project/sample storage layout, 20 project slots, sample capacity, USB compatibility names and update-loader recovery. No storage reset or migration is required for these runtime changes.

Preserve current behavior: per-note octave Chance, two-bar semitone movements, latched one-second mute fades, Break fades, cue transitions and effect tails. Keep the 8-voice one-core and 16-voice two-core budgets unless a separate measured decision justifies changing them. Do not hide overload by lowering polyphony, quality or effect depth.

Work in small changes, each with its own validation and before/after measurements. Keep the current 1.3 version until the user chooses a release version. Profiling artifacts and logs belong outside `build`; the finished build directory contains only the current versioned firmware.

## Phase 1 — Establish repeatable baselines and tests

Files: `tests/run_tests.sh`, `tests/dualcore_test.c`, `tests/c1_host.h`, `tests/dualcore_recovery_test.c`, `tests/ram_audio_profile.c`, diagnostic tools.

1. Record the source state, compiler/build flags, firmware hash, memory map and current test results. Preserve the current installable firmware.
2. Update dual-core scenes to use current selectable engines and valid presets. Remove misleading retired-engine names; reject accidentally silent fixtures rather than counting them as coverage.
3. Fix filtered reporting: show scenes actually executed, split strategies exercised and skipped scenarios. Fail if the filter selects nothing.
4. Add a short real-threaded dual-core test to routine host checks. Cover a mixed-engine scene, expensive synth/physical voices, drum/user-sample activity and automatic/fixed splits. Keep the existing recovery test.
5. Add an extended matrix covering current engine/model families, changing polyphony, modulation, inserts, stereo spread, lane pan and Generative Performance. Exercise rotating masks and scheduler-selected masks.
6. Compare one and two cores at the **same eight-voice budget** for PCM equivalence. Test the actual sixteen-voice worker capacity separately; it is not an equivalent workload to eight voices on one core.
7. Enable ThreadSanitizer in an explicit supported extended configuration. Report unavailable sanitizer support as skipped, not passed. Keep synchronous worker tests, but label their limits.
8. Retain waveform, continuity, sample integrity, scheduler tie-breaking and interrupted-job tests.

Exit: routine threaded checks run and pass, fixtures are audible, and existing recovery behavior remains intact. Do not refresh PCM golden files merely to make a failed optimization pass.

## Phase 2 — Capture device measurements and reclaim initial headroom

Files: `firmware/src/audio.c`, `console.c`, `fx.c`, `firmware/hal/fm1_cpu1.h`, linker/build tools.

1. Capture existing `audio_max_us`, `audio_late`, `cpu2_blocks`, `cpu2_wait_max_us` and worker-stack readings on the FM-1. Verify whether core 2 is actually running, including saved settings and fallback state.
2. Use a repeatable small workload set: ordinary six-track groove; heavy polyphony; Dynamics/Build/Drop; long shared effects; muted parts; uploaded sample kit. Include both an eight-voice comparison and the sixteen-voice two-core configuration.
3. Repeat with screen activity, fast knob edits, USB audio and the screen mirror separately, then together. Record CPU clock, tempo, core setting and fixture identity.
4. If existing counters cannot locate the cost, add an optional profiling build. Sample bounded primary-track, worker-wait, shared-effects and UI/IRQ-off timings. Use fixed-size counters; avoid per-sample logging, heap allocation and large trace buffers. Measure instrumentation overhead before interpreting results.
5. Reset/report counters at defined run boundaries. Never reset the worker mailbox or musical state to clear statistics. Keep profiling state out of project persistence.
6. Inspect linker maps for unreachable code, duplicate tables/strings and avoidable alignment/padding. Preserve stable engine IDs and file-format fields even where their engines are retired.
7. Consider scratch-buffer reuse only with a written lifetime/ownership map covering both cores, interrupts, USB transfers and recovery. Keep CPU stacks unchanged until worst-case high-water measurements justify any adjustment.

Exit: reproducible baseline measurements and enough space for the next bounded change. Without physical-device access, complete host/build work and mark target timing validation pending; do not infer FM-1 utilization from desktop nanoseconds.

## Phase 3 — Improve dual-core balancing

Files: `firmware/src/fx.c`, active engine registry, target benchmark tooling and scheduler tests.

1. Retain the cached exhaustive six-track partition and existing deterministic tie-breaking.
2. Benchmark current engine/model costs on the target across voice counts and representative presets. Include sample decoding, physical models, unison and release tails.
3. Add compact cost allowances for active insert/filter families, spread/lane pan and other measured per-track work. Use integer arithmetic and clamp costs to their storage range.
4. Cache/recompute estimates only when relevant state changes. Handle newly triggered voices and engine changes without relying indefinitely on a stale previous-block estimate.
5. Measure mailbox/handoff overhead. Introduce a handoff threshold or hysteresis only if it reduces total work or deadline peaks. Avoid needless track migration without compromising balance.
6. Account for asymmetric work actually concurrent with the worker. Simply adding post-join master-effect cost to one side does not make that serial work parallel.
7. Expand scheduler tests for estimates changing mid-play, zero-cost tracks, one dominant track, ties, all masks and repeated cached choices. Keep the job-failure snapshot/discard path valid for every chosen mask.

Exit: better or equal measured worst-case audio time across the workload set, unchanged PCM at equal voice budgets, no additional worker faults, and bounded scheduling overhead. Roll back complexity that does not produce a measured gain.

## Phase 4 — Reduce shared-DSP work

Files: `firmware/src/fx.c`, `perform.c`, filters, modulation and active effect implementations.

1. Profile the primary-core serial stages before choosing their order of work.
2. Move parameter-only coefficient calculation out of sample loops and cache it with explicit invalidation. Key caches on effective parameters, including modulation and performance overlays, not just saved project values.
3. Review duplicate gain/pan/conversion calculations and buffer clearing. Preserve integer rounding, DAC low bits and stereo summation order where exact equivalence is required.
4. Add zero-work paths only when no input, audible tail, pending transition or feedback state needs advancing. Prefer provable exact-silence behavior; do not add a short timeout that chops reverb or delay.
5. Keep mode switches, feedback changes, bypass transitions and un-bypass initialization continuous. Test tiny signals, full feedback, stereo difference signals and long decays.
6. After simpler optimizations, evaluate a separate parallel shared-effect job. Identify independent inputs, single-writer outputs, join order, buffer ownership and recovery behavior first. Reuse safe existing storage where possible.
7. Proceed with that additional job only if target measurements show a benefit after handoff costs and it fits memory. Document a rejected candidate when there is no safe gain; complete the optimization review without forcing an extra parallel stage.

Exit: unchanged audio for exact optimizations, retained tails/transitions, measurable reduction in serial cost and no added cross-core races. Any intentional numerical change requires an explicit listening comparison and explanation.

## Phase 5 — Add safe muted-track efficiency

Files: track rendering/mixing, voice/envelope handling, generative fades and engine-specific state; mute and continuity tests.

1. Define and test the current mute contract before changing it: fade down/up, live mute reversal, held notes, new sequence notes during mute, note-offs, release tails, source mute and performance mute.
2. Classify track state as audible/fading, fully faded but still stateful, or quiescent. A zero output gain alone is insufficient to establish quiescence.
3. First eliminate provably redundant output/mixing work while preserving state advancement. Let existing shared-effect tails continue.
4. For each engine family, assess a cheap state-advance path for envelopes, phase, sample position, modulation, sequencer state and pending note events. Engines that cannot preserve resume behavior cheaply retain normal rendering.
5. Skip eligible inserts/filters only after their internal state is silent and any transitions have finished. Avoid allocating special state buffers for every muted voice.
6. Ensure unmute resumes with valid state and the existing one-second ramp. Handle unmute during any fade or tail without clicks or stale sample positions.
7. Run mono/poly/unison, long-held notes, uploaded SAMPLE/GRAIN/drum kits, repeats, ties, filters, spread/lane pan, Break overlays and core-failure recovery tests. Compare output before mute and throughout unmute; exercise silence during the muted interval.

Exit: useful measured savings on eligible muted workloads, preserved resume behavior and no fade/tail regression. Document engines which intentionally retain full processing. Do not claim every muted effect can be suspended safely.

## Phase 6 — Improve display scheduling and snapshot safety

Files: `ui_generative_graph.c`, `ui_generative.c`, `gfx.c`, `lcd.c`, UI tests.

1. Measure actual draw time, LCD transfer wait and maximum time with interrupts disabled. Track note-event-to-visible-marker delay on hardware.
2. Keep the current latest-event approach: coalesce updates instead of queuing old frames. Preserve the 30-Hz fresh-note path and avoid repainting old snapshots after a newer one is available.
3. Shorten the protected snapshot to bounded copies and essential state. Derive source masks, pitch arrows and colours afterward from coherent copied data or a revision-checked source snapshot.
4. Do not assume interrupt masking on core 0 stops core 1. Any snapshot design must respect worker ownership and completion rules. Avoid unbounded retry loops; defer a frame under contention instead.
5. Add dirty regions for header, lanes, labels/meters and controls. Invalidate the old and new highlight positions and all regions affected by mute, preset, page, project or help changes.
6. Preserve DMA buffer lifetime: do not reuse canvas memory while LCD transfer reads it. Keep screen mirror output coherent with the device display.
7. Retain current marker sizes, knob colours and layout. Validate each of the sixteen columns, page wrap, every meter, source replacement, stopping, tails and screen switching.

Exit: lower measured drawing/IRQ-off cost and note-marker latency, no stale pixels or lost events, and no audio-deadline regression. Focused UI fixtures are sufficient; rerendering all groove projects is unnecessary for UI-only changes.

## Phase 7 — Reduce project bookkeeping and preserve flash discipline

Files: `project.c`, recording/step/preset/motion editing, bank/import/backup paths, persistence tests.

1. Inventory every persistent mutation: notes, recording, undo/redo, automation, sound/engine settings, kits, song chains, names, imports/restores and project replacement.
2. Introduce a bounded edit-generation scheme for known mutation paths. Keep runtime performance overlays, meter updates and temporary modulation out of it.
3. Coalesce edits and use revisions to avoid unnecessary full project hashes during playback. Retain a conservative hash fallback for uninstrumented changes until coverage is demonstrated.
4. Ensure quiet/stopped timing is re-armed while music or user input is active. Project dirty indication and autosave detection must still update correctly after stopping.
5. Preserve settings deduplication, deferred writes, retry delays, owner markers, sample validation, header-last publication and power-loss recovery.
6. Test every mutation category, no-op edits, continuous playback, recording, held external notes, rapid settings changes, disconnects and failed writes. Verify unchanged state produces no extra erase/program operations.
7. Do not change storage sizes or reuse project/sample flash as part of this optimization.

Exit: reduced main-loop hashing work, no missed saves, no new writes while transport/audio is active and intact recovery from interrupted writes.

## Phase 8 — Integrated qualification and delivery

1. Run the normal regression suite, current threaded dual-core matrix, supported sanitizers, target instruction budgets and memory checks.
2. Repeat the baseline device workloads with identical clock, tempo, effects and voice budgets. Record peak/average audio work, late buffers, worker wait/failures, stack use and display latency. Include overload and worker failure as deliberate fault tests.
3. Supported steady-state workloads must have zero late buffers and no new automatic fallback. The deadline is about 2.90 ms per audio half; aim for at least 15% headroom on agreed representative heavy fixtures. Deliberate overload tests must recover cleanly rather than meet a false zero-overload requirement.
4. Preserve current memory ceilings: flash 581,564 B; general RAM 94,208 B; pool 360,448 B; RAM code/data 32,512 B. Treat them separately. Reclaim space before consuming it; seek more headroom, with no unreviewed reduction in stack safety or feature capacity.
5. Test normal transport and Generative Performance, cue transitions, per-note octave Chance, two-bar semitone state, mute/Break ramps, FX tails, screen changes, USB MIDI/audio, sample upload, project import/export and saved settings. Use representative projects for runtime changes; exercise all project slots through storage tests without auditioning every groove.
6. Test both fresh settings and existing saved one-/two-core configurations. Install and recover on hardware; verify fallback behavior and USB flashing compatibility.
7. Publish a before/after report separating host correctness, desktop timings and physical-device measurements. State unsupported/skipped configurations and any optimization candidates rejected for lack of safe benefit.
8. Build the current versioned `.fwsc`, retain only that firmware in `build`, and deliver it with concise usage/release notes. Repository pushes, releases, Hub publication and device flashing remain separate actions requiring the user's instruction.

## Acceptance rules for every phase

- Exact PCM equivalence for changes intended to preserve numerical behavior.
- No relaxed golden tests, raised CPU budgets or reduced voices merely to conceal a regression.
- Valid fades, tails and recovery under intentional discontinuities and faults.
- No general-purpose heap allocation or unbounded work added to audio/worker paths.
- Explicit cross-core ownership and bounded synchronization.
- A measured benefit, or an explicit finding that the candidate cannot safely improve the current implementation.
- Re-run checks affected by a change; repeat the full integration set at the end rather than after every cosmetic edit.

## Deliverables

Updated source and focused tests; reproducible host/device profiling instructions; current memory and timing reports; documented mute/effect/snapshot ownership rules; a completed before/after optimization report; and one current versioned firmware package. Hardware-only acceptance remains pending until measurements and listening checks are actually performed on the FM-1.

Implementation status and evidence: [Optimization results](OPTIMIZATION-RESULTS.md). Physical-device gates remain open until measurements are captured.
