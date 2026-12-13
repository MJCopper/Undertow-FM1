/* SPDX-License-Identifier: GPL-3.0-only */
/* (Undertow) Included by seq.c: lesson data lives in flash; only keyboard edges advance a lesson.
 * Main-loop entry, exit and selection run with the audio interrupt disabled. */
#include "practice_format.h"
#include "practice_builtin.h"
static struct {
    volatile uint8_t on, pick, song, dirty;
    volatile uint16_t next;
    uint8_t choice, track, rec, options, loop, edit_loop, option_page, edit_guide_off;
    uint16_t first_bar, last_bar, edit_first, edit_last;
} practice;
typedef struct {
    uint16_t first, end, ticks;
    uint8_t numerator, denominator, section;
    int8_t key;
    uint32_t tempo;
} practice_bar_t;
#define practice_active() (!BOARD_SMK37 && practice.on)
static void seq_stop(void);
static void midi_forget_track(uint32_t track);
static const uint8_t *practice_file(uint32_t song_id)
{
    return song_id < NELEM(PRACTICE_SONGS) ? practice_bank_data + PRACTICE_SONGS[song_id] : 0;
}
static uint32_t practice_song_count(void) { return NELEM(PRACTICE_SONGS); }
static const char *practice_name(uint32_t id)
{
    const uint8_t *f = practice_file(id);
    return f ? (const char *)(f + 16) : "UNKNOWN SONG";
}
_Static_assert(NELEM(PRACTICE_SONGS) <= 256u, "practice picker IDs fit a byte");
static uint8_t practice_song_order[NELEM(PRACTICE_SONGS)];
static int practice_name_compare(uint32_t left, uint32_t right)
{
    const char *a = practice_name(left), *b = practice_name(right);
    for (;;) {
        uint32_t x = (uint8_t)*a++, y = (uint8_t)*b++;
        if (x >= 'A' && x <= 'Z') x += 'a' - 'A';
        if (y >= 'A' && y <= 'Z') y += 'a' - 'A';
        if (x != y) return x < y ? -1 : 1;
        if (!x) return 0;
    }
}
static void practice_sort_songs(void)
{
    uint32_t count = practice_song_count();
    for (uint32_t i = 0; i < count; i++) {
        uint32_t j = i;
        while (j && practice_name_compare(i, practice_song_order[j - 1u]) < 0) {
            practice_song_order[j] = practice_song_order[j - 1u]; j--;
        }
        practice_song_order[j] = (uint8_t)i;
    }
}
static uint32_t practice_picker_index(uint32_t id)
{
    for (uint32_t i = 0; i < practice_song_count(); i++)
        if (practice_song_order[i] == id) return i;
    return 0;
}
/* Factory cycles stay in flash once, with their complete verse counts. */
static uint32_t practice_verses(uint32_t id)
{
    return id < NELEM(PRACTICE_SONGS) ? PRACTICE_VERSES[id] : 1u;
}
static uint32_t practice_count(uint32_t id)
{
    const uint8_t *f = practice_file(id);
    return f ? pr_u16(f + 6) * practice_verses(id) : 0;
}
static practice_note_t practice_note(uint32_t id, uint32_t at)
{
    const uint8_t *f = practice_file(id);
    practice_note_t n = {PR_REST, 0, 0};
    if (at >= practice_count(id)) return n;
    return pr_file_note(f, at % pr_u16(f + 6));
}
static uint32_t practice_bars(uint32_t id)
{
    const uint8_t *f = practice_file(id);
    return f ? pr_u16(f + 8) * practice_verses(id) : 0;
}
static practice_bar_t practice_bar(uint32_t id, uint32_t at)
{
    const uint8_t *f = practice_file(id);
    practice_bar_t b = {0};
    pr_bar_data_t d;
    if (at >= practice_bars(id)) return b;
    uint32_t cycle = at / pr_u16(f + 8), local = at % pr_u16(f + 8);
    if (f && pr_read_bar(f, pr_u32(f + 56), local, &d)) {
        b.first = d.first; b.end = d.end; b.ticks = d.ticks; b.numerator = d.numerator; b.denominator = d.denominator;
        b.first += cycle * pr_u16(f + 6); b.end += cycle * pr_u16(f + 6);
        b.key = d.key; b.section = d.section || (practice_verses(id) > 1u && !local); b.tempo = d.tempo;
    }
    return b;
}
static uint32_t practice_bar_at(uint32_t index)
{
    uint32_t lo = 0, hi = practice_bars(practice.song);
    while (lo + 1u < hi) { uint32_t mid = (lo + hi) / 2u; practice_bar_t b = practice_bar(practice.song, mid); if (b.first <= index) lo = mid; else hi = mid; }
    return lo;
}
static uint32_t practice_pick_first(void)
{
    return (uint32_t)clamp((int32_t)practice.choice - 1, 0, (int32_t)practice_song_count() - 4);
}
static uint32_t practice_target(void)
{
    practice_note_t n = practice_note(practice.song, practice.next);
    return practice.next < practice_count(practice.song) && n.pitch != PR_REST ? n.pitch : KB_SILENT;
}
/* Pitch practice skips written rests and tied continuations. Starting a range on a tie teaches that pitch once. */
static void practice_advance(uint32_t restart)
{
    practice_bar_t first = practice_bar(practice.song, practice.first_bar), last = practice_bar(practice.song, practice.last_bar);
    uint32_t pass;
    if (restart) practice.next = first.first;
    for (pass = 0; pass < 2u; pass++) {
        while (practice.next < last.end) {
            practice_note_t n = practice_note(practice.song, practice.next);
            if (n.pitch != PR_REST && (!(n.flags & PR_TIE_IN) || practice.next == first.first)) return;
            practice.next++;
        }
        if (!practice.loop) break;
        practice.next = first.first;
    }
    practice.next = (uint16_t)practice_count(practice.song);
}
static void practice_select(uint32_t id)
{
    practice.song = (uint8_t)id; practice.first_bar = 0; practice.last_bar = (uint16_t)(practice_bars(id) - 1u);
    practice.loop = practice.options = 0; practice_advance(1); practice.dirty = 1;
}
static void practice_silence(void)
{
    uint32_t k;
    for (k = 0; k < KB_N; k++) {
        if (kb_note[k] != KB_SILENT)
            trk_note_off(&trk[practice.track], kb_note[k]);
        kb_note[k] = KB_SILENT;                 /* no release may leak into the regular input path */
    }
    kb_prev = fm1_in.notes;
}
static void practice_begin(void)
{
    uint32_t i;
    seq_stop();gen_exit();
    transport_req = aud_req = 0;
    practice.rec = song.rec;
    song.rec = 0;
    practice.track = song.sel;
    for (i = 0; i < NTRK; i++) {
        midi_forget_track(i);
        trk_all_off(&trk[i]);
        arp_forget(&trk[i]);
        trk[i].nheld = trk[i].arp_phys = 0;
    }
    memset(kb_chn, 0, sizeof kb_chn);
    memset(kb_ped, 0, sizeof kb_ped);
    kb_ped_trk = kb_ped_sol = 0;
    kb_layer = kb_mask = kb_lock = 0;
    practice_silence();
    practice.pick = practice.choice = 0;
    practice_select(0);
    practice.dirty = practice.on = 1;
}
static void practice_end(void)
{
    practice_silence();
    transport_req = aud_req = 0;
    song.rec = practice.rec;
    practice.on = 0;
}
/* Keep lesson navigation outside the ordinary keyboard scan loop. */
static __attribute__((noinline)) void practice_key(uint32_t k, uint32_t down)
{
    uint32_t pitch = 53u + k;                     /* FM-1: F3 .. G5, no octave mapping */
    track_t *t = &trk[practice.track];
    if (kb_note[k] != KB_SILENT) {
        trk_note_off(t, kb_note[k]);
        kb_note[k] = KB_SILENT;
    }
    if (!down || practice.pick || practice.options || kb_asleep || kb_boot_hold)
        return;
    /* Exact chromatic pitch: no octave/transpose, scale, chord, arp, take or recording path. */
    trk_note_go(t, pitch, KB_VEL(k));
    kb_note[k] = (uint8_t)pitch;
    if (pitch == practice_target()) {
        practice.next++;
        practice_advance(0);
        practice.dirty = 1;
    }
}
