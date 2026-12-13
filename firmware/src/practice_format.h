/* SPDX-License-Identifier: GPL-3.0-only */
/* Undertow SKL2 compact notation: two-byte events,
 * sparse metadata and shared bar blocks. Bounds and ties checked before publication. */
#pragma once
#define PRACTICE_FILE_MAX 32768u
#define PR_REST 128u
#define PR_TIE_IN 1u
#define PR_TIE_OUT 2u
#define PR_TRIPLET 4u
#define PR_FLAT 8u
#define PR_PPQN 96u
typedef struct { uint8_t pitch, flags; uint16_t ticks; } practice_note_t;
static uint8_t pr_byte(const uint8_t *p) { return *p; }
static uint32_t pr_u16(const uint8_t *p) { return pr_byte(p + (0)) | (uint32_t)pr_byte(p + (1)) << 8; }
static uint32_t pr_u32(const uint8_t *p) { return pr_u16(p) | pr_u16(p + 2) << 16; }
static uint32_t pr_crc(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xffffffffu, j;
    while (n--) { c ^= pr_byte(p++); for (j = 0; j < 8u; j++) c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1u))); }
    return ~c;
}
static uint32_t pr_base(uint32_t ticks, uint32_t flags)
{
    uint32_t b;
    if (flags & PR_TRIPLET) ticks = ticks * 3u / 2u;
    for (b = 384u; b >= 6u; b >>= 1)
        if (ticks == b || ticks == b * 3u / 2u) return b;
    return 0;
}
static int pr_title_ok(const uint8_t *p)
{
    uint32_t i, visible = 0;
    for (i = 0; i < 32u; i++) {
        if (!pr_byte(p + (i))) return i && visible;
        if (pr_byte(p + (i)) < 32u || pr_byte(p + (i)) > 126u) return 0;
        visible |= pr_byte(p + (i)) != 32u;
    }
    return 0;
}
static const uint16_t PR_DURATIONS[20] = {384,288,192,144,96,72,48,36,24,18,12,9,6,256,128,64,32,16,8,4};
typedef struct {
    uint16_t first, end, ticks;
    uint8_t numerator, denominator, section;
    int8_t key;
    uint32_t tempo;
    const uint8_t *events;
} pr_bar_data_t;
/* All reads are bounded, including when called while validating an untrusted file. */
static int pr_read_bar(const uint8_t *p, uint32_t n, uint32_t at, pr_bar_data_t *b)
{
    uint32_t bars = pr_u16(p + 8), count = pr_u16(p + 6), pos, flags, num;
    const uint8_t *q;
    if (at >= bars) return 0;
    if (64u + bars * 4u > n) return 0;
    q = p + 64u + at * 4u; pos = pr_u16(q); b->section = (uint8_t)(pos >> 15); pos &= 32767u;
    b->first = (uint16_t)pr_u16(q + 2);
    if (pos < 64u + bars * 4u || pos > n || n - pos < 5u) return 0;
    q = p + pos; num = pr_u16(q); b->ticks = (uint16_t)pr_u16(q + 2); flags = pr_byte(q + (4)); pos += 5u;
    if (!num || flags & ~7u || num > count || b->first > count - num) return 0;
    b->end = (uint16_t)(b->first + num);
    b->numerator = pr_byte(p + (10)); b->denominator = pr_byte(p + (11)); b->key = (int8_t)pr_byte(p + (53)); b->tempo = pr_u32(p + 48);
    if (flags & 1u) { if (n - pos < 2u) return 0; b->numerator = pr_byte(p + (pos++)); b->denominator = pr_byte(p + (pos++)); }
    if (flags & 2u) { if (n - pos < 1u) return 0; b->key = (int8_t)pr_byte(p + (pos++)); }
    if (flags & 4u) { if (n - pos < 3u) return 0; b->tempo = pr_u16(p + pos) | (uint32_t)pr_byte(p + (pos + 2)) << 16; pos += 3u; }
    if (num * 2u > n - pos) return 0;
    b->events = p + pos; return 1;
}
static practice_note_t pr_decode_note(const uint8_t *p)
{
    practice_note_t note = {PR_REST, 0, 0};
    uint32_t word = pr_u16(p), pitch = word & 31u, code = word >> 5 & 31u;
    if ((word & 0xe000u) || pitch > 27u || code >= 20u) return note;
    note.pitch = (uint8_t)(pitch == 27u ? PR_REST : pitch + 53u); note.ticks = PR_DURATIONS[code];
    note.flags = (uint8_t)((word >> 10 & 3u) | (code >= 13u ? PR_TRIPLET : 0u) | (word & 4096u ? PR_FLAT : 0u));
    return note;
}
static practice_note_t pr_file_note(const uint8_t *p, uint32_t at)
{
    uint32_t lo = 0, hi = pr_u16(p + 8);
    pr_bar_data_t b;
    practice_note_t empty = {PR_REST,0,0};
    if (at >= pr_u16(p + 6)) return empty;
    while (lo + 1u < hi) { uint32_t mid = (lo + hi) / 2u; if (pr_u16(p + 66u + mid * 4u) <= at) lo = mid; else hi = mid; }
    if (!pr_read_bar(p, pr_u32(p + 56), lo, &b) || at < b.first || at >= b.end) return empty;
    return pr_decode_note(b.events + (at - b.first) * 2u);
}
static int pr_file_ok(const uint8_t *p, uint32_t n)
{
    uint32_t count, bars, i, j, total = 0, prev = PR_REST, tied = 0, attacks = 0, end = 0;
    if (n < 64u || n > PRACTICE_FILE_MAX || pr_byte(p + (0)) != 'S' || pr_byte(p + (1)) != 'K' || pr_byte(p + (2)) != 'L' ||
        (pr_byte(p + (3)) != '2' || pr_byte(p + (4)) != 2u) || pr_byte(p + (5)) != PR_PPQN ||
        !pr_title_ok(p + 16) || pr_byte(p + (47)) || pr_byte(p + (54)) || pr_byte(p + (55)) ||
        pr_u32(p + 56) != n || pr_u32(p + 60) != pr_crc(p + 64, n - 64)) return 0;
    count = pr_u16(p + 6); bars = pr_u16(p + 8);
    if (!count || count > 8192u || !bars || bars > 512u) return 0;
    for (i = 0; i < bars; i++) {
        pr_bar_data_t b; uint32_t sum = 0;
        if (!pr_read_bar(p, n, i, &b) || b.first != end || !b.ticks || !b.numerator || b.numerator > 32u ||
            (b.denominator != 1u && b.denominator != 2u && b.denominator != 4u && b.denominator != 8u && b.denominator != 16u && b.denominator != 32u) ||
            b.ticks > 384u * b.numerator / b.denominator || b.key < -7 || b.key > 7 || b.section > 1u ||
            b.tempo < 100000u || b.tempo > 6000000u || (!i && b.tempo != pr_u32(p + 48))) return 0;
        end = b.end;
        for (j = b.first; j < b.end; j++) {
            practice_note_t e = pr_decode_note(b.events + (j - b.first) * 2u);
            uint32_t pitch = e.pitch, flags = e.flags, t = e.ticks, base = pr_base(t, flags);
            if ((pitch != PR_REST && (pitch < 53u || pitch > 79u)) || flags & ~15u || !t || !base ||
                ((flags & PR_TRIPLET) && t != 256u && t != 128u && t != 64u && t != 32u && t != 16u && t != 8u && t != 4u) ||
                (pitch == PR_REST && (flags & 3u)) || ((flags & PR_TIE_IN) != 0u) != tied || (tied && pitch != prev)) return 0;
            attacks += pitch != PR_REST && !(flags & PR_TIE_IN); tied = (flags & PR_TIE_OUT) != 0u; prev = pitch; sum += t;
        }
        if (sum != b.ticks) return 0;
        total += sum;
    }
    return end == count && attacks && !tied && total == pr_u32(p + 12);
}
