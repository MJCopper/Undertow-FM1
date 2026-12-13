# Built-in Practice songs

Practice offers 36 songs embedded in the firmware. Uploaded songs, user-song flash
storage, command 89, and the web Practice editor are removed. The former 112 KiB
allocation is unassigned; all 20 project slots keep their addresses.
See [storage](shared-storage.md) and [the song catalogue](practice-songs.md).

Select Practice through HOME views and press OCT+ to start. SELECT opens the
alphabetical song list; PRESETS changes its sound; HOME exits. EDIT opens range
options: K1 first bar, K2 last bar, K3 loop, K4 section. OCT+ applies/restarts and
OCT− cancels. Written rests and tied continuations need no extra keypress. The
sequencer stays stopped; timing is not scored.

Factory scores contain compact canonical cycles plus audited verse counts. Firmware
maps full-song event and bar positions onto those cycles. The offline score-building
tools use `tools/practice_format.mjs`; that converter is not shipped in the web tool.
Backups contain music, patterns, sounds and settings. Obsolete uploaded Practice
content in older backups is ignored and cannot be restored.

## SKL2 compact notation

Integers are little-endian; musical timing uses 96 ticks per quarter. The 64-byte header contains these fields:

| Offset | Type | Meaning |
|---|---|---|
| 0 | 4 bytes | `SKL2` |
| 4 | u8 | Version 2 |
| 5 | u8 | PPQN 96 |
| 6 | u16 | Expanded note/rest event count |
| 8 | u16 | Bar count |
| 10, 11 | u8 each | Default time-signature numerator/denominator |
| 12 | u32 | Total ticks |
| 16 | 32 bytes | NUL-terminated printable ASCII title, at most 31 characters |
| 48 | u32 | Default microseconds per quarter |
| 52 | i8 | Import transposition, metadata only |
| 53 | i8 | Default key signature, -7..7 |
| 54 | 2 bytes | Reserved, zero |
| 56 | u32 | Entire file length |
| 60 | u32 | CRC-32 of bytes 64..end |

Then come four bytes per bar: `reference:u16, first_expanded_event:u16`. Reference bit 15 marks a section start;
its low 15 bits address a bar block. The event indices increase from zero. Identical blocks share their address,
including repetitions in other sections. The device seeks bars using the index without expanding the song in RAM.

A bar block begins `event_count:u16, actual_ticks:u16, metadata_flags:u8`. Optional fields follow in flag order:
bit 0 overrides numerator/denominator (two bytes), bit 1 overrides key (i8), bit 2 overrides tempo (u24).
Defaults apply independently to each block, so repeated references do not depend on preceding metadata.
Only changes from the song defaults are stored. Pickup/final bars use actual tick lengths.

Every event is one u16: bits 0..4 pitch code (0..26 = F3..G5, 27 = rest), bits 5..9 duration code,
bit 10 tie-in, bit 11 tie-out, bit 12 prefer flats; bits 13..15 must be zero. Duration codes 0..19 represent
`384,288,192,144,96,72,48,36,24,18,12,9,6,256,128,64,32,16,8,4` ticks. The last seven imply triplets.
No velocity, MIDI programs, controller streams, audio or rendered notation is stored. Tempo is retained for audition.

References, counts, durations, flags, pitch range, bar sums, total duration and tie continuity are validated.
At least one playable attack is required. Browser files support 8192 expanded events and 512 bars, up to 32 KiB;
available shared staging space still applies to uploads.

## Flash layout and USB protocol

See [FM-1 shared storage](shared-storage.md) for the current SFS1 directory, memory map, recovery rules and
command 89 protocol v3. INFO tag `5A 03 0A` advertises this implementation. Earlier practice-bank protocols are
not supported. SMK-37 firmware does not allocate this pool.
