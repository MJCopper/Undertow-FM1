# Firmware architecture

Undertow builds the application as one C translation unit. The FM-1 and SMK-37 share instrument code. Each board has a separate hardware configuration and package identity. The updater has its own image, linker script and entry point. The application linker script fixes the flash, ordinary RAM, buffer pool and executable RAM regions.

## Ownership

| Layer | Module entry points | Responsibility |
|---|---|---|
| Hardware | `firmware/hal/`, startup assembly | Registers, interrupt entry, DMA, timers, flash access and board wiring. |
| Platform | `storage.c`, `storage_hw.c`, `usb.c`, `lcd.c`, `gfx.c` | Flash records and journals, peripheral endpoints, LCD transfer and drawing primitives. Storage tests substitute the NOR read, erase and program operations. |
| Instrument | `engine_catalog.c`, `engines.c`, `voice.c`, `fx.c`, `seq.c`, `arp_pattern.c`, `step_edit.c` | Selectable engines and their stable IDs, voices, mixing, timed events and note/pattern transformations. |
| Application | `preset_sound.c`, `sound_change.c`, `sound_audition.c`, `undo_history.c`, `arrangement.c`, `project*.c`, `bank.c` | Patch changes, reversible auditions, undo, arrangement management, project encoding and project operations. |
| Interfaces | `ui_pages.c`, `ui_controls.c`, `ui_control_dispatch.c`, `ui_leds.c`, `ui_project_actions.c`, `editor*.c`, `smk_ui.c` | Page definitions, gesture ownership, panel feedback, protocol parsing and replies. |
| Composition | `undertow.c`, `main.c`, `firmware/loader/` | Include order, target selection, startup, foreground scheduling and loader composition. |

The complete source ownership map lives in `tools/check_layers.py`. Some subsystems span layers. For example, `transport_request.h` defines the transport command, `transport_block.c` consumes it in the audio interrupt, and `transport_control.c` provides foreground operations that briefly exclude the interrupt.

## Execution contexts

| Operation | Writer and reader | Timing contract |
|---|---|---|
| Transport request | Panel, editor or arrangement action publishes one command. The primary audio interrupt consumes it. | A pending command can be superseded. The interrupt applies it between render blocks. Foreground synchronous stop takes the interrupt guard. |
| Sound preview | The foreground audition module owns one snapshot, including kit and FM6 data. The browser owns its cursor, timeout, key audition and page context. | Prepare flash-backed data before acquiring the motion guard. Recheck the track revision. Restore momentary changes before capturing the original sound. Capture, restore and apply run under the same guard. |
| Project operation | Foreground code owns the wire buffer, decoded scratch and selected slot. The interface translates `project_result_t` to visible feedback. | Validate input before installation. Stop playback for saves, and exclude the audio interrupt when replacing live track state. An unsuccessful write leaves the destination uncommitted. |
| Web project transfer | The command handler owns framing, byte offsets, timeout and replies. Project transfer operations validate records and publish them. | One transfer owns the shared scratch. Timeout, USB reset and explicit close release the transfer and temporary pattern map. |
| Performance | The foreground changes cue requests and effect settings. The sequencer owns note decisions. Each rendering core advances the DSP state of its assigned tracks. The primary mix handles the shared tail. | No flash I/O, allocation or foreground wait in the audio path. Pan/spread side buffers start at the same ramp position as their mono track. |
| Input and feedback | The foreground input pass consumes physical encoders. Draw and LED code read the resulting state. | One read per role per pass. Calibration reads raw encoders before the logical mapping is known. Drawing must never consume an encoder detent. |

## Extending the firmware

- **Page or knob.** Add the page description to `ui_pages.c`, route the input through the existing control owner, and invoke the relevant action. Keep rendering and LED feedback read-only. Test same-frame overlay entry, release and return to the underlying page.
- **Engine or preset.** Use the engine descriptor and catalog. Preserve stored engine and preset IDs. Route actual sound changes through the shared preset operations. Test a repeated note, a chord, release, audition cancellation and undo.
- **Performance effect.** Define its settings and timing, then put note decisions in the sequencer path or continuous processing in the per-track audio path. Expose the result to the graphical lane. Test neutral output, target selection, fade continuity and worst-buffer timing.
- **Storage or editor operation.** Keep byte encoding in the codec and flash records in storage. Return a domain outcome and translate it at the panel or protocol boundary. Exercise full flash, interrupted writes and invalid input before testing the successful path.

## Enforcement and verification

The release builder and host suite run `python3 tools/check_layers.py`. It checks file ownership, local include direction, identifiable calls to higher layers, direct access to the transport mailbox and audition snapshot, and raw encoder access. The symbol check analyzes C source; it cannot prove the target of every macro or indirect call. `tools/layer_exceptions.txt` lists the specific legacy calls that remain, including bank feedback, persistence messages, board fault and update callbacks, and sample import. Each exception names the caller file and symbol. Introducing a different call or retaining a stale exception fails the check.

Run `tests/run_tests.sh` after building the target. Use `EXTENDED=1` for screenshot comparisons and sanitizer workloads. The build also checks section limits, register access and RAM-only code paths. When extracting foreground functions, update `tools/size_fns.py` to retain the existing optimization policy. Compare the rendered PCM hashes from `tests/ram_audio_profile.c` and the Neon Tides workload before and after changes to audio code.

On an FM-1, compare the same project, presets, cue settings and loop count. Record worst-buffer time, late halves, voices shed, USB underruns and overruns, and each core’s peak. Run both the headphone and USB outputs. Include preset preview and undo during playback, leaving Performance to edit a track, returning to Performance, saving, loading and rebooting. The host tests do not measure DAC or USB timing on the device.
