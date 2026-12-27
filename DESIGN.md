# Undertow design

Use the [panel guide](docs/FM1-UI.md) for screen layouts and controls. The [playing guide](docs/PERFORMANCE.md) covers live editing, sequencing and ARP. The [Generative Performance guide](docs/generative-performance.md) covers cues, track selection and effects.

For implementation boundaries and test coverage, see [firmware architecture](docs/Firmware-architecture.md), [shared storage](docs/shared-storage.md) and [runtime profiling](docs/RUNTIME-PROFILING.md).

## Interface rules

1. Lay out K1–K4 in physical order. Keep related parameters on one screen when they fit.
2. Use green, yellow, orange and red for the four knobs. Identify tracks by number as well as colour.
3. SELECT moves between rows and pages. ALGORITHM selects the track outside the preset browser.
4. Keep graphics in a separate panel. Use ARP, SCL, ENV and Performance as layout references.
5. Keep playback independent of page navigation. A running Performance or ARP phrase can continue while the player edits the sound.
6. Give each gesture one owner through release.
7. Make destructive actions deliberate. Indicate which track or project will change.
8. Preview edits without changing the saved project.
9. Keep the selected row and sounding step visible.
10. Use the labels printed on the panel in control hints.
11. Keep essential control feedback visible when optional hints are hidden.

## Panel control routing

The foreground starts one input pass in `ui_controls.c`. Hardware and remote encoder deltas enter through `panel.c`.
`control_take` reads each role once per pass. A detent that arrives after its role was read remains queued for the
next pass. Contexts that swallow input can drain remaining roles through `control_drop`.

`ui_control_dispatch.c` hands turns to the preset browser, held layer, or underlying page. A preset browser opened
in the current pass takes Algorithm and Select for category selection. Algorithm selects tracks when the browser
is closed. Menu, name entry, and Performance use the same encoder intake. Firmware page and layer handlers still
own their parameter edits and shortcut actions.

The foreground samples held panel buttons once per pass. Page taps and octave taps keep their press context and
are cancelled when that context is replaced. Screen wake and project transfers cancel pending panel gestures and
suppress buttons still held until their release. The keyboard router runs on the
audio side. It chooses the destination for new presses while the stored key and track state retains responsibility
for releases across screen changes.

## Display

The FM-1 uses the Undertow palette. The colour definitions live in `tools/gen_ui_palettes.py`. See the [branding guide](docs/BRANDING.md) for artwork sources.

**Type:** Barlow Condensed, SIL OFL 1.1. Labels are lighter than the bold values.

| Face | Font | Use |
|---|---|---|
| S | Medium 13 px | Labels, units, lists |
| M | Bold 16 px | Names, the header, values too wide for V |
| V | Bold 24 px | Knob card values (BLOCKS): three figures and a unit fit a card |
| L | Bold 28 px | Big numbers |

### Palette

| Role | Colour |
|---|---|
| BG | #000000 |
| SURF (tiles) | #080808 |
| TEXT, THEME, ACCENT | white |
| REC | red |
| MID, DIM, LINE | derived greys |

**Track colours:**

| Track | Colour |
|---|---|
| 1 | vermilion #FF5A36 |
| 2 | teal #22C3B4 |
| 3 | amber #FFBF00 |
| 4 | violet #9580FF |
| 5 | pink #FF6FAE |
| 6 | lime #A3E635 |


## Audio precision and rendering

The master limiter and USB LEVEL FIXED retain the DAC's seven fractional bits through gain multiplication. Track envelope scaling retains the full Q15 envelope until multiplication. MULTI interpolates the complete gain difference across each 32-sample block, reaching the next gain without a block-edge remainder.

MULTI caches crossover and attack/release coefficients until their parameters change; envelope detection remains live. FMINI interpolates shared smoothed filter knobs once per track block, while retaining per-voice modulation and filter calculations. USB audio sends only the left/right master mix after shared effects. Track-stem capture, scaling and multichannel packing are removed. The default format remains 44.1 kHz, 16-bit stereo without resampling; the 1,024-frame stereo ring occupies 4 KiB in the pool.

SYNTH WAVE uses six 128-point harmonic bands (32, 16, 8, 4, 2 and 1), with shared normalization and pitch crossfades. Upper partials fade between approximately 15 and 20 kHz. This reduces high-note aliasing from the source tables; nonlinear WARP and phase modulation can still generate additional harmonics. Sample rate, voice limits and other oscillator models retain their existing behavior.

`tests/dsp_precision_test.c` checks fractional gain accuracy, gain-ramp endpoints, band transitions and folded harmonics. `tests/fmini_cache_test.c` checks an output corpus against the pre-cache hash; MULTI and stereo USB tests check cache invalidation and preservation of the final master samples respectively. Host spectra and target instruction budgets complement listening and timing checks on hardware.

## Sequencer reference

**TAKE in detail:**
- **What it keeps:** the last *complete* pass, notes and knob moves together.
- **What is logged:** while the track plays with REC off, the keys and their chords, MIDI and the arpeggiator (everything REC would record) and the knob moves are logged.
- **How notes merge:** as REC merges them. A held note ties into empty steps only, so a take never wipes a note. (2.0, #25) On a POLY track playing forward a held note goes on by itself to its key's release, a per-note tie beside whatever each step holds (4 notes a step, no pitch twice; no room: it ends there), and a note played meanwhile doesn't end it; a note played into a long one goes in beside it.
- **Undo:** one undo (hold SAVE) puts back the steps and the automation.
- **On a chain** (2.0, #44): a TAKE keeps the chain's last whole round, each part's pass into it (`bank.c` `take_part`), and a note held over a switch goes on into the next part's first steps. Each part gets its own undo copy: the part shown first; the others' are undone on them (elsewhere: UNDO NEEDS PATTERN 07). PLAY ONE LOOP FIRST until a whole round has played.
- **What it says:**
  - **BLOCKS:** the TAKE box sits over the panel for about 2 s. It shows the track's number on its colour, TAKE KEPT, what went in (14 NOTES, 3 KNOB MOVES; AUTOMATION FULL when the moves found no room), and [SAVE] HOLD TO UNDO. A newer message, an undo for example, ends it.
  - **Views with no panel for the box** (a layer, LARGE's tall cards, the MIXER): TAKE T1 in the header, then HOLD [SAVE]: UNDO (U4: one wording for the undo hint).
  - **Partial:** TAKE PARTIAL (TAKE T1 PARTIAL in the header) when more than about 128 notes in the pass overflowed the log.
  - PLAY ONE LOOP FIRST, NOTHING PLAYED or DISARM REC FOR A TAKE when there is nothing to take (U4: the way out, not just the problem).
- **Hint:** while HOME is held, the header says [SAVE] TAKE.

**FREE TAKE in detail** (2.5; `take.c` `free_note`, `ui_take.c` `fr_*`; tests/freetake_test.c): a take of what was played
while stopped, its tempo, length and first beat found by Undertow.
- **The log:** while the transport is stopped, each note's start and end from take_note's callers (the keys and their
  chords, MIDI, the arp), 4 bytes each (the time in 2 ms, 15 bits; the note; the velocity, 0 an end; the track) in a
  ring of 512 in the pool. Only those since the last stop count (`seq_stop` → `free_stop`: `free_n0`); nothing is
  logged while the picker is open (`free_hold`), so its PLAY's stop moves nothing.
- **The phrase:** the last one after a silence of over 2.5 s, 30 s at most (`fr_phrase`); notes started within 30 ms
  of the one before, chained, are one onset (a chord, a strum).
- **The tempo:** every BPM from 40 to 240 scored by how the onsets sit on its 1/16 grid at the best phase, |the sum of
  their unit phases|² (`fr_fit`; the phase by CORDIC, `fr_atan2`; no 64-bit divide on the chip: `fr_inc` without
  one). The guesses are the score's peaks, so ×2 and ÷2 come side by side, the one between 80 and 160 first when it
  scores at least 80 % of the best (`fr_guess`).
- **The picker** (its own screen while `fr.on`: the header FREE TAKE, cards GUESS BARS FROM TEMPO, the panel
  PATTERN's steps, the footer OCT+ KEEP, OCT- BACK, PLAY LISTEN): KNOB 1 the guess, KNOB 2 the bars (1, 2, 4 at 1/16;
  8 at 1/8), KNOB 3 which onset is the 1 (a pickup before it wraps to the loop's end), KNOB 4 TEMPO SET or KEEP (KEEP
  when another track has notes or the clock is external). Each turn renders the take afresh from the track as it was
  (`fr_from`). PLAY loops it; OCT+ (or SHIFT + SAVE again) keeps it; OCT- puts back the steps, LEN, DIV and the BPM.
- **It replaces the pattern** (the user's pick after the first unit test: an overdub lost a chord's fourth note on
  steps that held three): every step cleared as on a new unit, then the notes put in as a played take would be
  (`rec_put`, per-note ties, drum lanes, FEEL's nudge); one undo, SAVE held.
- **The hint** (2.5, `ui_layer.c` `free_hint`): the first 8 notes played stopped (16 log entries since the stop) say
  SHIFT + SAVE: FREE TAKE (SMK: SHIFT + BT) once, bit 0 of `layer_seen` (no layer has it); not over a message, a
  dialog or the menu, never with HINTS OFF.

Add a combo here before adding it to the code. Every SHIFT combo has to appear on the SHIFT map.

**UNDO in detail** (`ui.c` `undo_ring`, `undo_step`):
- **What's kept:** the last 6 undoable acts, on any tracks. A copy is taken by a sound load, a take, a clear, a SEQ TOOLS action or an automation edit. Loads in a row while browsing count as one. Pattern loads, launches and the song take none: the pattern left is kept as it was.
- **How:** SAVE held goes one back. Then, while the undo box shows (2.7 s, `UNDO_WIN`), OCT− goes further back and OCT+ forward again. A new edit after undoing drops the redo.
- **A copy belongs to its pattern:** taken while the track was on another pattern, SAVE held says UNDO NEEDS PATTERN 07 (its number) and changes nothing.
- **What it says:** the box (BLOCKS) or the header names the act and its track (UNDO T1 TAKE) and how far back you are (2 OF 5 UNDONE). The keys dim when there is nothing more that way.
- **The song's lists** (2.5, `UNDO_LISTS`): CLEAR SONG and SHIFT + EDIT's entry clear keep the lists in the copy's step room (`lists_undo`; a static assert checks they fit): SAVE held swaps them back, the tracks as they are.
- **Not undoable:** project and user-sound saves, a project load, a scene stored over another (U2: its dialog), erasing a sound, clearing an entry (KNOB 2's CLEAR, which may erase its pattern) or a pattern. Their dialogs say CAN'T BE UNDONE. (U1) EDIT's step clear on NOTES and the grid takes a copy: a run of them (under 1.5 s apart, nothing else changed) is one. (U2) A recording pass is one: REC arming takes a copy (RECORDING), dropped again when it recorded nothing.

**FLAM** (`seq.c`): RATCHET's fifth value on SEQ › FEEL (2.0; KNOB 2: X1–X4, then FLAM; SEQ › CHANCE's knob 3 before). The step plays a grace hit at 9/16 of its velocity, then the full hit 15 ms later (at most half the step). Chords and drum hits flam too; the chance is rolled once for both.

**SEQ › NOTES and FEEL**. PRESETS moves the cursor on both, so no knob is the step any more; it jumps a long note's ties (back onto its first step, on past its end), and the header shows the cursor's step (NOTES 5). The footer says so, PRESETS: STEP (the SMK: K4: STEP), then on NOTES the keys' PICK or WRITE; SHIFT's map has the combos (RANGE, COPY, PASTE, DELETE).
- **The selection** (`ui.c` `nsel`): the cursor's step, or a range: SHIFT + PRESETS stretches it from where it was (a SHIFT combo; the header says NOTES 5-8). With REC off a key picks its note in the selected steps (again: dropped; its row lit on the roll's keyboard strip); none picked: every note. The cursor moved any other way drops it.
- **NOTES**, the piano roll (Undertow's STEP page): PITCH, START, LENGTH, VELOCITY of the selection as a unit; nothing selected (an empty step, a tie): the cards read --, and the knobs write nothing (notes go in with REC or a paste). PITCH walks the track's SCALE (CHROMATIC: semitones), each note with the steps it goes on; one note off the keyboard, or onto a note that stays there, and none moves. START moves whole steps (nothing picked, or whole chords): their notes, each as long as it is, with the step's values, locks and automation (with nothing else on their steps and an empty step beside them, the steps round as before 2.0); picked notes go into the chord a step on or onto a step where none starts, with their step's values. **Notes overlap**: a note moved back past the end of the note before goes in beside it, and that note keeps its length; a step where another note starts stops whole steps. Something in the way: nothing moves, STEP n TAKEN. LENGTH is 1–99 % of the step (the GATE lock below: the step's, for the notes ending there), then 1 STEP (100 %; (2.0, the user's standard) where a new pattern's notes start: PATTERN's GATE is 100 % by default, 50 % before), then 2–128 STEPS ((2.0.2, #58) 2–16 before, though REC tied further; past its pattern's end a note goes on into a chain's next part, never past that part), each note's own: the picked ones alone (a chord's notes can end on different steps), through steps where other notes start. A note goes on only where there is room: 4 notes a step, no pitch twice, no lane hits; else it ends before that step, STEP n TAKEN. VELOCITY moves every step by the same amount. Each knob's run of turns is one undo. The roll draws a note going on as one bar through the step lines.
- **How it is kept** (`ui_input.c` `ed_open` / `ed_close`): every edit works on a copy of the steps unfolded (each TIE as the notes it holds, tied), note by note, folded back (a step where the notes before all go on, and nothing else: a TIE again) and written at once with the audio IRQ off. A step not changed keeps its bytes; a pattern without overlaps folds back to TIEs, as 1.4 reads it.
- NOTES keeps STEP's ways: step entry with REC on (keys held together: a chord; (#31) PRESETS meanwhile its LENGTH; let go: the cursor past its ties; (2.0) on a POLY track a note entered on a long note's step goes in beside it, the long one going on; MONO replaces it as before), a held step's locks, [EDIT] clearing the cursor step with its notes' ties while REC is armed (the notes going on through it end before it; a tie left behind would hold nothing, unseen; PRESETS lands on such a tie as on an empty step). **SHIFT + EDIT** deletes the selection, REC armed or not: the picked notes, else every note starting in it (its hits too), each with the steps it goes on; a step left with nothing is cleared with its locks; one undo, DELETED 3 NOTES. A DRUM track's NOTES is its grid: LANE, HIT, ACC (the range's steps), VELOCITY.
- **FEEL**, the 16 tiles: CHANCE (OFF, a REST; 1–100 %; then COND's conditions FILL to 4:4, one knob), RATCHET (x1–x4, FLAM), NUDGE, TYPE (- ACC SLD A+S), each set on every selected step. A tile shows its step's value of the knob turned last; a range is framed. A DRUM track shows its grid.
- **SHIFT + OCT- / OCT+** copy and paste the selection: its notes (picked: those), each as long as it is, from the first one's step (two bars at most), with their steps' values; pasted at the cursor into what is there (the chords and the notes going on there: 4 a step, no pitch twice, no tie onto hits; a step with no start of its own takes the copied one's values); anything in the way: nothing, said. The paste is one undo and the selection after. **On a DRUM track's grid** (2.0, the user's ask) the copy is the LANE card's lane, its hits and their accents from its first hit (COPIED KICK 4 STEPS; none there: NO KICK TO COPY), and the paste puts them on the LANE shown then (PASTED ON CLAP: a figure moved from lane to lane); SHIFT + OCT- again on the same steps and lane copies every lane (COPIED ALL LANES), pasted where they were, and once more the lane. FEEL has no LANE card: every lane.
- A note's own length within a chord, and notes that overlap, are a tie bit a note (#25: core.h `step_ties`, the pattern record's version 3). Velocity, chance, ratchet, nudge and type are a step's.
- **SEQ TOOLS on notes that overlap** (2.0, #25, `ui_tools.c`): REVERSE goes note by note when a per-note tie is anywhere in LEN: each note starts where it ended, its ties after it, with its step's values; a step's locks and automation go where its first note starts now (lane hits and steps with no start of their own mirror). Without overlaps REVERSE is as before (whole steps, a note's ties after it). RANDOM and COOK change only the notes starting on a step, each with the steps it goes on (`tl_chord_to`; two meeting on a step: that step as it was). SHIFT, DOUBLE and HALF keep a note beside its ties as they are.
- **Recording overlaps** (2.0, #25, `seq.c` `rec_hold_mix`, `ui_take.c`): REC while playing on a POLY track going forward: a key held while another starts on a later step goes on as its own pitch, a per-note tie each step, beside what the step holds (4 notes a step; lane hits or no room: its hold ends there); let go before a step's middle, it is taken out of that step again. A note recorded into a TIE goes in beside the notes the TIE holds. MONO, LEGATO and UNISON, and the other directions, record as before 2.0: a new note on another step ends the hold, held notes write TIEs. TAKES merge the same way (above).
- **On a chain** (2.0, #44, SEQ › SONG's CHAIN below): the parts are one pattern here too. The header names the chain and the part (A-B · 02), the title and START count the steps on through its parts (NOTES 71, START 71 /128), the DRUM grid its pages (PAGE 5/8). Stopped, PRESETS past the part's end puts the track on the next part (its first after its last), back past its start on the one before, step entry's cursor and the grid's page keys likewise (`bank.c` `chain_cursor`); what the track had is kept first, as at any switch. Playing, the cursor stays in the part playing and the pages follow it (a pattern in RAM a track, as ever).
  - **A note across the parts** (the user's report on the unit: notes couldn't span them): a note goes on from a part into the next as from a step into the next: its tail is the next part's first steps tying it on (`bank.c` `chain_tails`; the next part's pattern changed and kept, its copy staged to come in too). LENGTH past the part's end writes the tail (the card counts the whole note, NOTES' 16 steps at most); PITCH takes it along; an edit that leaves the note short of the part's end (deleting it, moving it, shortening it) takes the tail out. From the chain's last part it goes on into its first, as the chain loops. Not into a REST, nor into the same pattern again (PATTERN END there).
  - Playing, at a LOOP switch with both going forward (a chain's next part, `launch.c` `launch_next`), the notes the incoming first step ties (or its TIE holds) go on: one note-on, no gap.
  - REC: a key held over the switch goes on into the next part as into a step: its first steps tie it (`seq.c` `rec_hold`).
- **PATTERN**'s PRESETS turns the track's DIR (PLAY's knob 3 before), shown under its steps.

**NUDGE** (`seq.c` `seq_enter`): a NOTE step plays up to half a step early or late, in 64ths of its own length (−32 to +31; 0 on the grid).
- **Early** notes play in the step before, in the play direction. The first step after PLAY can't be early, so it plays on the grid; so does an early step under RAND, and one where the next pattern may come in (a launch, the song: the early note would be the outgoing pattern's).
- The step's automation and locks move with it. RATCH parts and a FLAM's full hit count from where the step plays.
- A trig condition on an early step counts the pass that step opens.
- TIE and REST steps keep to the grid.
- The piano roll and the DRUM grid draw a nudged note where it plays. The card reads +12 /64.
- **FEEL** (REC held, knob 4; OFF by default): REC and takes keep where you played. A note going into an empty step sets that step's nudge, so it plays back as played. A step that already has notes keeps its own nudge. With FEEL OFF, recording lands on the grid as before.
- Nudge is saved with the pattern.
- User presets are sounds only since phase 5: SAVE › USER writes no pattern, and SEQ › PHRASES is gone with the factory phrases.

**A step's own note length** (GATE as a lock: `motion.c` `motion_param`, `ui_input.c` `len_set`): (2.0) NOTES' LENGTH up to 100 %, SEQ › PLAY knob 4 GATE before.
- It shows the cursor step's GATE: its own, or the track's (2.0: both live; SEQ › PLAY dimmed the track's). Turning it gives the step its own, starting from the track's; turned back to the track's value, the step follows the track again. SAVE held undoes it.
- The step's notes last that long, as a share of the step (1–100 %); the next step goes back to the track's GATE. RATCH parts take it too. For a note longer than a step, TIE steps still do it.
- It's a parameter lock, so it uses one of the 64 shared automation records (AUTOMATION FULL when they're used up), and the roll marks the step. CLEAR and [EDIT] on a held step remove it with the step's other locks. (2.0.2, #56) A step held no longer turns it with knob 4 after the PATTERN page: SEQ's own pages never give a held step their knobs (a held step kept PATTERN's LEN, DIV, SWING and GATE until a sound page was shown, the drum grid's KIT, PITCH, TONE and DECAY gone).
- GATE can be automated now too: knob moves recorded with REC, and takes. LEN, DIV and SWING still can't.
- Patterns and live switches keep it with the pattern's locks; the pattern's own GATE is always the track's, never a step's.

**PLAY DIRECTION** (`seq.c` `seq_next`): DIR, per track: (2.0) PATTERN's PRESETS (PRESETS: DIR), SEQ › PLAY knob 3 before.
- **FWD:** 1 to LEN, as always. **REV:** LEN down to 1. **PING:** up and down, each end played once (1 2 3 4 3 2 1 2 …). **RAND:** any step each time.
- **A pass is LEN steps** in every direction. Takes, trig conditions (1:2 …) and launches at a loop's end count passes this way, so a 1:2 step in REV still plays every other time round.
- **REC and takes** put a note played late in a step on the next step in the direction. With RAND nobody knows the next step, so the note goes on the step playing.
- DIR stays when a sound is loaded; a pattern brings its own.

**Patterns, lists and the song** (phase 5; `bank.c`, `ui.c` `lists`, `launch.c`): the notes live in patterns, and a project says which ones each track plays.
- **A pattern** is a track's notes exactly as they play: all 64 steps whole (chords, velocity, accent, slide, chance, RATCH or FLAM, trig condition, nudge, drum hits and their accents, (2.0) each note's own tie: notes that overlap), LEN, DIV, SWING, GATE and DIR, and the track's automation and locks. The sound is not part of it. A pattern with a per-note tie is record version 3, which 1.4 and older read as empty.
- **The pool:** 64 patterns, 01–64, local to each project. Entries in the same project naming one pattern share edits; saved projects have independent immutable snapshots. COPY (SEQ › SONG) gives an entry its own.
- **The lists:** each track has 16 entries, A–P. An entry names a pattern (or none) and its REPS, the passes it plays (1–16). A track is on one of its entries and plays that entry's pattern; HOME, the SEQ pages and the keys edit it there.
- **A project** keeps its own sounds, mix, pattern lists, scenes and playback settings. See [shared storage](docs/shared-storage.md) for capacity and save behaviour.
- **Kept by itself:** a pattern has no save. What a track has is kept as the pattern it's on:
  - Playing, a pattern a track leaves (a launch, the song) waits in RAM, six at most (one a track); whatever reads it reads that copy.
  - Written at the autosave's quiet stop: stopped for 2 s with nothing sounding, at most once every 20 s (sooner when six are waiting; 1.x: 10 s, once a minute). RESTORE LAST OFF still writes them; only the project isn't.
  - A project save or load and the editor's backup write them first. Pulling the power before then loses the last edits, as with the autosave.
  - Loading a project stops the transport first.
- **A new pattern:** steps on a track that's on no pattern (a new project, a cleared entry) become one when first kept: the first free number, on the track's entry (the list's first empty one when that entry names another).
- **PATTERNS FULL:** with no free number, or (playing) no room left to wait, what a track has can't be kept, so the save, load, launch or song move that would leave it doesn't happen. SAVE › PATTERNS clears the unused ones.
- **AUTOMATION FULL:** the 64 automation records are the six tracks'. A pattern that comes in without room for its automation plays without it and keeps it stored; its track takes no new automation until another pattern comes in.

**SEQ › SONG** (`ui_graph.c` `graph_song`, `ui_input.c` `song_knob`, `bank.c` `song_*`), after PLAY. (U2: SEQ held is SEQ TOOLS on every page; SONG is reached as a page.)
- **The rows**: a row per track, as on the PERFORM map: its number in its colour, then its 16 entries. An entry naming a pattern is the pattern's number in a tile, an empty one a dot. The entry the track is on is a tile of its colour; the one staged to come in (a launch, the song's next) is outlined; REPS past 1 put a tick each under the tile (three at most). The selected track's row is a band of its colour, everything on it INK; KNOB 1's entry is white. A REST (#28) is a tile like a pattern's with a dash for the number, in the track's colour while the track is on it; the rests between patterns stay a bare dash.
- **Knobs:** 1 ENTRY (A–P), 2 PATTERN, 3 REPS (CHAIN, 1–16x), 4 SONG (OFF, ON, ONCE).
- **KNOB 2 picks, OCT+ puts it in.** It runs through REST, the kept patterns, then NEW, COPY, COPY+, CLEAR, then SOUND and, on an entry with a sound, NO SOUND; an empty entry's -- first, then NEW, then REST and the patterns. The footer says what OCT+ will do:
  - **SET 07:** the entry names 07. When the track is on that entry, 07 comes in as a launch does.
  - **SET REST** (#28): the entry is a REST, a rest wherever it is in the list (below). When the track is on that entry, it goes silent as a launch does.
  - **COPY 06 TO 17:** a new pattern, a copy of the entry's (the track's edits in it first), and the entry names it. A track on that entry goes on with the copy. (2.0, #34, the user's pick 2A) The copy takes the first free number after its original's (06's copy is 08 when 07 is used; round to the first free before it), so copies sit beside their originals in the pool; nothing else is renumbered (`bank.c` `pool_alloc_after`).
  - **NEW 22** (2.0, #32): a new empty pattern, the first free number, with the track's LEN, DIV, SWING and DIR and GATE at its default, 100 % ((2.0.2) the track's before, so a pattern from before 2.0 passed its 50 % on; a track on an empty entry gets 100 % too), and the entry names it (T1 F NEW 22); a track on that entry goes to it as a launch does. Recorded into or edited, it is kept as patterns are. PATTERNS FULL when no number is free. The web editor's too (LIST op 7).
  - **COPY 06 TO 22 AT F** (2.0, #33, COPY+): the copy (its number as COPY's) goes into the first empty entry after the entry, past the block it starts (C D E: F; an empty entry between patterns, a rest, counts as empty), with the entry's REPS; the entry stays as it is. Not offered when no empty entry follows. On a chain (#44), all of it: COPY A-B TO F-G, each part copied into as many empty entries in a row after the chain, a chain again, their REPS too. On the rows that entry shows the copy's number, framed in TEXT, while COPY+ is picked. The web editor's too (LIST op 8).
  - **PLAY** (no pick): the track goes to the entry as a PERFORM key does: at once when stopped, at the LAUNCH point when playing.
  - **SET SOUND STRINGS** (2.0, #30): the track's sound now goes on the entry (T2 C SOUND STRINGS), a user sound by its slot, a factory one as its engine and preset (`bank.c` `snd_of`, `song_snd`). It must be that sound as it was loaded: values, an FM6 patch, a DRUM-X preset's kit unchanged since (edited: SOUND EDITED, then SAVE > USER FIRST; OCT+ doesn't breathe). **SET NO SOUND** takes the entry's off (T2 C NO SOUND).
  - OCT− drops the pick (CANCELLED); with none, a launch staged for the track (not the song's next).
- **An entry's sound**: when the track comes onto the entry it loads that sound as PRESETS or USER would, all but the track's own values (`param_kept`), not an undo step. Playing, the main loop prepares it when the entry is staged (`stage_entry`: `esnd_make`) and the swap puts it in with the pattern (`launch.c` `esnd_put`): the entry's first step plays it, an engine change fading from that block (2.9 ms). Stopped (`ent_go`), at once. A tile with a sound has its top right corner cut (a 4 px step to the ground), and with no pick the footer names the entry's sound after OCT+'s hint (OCT+: PLAY  SOUND STRINGS). COPY+ copies it with the entry, CLEAR takes it away. Projects keep it.
- **CLEAR clears the entry** (KNOB 2's last choice but SOUND's, after COPY and COPY+; U2: was EDIT), stopped (STOP TO CLEAR), after a dialog: CLEAR ENTRY C?, then what becomes of its pattern. It goes too when nothing else names it (erases pattern 07 too) or stays (pattern 07 stays: entry D uses it; entries D and T1 A use it; 3 entries use it; a saved project uses it). T2 goes empty when the track is on that entry: its steps and automation go with it. Can't be undone. A REST clears at once, playing too: nothing goes with it, so no dialog.
- **SONG ON:** playing, each track moves to its next entry at its own pass end, once the entry's REPS are played, whatever LAUNCH says. An empty entry between the track's first and last pattern is a rest (1.2.1, #12): silence, for its REPS passes of the track's LEN (the timing the track has), on no pattern, so nothing is kept unless it is recorded into (then a new pattern names that entry). The empty entries after the last end the list; after the last, the first again. A list of one entry stays on it. On the rows a rest is a dash, lit while it plays, framed while staged, its repeats under it; KNOB 3 sets an empty entry's REPS too (were --). (2.0.3) The next entry is staged as the one before comes in; a change to the list after that (COPY+ into it, another pattern, a REPS, a sound) stages it again, so it is heard that round; the same pattern again goes on as the track has it, with its edits (#71).
  - **A REST** (#28, KNOB 2) is such a rest wherever it is: the list runs from its first pattern or REST to its last, so a track can start later (a REST first) or end sooner (a REST after its last pattern), without an empty pattern. Its REPS count passes of the track's length (the pattern before it). GLO + PLAY starts a track on its REST. A PERFORM key on a REST makes the track drop out at its launch point; recorded into, a REST becomes a new pattern in that entry. Empty entries before the first pattern or after the last are still passed over, so the lists of before play as they did. The entry stores 65 (`PAT_REST`): firmware before this one refuses a project that holds a REST.
  - PLAY goes on from the entry each track is on; GLO + PLAY starts every track from its first entry.
  - A launch (a PERFORM key, a scene, SONG's PLAY) moves the track's place: the song goes on from there. PERFORM's OCT− leaves the song's next alone.
  - SONG OFF: each track loops the entry it's on.
  - **SONG ONCE**: PLAY starts every track from its first entry (or REST); each plays its list once, its last entry's REPS too, then goes silent (a rest on the empty entry after its last, on its last when all 16 are used); when the last track's end comes in, the transport stops and every track is on its first entry again. A launch of a track's own (a PERFORM key, a scene) after its end plays, and its list goes on from there. STOP mid-song, then PLAY: from the top. The web editor sets SONG as OFF, ON or ONCE (LIST2, INFO 58 01); an editor before shows ONCE as on.
- **A chain**: KNOB 3 below 1x is CHAIN (an entry with one after it): the entry goes on into the next, and entries on CHAIN with the one they end on are one pattern wherever the track plays them, each part (a pattern or a REST) with its own LEN, DIV and SWING, up to all 16 entries. An empty entry ends a chain. KNOB 3 right again: a number, the chain split.
  - SONG OFF: the track loops the whole chain (its next part at each part's pass end, the first after the last).
  - SONG ON and ONCE: the chain is one block, each part once, its last entry's REPS repeating the whole block (A and B on CHAIN, C 2x: A B C A B C), then the list goes on (ONCE: after it, the track's end).
  - A launch (a PERFORM key, a scene, SONG's PLAY) onto any of its parts starts it from its first. LAUNCH LOOP while the track plays a chain comes in at the chain's end, as at a pattern's (until then the rows frame it as staged; PERFORM's OCT- drops it). A scene naming the chain a track plays leaves it be. PLAY from stopped starts a chain from its first part.
  - The rows put a chain's tiles on a box of their own: the band's height and 2 px round the tiles, the track's colour dimmed (35 % of it on the ground), on the selected track's band too. The tiles on it are drawn as anywhere (the one playing, the one picked); a staged frame and the repeats' ticks on it take the track's colour. Two chains side by side keep a notch between them (each box ends 2 px inside its tile there); COPY+'s copies of a chain are on one too. Its parts on CHAIN have no ticks, its last's are the block's repeats.
  - Stored as the entry's REPS byte 16 (`REPS_CHAIN`): firmware before this one refuses a project holding one. The web editor draws a chain's box (the track's colour dimmed on the Song tab's ground, a notch between two side by side) and has CHAIN below 1x in REPS (LIST2); an editor before shows 1x, and a REPS it sets there splits the chain as KNOB 3 turned right.
- **The header** (BLOCKS), in the selected track's colour before the title: SONG ON (SONG ONCE) on this page while the song plays; on the other SEQ pages, the pattern being edited: its entry, its number and, when more than one entry names it, how many (C · 06 · 2x); on a chain, its entries and the part's number (A-B · 02).

**A song you can follow, and from any entry** (2.5; the user's picks 2B and 3A):
- **Its bars** (2B; `bank.c` `ent_len48`, `ent_at48`, `song_at`): in 48ths of a quarter (`DIV_48`; a bar 192): an
  entry one pass of its pattern's LEN steps of its DIV (`pool_div`, the pool's DIV beside its LEN); a REST, or an empty
  entry inside the list, as long as the pattern before it (the track keeps its LEN and DIV over a rest: #97; one first
  in the list counts the list's last pattern), an empty entry outside the list nothing; the song the longest list. Where the song is: the entries before the one the track is on, the
  passes made there (`take_pass - take_p0`), the steps into this pass. With SONG on and playing, a line along the
  header's foot shows where it is, notched at the entries; SONG's mark says BAR 9 OF 32 (in place of SONG ON), its
  footer the entry's BARS 9-16. ponytail: a chain's REPS count per
  part (`ent_at48`).
- **SHIFT + PLAY** (`bank.c` `song_from`): the selected entry's start in the song puts each track with a list on the
  entry its list is on then (the place modulo its list's length: a shorter list loops, SONG ONCE's end too), stopped
  there by `ent_go`, and each track's place in it, in 48ths, goes to `seq.c` `sl_at` (a track without a list: as far
  into its own pattern, as an SPP). The PLAY request that follows starts through `seq_go`: `seq_locate_at` (SPP's
  locate, a place a track) instead of `seq_start`, the passes made counted (`take_pass`, so the song moves on after
  the right REPS). `sl_on` is read only by `seq_go` (from `events_block` and the count-in's end, both kept in their
  shape: tests/target_budget.py reads their loops from the layout); a PLAY press and `transport_stop_now` drop it.
  External clock: refused (CLOCK EXTERNAL).
- **SHIFT + EDIT** (`ui_input.c` `song_del`): the entry emptied (its pattern, sound bytes), the pattern left in the
  pool, a track on it playing on to its end; `lists_undo` first (shared with CLEAR SONG).
- **SAVE › PROJECT's KNOB 3** (3A; `ui.c` `proj_k3`): LOAD, NEW (any slot: the session left on no slot), CLEAR SONG
  (`ui_input.c` `song_wipe`: the lists, their sounds, the entries the tracks are on and SONG emptied; the tracks'
  patterns and the scenes stay; undoable) and CLEAR TRACKS (`tracks_wipe`: stopped, every track's pattern kept in the
  pool first, then its steps and automation cleared, the sounds kept; no undo: its dialog says the patterns stay in
  PATTERNS and the sounds stay).

**PERFORM layer and live switching** (`ui_layer.c` `layer_perf`, `launch.c`, `bank.c` `bank_switch`): ARP held.
- **The map**: a row per track, its number in its colour, its list's 16 entries A–P across as the white keys run (F3 = A to G5 = P).
  - An entry naming a pattern shows its letter, an empty one a dot. The entry the track is on is a tile of the track's colour (DIM while muted); the one staged to come in is that tile's outline.
  - At the row's end, M in REC's colour while the track is muted, outlined while a mute is staged to turn (the M's colour says how it is now).
  - The selected track's row (the keys' and knobs' track) is a band of its colour with everything on it in INK, as on HOME.
  - Under the tracks, SCN and the 16 scenes in the keys' order (see Scenes).
  - **Header** (BLOCKS): PERFORM and the LAUNCH point at the right (PERFORM BAR), the lock before it while locked; a message takes its place for a while.
  - **Footer**: WHITE: PATTERN and BLACK: MUTE. In SCENE, WHITE: SCENE and [SAVE] + WHITE: STORE, since storing is the gesture to learn there. This is the one screen that doesn't label SELECT, PRESETS and OCT− (UX rule 2): the mockup's choice, kept on request.
  - **Keys:** the entry playing and the staged one lit, the other kept ones breathing.
- **A key, stopped** (or counting in): the track goes to that entry at once, no dialog. What it had is kept as the pattern it was on, so there's no undo to take.
- **A key, playing:** the entry is staged and the header says when it comes in (T1 C AT LOOP END). Another key replaces it; an empty entry says T1 F EMPTY and leaves it staged.
- **Black keys 1–6: staged mutes** (`bank.c` `mute_switch`). Each tap turns its track's MUTE the other way ((2.0, D 1A) held past HOLD, the track is cut while held instead, nothing staged: One mute). Stopped, at once, as on GLO. Playing, at the LAUNCH point, as a pattern (LOOP: that track's own pass end); the header says so (T4 MUTE AT LOOP END), and a second press before it lands takes it back (T4 MUTE CANCELLED). The step starting at the point plays as the new MUTE says. The map's M shows them; a sounding track's key is lit, a muted or staged one breathes.
- **OCT−** cancels everything staged, every track's entry and mute (CANCELLED; NOTHING STAGED when there was none). The song's next stays: it's the song.
- **The list replaces the chains** of before: an order of patterns to play through is the track's list with SONG on (see SEQ › SONG).
- **PRESETS turns KEYS:** TRACK (the selected track's entries, as above) or SCENE, kept with the settings; the footer's WHITE: PATTERN or WHITE: SCENE says which.
- **Scenes** (`bank.c` `scene_store` / `scene_recall`): 16 on the white keys in SCENE. A scene is the entry each track is on (none when the track is on no entry's pattern: that track is left as it is) and every track's mute.
  - **SAVE held + a key** stores the tracks as they are now (SCENE 5 SAVED), playing or not. With the layer locked, SAVE leaves the lock alone (in TRACK it closes the lock, as on any layer).
  - **A key** recalls it: each track goes to its entry and its mute turns as the keys do: at once when stopped (LOADED SCENE 5), staged for the LAUNCH point when playing (SCENE 5 AT NEXT BAR), so with BAR or BEAT everything lands together. A track already on the scene's entry gets nothing staged; an empty scene says so.
  - **The map:** the row under the tracks, SCN and then the 16 scenes in the keys' order: a kept one its number in a box (bright while KEYS is SCENE), an empty one a dot; the one recalled or stored last is filled, outlined while its changes are still to come. Its key is lit, the other kept ones breathe.
  - Scenes belong to the project and are included in autosave.
- **SELECT turns LAUNCH** (the header shows it: PERFORM BAR), kept with the settings:
  - **LOOP** (the default): when the track's pass ends, in its direction.
  - **BAR:** on the next bar, as the click counts bars (four beats of four 1/16 steps).
  - **BEAT:** on the next beat.
  - **NOW:** on the next step; the playhead goes on where it is.
  - LOOP, BAR and BEAT start the pattern from its first step in its direction, a new pass.
- **The switch** happens in the audio interrupt on a step boundary: the steps, LEN, DIV, SWING, GATE and DIR and the track's automation and locks all at once. The old pattern's notes end; its NUDGE or RATCH parts still to come are dropped. What the track had is kept as the pattern it left.
- **No undo:** a switch takes no undo copy (nothing is lost). An undo copy taken on the pattern left says UNDO NEEDS PATTERN 07 and changes nothing.
- **Stopped before the launch point:** the staged entry or mute comes in at once (the song's next doesn't: PLAY stages it again). A project load drops them.
- **No room for its automation** in the shared pool: the steps come in without it, and staging says AUTOMATION FULL.
- **Throws** (knobs 1–4; `throw.c` `throw_id`): **CUTOFF** (the sound's tone: its first HOME parameter where that is one, CUTOFF on most engines; U3 V2 `THR_TONE` where it picks a sample or a source), then **REVERB**, **DELAY** and **DIST**, the track's sends on every engine (U4: were VERB, DLY, DRV). Each knob pushes its parameter away from its value for a moment. The card shows how far it's out, in the knob's steps (+0 at rest, +18), its gauge from the middle.
  - Once the knob rests (120 ms), the throw glides back in a line over one bar ((2.0, D 2A) over MENU › CONTROL › RETURN's time: One way back). STOP drops it at once. It never goes past the parameter's range. (2.0) OCT+ in PERFORM keeps every throw out: its value as it sounds then becomes the parameter's own (`throw_keep`; not recorded, no undo, as MOMENTARY's OCT+).
  - It's never saved and never edits the sound: the audio interrupt puts it on at the start of each block (so a note starting then reads it too, its attack for example) and takes it off after the mix. What the screen, the editor, projects and presets see is always the parameter's own value. Automation or a lock writing the parameter meanwhile wins.
- **Timing:** Undertow rounds each DIV's step down to whole samples, so 1/32 and triplet tracks run a few samples a beat ahead of 1/16's. Their step starting less than half a step before the bar line counts as the bar's.

**DUCK** (FX › DUCK, after SLICER; `duck.c`): a track dips under another track's hits, the classic sidechain pump.
- **Knob 1 BY:** the track it ducks under, OFF or T1–T6. The knob steps over the track itself.
- **Knob 2 DEPTH:** how far down at each hit (100 % is silent). The default is 76 %.
- **Knob 3 REL:** how long it takes to come all the way back, in a straight line. Times are the envelopes' (1 ms to 10 s); the default is 199 ms.
- **What counts as a hit:** every note the source starts: steps, ratchets, flams, keys, MIDI and the arpeggiator. A DRUM kit counts its KICK lane only, so its hats never pump anything. A muted source strikes nothing.
- **The sound:** the gain drops to DEPTH over 3 ms (no click) and comes back over REL. It sits on the track's own signal after DIST and the SLICER, before LEVEL, PAN and the sends, so its effect sends dip too, while delay and reverb tails already there ring on.
- **The graph:** the track's level over one bar of its source's steps: a dip at each hit, its recovery over REL, the hits marked underneath in the source's colour.
- The three belong to the track's mix: a sound load keeps them, and they're saved in the project. DEPTH and REL can be automated; BY can't. With BY OFF the mix is bit for bit as without ducking.

**The stereo delay and chorus** (2.5; `fx.c` `dly_mono`, `dly_stereo`, `cho_st`; tests/stdelay_test.c): GLO › DELAY's
MODE (`G_DMODE`, GSID 27): MONO, STEREO, PING.
- **MONO** is 2.2's line, bit for bit: one 65,536-sample int16 line at 44.1 kHz in `dly_buf` (128 KiB).
- **STEREO and PING** use the same 128 KiB as two 32,768-sample lines at half rate (22.05 kHz, 1.49 s each), written
  through HALL's 1-2-1 filter and read interpolated (the repeats lose the highs above about 10 kHz); their loop's
  products round towards 0 (`mulq15z`), so a tail dies to exact 0. PING feeds each line into the other.
- **Stereo sends:** a second sum (`mixsum_t` `e`, the right send) from each track's PAN in `mix_part`, `mix_spread`, the
  lane pans and `smx_render`; MONO's right send is skipped. The stereo wet goes out beside HALL's (`rev_side`).
- **The chorus** (its CHORUS and FLANGER; PHASER stays mono) reads its line twice, the LFO 180° apart, in STEREO
  and PING (`cho_st`).
- **Switching** fades a block and clears the lines over 32 blocks (`dly_switch`, `dly_clear`), as HALL's `rev_switch`.
- **The mono loops keep 2.2's shape;** the stereo work sits in noinline helpers with their own target_budget lines
  (`smx_right`, `dly_mono`, `dly_stereo`, `cho_st`, `perf_pre_st`): stereo branches inside the mono loops had cost
  +20..77 % on its estimate.
- New projects use stereo delay by default.

**FX › DELAY and FX › REVERB** (2.5, the user's 1A; `params.c` `GR_FXDLY`, `GR_FXREV`): after FX's first page, the track's
send on KNOB 1 beside the bus's own on KNOB 2-4 (GLO › DELAY's TIME, FEEDBACK, COLOR; GLO › REVERB's TYPE, SIZE,
DAMP); the graphs as GLO's, scaled by the send. A knob's automation only for the track's own (a pointer into `t->p`):
the buses' values are global. TIME turns in `DTIME_ORDER`, the dotted values in their place.

**STRUM** (2.5, the user's 7B; `voice.c` `sq`, `strum_*`; tests/chord_test.c): SCL › CHORD's KNOB 3 STRUM (OFF, 1-100
ms) and KNOB 4 DIR (DOWN, UP, ALT; dim at OFF), `P_STRUM`, `P_SDIR` before `P_E0` (SIDs 146, 147; `P_COUNT` 148).
`trk_note_on` hands a note to the track's queue (`strum_add`, only inside `events_block`: `sq_in`), `strum_flush` at
its end sorts the chord and spreads it over STRUM (one divide a chord; ALT turns each chord round, from down at
PLAY), `strum_tick` at its start plays what is due. A note-off drops its queued note; `trk_all_off` clears the queue.
POLY only; kept by a sound load. With STRUM on, CHORD's graph draws the notes in time (`graph_strum`).

**KEEP SENDS** (2.5, MENU › CONTROL, OFF by default): bit 5 of the settings' MIDI byte [15][17] (`PREF_KEEP_SENDS`),
read by `params.c` `param_kept` (through `ks_io`, set in `ui.c`; a build without the UI: OFF), the one rule of every
load (PRESETS, a user sound, a song entry's sound, the editor's): ON, CHORUS DELAY REVERB stay the track's, as LEVEL and
PAN. `preset_fill` asks it before writing a preset's sends; DIGITAL's `fm4_load_preset` puts the kept ones back after
`fm4_preset_values` (`fm4_convert.c` comes before `params.c` in the host builds). The editor's MENU id 21.

**One mute**: the black keys 1–6 in GLO, FX and PERFORM are the six tracks' MUTE and do the same in each. A tap (let go within MENU › HOLD) toggles it, latched and saved (MIXER's card, HOME and every map agree): GLO's and FX's at once, PERFORM's at its LAUNCH point (stopped: at once). Held, the track is cut while the key is: FX's and GLO's from the press, PERFORM's once it is a hold (so a tap there cuts nothing). Muted means silent now: a MUTE ramps the track to 0 in 2.9 ms in the mix, as a cut does (`fx.c` `mix_part`), and still refuses new notes; before 2.0 a MUTE only refused new notes and let the sounding ones ring out. FX LATCH latches the effects only. FX's map draws the black keys as GLO's (the speaker, the note, the number; lit while the track sounds), its footer WHITE: EFFECTS, BLACK: MUTE, K1-4: MACROS (latched: WHITE: ON / OFF, BLACK: MUTE, OCT-: ALL OFF).

**One way back**: MOMENTARY's values (LFO held + a knob), the FX layer's macros and PERFORM's throws come back the same way, set once in MENU › CONTROL › RETURN (after STEP PREVIEW; the editor's id 20): SNAP (at once, MOMENTARY's before 2.0), 1 BEAT, 1 BAR (the default, the throws' before 2.0), in a line. What starts it stays: LFO let go (or the menu, a dialog, NAME, a layer), FX let go (a locked FX layer: closed) and the keys pressed with it ((2.0.3, #69) while one is held its effect plays and the FX map shows: the macros stay), a PERFORM knob at rest (120 ms). OCT+ keeps them in all three while held: LFO held, FX held (or a key pressed with it), PERFORM open (OCT+ breathes then). A list's value (a TYPE, a WAVE, MIXER's MUTE) comes back at once, not through the values between; a value something else writes while it comes back (an edit, automation, a load) stays as written. FX's macros used to snap back when FX was let go; FX + OCT- (latched) and the menu still turn them off at once. The footer says it while something would come back (MOMENTARY's page, FX's map, PERFORM's): LET GO: BACK OVER 1 BAR (BACK OVER 1 BEAT, BACK), OCT+: KEEP, side by side. MOMENTARY's values and FX's macros share one list in the main loop (12 values: 8 LFO's, FX's 4); the throws keep their offsets in the audio interrupt, over what sounds (the sheet had them in the list too: there a lock or automation would wipe a throw at its next step), and only take RETURN's time (`thr_beats`, set each pass).

**The FX layer's map** (phase 9): fourteen effects, seven a row, an octave each (F3 .. E4 over F4 .. E5), in 30 px cells; the REPEATs' rate written 8, 16, 32 (the "1/" doesn't fit beside the key's letter). The four new ones, in the white keys after OCT DN (`perform.c`): GATE (the mix chopped on the sixteenths, open their first half; DEPTH how deep), DUB (the dry mix into the delay, its feedback up to 0.94 and its return at MIX's default while held; the echoes ring out after), FLANGE and VINYL (buffer effects: a jet sweep 0.3 .. 6 ms, a bar each way, fed back; a 0.555 Hz wow of ±0.4 %, a 4.5 kHz low-pass and crackle). Their icons, Fukiai's: a pulse, echoes trailing off, a comb, a record.

**QUANTIZE SOLO** (2.1, #74, kovacsarnold's request; `seq.c` `kb_pitch`, `kb_solo`): the white keys play as WHITE (C4 the root, a scale degree a key, CHRD's chords), the black keys single notes of the same scale, five to an octave: C# D# F# G# A# are 0..4, plus (note / 12 − 5) × 5, so C#4 is the root, F#3 G#3 A#3 the three degrees below it, F#5 seven above, and the SMK-37's C#3 D#3 G#5 A#5 carry the run on. One walk for both (`kb_degree`); the black keys an octave above the white ones' is a constant (`SOLO_OCT`, 0: the same octave). A black key is no chord's: it plays its note alone (`key_on`, step entry's `chord_make`); KBD HOLD doesn't hold it (the SMK-37's pedal does, and its release ends it), pressing one doesn't start a new chord, and one down doesn't make a white key join the held chord; with the ARP on it sounds directly (`input_on`, recorded as with the ARP off), its notes and the ARP's kept apart (`midi_local_held`): a note both play ends with the black key, not with the ARP's step or a white key let go (`kb_sol_held`). Each key keeps what it was pressed as (`kb_sol`), so QUANTIZE turned while it is held leaves nothing hanging. SCALE LEDS light the black keys too, the roots brighter. The stored value 5 is appended; firmware before 2.1 clamps it to SEQ+T (`param_fit`): the keys snapped.

**Chord follow** (2.1, SCL > FOLLOW, `follow.c`): three track settings, `P_FOLLOW` (OFF, T1..T6: the track whose chords it follows; never itself, as DUCK's BY), `P_FMODE` (KEY, SCALE, FIT) and `P_FNOTE` (ROOT, LOW, HIGH, LAST), kept by sound loads (`param_kept`), never automated (`motion_param`), stored ids 143..145 (`sid_p`: a parameter after the lane pans takes its P_* + 8). Every track keeps the chord it leads with (`fol_src`): its latest step's notes as they sound (`seq_step` → `fol_step`), or the keys and MIDI notes it holds (`input_on` / `input_off` → `fol_key`: a note with none held starts a new chord; QNT SOLO's black keys are none of it); a muted track leads, a kit doesn't; STOP and a panic clear it. Its root: the note with a fifth above it, then a third, then a flat fifth, a tie to the first from the lowest note up (`fol_root`). A following track's notes move as they start, at the voice (`trk_note_on` → `fol_on`): KEY by the chord's note's distance from its ROOT the nearest way (−5..+6), SCALE by as many steps of its own scale (`fol_shift`, `fol_walk` over SOLO's `kb_degree`), FIT to the chord's nearest note, a tie down. `fol_map` keeps the sounding note of each note played, so a note-off ends exactly it (`fol_off`; 255 while another note of the track sounds it too: FIT's two onto one), a retrigger where the chord has moved ends the old pitch first, and tied notes keep theirs; recording, TAKES and step entry keep the notes as played. The followed tracks tick first (`fol_order`, `events_block`), so on one step the chord comes before the note that follows it. The helpers are not inlined (`fm1_alnk0_irq` 7,997 of 8,441). User presets past 144 parameters are version 6 only: `UP_PUT` stages one directly and passes its pattern over (`up_parse`).
