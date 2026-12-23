# Undertow shared flash

**Pre-release storage layout:** the FM-1 UTS7 layout has not yet been validated by installing and power-cut testing on hardware. Back up or export projects before installing; first boot clears Undertow-owned writable storage.

The FM-1 release build disables user-sample upload, playback and restore. Built-in SAMPLE and GRAIN sources remain available. The former 16 KiB user-sample bank is reclaimed for 4 more pattern-store sectors, increasing the immutable pattern store from 58 to 62 sectors. The FM-1 keeps 20 project slots (A–T), an autosave and 64 local pattern IDs per project. Each sector has eight 512-byte units, including one sector reserved for safe cleanup. Compact records use one unit and dense records use two, for a theoretical maximum of 488 compact or 244 dense retained records. Fragmentation and a mixture of record sizes can reduce usable capacity. Identical patterns can share immutable records; editing a project does not change another project's saved patterns.

The 20 project roots and autosave share a 26-sector journal. Each save writes a new sector and commits its header last; the previous valid root remains available during the write. Identical stored objects are not rewritten. Pattern deduplication filters candidates by their stored checksum and then compares the full record. Cleanup discovers roots in one journal scan and validates each selected payload, falling back to an older valid root if needed.

The previous fixed layout had 192 pattern records (188 after the four-record cleanup reserve). Internal pattern keys are now nine bits, with 511 nonzero values; portable projects do not contain device-local keys.

On an empty journal, cleanup root discovery reads 26 headers. Actual boot and save times require device measurement.

`node tools/storage_pattern_probe.mjs` measures the pattern codec against the bundled portable projects. In the current 20-project collection, its 128 distinct 888-byte records encode to 207–458 bytes, with a 243-byte median; all fit in one unit. Dense records fall back to two units. Results are not a capacity guarantee.

The host `tests/descdump.c` reports that all 192 FMINI factory presets have no optional overrides; all 127 SYNTH presets have three or four. Optional overrides now live separately from the fixed preset records. The target FMINI and SYNTH tables decreased from 6,144 to 5,376 bytes and from 4,064 to 3,556 bytes respectively; separate override data offsets some of that saving. The project compatibility signature still hashes the original four-entry representation. FMINI's engine table keeps only the 192 selectable patches and packs their used fields into 16 bytes each, down from 200 patches with a 32-byte stride; the retained data and rendered audio are checked against the original.

The FM-1 release keeps a 448-byte catalogue of 32 names, engines and categories, a single 192-byte sound and its one-byte slot index. Browsing the catalogue requires no flash reads. The foreground loads the selected sound before applying it. Backup reconstructs the original 3,080-byte banks in transfer scratch memory. FM6 patches are now read from their atomic user-sound journal records on demand rather than mirrored in a 3,728-byte pool cache. Reads use the bounded storage path from main-loop preset/project code, not the audio renderer; the separate SMK-37 cache remains unchanged. Pattern staging uses another 888 pool bytes. Pattern writes reuse the main-loop pack buffer only when their input is the pattern-work buffer; pending-pattern flushes retain their own input so they cannot overwrite another in-progress pattern.

The UTS7 layout stores user sounds and their optional FM6 patches in atomic journal records. The journal uses the six former sound sectors as 48 fixed 512-byte units, with up to 32 live records and a cleanup reserve. In one host workload, 3,000 edits caused 379 sector erases. Firmware and standalone tests cover interrupted writes and recovery.

Scratch sharing must account for two existing aliases: portable sound imports keep the incoming record in `proj_wire_u.raw` through the sound write, and `st_save` calls `st_current`, which overwrites `st_buf` before copying its input. Neither buffer is a generally safe temporary source for an overlapping operation.

After an uncertain pattern write, a successful flash rescan preserves the active and in-progress transfer maps; a failed rescan keeps those maps and blocks further writes.

The FM-1 application includes the former 16 KiB user-sample bank. Its payload capacity is 597,948 bytes (`0x91FBC`); the physical end, package region table, plaintext window and update loader agree on `0x97000`.

| Range | Purpose | Size |
| --- | --- | --- |
| 0x04000–0x96FFF | Encrypted application and metadata | 588 KiB |
| 0x97000–0x9EFFF | Shared project/autosave root journal | 32 KiB |
| 0x9F000 | User-sound journal | 4 KiB |
| 0xA0000–0xBBFFF | Immutable pattern records | 112 KiB |
| 0xBC000–0xCCFFF | Shared project/autosave root journal | 68 KiB |
| 0xCD000–0xD7FFF | Immutable pattern records | 44 KiB |
| 0xD8000–0xDBFFF | Immutable pattern records (four reclaimed sectors) | 16 KiB |
| 0xDC000–0xDFFFF | User-sound journal | 16 KiB |
| 0xE0000–0xE4FFF | Update loader staging | 20 KiB |
| 0xE5000 | Shared project/autosave root journal | 4 KiB |
| 0xE6000–0xE7FFF | Reserved stock updater staging | 8 KiB |
| 0xE8000 and 0xEA000–0xFBFFF | Remaining pattern records | 76 KiB |
| 0xFC000–0xFDFFF | Settings copies | 8 KiB |
| 0xFE000 | User-sound journal | 4 KiB |

The flash head, calibration/pairing sector at 0xE9000 and key-MAC sector at 0xFF000 remain protected. SMK-37 uses its separate layout.

The stock updater's staging at 0xE6000–0xE7FFF is excluded from Undertow storage. Export projects before changing firmware; other stock-firmware behavior has not been verified on hardware.

## User samples

FM-1 user-sample upload, playback and restore are disabled in the release build; backup object 32 is empty and non-empty user-sample dependencies are rejected. Built-in SAMPLE and GRAIN sources remain available. SMK-37 retains its separate user-sample layout.

On builds with user samples enabled, backup object 32 holds USR1. Objects 33–34 remain empty.

## Installation and reset

Export portable projects before installing. **The UTS7 layout resets all Undertow-owned writable storage**, including projects, sounds and settings, on first boot. Older complete archives without user samples are accepted by the current web editor, which supplies the four newly added empty pattern-sector objects. An older archive containing user samples is rejected before writes; use portable project files for musical data. The previous firmware rejects the larger package through its in-app updater; use M-Flasher for the first installation. **The former USR1 bank is overwritten by the application.** Subsequent updates use the expanded layout's updater. The installer and physical-device behavior have not been verified on hardware.

Complete restore uses a 1,024-byte RAM map to associate archive keys with device keys. It reuses byte-identical patterns and allocates new records for other patterns. Cleanup protects every mapped record until completion or cancellation. If the old and incoming patterns cannot fit together, restore reports an error before replacing project roots. This preserves the prior committed project references if a pattern-sector restore is interrupted. Other backup objects commit independently, so a failed or interrupted whole-device restore can still leave a partial mix of old and new objects; it is not an all-device atomic rollback. Keep an independent backup and portable project exports.

The browser checks archive checksums, settings and sound-bank headers, pattern-sector structure, project-root headers and checksums, and project pattern references before sending restore requests. This does not validate every project field or make the restore atomic.

With either current owner marker present, normal boot retains musical data; if both are missing, first-boot initialization clears the permitted shared storage before writing mirrored markers. Native tests exercise the reset/retry paths, sample-command refusal and update-loader boundaries. Physical-device installation, audio audition and power interruption still require hardware checks.

If the user-sound journal cannot be read at startup, sound writes and backup/project transfers fail rather than saving an incomplete cache. After an uncertain sound write, the firmware rescans committed records; a failed rescan blocks further sound writes. Restart after the flash read problem is resolved to reload the sounds. A failed pattern read also aborts backup listing rather than reporting an empty pattern sector.

## Source attribution

User-sample playback, encoding and the web waveform editor are adapted from [upstream firmware](https://github.com/LIkst4/skiff-atlatl), commit `4661aa1d6b3a763aaf344dc5a2bf94c8464df2a0`, under GPL-3.0-only. Original copyright notices remain. Product labels and added functionality use Undertow; software/firmware is by MCopper.
