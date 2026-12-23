/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* UNDO of a load. A sound load (a factory or user preset, an engine jump, TOOLS INIT, the
 * editor's PRESET / G_ENGSEL / UP_LOAD) changes the sound only; a pattern load (SAVE > PATTERNS) changes
 * the steps and the pattern parameters only. Each first copies the track as it was; SAVE held 0.7 s
 * swaps back what the loads changed, so steps recorded after a sound load, or a sound edited after a
 * pattern load, stay as they are. Undertow: UNDO_N copies, any tracks (undo_ring below): SAVE held goes one
 * back, then OCT- further, OCT+ forward (undo_step). Loads in a row on one track with nothing changed in
 * between (the PRESETS knob through the list, one pattern after the other, an editor audition) keep the
 * copy from before the first, so one undo goes back past the whole browse. Not snapshotted: power-on, projects.
 * 1.1.5: a lock or automation edit by hand (a step held and a knob turned, a step's locks cleared, SEQ > AUTO LIST)
 * takes the copy too (UNDO_MOT: SAVE held puts the track's motion back, the sound and the steps stay; motion_undo_take).
 * A sound load keeps the track's motion on the parameters every engine has (load_end, motion.c motion_sound_loaded);
 * a pattern load drops it all (the steps it was on are gone) */
enum { UNDO_SOUND = 1, UNDO_PAT = 2, UNDO_MOT = 4, UNDO_KIT = 8, UNDO_LISTS = 16 };   /* ((2.5, 3A) UNDO_LISTS: CLEAR
                                                                     * SONG's, the song's lists in the copy's steps;
                                                                     * UNDO_KIT, Undertow phase 7: INIT on DRUM-X,
                                                                     * the project's kit: sound_init) */
typedef struct {
    uint8_t trk;                 /* track + 1, 0 = nothing to undo */
    uint8_t keep;                /* the track is as the last load left it (undo.after): a next load keeps the copy */
    uint8_t what;                /* UNDO_SOUND | UNDO_PAT: what the loads since the copy changed (undo_swap) */
    uint8_t eng, preset, user;
    uint8_t pid;                 /* (Undertow phase 5) the pattern the track was on (trk_pid): only there does it undo */
    uint8_t fm6_slot;            /* the track's FM6 patch and its SLOT (eng_fm6.c): an edited or a project's */
    uint8_t fm6[FP_SIZE + 1u];   /* patch is the track's own, not a factory one */
    dx_lane_t dx[DV_NLANE];      /* (Undertow phase 7, UNDO_KIT) the DRUM-X kit as it was */
    int16_t p[P_COUNT];
    step_t step[NSTEP];
    motion_store_t motion_backup; /* one track only, swaps with the shared event pool on undo */
    uint32_t after;              /* track_sig right after the last load */
    uint32_t t_ms;               /* time of the last load (the editor's SETs after it belong to it) */
    const char *name;            /* (Undertow) what it undoes: TAKE, CLEAR, PATTERN, SOUND, a tool's name (the undo box) */
    uint16_t seq;                /* (2.0) its number (undo_push; 0: none): a SET layer's OCT- finds its copy by it */
} undo_t;
/* Undertow: UNDO_N copies in a ring (.ramx, after the RAM code: app.ld), the newest at undo_top; undo_back of the newest
 * are undone (each then holds the track as it was after it: its redo). A copy is one swap, so undo and redo are the
 * same act (undo_step). A new copy drops the undone ones (a new edit ends the redo); the oldest goes when all UNDO_N
 * are used. `undo` is the newest: loads in a row share it as before */
#define UNDO_N 6u                        /* (2.5: 8 before; their 3.3 KiB of .ramx went to the stopped take's log) */
#define UNDO_WIN 180u                    /* the undo window, frames (~2.7 s): OCT- back, OCT+ redo (undo_step) */
static undo_t undo_ring[UNDO_N] __attribute__((section(".ramx")));
static uint8_t undo_n, undo_top, undo_back;
static const char *undo_label;   /* the next copy's name, set just before its load_begin (tl_undo_take,
                                  * motion_undo_take); 0: by what it changes */
#define undo (undo_ring[undo_top])
/* (2.0) the copies numbered; pin: the copy a SET layer's first change took (SEQ TOOLS, REC: the track as the layer
 * opened, its OCT- puts that back: ui_tools.c tl_put_back; was a copy of its own, 1.1 KB of the pool), kept while the
 * ring turns (undo_push); pin_next: such a layer open, its first copy not taken yet */
static struct { uint16_t seq, pin; uint8_t pin_next; } upin __attribute__((section(".ramx")));
static void undo_clear(void)                               /* (a project load: the copies were the old project's) */
{
    undo_n = undo_back = 0;
    if (upin.pin) {                                        /* (a layer's: its next change is the put-back's) */
        upin.pin = 0;
        upin.pin_next = 1;
    }
}
/* the slot of copy seq while it holds the track as it was before its change (not undone, not gone), else -1 */
static int32_t undo_find(uint32_t seq)
{
    uint32_t a;
    for (a = undo_back; seq && a < undo_n; a++)
        if (undo_ring[(undo_top + UNDO_N - a) % UNDO_N].seq == seq)
            return (int32_t)((undo_top + UNDO_N - a) % UNDO_N);
    return -1;
}
static void undo_push(uint32_t what)                       /* a new copy: the caller fills `undo` */
{
    if (upin.pin && undo_find(upin.pin) < 0)
        upin.pin_next = 1;                                 /* ((2.0) undone past it: the next copy is the put-back's) */
    undo_n = (uint8_t)(undo_n - undo_back);
    undo_top = (uint8_t)((undo_top + UNDO_N - undo_back + 1u) % UNDO_N);
    undo_back = 0;
    if (undo_n < UNDO_N)
        undo_n++;
    else if (upin.pin && undo.seq == upin.pin)             /* ((2.0) the oldest is the put-back's: it takes the next */
        undo_ring[(undo_top + 1u) % UNDO_N] = undo;        /* oldest's place, that one goes) */
    undo.seq = ++upin.seq ? upin.seq : ++upin.seq;         /* (1.., 0: none) */
    if (upin.pin_next) {
        upin.pin = undo.seq;
        upin.pin_next = 0;
    }
    undo.name = undo_label ? undo_label : (what & UNDO_SOUND) ? "SOUND" : (what & UNDO_PAT) ? "PATTERN" : "AUTOMATION";
    undo_label = 0;
}
static uint8_t undo_depth;       /* loads nest (an engine jump loads its first preset): the outer one counts;
                                  * undertow_init / project_load raise it to take no copy at all */
