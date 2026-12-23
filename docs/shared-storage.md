# Undertow shared flash

The FM-1 keeps 20 project slots (A–T), an autosave and 64 local pattern IDs per project. There are 252 physical one-kilobyte pattern records, with one four-record sector reserved for safe cleanup: up to 248 different retained records. Identical patterns can share immutable records; editing a project does not change another project's saved patterns.

The 20 project roots and autosave share a 27-sector journal. Each save writes a new sector and commits its header last; the previous valid root remains available during the write. Identical stored objects are not rewritten. Pattern deduplication filters candidates by their stored checksum and then compares the full record.

The FM-1 application now includes the former 16 KiB user-sample bank. Its payload capacity is 597,948 bytes (`0x91FBC`); the physical end, package region table, plaintext window and update loader agree on `0x97000`.

| Range | Purpose | Size |
| --- | --- | --- |
| 0x04000–0x96FFF | Encrypted application and metadata | 588 KiB |
| 0x97000–0x9EFFF | Shared project/autosave root journal | 32 KiB |
| 0x9F000 | User FM6 patches, copy A | 4 KiB |
| 0xA0000–0xBBFFF | Immutable pattern records | 112 KiB |
| 0xBC000–0xCCFFF | Shared project/autosave root journal | 68 KiB |
| 0xCD000–0xDBFFF | Immutable pattern records | 60 KiB |
| 0xDC000–0xDFFFF | User sound banks | 16 KiB |
| 0xE0000–0xE4FFF | Update loader staging | 20 KiB |
| 0xE5000–0xE6FFF | Shared project/autosave root journal | 8 KiB |
| 0xE7000–0xE8FFF and 0xEA000–0xFBFFF | Remaining pattern records | 80 KiB |
| 0xFC000–0xFEFFF | Settings and FM6 patch copy B | 12 KiB |

The flash head, calibration/pairing sector at 0xE9000 and key-MAC sector at 0xFF000 remain protected. SMK-37 uses its separate layout.

## User samples

FM-1 user-sample upload, playback and restore are unavailable. Built-in SAMPLE and GRAIN sources remain available. Existing projects and sounds that used USR1 need a replacement sound; the old DRUM USR1 kit resolves to STD. SMK-37 retains its separate sample layout.

Backup objects 32–34 are empty. A backup containing user samples is refused before any restore writes; keep an external copy for use with compatible older firmware. Portable projects containing samples cannot be imported into this firmware. Sample-free projects remain importable when their firmware sound and layout signatures match, including the previous one-bank layout.

## Installation and reset

Export portable projects before installing. **The new layout resets all Undertow-owned writable storage**, including projects, sounds and settings, on first boot. Complete backups from the previous layout cannot be restored into it; use compatible portable project files instead. The previous firmware rejects the larger package through its in-app updater; use M-Flasher for the first installation. **The former USR1 bank is overwritten by the application.** Subsequent updates use the expanded layout's updater. The installer and physical-device behavior have not been verified on hardware.

With either current owner marker present, normal boot retains musical data; if both are missing, first-boot initialization clears the permitted shared storage before writing mirrored markers. Native tests exercise the reset/retry paths, sample-command refusal and update-loader boundaries. Physical-device installation, audio audition and power interruption still require hardware checks.

## Source attribution

User-sample playback, encoding and the web waveform editor are adapted from [upstream firmware](https://github.com/LIkst4/skiff-atlatl), commit `4661aa1d6b3a763aaf344dc5a2bf94c8464df2a0`, under GPL-3.0-only. Original copyright notices remain. Product labels and added functionality use Undertow; software/firmware is by MCopper.
