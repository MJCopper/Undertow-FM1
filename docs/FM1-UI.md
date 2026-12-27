# Undertow 1.5 panel guide

Turn **SELECT** to move the white edge to another row. Green, yellow, orange and red correspond to K1 through K4. A dim value has no current effect, but you can prepare it for later. A blank cell has no control. Tap the family button to advance a whole page. Turn SELECT backwards to enter the preceding page at its last row.

Hold **GLO** and turn SELECT for tempo. With BPM LOCK off, SELECT also controls tempo on HOME and ordinary single-row parameter pages. HOME shows six numbered tracks with preset names. The coloured frame marks the selected track. Filled notes show hits, horizontal lines show ties and a shaded column follows playback on each track. Muted notes appear as dim outlines. The footer shows the selected preset and engine. In Performance, SELECT adjusts tempo and ALGORITHM changes the focused track. Press PLAY to return to a running Performance after editing.

## The four reference screens

| Screen | Convention used across the UI |
| --- | --- |
| ARP | Compact setting cells, a white edge on the active row, and a preview graphic below the controls. |
| SCL | Related settings grouped into rows with a graphic that follows the focused row. |
| ENV | Knob colors identify settings. Values and units sit together, and the graph follows the envelope. |
| Generative Performance | Track colors identify lanes. Knob colors identify effects. The shaded playback column shows where the groove is playing. |

![ARP preview](img/panel/arp_step.png) ![SCL chord editor](img/panel/chord.png)

![ENV graph](img/panel/env.png) ![Performance rhythm](img/panel/performance_rhythm.png)

In the standard display, knob settings use ARP’s 56 × 23 pixel cells. The control just turned gets a colored right edge. Performance puts all four settings on one row, leaving six taller track lanes above them. Turning a Performance knob briefly shows its full label above the row.

The **LARGE** accessibility setting retains its larger readouts on applicable pages.

The white edge also marks focus in lists, the preset browser, and the FM6 and PULSE editors. A dim value indicates reduced availability or an inactive setting. Use the footer for navigation and the header for page status and short hints.

Some screens need a layout of their own. Performance keeps the cue, bar, and elapsed time visible, and SELECT adjusts tempo there. Diagnostics use a read-only list, naming shows the current character, and destructive confirmations keep the two OCT actions visible. Sequencer and pattern-pool grids use cell outlines so the focused step or slot stays distinct from playback.

## Where controls moved

| Control | Location |
| --- | --- |
| Envelope 2 | ENV, second row. Drums use the filter envelope. |
| LFO sync, trigger, polarity and ENV sync | LFO, second row. MOD still edits routes. |
| Filter drive and blend | FX → FILTER, second row. Drum modulation depths use K3 and K4. The second SYNTH filter is EDIT → FILTER B. |
| Insert mix | FX → INSERT, second row K1 |
| Delay and reverb sends | FX → DELAY or REVERB, first row K1 for this track. MASTER rows change the same settings as GLO for all tracks. |
| Delay mode | FX → DELAY, last row K1. On GLO → BUS FX, turn SELECT from Delay Time to Delay Mode. |
| Shared effects | GLO → BUS FX. SELECT moves through Delay Time, Delay Mode, Reverb and Chorus. |
| Step editing | SEQ → STEP. SELECT moves between note or drum-hit controls and Chance, Ratchet, Nudge and Type. Both rows use the same selection and graph. |
| Drum lanes | EDIT → KIT LANES. SELECT switches between Sound and Mix. K1 picks the lane for both. DRUM-X has a separate SOUND editor and uses the Mix row. |
| FM6 editing | EDIT → OPERATOR or ALL OPS. SELECT scrolls the settings rows, PRESETS picks the operator. The OP ENV page shows the envelope rates for all six operators and two rows of output levels. Edit the individual envelope rates and levels together under OPERATOR. |
| Voice allocation, detune, spread and stack | EDIT → VOICE, second row |
| Scale, chord and follow | SCL, rows 1–3. The graphic follows the selected row. |
| Direction and retrigger velocity | SEQ → PATTERN, second row K1 and K2. The small bars show the velocity ramp. |
| Multiband compressor | GLO → MULTI. Set mix and crossovers first, then adjust LOW, MID and HIGH. |

![Drum filter](img/panel/filter_drum.png) ![Track send and shared delay](img/panel/fx_delay.png) ![Insert mix](img/panel/insert_filter.png)

![LFO timing](img/panel/lfo_2.png) ![Voice allocation](img/panel/voice_2.png)

![Pattern playback](img/panel/pattern_playback.png) ![Multiband](img/panel/multi.png)

## Audition and save

Turn **PRESETS** to open the browser. Choose a category with SELECT or ALGORITHM. Turn PRESETS or K1 to audition. Release OCT− to cancel or OCT+ to accept. Holding either OCT button defers auto-accept. Pressing both cancels the button gesture. Otherwise the sound auto-accepts after three seconds of inactivity.

- K2 filters by engine. K3 clockwise marks a favourite and anticlockwise removes it. K4 filters by list. These controls pause automatic acceptance. Set K2 and K4 to ALL if the list is empty.
- SAV opens PROJECT. Tap again for USER SOUNDS, then PATTERNS. PRESETS moves through slots. Hold HOME and turn PRESETS to browse sounds without moving the slot. Destructive actions require confirmation.
- PRESETS moves the step on NOTES and FEEL, selects the entry on SONG, and selects the FM6 operator or the drum sound in a PULSE kit.

## SYNTH editing

On a SYNTH track, tap **EDIT** for seven settings rows on one screen. **SELECT** moves through the two oscillator rows, sub oscillator and modulation, ACID, MODAL, POLY MOD, and FILTER B. The white edge shows which row K1–K4 edit. Tap EDIT again to go to VOICE, or turn SELECT past the last row.

## PULSE drum kits

On a DRUM track, turn **PRESETS** and choose **PULSE CURRENT** to keep your lane edits or **PULSE RESET** to reload the factory kit. You can also choose **PULSE** or **PULSE+** with the drum track’s **KIT** control. Use **EDIT → SOUND** to shape each lane's A and B settings. **MORPH** blends the two, and **LANE MIX** sets each lane's level and pan.

Older Undertow builds display these kits as **DX** and **DX+**. Existing project and preset files use the same kit values. Each track saves its own edited kit with the project.

## ARP and settings

ARP shows OFF, LIVE or PREVIEW. Use SELECT to pick a row. Turn REROLL or change RATE, OCTAVE or the whole phrase’s TRANSPOSE to generate a new preview. Each reroll applies the mutation percentage set by AMOUNT. Set it to zero for a clean reroll. Turn MUTATE to vary the current preview or set EVOLVE to automate it every 1–16 bars. Hold one of the four rightmost black keys to store a temporary phrase and tap to recall it. Yellow text shows when queued changes take effect. Leave ARP to edit the sound while the phrase plays. Return to ARP and press OCT+ to write the phrase with its timing or OCT− to cancel and turn ARP off.

Hold **HOME** and release to open settings. Under MIDI choose TRACK CHANNELS with PRESETS and open it with OCT+. PRESETS selects T1–T6. Any of K1–K4 adjusts its channel. OCT− returns. In Diagnostics, PRESETS changes page, OCT+ resets the counters and OCT− returns.

![Browser](img/panel/presets.png) ![Track channels](img/panel/menu_midi_scroll.png)
