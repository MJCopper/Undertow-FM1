# Undertow 1.2 shared flash

The FM-1 keeps 20 project slots (A–T), an autosave and 64 local pattern IDs per project. There are 192 physical one-kilobyte pattern records, with one four-record sector reserved for safe cleanup: up to 188 different retained records. Identical patterns can share immutable records; editing a project does not change another project's saved patterns.

The application partition has been reduced by 16 KiB. Its payload capacity is 581,564 bytes (`0x8DFBC`), and its physical end, the package region table, the plaintext window and the update loader now agree on `0x93000`.

| Range | Purpose | Size |
| --- | --- | --- |
| 0x04000–0x92FFF | Encrypted application and metadata | 572 KiB |
| 0x93000–0x96FFF | User sample bank USR1 | 16 KiB |
| 0x97000–0x9EFFF | Projects A–D, A/B metadata pairs | 32 KiB |
| 0x9F000 | User FM6 patches, copy A | 4 KiB |
| 0xA0000–0xBBFFF | Immutable pattern records | 112 KiB |
| 0xBC000–0xDBFFF | Projects E–T, A/B metadata pairs | 128 KiB |
| 0xDC000–0xDFFFF | User sound banks | 16 KiB |
| 0xE0000–0xE4FFF | Update loader staging | 20 KiB |
| 0xE5000–0xE6FFF | Autosave, A/B | 8 KiB |
| 0xE7000–0xE8FFF and 0xEA000–0xFBFFF | Remaining pattern records | 80 KiB |
| 0xFC000–0xFEFFF | Settings and FM6 patch copy B | 12 KiB |

The flash head, calibration/pairing sector at 0xE9000 and key-MAC sector at 0xFF000 remain protected. SMK-37 uses its separate layout.

## User samples

USR1 holds up to 16 zones sharing 15,616 bytes of mono 4-bit IMA ADPCM: about 1.416 seconds at 22,050 Hz. The 16 KiB bank includes a 512-byte header area and a reserved final 256-byte page. The web utility reads the device's capacity, supports file import, recording, waveform trimming and key mapping, and refuses oversized banks before upload. Select SAMPLE / SET USR1, or GRAIN / SOURCE USR1, to play the material. Key-mapped banks play with SAMPLE; drum banks use DRUM / KIT USR1, including on track 6 in Generative Performance. SLICE and per-zone effect mixing are not enabled.

Uploads invalidate playback first, write audio, validate the audio CRC and every zone boundary, then commit the header last. Boot scanning checks the audio CRC again. Writes cannot reach the reserved tail or project metadata. Reset-owner markers are mirrored in the two settings-sector footers, outside the sample bank; sample operations cannot erase them.

Complete backups include the 16,128-byte sample image as object 32; 33 and 34 are reserved and empty. Portable project files include referenced samples. Project import reuses an identical USR1 bank or requires an empty bank, and commits the destination project last. A different occupied bank is refused before dependency writes. Backups validate sizes/checksums before starting a restore; an interrupted transfer leaves its sample header unpublished.

## Installation and reset

Installing 1.2 clears all previous shared musical data, including projects, patterns, sounds, settings and autosave. There is no migration. A first-boot clear erases only allowed storage sectors, then writes mirrored durable owner markers. If clearing or both marker writes fail, the next boot retries. With one valid marker, boot repairs only the missing mirror. Each settings A/B save stamps its owner before publishing its header; the other copy survives an interrupted erase or program. Later boots and interrupted sample operations preserve musical data.

Use M-Flasher for the initial move from 1.1: its in-app updater expects the previous, larger image boundary. The 1.2 updater preserves the sample bank on subsequent 1.2-layout updates. Reimport the refreshed 1.2 groove files after installation. Keep external copies of projects and samples.

The native tests exercise the first-boot clear, interrupted erase/program retries, subsequent-boot preservation, sample boundary/CRC validation, streaming backup/project transfers and update-loader protection. Physical-device installation, audio audition and power interruption still require hardware checks.

## Source attribution

User-sample playback, encoding and the web waveform editor are adapted from [upstream firmware](https://github.com/LIkst4/skiff-atlatl), commit `4661aa1d6b3a763aaf344dc5a2bf94c8464df2a0`, under GPL-3.0-only. Original copyright notices remain. Product labels and added functionality use Undertow; software/firmware is by MCopper.
