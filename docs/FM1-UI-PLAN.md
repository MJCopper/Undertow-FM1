# Undertow FM-1 interface review and implementation plan

This is a source review of the FM-1 interface. The designs below are proposals. Screen fit, readability, control feel and playback responsiveness need verification on the device.

## Design rule

Group settings musicians adjust together when they share a useful graphic. Keep separate screens for tasks that need a full grid, list or timeline. Use the four-row ARP editor as the upper limit. A two-row editor should give the rest of the space to the graphic.

### Control conventions

- SELECT moves one row per detent. Beyond a boundary it opens the adjacent visible page in the same family. Enter backwards on the last available row. At either end, stop and flash the existing edge indicator. Retain repeated family-button presses as a shortcut between pages.
- K1–K4 edit the active row. Use the Performance knob colours in physical order, green, yellow, orange and red. Give the active row a bright edge as well as colour. Use white values, visible units and black dividers. A contextual hint must leave the title, track and battery readable.
- ALGORITHM selects the track in normal editors, including while Performance runs in the background. PRESETS auditions sounds. Preserve category selection with either SELECT or ALGORITHM inside the sound browser.
- Keep explicit exceptions for grids, lists, operators and drum lanes. Show the exception where it is used, such as PRESETS STEP. Keep Performance SELECT tempo, HOME SELECT view and the existing held shortcuts.
- Keep GLO + SELECT for tempo. With BPM LOCK off today, SELECT edits tempo on ordinary pages but navigates rows on the existing multi-row editors. Apply the existing row priority to every new multi-row editor. Keep the existing tempo shortcut on ordinary pages during the first rollout. Test a later change to make SELECT navigation universal separately.
- Ordinary parameter changes remain live. Only preview or confirmation screens should show OCT− cancel and OCT+ apply. Preserve keyboard octave controls elsewhere. Do not copy the preset browser's automatic timeout to destructive operations.
- Use a persistent track number for track controls and a MASTER badge for shared settings. On mixed pages mark scope per row, including in the knob hint. Keep Performance's temporary transformations visually distinct from project edits.

## Screen inventory and proposals

Page names come from firmware/src/params.c. Visibility depends on the engine and kit through page_visible in ui.c. Counts below describe named pages within each group, not screens visible simultaneously.

| Area | Finding | Recommended change |
| --- | --- | --- |
| HOME | SELECT cycles views, unlike edit pages. The keyboard is used for normal notes. | Keep both views. Show the view name on change and keep the current track and background Performance indicator visible. |
| ARP | Four rows already work. The title ARP TO SEQUENCER describes only the write workflow. | Use ARP with explicit OFF, LIVE or PREVIEW status alongside the actual mode. Keep the compact pattern, key audition, hold and OCT− reset to OFF. Never imply a preview has already been written. |
| ENV | ENV and ENV 2 are separate pages with the same ADSR controls. ENV 2 is a modulation source. Drum ENV controls the filter. | One two-row editor with both curves, the active one bright. Label rows AMP and MOD, or FILTER on drums. Preserve hidden rows for one-shot and engine-specific envelopes. |
| LFO | LFO 2 contains sync, trigger, polarity and envelope sync for the same LFO. Its name suggests a second oscillator. | One LFO editor with two rows and a waveform. Spell out ENV SYNC. Keep MOD separate for routing. |
| FX | FILTER, FILTER 2 and drum-only FLT MOD split eight controls across three pages. EDIT also has a different FILTER 2. | One track FILTER editor. Rename the SYNTH-specific second filter in EDIT to SYNTH FILTER 2 or FILTER B. Keep DRIVE, SLICER and DUCK distinct. |
| FX and GLO | DELAY and REVERB occur in both families. FX K1 affects one track and K2–4 affect all tracks. Delay mode and insert mix also take over PRESETS. | Retain both access paths to the same bus controls. Keep track sends on FX, clearly mark shared rows, and expose delay mode and insert mix in visible cells. Avoid two independent copies of any value. |
| GLO | MULTI, MB LOW, MB MID and MB HIGH separate three parallel sets of controls from their master settings. | One four-row MULTIBAND editor with crossover and gain reduction feedback. Retain MIXER, CHORUS and GLOBAL. Show six mixer tracks together. |
| EDIT | VOICE and VOICE 2 split eight related settings. Engine-specific EDIT 1 and EDIT 2 vary substantially. | Merge VOICE first. Follow with per-engine row designs only where the controls and graph fit. Keep specialised SYNTH, 303, MODAL, POLY MOD and kit tools. Preserve FM6 OPERATOR, ALL OPS and DX SOUND row navigation. Exclude hidden retired FM operator pages from the visible count. |
| SCL | SCALE, CHORD and FOLLOW form a chain, but affect different things. | Prototype a three-row harmony editor with a keyboard showing input and output notes and the follow source. Retain separate pages if the graph cannot explain FOLLOW. Hide for unsupported engines. |
| SEQ | RETRIG contains only retrigger velocity. PATTERN uses PRESETS for direction. | Merge into PATTERN. Keep NOTES, FEEL, AUTOMATION and SONG as dedicated views with their existing selection and audition controls. |
| SAV and browser | SAV PRESETS still has direct sound stepping, engine selection, favourite marking and filtering. Turning PRESETS there opens the newer preview browser. | Preserve PROJECT first and its six visible slots. Move favourite marking, engine access and filters into the new browser before retiring the old view. Keep user-sound management and pattern management distinct. Use consistent LOAD, SAVE, RENAME, DELETE and confirmation wording, including the selected slot and name. |
| Performance | Single-screen effects and keyboard cues are already efficient. OCT keys are guide controls here. | Keep layout, colour order and live controls. Align guide and header wording with actual routing. Check track focus versus effect targets, mutes and guide exit. |
| Held layers and transport | A physical key can change roles on hold, in a browser, in guides or during a preview. | Preserve tap, hold and latch behaviour. Show active layer and release state consistently. Verify no held control reaches the underlying screen during transitions. |
| Hold HOME | DISPLAY, CONTROL, AUDIO, SYSTEM and MIDI use tab and list navigation. Six MIDI channels lengthen the list. Diagnostics has three pages with little indication of position. | Keep the settings list. Group the six channel rows behind TRACK CHANNELS with all six values visible. Add page numbers and PRESETS hints to Counters, Worst Buffer and Scheduler. Keep calibration, reset, about and name entry as dedicated tasks. |

## First layouts

Each row below maps left to right to K1 through K4. Existing parameter ranges, dependencies, defaults and automation remain intact.

| Editor | Row | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- | --- |
| FILTER | Shape | Type | Cutoff | Resonance | Character |
| | Colour | Drive | Blend | Drum ENV depth | Drum LFO depth |
| PATTERN | Timing | Length | Division | Swing | Gate |
| | Playback | Direction | Retrig velocity | — | — |
| LFO | Wave | Rate | Wave | Phase | Fade |
| | Timing | Sync | Trigger | Polarity | ENV sync |
| ENV | Amp or filter | Attack | Decay | Sustain | Release |
| | Mod | Attack | Decay | Sustain | Release |
| VOICE | Play | Voice | Glide | Glide mode | Priority |
| | Stack | Allocation | Detune | Spread | Stack |
| MULTIBAND | Master | Mix | Low crossover | High crossover | Upward |
| | Low, mid, high, one row each | Amount | Attack | Release | Gain |

On melodic FILTER tracks omit the two drum cells. Use unused panel space for context, such as the current playback direction or retrigger ramp. Inactive knobs must have no effect. Keep existing conditional parameter descriptions, including synced time units.

## Implementation sequence

1. **Establish the baseline.** Capture current screens and control mappings for a melodic synth, one-shot, drum kit, DX kit and FM6. Include LARGE and HINTS settings. Record image size and interrupt budgets. The reviewed 1.5 build has 1,296 bytes of application flash free.
2. **Build one reusable editor using FILTER.** Reuse sheet_t, sheet_of, sheet_rows and select_turn. The current sheet lookup uses graph ID, which several pages share. Use an explicit editor identity and row descriptor for consolidated groups. Resolve value, scope, label, units, enabled state and edit target from the same descriptor. Reuse existing edit paths for automation, MIDI learn, undo, acceleration and dirty state. Preserve the current ARP and specialist handlers.
3. **Validate the interaction before widening it.** Replace the old FILTER entries and drawing branches together. Update active-row signatures, page numbering, saved family positions, graph refresh, hints, quick layers and editor mappings. Preserve parameter IDs and portable project formats. Check the release binary after every group.
4. **Consolidate PATTERN, LFO, ENV, VOICE and MULTIBAND.** Move direction, delay mode and insert mix into visible cells before freeing their PRESETS bindings. Keep their automation and MIDI learn support. Save and clamp row selection across track or engine changes. Return to the same row after leaving the sound browser.
5. **Review shared FX and presets.** Prototype linked bus editors, then close the feature gap between the two browsers. Check user presets, favourite filters, unavailable engines, audition cancellation and edits during playback. Retire old routes only after parity.
6. **Finish the consistency pass.** Review the settings hierarchy, guidance, Performance guides and confirmation dialogs. Update README, quick references and web help together. README currently says 1.4. The Performance guide still describes immediate preset cycling in its table despite describing the preview browser above it.

## Release checks

- Exercise every visible row in both directions, repeated page taps, disabled cells, engine changes, return from modal screens and both BPM LOCK settings. Verify that each knob changes only its advertised parameter and scope.
- Check the full 240 × 240 display with the longest labels, extreme values, negative numbers, percentages and time divisions. Verify the graph, battery, header, lower border and row separators during rapid edits. Include a reduced-colour readability check.
- Test held notes, ARP preview and cancellation, live Performance switching, PLAY tap and hold, MIDI learn, motion recording, undo and project round trips. Include FM6 operator and DX lane selection and the six-slot project list.
- Compare deterministic audio with the same parameter values. Run the host UI, browser, ARP, Performance and project tests, then release build, memory and interrupt budget checks. A UI-only change should use focused representative grooves unless it changes shared playback or persistence code.
- On the FM-1 check display flicker, encoder pickup, rapid changes, button LEDs, USB and headphone audio during a busy groove. Do not reclaim space by shrinking audio buffers, dropping features or changing the storage layout.

## Detailed delivery plan

The following work packages expand the sequence above. They cover the FM-1 front panel. Preserve the SMK-37 controls and the web editor protocol. Version numbering, DSP, scheduler, project storage, knob ranges and voice allocation are outside this redesign. No migration or flash reset is needed.

### 0. Record the baseline and protect compatibility

- Generate a table of reachable screens for each engine from PAGES, page_visible, page_group and sheet_of. Include standard drums, DX kits, melodic and one-shot samples, and user sounds. Record the physical key, page title, available rows, four knob targets, PRESETS role, SELECT role, OCT actions and scope. Include alternate entry from held shortcuts, SHIFT and locks.
- Capture reference frames and parameter snapshots before conversion. Use a representative synth, FM6, sample, standard drum and DX track. Save a project with non-default filter, voice, retrigger, harmony and multiband settings and MIDI mappings for round-trip checks.
- Confirm whether page indexes escape the UI through settings, MIDI remote commands, macros, the screen mirror or editor descriptors. Keep parameter IDs, ranges and protocol identifiers stable. Replace internal positional assumptions with named lookups before deleting entries.
- Record release size, RAM and instruction budgets. Keep the existing release package available separately for comparison. The 1,296 free application bytes are the total available, not an allocation per feature. Host prototypes can coexist with existing screens. Device builds should include one implementation of each screen.
- Finish when the baseline builds, the existing UI and control tests pass and every parameter and shortcut has a destination in the proposed design.

### 1. Shared controls and graphics

**Page model.** Extend the existing sheet mechanism with a compact, read-only description for each ordinary multi-row editor. Give each editor a stable identity independent of its graph. A row describes visibility, label, scope and up to four parameter targets. A cell can be a track parameter, engine parameter, master parameter or inactive. Keep specialised callbacks for ARP, drum lanes, FM6 and dynamic modulation routes. Avoid a separate copy of musical values in the UI.

**Binding.** Resolve the active cell once through the existing descriptor and edit machinery. Both drawing and editing must use its resolved parameter, units, enabled state and scope. Run the same parameter fitting, acceleration, motion capture, MIDI learn, undo, engine callbacks and redraw invalidation as before. Inactive cells must consume their detent without falling through. Preserve controls whose values remain useful even while an effect is bypassed.

**Navigation.** Store a row per logical editor in volatile UI state. Re-enter a family on its last visible page and row, except SAV which opens PROJECT. Repeated family presses advance a page and wrap. SELECT moves through visible rows and then pages without wrapping. From the next page, entering backwards selects the final visible row. Preserve the current row on track change where possible. Otherwise choose the nearest valid row, then a valid page, then HOME. Skip hidden rows in page counts and prevent empty row loops. A browser or dialog returns focus to the same editor. Never carry an encoder event through a transition.

**Routing.** Check modal dialogs and naming first, then the browser, held layers and guides, then the page. Preserve transport and key audition where currently allowed. Use the existing control snapshot and consumption mask. Update control dispatch, header hints, footer hints and the SHIFT map together. In particular review presets_turn, select_turn, control_page_turns, sheet_rows and the PRESETS labels in ui_layer.c. Retain GLO + SELECT tempo, even inside a row editor. Keep the user's BPM LOCK preference for ordinary pages. Show the active SELECT role in the hint when it differs.

**Rendering.** Start from the existing ARP grid and extract reusable panel, text fitting and selection drawing. Layout target on the 240 × 240 screen follows.

| Area | Initial pixel budget |
| --- | --- |
| Header | y 0–23, track or MASTER, title, battery, transient hint |
| Grid | y 24 onward, 4 columns with 4 px outer margins, 2 px gutters and 36 px per row including divider |
| Graph | Remaining space through y 219, approximately 124, 88 or 52 px for two, three or four rows |
| Footer | y 220–239, position and context-specific controls |

Treat these as prototype dimensions. Measure the actual font bounds, including descenders and signs, under LARGE. Fit labels with reviewed abbreviations before reducing text size. Preserve the entire value and unit. Align dividers to the same pixels on every redraw. Handle rows crossing the 120-pixel drawing boundary and redraw both halves from one consistent view. Reuse drawing buffers. No new full-screen framebuffer. Invalidate affected rows and the graphic on value changes, modulation, playback, row changes, track changes and incoming MIDI. Keep bright values legible without relying on hue alone. Respect HINTS off and retain essential scope and selection indicators.

**First acceptance gate.** Implement FILTER end to end before converting more pages. Compare every control to the baseline with MIDI learn and automation active. Confirm the graph, track changes, reverse navigation and a round trip through the preset browser on device. Measure image size, redraw load and audio deadlines. Fix the common implementation here before propagating it.

### 2. Convert the seven groups

Use the first-layout table above and the harmony rows below. Replace the old page definitions, graph-specific assumptions, navigation counts and obsolete hints in the same change for each group. Keep the previous page until its last unique function is represented. The target is 18 definitions consolidated into seven, a reduction of 11 across the catalogue. The number visible on any track varies.

| Order | Group | Graphic and specific checks |
| --- | --- | --- |
| 1 | FX → FILTER | Use the existing filter response with a cutoff marker. Resolve Character through track_desc for each type. Drive and Blend remain on K1/K2 of row two. K3/K4 on that row are drum-only depths. Verify standard drum, DX and melodic tracks. Keep the existing MOD routes linked to the same values. |
| 2 | SEQ → PATTERN | Keep the pattern strip and current position. Show direction and a retrigger velocity ramp. Keep the two unused cells informational. Verify division, length, swing, gate, reverse and random directions, retrigger playback, motion and the held SEQ shortcut. Preserve per-step ratchet settings. |
| 3 | LFO → LFO | Show the waveform with phase and fade. Show effective rate or division when synced. Explicitly label ENV SYNC. Keep MOD as a separate routing editor with fixed and user routes. Verify modulation state survives page changes. |
| 4 | ENV → ENVELOPE | Draw the two existing envelope shapes with the selected curve emphasized. Keep ADSR knob positions identical. Show time or note units according to sync. Verify drum filter ENV, one-shot visibility and engines with dedicated envelopes. |
| 5 | EDIT → VOICE | Show voice mode and stack spacing using current parameter values. Distinguish available settings from settings that are inactive in the current mode. Preserve allocation, priority and unison behaviour. Check held notes through edits. |
| 6 | GLO → MULTIBAND | Display Master, Low, Mid and High with explicit band identity on every row. Show actual crossover positions. Use existing gain-reduction data if readable safely. Otherwise draw static band settings and label them as settings. Do not create audio-thread work just for the display. Test low/high ordering and all 16 controls. |
| 7 | SCL → HARMONY | Row one edits Root, Scale, Quantize and Transpose. Row two edits Chord, Voicing, Strum and Direction. Row three edits Follow source, Mode and Note. Use the final cell for source status. Show input and resulting notes on a compact keyboard, and identify the source track on FOLLOW. Preserve chord-key entry, follow-chain rules, transposition and unsupported-track exclusions. Switch the graphic with the row if showing everything together is too dense. |

### 3. FX, GLO and engine editing

- Keep FX overview as a fast four-knob page for Drive, Chorus, Delay and Reverb. Retain the existing single-page Drive, Slicer and Duck controls. Keep GLO opening MIXER first on initial use and remembering its previous page thereafter.
- Use one definition for each shared bus. FX entry adds a track Send row with a clear T1–T6 badge. GLO entry opens the master controls directly. Present master Delay Time, Feedback, Colour and Mix in one row and Mode in a second. Present master Reverb Type, Size and Damping in one row. Keep Chorus Rate, Depth, Mode and Feedback together. Preserve all original access to master settings. Give track sends and global settings distinct labels even when hints are disabled.
- INSERT keeps Type and its three type-dependent controls together. Put Mix on a second row with transfer-curve or modulation feedback. Preserve MIX motion recording and MIDI learn. Remove PRESETS overrides for Direction, Delay Mode and Insert Mix only when their visible replacements work. Verify the normal and held-layer routes separately.
- Rename the second SYNTH filter to FILTER B. For each engine, compare EDIT 1 and EDIT 2 parameter names and graphs. Combine them only when their eight controls can share space without losing engine-specific feedback. Record each decision. Preserve 303, MODAL, POLY MOD, dedicated kit tools, FM6 operators and ALL OPS. Apply shared styling to these views without changing their operator or lane picker.
- On HOME, MIXER, DRUM LANES, LANE MIX, NOTES, FEEL, AUTOMATION and SONG retain native graphics and actions. Align the title, selected track, temporary Performance indicator, scopes, units, empty states and encoder help. Check that the selected drum lane and drum-grid cursor survive a page round trip.

### 4. Preset selection and SAV

1. Inventory the actions in GR_BROWSE and map each to the two-column browser. PRESETS and K1 step through sounds, SELECT and ALGORITHM select categories. K2 filters by engine with an ALL option, K3 marks or unmarks the highlighted favourite and K4 selects the legacy list filter. Reconcile category and filter choices into a single visible result set. Make the active filter and empty-state escape obvious. Keep the old engine selection capability by previewing a valid sound when changing engine.
2. Preview sound changes on the original track. OCT+ or three seconds after the last browsing movement commits a valid candidate. OCT− restores the original. Favourite editing is an explicit library action. It must not accidentally commit an audition. Suspend automatic commit while editing favourites or filters until a new preview is selected or explicitly accepted. Keep user sounds, engine eligibility and original favourite IDs intact.
3. Test empty USER and FAVOURITE categories, removal of the last favourite, track restrictions, user sound replacement, physical and MIDI notes during audition, changes during playback and cancellation from each surrounding page. Preserve existing confirmation, undo, user-patch and track-specific kit behaviour.
4. Once coverage is complete, retire SAV → PRESETS. Keep PROJECT, USER SOUNDS and PATTERNS. Preserve access from SAV via a labelled sound-browser action if a player needs it without turning PRESETS away from a slot list. Do not displace NAME, LOAD, NEW, SAVE or DELETE. Keep six visible project slots and all 20 accessible. Use the selected item name and slot in overwrite and delete confirmations. Require explicit confirmation for destructive actions.
5. Remove obsolete browser renderers, duplicate shortcuts and help only after verifying the replacement paths. Do not remove user sound storage, compatibility flags or editor commands.

### 5. Settings, guides and special modes

- **Settings.** Keep ALGORITHM or SELECT for tabs, PRESETS for rows and OCT or K1–K4 for values. Replace the six inline MIDI channel entries on the device with TRACK CHANNELS. OCT+ opens a six-row view. PRESETS selects a track, K1–K4 change its channel and OCT− returns. Keep the six existing menu IDs, settings and individual web controls. Reuse menu_put so channel validation and saving remain consistent. Keep calibration, reset and about actions separate.
- **Diagnostics.** Display 1/3, 2/3 or 3/3 and a PRESETS navigation hint on all three views. Preserve OCT+ counter reset, OCT− back, signed bias, track assignments and calibration. Show the correct page count on configurations without scheduler data.
- **ARP.** Keep four rows, the graph and existing key controls. Derive OFF, LIVE and PREVIEW from actual state, including active live mode away from the page. Show a temporary APPLIED confirmation only on successful write. Preserve original-sequence muting during preview and OCT− cancellation to OFF. Test HOLD, rate, gate, reroll, mutation, manual audition and leaving and returning during playback.
- **Performance.** Retain the existing layout, keyboard lighting, guides, cue combinations, tempo and mute fades. Align wording between the header, guide pages and normal screens. Enter FX, GLO, EDIT, SAV or SEQ during playback and return without an intermediate screen, stale button LED, unintended note, changed target or transport interruption. Keep track selection separate from variation targeting.
- **Dialogs, naming and layers.** Use the same confirmation order, editing focus and return destination across project, sound, pattern and settings operations. Keep explanatory text for stop-required or disabled actions. Verify cancellation after a browser, held shortcut or guide. Check the physical LEDs and display against the same owner.

### 6. Verification and handover

| Test layer | Required result |
| --- | --- |
| Host navigation | Enumerate both directions on all visible rows for each engine. Test large detent bursts, repeated family presses, row memory, empty categories, unsupported pages, simultaneous inputs, modal entry and exit, and no event leakage. |
| Parameter equivalence | For every moved cell test minimum, midpoint and maximum. Compare resulting track, global, automation and learn state with the old route. Verify hidden and unused cells perform no writes. Test project, user preset, editor and backup round trips. |
| Rendering | Generate before/after screenshots of every converted row, including long values, conditional controls, low battery, background Performance, LARGE and hints off. Check clipping, separators, dirty redraw versus full redraw and graph updates during playback. Review intentional differences before updating reference images. |
| Audio and timing | Compare identical workloads and PCM at equivalent settings. Run focused playback tests with Neon Tides, drums/DX and an FM6 scene. Check busy transitions, USB recording and headphone playback on hardware. Compare peak time, late halves, voice shedding and USB counters against the baseline. |
| Packaging | Run the standard host suite, release build, memory report, target instruction budget, web bundle checks and branding checks. Verify SMK-37 paths still compile. Do not relax safety margins to fit the UI. |
| Documentation | Update the README version and workflows, quick references in both languages, Performance guides, web hints and screenshots. Provide a short old-to-new control map for changed PRESETS roles, filtering, project access and MIDI channels. |

Keep each conversion independently reviewable and reversible. If a build exceeds its budget, first remove unreachable renderers, share text and drawing code and simplify ornamental graphics. Preserve scope labels, graph readability and access to every setting. If a combined screen remains unreadable, retain the specialised view and document the exception before moving on.

**Definition of done.** Every baseline action has a tested destination. Every multi-row editor uses the same navigation and knob colours. No edit silently changes its track or master scope. All release checks pass, device-only results are recorded separately, and the control guide matches the shipped interface.
