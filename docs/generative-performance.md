# Generative Performance

Tap **PLAY** on a normal instrument screen to enter or return to Performance on release. A tap changes only the view: stopped grooves stay READY and playing grooves continue. **Hold PLAY outside Performance**, using the normal Settings → HOLD timing, to start or stop the sequence once while staying on the normal screen. Its release does not enter Performance. In Performance, **PLAY starts directly in MAIN or stops on the press**; holding or releasing it adds no further action. **INTRO** remains a separate keyboard cue for starting with an introduction.

The normal screen buttons, including **FX, SAV and SEQ**, open their usual screens and retain their normal tap/hold behavior. Performance keeps running underneath. **SAV opens the ordinary save/project screen**, rather than returning to Performance. Press PLAY from a normal instrument screen to return, then press it again if you want to change playback. Menus, dialogs, modified button combinations and file transfers retain their own controls. This mode is for the Undertow/FM-1 panel, not SMK-37.

Performance changes are temporary. Source steps, sound parameters, song lists, project files and save slots retain their original contents under the temporary transforms. Explicit PRESETS changes edit the selected sound as usual. Nothing is allocated in flash. Stopping retains effects, mutes, BPM, targets and roles. While the Performance screen is visible the keyboard controls the performance; normal screens retain their usual note entry, sound editing, mixer, tempo and effect controls while the session continues. Edits change the underlying groove and remain after the temporary transforms are removed. The normal header shows PERF while a session exists. The SAVE button opens the ordinary project save/load screen; loading or creating a project ends the session. Restarting also ends the session. Saving and other flash operations retain their stop-required restrictions.

## Keyboard

Key names refer to the physical keyboard, regardless of octave transpose. Press OCT−/OCT+ to cycle through the keyboard guide, controls/legend guide and Performance view. SELECT adjusts tempo and ALGORITHM selects tracks. On the Performance view, turn PRESETS to open the sound browser for the selected track. Inside the browser, SELECT or ALGORITHM chooses a category and PRESETS auditions a sound on the track. Each category remembers its selected sound until the browser closes. OCT+ or three seconds of inactivity keeps it. OCT− restores the original sound. Playback continues while you browse.

| Key | Action |
| --- | --- |
| F3 | INTRO: starts from READY; while playing, queues another introduction |
| G3 | BUILD: gradual filter rise and drum development, then a one-bar DROP |
| A3 | DROP: full level for one bar, then MAIN |
| B3 | OUTRO: fades individual tracks in sequence, drums last; stops in READY |
| C4 / D4 / E4 / F4 | Select RHYTHM / MELODY / DYNAMICS / SPACE knobs |
| G4 | Add one FILL bar, up to the selected LENGTH |
| A4 | Add one BREAK bar, up to LENGTH; fade targeted tracks down/up over 0.5 s |
| B4 | LOCK / unlock the current deterministic variation |
| C5 | Toggle FORM and ROLES settings |
| D5 / E5 / F5 | Select both leads / drums / all tracks |
| G5 | CLEAR EFFECTS: zero RHYTHM, MELODY, DYNAMICS and SPACE only |
| SELECT encoder | Adjust tempo (BPM shown at bottom centre) |
| OCT− / OCT+ | Cycle the two manual pages and Performance view |
| SAV | Open the ordinary save/project screen; hold retains normal undo behavior |
| ALGORITHM encoder | Select the previous/next track, including untargeted tracks |
| PRESETS encoder | Cycle the selected track’s preset through the usual sound list |
| First six black keys | Toggle individual target tracks 1–6 |
| Last five black keys | Set cue length to 1, 2, 4, 8 or 16 bars |

Form cues start at the next bar. INTRO/BUILD/DROP/OUTRO replace only the pending form cue; pressing the same pending form key cancels it. FILL and BREAK are independent overlays: both can run together over INTRO, BUILD, DROP, OUTRO or MAIN without replacing or restarting the form cue. Each press adds one bar to that queued or active overlay, up to LENGTH; extensions retain its original start. Changing LENGTH trims queued overlays, while already longer active overlays finish normally. The screen shows separate F/B counters (">" queued, ":" active), and queued overlay keys breathe. Form transitions continue on schedule; OUTRO clears overlays when entering TAIL. Clear Effects preserves all cue state. STOP clears it. INTRO, BUILD and OUTRO use the selected length (default eight bars); changing length during these cues affects the next cue. DROP lasts one bar. DROP removes its automatic octave shift and filter scoop, keeping source pitch and filter tone (manual Melody settings remain active), adds the existing targeted accent, and holds selected melodic notes for at least 112/128 of their step (longer effective gates remain longer). A targeted melodic reverb-send bloom adds up to 48 units through the bar. DROP includes the standard Fill phrase on the assigned drum track. On returning to MAIN, the added hold and reverb input release over 0.5 seconds and performance Filter motion fades back in over the same interval; reverb buffers and held notes are not cleared at the cue change. The automatic Fill ends with DROP, while independently queued/manual Fill durations continue normally. Filter knob amounts are retained. DROP adds no gate or reverb changes to drums; their manual effects remain active. Source notes, envelopes and stored parameters are unchanged. BREAK fades targeted parts down over 0.5 seconds, holds them down for the overlay, then restores them over 0.5 seconds when it ends. Interrupted fades reverse from their current position. This envelope is independent of the one-second latched mute fade and also covers stereo spread and lane-pan signals. STOP clears the transient Break phase and preserves the latched mute fade. PLAY stops on the next audio block without waiting for the bar and clears queued durations. Clear Effects resets only the four macro banks. OUTRO enters TAIL after its last bar: sequencer, arpeggiator and song changes pause while effects decay. READY follows two seconds of continuous near-silence. Sustained feedback fades between six and eight seconds; effect memory clears over 32 short audio blocks before READY. PLAY still stops immediately.

The main screen always shows meter and HOLD/FOLLOW. Available action keys are dimmer than the active cue; the pending action pulses. Tapping PLAY in READY starts directly in MAIN; INTRO starts the separate introduction cue.
Pressing INTRO during an OUTRO tail starts the introduction immediately instead of resuming MAIN.

## Four knobs

Select a family with its white key, then turn the four knobs from left to right:

| Family | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
| --- | --- | --- | --- | --- |
| RHYTHM | Density −100…100 | Rotate −8…8 steps | Repeat probability (curved) | Timing −8…+8 /64 step |
| MELODY | Phrase End % | Passing % | +/-1 OCT % (−100…+100) | Echo % |
| DYNAMICS | Strong-beat accents | Gate −100…+100% (curved) | Velocity variation | Filter motion |
| SPACE | Delay send | Delay feedback | Reverb send | Stereo motion |
| FORM | Cue length | Meter | HOLD LOOP / FOLLOW | Variation every 1…16 passes |
| ROLES | Lead A track | Lead B track | Drum track | Protect kick/snare |

All four transformation families start at zero, display **0**, and can be combined. Negative density removes weaker offbeats before stronger notes; added notes are quieter ghost notes. Accents increase velocity gradually. Passing adds a quiet, short note on a weak-beat rest immediately after a single note. It can look ahead up to three steps for the next single note, crossing intervening rests. The notes must be within seven semitones and have an intermediate pitch in the track scale. Consequently, even at 100%, Passing only plays on eligible gaps; chords, ties and other patterns may leave it silent. Echo briefly repeats the preceding single note at its original pitch. Each has its own chance. Passing has first choice, followed by Echo and then positive Density. Negative Density can thin both additions. Passing and Echo work on selected melodic tracks and preserve authored notes and ties. Phrase End can move the last untied single note in the written pattern one scale degree toward the nearest root. +/-1 OCT % rolls after Phrase End. Its magnitude sets the chance and its sign selects one octave down or up. A chord shares one octave roll. Passing and Echo retain their own pitches. LOCK repeats the choices. Generated repeats are bounded to four; timing ranges from early (negative) to late (positive), in 1/64 of each track’s step length. The value is the maximum shift; individual notes receive deterministic smaller shifts. Early scheduling uses the normal sequencer look-ahead: random direction and pending pattern launches cannot anticipate the next note, and the first note cannot play before transport starts. LOCK repeats the current choices, including stereo motion at matching pattern positions, while knob changes remain live.

Positive Density adds on rests and can re-articulate ties; it cannot add to an already occupied step. Melodic additions borrow the preceding written pitches or drum-lane hits retained after an engine change, but not that note's ties, slide, chance or trigger condition. Generated drum hits likewise do not inherit conditions left on a rest. INTRO and OUTRO thinning can suppress additions while active.

On a melodic engine, Melody treats retained drum-lane hits as their played pitches, including mixed note-and-lane chords for Octave. Passing, Echo and Phrase End still require eligible single-note patterns. Empty note steps count as rests for these effects. Drum engines retain their drum behavior, and the saved pattern is not converted.

### Dynamics

Dynamics shapes targeted sequencer notes. ACCENT and VELOCITY build more strongly toward 100%. Accent adds up to 252 velocity units on quarter-note anchors and subtracts up to 126 on sixteenth-note offbeats before clamping. Velocity adds deterministic variation up to ±120 units at 100% and ±40 at 50%. Both clamp to MIDI velocity 1…127. Velocity also swings rendered lane gain on each hit, reaching silence or nearly twice the level at full depth. The gain changes ramp over a few milliseconds, and protected kick and snare steps keep their gain. Programmed Accent still sets the MIDI velocity.

FILTER follows the transport beat. The cutoff reaches its darkest point on the beat so short note attacks catch the sweep. It reopens gradually over the first three quarters of the beat, then closes into the next beat. Above 30%, filter drive ramps in and the sweep widens. Above 60%, cutoff, resonance and drive change more sharply. At 100%, a fully open cutoff dips to 24 and the sweep can add up to 118 resonance units and 110 drive units before parameter limits. The sweep moves upward from darker authored cutoffs and uses a temporary low-pass on bypassed tracks. The filter smooths cutoff changes across audio blocks. In 4/4, each beat spans four sixteenth steps. In 6/8 it spans three, and 7/8 uses groups of four, four and six. BUILD layers its longer filter move over this motion. DROP eases the beat sweep out and back in.

Velocity changes use the normal per-voice gain ramp. Ringing drum hits now
retain the preceding gain when retriggered at a different velocity, so their
existing sample-continuity correction also remains continuous after gain.
Fresh drum hits keep their original sharp attack. The automatic velocity-based
filter boost grows gradually above velocity 111 instead of switching fully on
at a threshold; velocity 127 retains the original maximum boost. These changes
address two verified discontinuities, not a confirmed diagnosis of hardware
stutters. BUILD's combined filter-depth issue is still under investigation.

SPACE Throw and Reverb keep fine control near zero and reach the maximum send at 100%. Gate, delay feedback and stereo motion retain their existing ranges and response.

G5 Clear Effects resets only the sixteen RHYTHM, MELODY, DYNAMICS and SPACE
controls and invalidates their generated-event cache. It preserves mutes and
fade progress, targeted and selected tracks, BPM, presets, roles/protection,
FORM settings, LOCK, active/queued cues and the current transport position.
Current notes are not forcibly released. Authored repeats/timing continue;
future generated repeats fall back to the source pattern. An unfinished track
key hold also continues normally. Cue behavior (including BUILD's own filter
movement) stays active until that cue ends or is changed.

## Form and track roles

Defaults are **T1/T2 leads**, **T3–T5 supports**, **T6 drums**, with the first two tracks targeted. INTRO progressively admits events as well as fading parts in, with drums and supports before the leads. OUTRO gives each track its own fade interval: Lead A, Lead B, remaining supports, bass and finally drums. Event thinning follows each track’s fade. Mono, stereo spread and panned drum signals share the same fade ramp. BUILD fades into its opening filter position over 0.5 seconds, then progressively adds accents, brightness and drum density, with the automatic chance of adding a hi-hat reaching about 63% on eligible steps near the end. The Rhythm Repeat knob still controls generated repeats during BUILD. Already-enabled filters begin at their current effective cutoff; bypassed filters enter from fully open. The entry fade does not extend the cue or delay DROP. Role, meter and HOLD/FOLLOW changes are available while stopped. Drum variations apply when the assigned track uses a drum engine; protection preserves the pattern's kick/snare hit-mask events, velocities and repeats. FILL adds accented snare/tom/rim rolls across the second half of each bar, including sparse or untargeted drums. The phrase uses one hit per step throughout (sixteenths at the standard track division), with no faster ending or snare retriggers. The kick plays its original first hit and is excluded from fill repeats, including note-encoded kicks. FILL intentionally allows snare accents and rolls with PROTECT enabled; outside this explicit cue, ordinary kick/snare protection is unchanged. FILL and BUILD can develop the drum track even when only leads are targeted.

Set meter to match the groove: **4/4** (default), **3/4**, **6/8** or **7/8**. Meter controls performance bar boundaries without rewriting the source patterns. For example, choose 3/4 for a waltz and 7/8 for a seven-beat groove. Variation choices refresh every four track passes by default; each track keeps its own pass count.

**HOLD LOOP** loops the current entries, including chained parts, without changing the saved SONG setting. **FOLLOW** rewinds on INTRO and follows the project's song lists; SONG ONCE finishes in READY. External MIDI clock drives the same cues; clock loss stops playback and returns to READY. Performance and the existing FX hold/throw gestures use separate control sessions; exit Performance to use those gestures.

## Validation

`tests/generative_test.c` exercises the PLAY gesture, keyboard ownership, cue timing and meters, neutral output, bounded transformations, drum protection, project/step preservation, HOLD chains, FOLLOW ONCE, external clock and clock loss, transfer/menu exclusions, and dense six-track rendering. `tests/run_tests.sh` includes these checks and the existing regression suite. Target builds check image, RAM, RAM-code and audio-function instruction budgets. These host/static checks do not replace testing real-time audio and controls on the device.


The fifteen generated groove projects have an additional real-project audit in `tests/groove_performance_test.c`, run by `node tools/review_performance_grooves.mjs`. It imports each saved project, exercises the full cue sequence with lead and all-track macros, then stresses maximum macro values separately. Both the eight-voice fallback and sixteen-voice worker mix paths are checked for clipping, drum protection, bounded voices, clean STOP and source preservation. Host worker calls are synchronous, so device timing still requires hardware testing. With generated project fixtures present, `GROOVE_PROJECTS=1 tests/run_tests.sh` includes this audit.

The six-part collection and rendered Performance demonstrations are in `build/projects`. Its 90 distinct immutable pattern records fit together across fifteen project-owned banks in the updated firmware. Each project has 64 local slots; the native library test imports, reboots, loads, plays and exports all fifteen in one simulated device. The download contains individual import files, not a complete device backup. See [project storage](shared-storage.md) for physical capacity and upgrade-reset details.

## Completion checks

The regression tests compare 2,048 complete audio blocks against normal playback, including every DAC low bit, at neutral settings. They check weak-note ranking, gradual accents, rest-only responses, locked stereo choices, FILL replacement/extension, READY guidance, external-clock recovery and bounded tail clearing. The portable-project test renders with active macros and verifies byte-identical live exports, an unchanged autosave signature, no flash writes during playback, refusal to SAVE while playing and a successful source SAVE after STOP and a completed autosave/restore round that recovers the source music.

Hardware acceptance remains necessary: audition representative six-track grooves and the neutral comparison; verify tap/hold PLAY, pending versus active LEDs, count-in cancellation and external-clock recovery; measure worst-case audio deadlines with six tracks, sixteen voices and effects; confirm tail completion and a clean restart with long delay/HALL patches. Host worker calls are synchronous, so they cannot prove actual two-core scheduling or physical control behaviour. No device was flashed by this implementation.

The default shared cue length is eight bars (INTRO, BUILD and OUTRO). FORM and the black-key length shortcuts still select 1, 2, 4, 8 or 16 bars for subsequent cues. Default OUTRO order is T1 → T2 → T4 → T5 → T3 → T6, with non-overlapping fades; role changes move the leads and drum track accordingly.


## Graphical display

The header shows the active cue, pending action, bars remaining, performance time and progress bar. One-pixel black gaps separate the six grey track panels, and the effect controls sit in their own grey panel. A feathered column moves one step at a time through the sixteen-column grid across all six track lanes. There are no beat dots. The highlight clears on STOP and during the effect tail. Tracks with different divisions or lengths can run independently.

Each lane keeps its track/role label, fade meter and sixteen-step display. A + marks variation targets, an outline marks the selected track, and M overlays the fade meter for a muted track.

Seven-pixel-wide note markers use each track's colour:

- Filled blocks with softened corners: played source notes.
- Outlined blocks with a coloured centre: generated additions.
- Subdued blocks with a diagonal strike: skipped notes; grey indicates failed chance/conditions.
- White up/down arrows: the played melody is above/below its original source pitch. Drum kits do not show pitch arrows.
- Paired marks below a note: repeats. A short white corner mark indicates shifted timing.

Dim outlines show unplayed source notes; horizontal lines show ties. Each track shows its own sixteen-step page. History clears on edits, source replacement, project loading and Performance cleanup. Pitch arrows are derived for display without changing playback or adding audio processing.

The six lanes replace the former VIEW/STEP line and separate selected-track family graphic. The family title is centred below the lanes in the same yellow AF_M font as MAIN/INTRO; the four knob labels/values/bars remain below it. Effect labels and bars match the physical knobs: K1 green, K2 yellow, K3 orange and K4 red. Values remain white for readability. LOCK/VARY, cue length, meter and HOLD/FOLLOW sit at the bottom right. The selected track’s preset name remains at the bottom left and truncates when needed to leave a gap before the centred BPM. Row heights and track/control positions are unchanged. OCT−/OCT+ open two help pages containing the keyboard map, control explanations and graphical marker legend. ALGORITHM selects any of the six tracks using the normal track selector without changing variation targets; PRESETS uses the normal sound list for that track. G5 Clear Transforms, B4 Vary/Lock, C5 Form/Roles and the four family keys remain fully lit.

Fresh note activity can refresh at 30 Hz; envelope-only animation stays capped at 15 Hz. Note events are coalesced into the latest snapshot rather than queued. Marker rendering avoids drawing source outlines underneath played or skipped markers and shares colour calculations across each lane. A normal animated update redraws the top 152 rows in two canvas strips. Fresh note-only frames between full lane refreshes redraw just the 152 × 120 note-grid area, halving transferred pixels for those frames and reusing labels, meters and controls. Full control changes draw 240 rows. The bounded post-trigger history, source preservation, dedicated variation RNG and audio rendering are unchanged. Display snapshots copy source pitches under the IRQ guard, then derive pitch arrows after releasing it. No drawing runs with interrupts disabled.

`tests/generative_graph_test.c` checks trigger outcomes, ghost notes, thinning, long-pattern paging, track/preset/help controls, redraw limits and source/RNG preservation, and can render native screenshots. `tests/font_metrics_test.py` checks every compact glyph metric in the target ELF against its generated value; generation also verifies lossless font-data decoding. Unused legacy pixel-font rendering is excluded from the Undertow-only build. Hardware reading, worst-case timing and listening still require device verification.

Performance graphics use the existing Undertow track palette: vermilion, teal, amber, violet, pink and lime. Lane labels, fade meters and note markers use their track colours, except that Passing and Echo use their matching Melody knob colours on the played step. A note changed by Phrase End is green with a white centre; pitch arrows show its resulting direction.

Four small coloured marks beneath each played step correspond left to right to the four knobs in the **currently displayed effect bank**. Rhythm, Melody and note-level Dynamics marks show changes made at that step; Density and Rotate can also mark removed notes. Filter and Space marks show that the continuous effect was enabled for the note, not that an audible change occurred. Delay feedback is shared and can mark notes on untargeted tracks. Marks record what happened when the step played and update on its next pass.

Four small lane indicators show which knobs in the visible bank are enabled for that lane. Bus FB lights across the lanes because it controls the shared delay. An enabled lane indicator does not mean an effect has changed a note: it can appear while the effect waits for an eligible event or is limited by protection. Shapes and text also identify note events. Family headings and knob labels/bars use Undertow colours, while numeric values remain white.

Knob scaling: Density and Repeats use a quadratic response, so 50 gives 25% effective strength and 100 retains the full effect. Density still ranges from −100 to +100; Repeats displays the actual resulting probability. Gate uses a signed quadratic curve to move the authored gate toward its minimum or maximum. At −100% the note gate is 1/128 of the step. Settings below −30% also fade ringing lane audio between note gates, reaching silence at −100%. Above +50%, untied melodic notes can extend into the next rest, up to one extra step. Ratchets and ornaments retain their shorter timing. Zero remains an unchanged overlay. Rotation stays −8…+8 steps. The Melody controls display percentage chances. Space controls retain their existing 0…100 amount ranges; BUS FB explicitly identifies shared delay feedback. Form lengths and Roles are unchanged. Performance controls remain session-only; existing project files need no conversion.

At half Gate travel, the note length moves a quarter of the way from its authored gate toward the selected endpoint. The numbers and bar display knob travel.

Track keys support two gestures in Performance. Tap one of the first six black keys to toggle that track as a variation target (the tap takes effect on release). Hold it for 600 ms to toggle a latched performance mute instead. The track fades out over one second and stays muted after release; hold it again to fade back in. Multiple tracks can be latched independently. The lane shows M, the key is off, and its gain meter follows the fade. Existing effect tails decay naturally. These mutes are separate from saved track mute/level settings and never alter the project. CLEAR EFFECTS preserves mute latches and fades; STOP, INTRO and OUTRO preserve the latches; mode exit clears them. Returning to the Performance screen retains mutes; ending the session and creating a new one clears them. Reversing a fade continues from its current level at the same fade rate. Menu/transfer exclusions and keys already held on entry cannot trigger an unintended mute.

The mute envelope advances once per track audio block; mono, spread and lane-pan sums use the same envelope position. Full fade travel is one second at the audio sample rate, independent of tempo. Native tests cover tap/hold distinction, timer wrap, independent simultaneous holds, menu/entry exclusions, source/RNG preservation, mute persistence and exact full-travel timing in both directions. Sparse font kerning rows reclaim flash without changing typefaces, glyphs or spacing; generation checks reconstruction, host rendering checks all 262144 character-pair lookups, and the target ELF check verifies its compact metrics and kerning arrays.

Performance keyboard lighting: the first six black track keys breathe when unmuted and outside the variation target mask. Targeted/effected tracks remain fully lit. A saved or latched mute takes priority and leaves its track key completely off. Formerly dim white action keys are off instead; family, Vary/Lock, Clear Transforms, Form/Roles and active cue keys retain their full lighting, and pending cues retain their breathing indicator. There is no static dim/mid-level keyboard illumination in Performance, including with the global LED setting at DIM/DIM LO/INV. Ordinary screens keep their normal lighting. The main-screen cue-duration and key-lighting tests cover all cue limits, both queued/active extensions, mid-bar additions, replacement, clearing, STOP and all hardware LED modes.

Screen buttons leave Performance and open their ordinary pages without changing playback or session settings. PLAY from a normal instrument screen returns to Performance without toggling transport. PLAY while Performance is visible starts directly in MAIN, or stops, retaining the setup. INTRO remains independent. View changes retain queued cues, Fill/Break, DROP release, LOCK, targets, fades and elapsed time. Incomplete mute holds are cancelled and held keys cannot trigger actions in the other view; normal notes still receive their releases.

Performance effect controls whose range reaches 100 accelerate to exactly five units per detent during a sustained fast turn (about 75 ms per detent or faster). Slow turns remain one unit; the first two detents, reversals and pauses retain precision. This is enabled in Performance independently of the normal KNOB ACCEL preference. Rotation, timing and FORM/ROLES keep their discrete steps. Signed values clamp at −100/+100 and percentage controls at 0/100.

Percentage controls now show `%` in their labels. REPEAT shows its actual curved probability to one decimal place through 10%, then whole percentages above 10% (for example 0.1, 1.0, 9.6, 10, 25). Playback uses the same 0.1% probability resolution. Its bar retains its existing scale. Timing, step rotation and FORM/ROLES controls use their own units. Rows, font sizes and bar positions are unchanged.

Per-track beat underlines are removed. The feathered highlight advances one column per performance step through the full sixteen-column grid, across all six lanes, and wraps after column sixteen. Beat dots are removed; the column highlight indicates timing. Source, trigger and variation marks remain in the lanes.

SPACE strength: Throw and Reverb add up to 100 send units (previously 50),
clamped to the track maximum of 127. Stereo adds up to ±64 pan units
(previously ±32), reaching the full left/right range around a centred track;
it moves the track pan rather than widening a mono sound. Lower amounts remain
proportional. These controls affect targeted tracks only. BUS FB raises the
shared delay feedback by up to 60 units, capped at its normal maximum of 120,
so echoes last longer across all tracks feeding that bus. It does not feed the
delay itself: use Throw or an existing delay send, and an audible global delay
MIX, to hear it. With no delay input/tail it has nothing to repeat. Zero retains
the exact saved setting, and all source settings restore after each block.

Transport settings retention: INTRO, OUTRO (including its tail returning to
READY), and PLAY STOP preserve all sixteen macro amounts, performance mute
latches, variation targets, selected track, BPM, track levels/saved mutes,
LOCK/locked choices, roles and form settings. STOP releases notes, cancels
queued cues and Fill/Break overlays, and clears their transient envelopes.
Generated-event caches refresh before INTRO playback restarts. Starting again
preserves mute fade positions; fully muted tracks stay silent from the first note.
INTRO/OUTRO envelopes remain temporary and do not change track level settings.
Clear Effects explicitly resets macro amounts. Leaving Performance or loading
a project still starts a new performance session.

DROP handoff: its added reverb send and melodic hold persist at the MAIN
boundary, then release over half a second. The existing cue-entry phase
counter is shared with this release, adding no persistent state or buffers.
When performance Filter uses an automatically enabled filter, DROP keeps it
fully open and warm, then glides it back to the manual sweep through the same
release. An authored filter keeps its type and starts from its source cutoff.
The assigned drum track gets the existing Fill phrase during DROP, even when
untargeted; this automatic Fill ends at MAIN and does not consume or overwrite
manual Fill timers. Gate amounts are calculated consistently for initial hits,
repeats and displayed event metadata without temporarily editing source gates.

The top-right M:SS timer measures elapsed performance time from pressing INTRO
in STOP/READY, including any count-in or external-clock wait. It keeps counting
through cue changes, queued INTRO while playing and the OUTRO tail. STOP or
completed OUTRO freezes the final duration; the next INTRO from READY resets
it. Minutes continue past 59, independently of BPM, meter and pattern length.
Cue LEFT remains beside it. Timer state stays in RAM and is not saved to projects.

LEFT shows the remaining Fill/Break bars when used over MAIN. If both are
active, it shows the longer remaining duration; the F/B badges retain their
individual counts. During INTRO/BUILD/DROP/OUTRO, LEFT continues to show that
form cue duration. Queued overlay durations stay in their F/B badges.

## Background-session verification

`tests/generative_session_test.c` covers single-press entry, direct MAIN start/stop, hold/release suppression, all normal screen buttons including SAV, cue/settings/timer retention, return without a transport toggle, active audio equality, held-note ownership and incomplete mute holds. The full default regression suite also covers project persistence, source-only export, external clocks, audio continuity and worker recovery.

Hardware acceptance: run a 20–30 minute performance while repeatedly switching views during INTRO/BUILD/DROP/OUTRO, Fill/Break and long effect tails. Edit notes, presets, engines, lengths, mixer, tempo and ordinary FX, then return and confirm continuous playback. Exercise MIDI clock and held notes, STOP/restart, project load. Check real CPU load and audio deadlines with six tracks and sixteen voices. Host tests cannot establish actual device scheduling or audible continuity.

## Screen-transition handling

A screen-button press keeps Performance visible while the normal tap/hold handler decides the destination. The view changes after that input update has committed the page, held layer or menu, so the previous normal page is never rendered as an intermediate frame. HOME from Performance opens Home Tracks; a hold retains the usual shift preview and Settings behavior. SAV retains normal save-page and undo gestures.

PLAY returning to Performance first lets normal button releases finish. Released layers and keyboard masks are settled before ownership changes. A page release and PLAY in the same input update cannot stop playback or leave a gesture pending. Ordinary page indicators follow the visible view; genuine ARP/FX activity indicators retain their normal meaning.

The session regression compares the displayed pixels before and during navigation presses, checks every screen button and its indicator, repeats HOME round trips including the shift-preview boundary, and exercises held layers, simultaneous release/PLAY, SAV undo, notes, mute holds and unchanged active audio. Groove-library rerenders are unnecessary for these routing changes.

Normal-screen PLAY distinguishes tap and hold using the normal HOLD preference (0.3–0.6 seconds). A short tap enters Performance on release without changing transport. A hold toggles transport once, stays on the current normal screen and consumes its release. With an existing hidden Performance session, it stops or restarts that same setup directly in MAIN. Inside Performance, PLAY remains immediate on press. Modified button combinations, transfers and screen-wake exclusions retain their normal handling.
