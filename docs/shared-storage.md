# FM-1 project-owned pattern storage

The FM-1 retains **20 project slots (A–T)** and an independent autosave. Each project now owns its **64 local pattern slots**. The six tracks share those slots within that project. Editing, clearing or importing a pattern in one project does not alter another saved project. Loading a project restores its saved snapshot; SAVE commits changes to the selected slot.

The fifteen six-track Performance grooves use **90 distinct pattern records** and have been tested together in one simulated device, including cold boot, loading, Performance playback and independent exports. There is no longer a device-wide limit of 64 patterns across all projects.

## Capacity and layout

Patterns are immutable records underneath the project-local banks. Identical data can share a physical record; an edit writes a new record and changes only the active project's local reference. Flash is finite: **192 one-kilobyte physical records** are available, with an erased four-record sector reserved for safe cleanup. Up to 188 different records can be retained at once, depending on active edits, saved projects and the autosave. Twenty typical six-pattern projects fit; twenty completely different 64-pattern projects do not.

| Range | Purpose | Size |
| --- | --- | --- |
| 0x97000–0x9EFFF | Projects A–D, original A/B metadata pairs | 32 KiB |
| 0x9F000 | User FM6 patches, copy A | 4 KiB |
| 0xA0000–0xBBFFF | Immutable pattern records in reclaimed Practice space | 112 KiB |
| 0xBC000–0xDBFFF | Projects E–T, original A/B metadata pairs | 128 KiB |
| 0xDC000–0xDFFFF | User sound banks | 16 KiB |
| 0xE7000–0xE8FFF and 0xEA000–0xFBFFF | Pattern records in the former shared bank | 80 KiB |

Application, loader staging, calibration, settings, FM6 patches and project metadata boundaries are preserved. Practice still has only its 36 built-in songs, embedded in the application. Removed samples and uploaded lessons are not restored. The SMK-37 keeps its independent four-slot storage implementation.

## Save and interruption behaviour

The existing SKF5 payload stores a private pattern-key map in previously unused padding. Public sound parameters and the portable sound fingerprint are unchanged. Record payloads are checksummed and programmed before their final commit headers. Project metadata still uses its original atomic A/B pair; only a fully written snapshot becomes the saved project.

Cleanup copies live immutable records into the reserved sector before erasing their previous sector. Keys remain stable, so no project metadata needs rewriting during cleanup. Allocation rotates through sectors. Full storage or failed programming returns an error without replacing the saved project. The active bank, in-flight transfers, saved slots and autosave all pin their records. Unreferenced records can be reclaimed on a later write.

The autosave includes the active local pattern map, including unused patterns in that bank. Changing an unused bank pattern marks the project dirty. Performance overlays never change this map or the source records.

## Upgrade reset

This firmware deliberately does not migrate device project storage. On the first boot from an earlier project-bank format, it clears all twenty project slots, the pattern record store and autosave, then starts with an empty project bank. Device settings and user sound presets are preserved. A durable reset marker lets an interrupted clear resume; the marker is erased last. Subsequent boots preserve projects saved with the new bank format. Reimport portable project files after installing.

Old complete-device backups contain the old private pattern-bank format and will trigger this reset; use portable project files to repopulate the device. Hardware boot and power-cut testing remain outstanding.

## Web utility and files

Use the current bundled web utility with this firmware. Project import stages a separate local bank and commits the destination project last; the current music and other saved slots remain unchanged. Saved-project export reads that project's bank rather than the active project's bank. Optional `pool` IDs in portable JSON preserve unused owned patterns and their local numbers. Device-private keys are removed from portable files. Existing musical project files still import.

Command 90 retains its sound/layout compatibility bytes and adds a local-storage capability byte to BEGIN. Operation 9 starts an isolated destination bank. Older firmware remains supported by the utility's previous shared-bank import path.

Complete backups add whitelisted archive objects **45–92**, carrying the immutable record store without exposing flash addresses. Those records restore before project metadata; live music restores last. Existing IDs remain stable, including E–J at 10–15, K–T at 35–44 and empty retired sample IDs 32–34. Backups made by this firmware remain restorable; earlier private bank formats are cleared rather than migrated. Complete restores commit objects individually and can be partial after disconnection; keep the source archive until verification.

## Verification

`tests/project_owned_test.c` covers interrupted upgrade reset, settings/preset preservation, edit isolation, repeated allocation, fragmented live-record relocation, torn writes, capacity exhaustion, all twenty slots and a complete-backup round trip onto blank flash. With the generated fixtures, it also imports all fifteen actual grooves into one device, reboots, loads and plays every project, and verifies exports against their original pattern checksums. `tools/review_performance_grooves.mjs` runs that library test before rendering all fifteen through the eight- and sixteen-voice Performance paths and maximum-macro stress cases.
