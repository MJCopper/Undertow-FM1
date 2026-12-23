/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static uint8_t load_from;        /* a sound load (the outer one): the engine before it (load_end) */
static uint8_t load_mo;          /* .. the track's motion paused while the sound changes: bit 0 set, bit 1 it was ON */

static uint32_t fnv(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
static uint32_t steps_sig(const track_t *t) { return fnv(2166136261u, t->step, sizeof t->step); }
static uint32_t track_sig(const track_t *t)      /* the sound (an FM6 track's patch, a DRUM-X track's kit), the steps */
{
    uint8_t id[3] = {t->eng_req, t->preset, t->user};
    uint32_t h = fnv(fnv(steps_sig(t), t->p, sizeof t->p), id, 3), k = trk_index(t);
    h = fnv(h, fm6_patch[k], sizeof fm6_patch[k]); /* (a patch the editor sent between two loads) */
    if (trk_dx(t))                               /* ((Undertow phase 9) a kit edited between two preset loads) */
        h = fnv(h, dx_kit_of(t), sizeof DX_KIT_DEF);
    for (uint32_t j = 0; j < motion.count; j++)
        if ((motion.event[j].place >> 6) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}
static uint32_t motion_sig(const track_t *t)     /* the track's motion only (the sound moves while it plays) */
{
    uint32_t h = 2166136261u, k = trk_index(t);
    for (uint32_t j = 0; j < motion.count; j++)
        if ((motion.event[j].place >> 6) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}

/* load_begin, the copy taken: a pattern load drops the track's motion (its steps go); a sound load pauses it (PLAY
 * OFF while the sound changes under it) and load_end keeps what still means the same (motion_sound_loaded) */
static void load_motion_hold(track_t *t, uint32_t what)
{
    if (what & UNDO_PAT) {
        motion_reset(t);
        load_mo = 0;
        return;
    }
    load_from = t->eng_req;
    load_mo = (uint8_t)(1u | (motion_enabled(t) ? 2u : 0u));
    motion_set_enabled(t, 0);
}

/* (Undertow 1.3, from Undertow 1.2) MOMENTARY (ui_input.c mom_turn: LFO held, the knobs' changes go back when it is let go)
 * and ((2.0, D 2A) one way back) the FX layer's macros (ui_layer.c layer_knob: back when the layer closes): the values
 * turned, where they are (a track's p[], song.g[], perform.c perf_k) and what they were; let go, each comes back over
 * MENU > CONTROL > RETURN in a line (mom_poll; a list's value at once: a WAVE does not step through the others). In the
 * main loop's pool (no .bss) */
#define MOM_LFO 8u                                /* LFO's values at most (MOMENTARY FULL past them) */
#define MOM_N (MOM_LFO + 4u)                      /* .. and FX's four macros */
#define MOM_SNAP 2u                               /* mom_t t0, held: a list's value (back at once when let go) */
typedef struct {                                  /* (12 bytes: the SMK's pool) */
    volatile int16_t *vp;
    int16_t v, from, put;                         /* what it was; let go: from where, the value put last */
    uint16_t t0;                                  /* held: 0 (or MOM_SNAP); let go: when (fm1_ms, odd) */
} mom_t;
static struct {
    uint8_t n;                                    /* values held or on their way back, 0 = none */
    mom_t e[MOM_N];
} mom __attribute__((section(".pool")));
static int mom_fx(const mom_t *e) { return e->vp >= perf_k && e->vp < perf_k + 4; }   /* FX's macro, else LFO's value */
static void mom_back(const track_t *t)            /* a sound load into t (0: a project): its values back first */
{
    uint32_t i, k = 0;
    for (i = 0; i < mom.n; i++) {
        volatile int16_t *p = mom.e[i].vp;
        if (!t || (p >= t->p && p < t->p + P_COUNT) || (p >= song.g && p < song.g + G_COUNT))
            *p = mom.e[i].v;                      /* (a global: back too, before the load's undo copy) */
        else
            mom.e[k++] = mom.e[i];
    }
    mom.n = (uint8_t)k;
}
static void mom_drop(const track_t *t)            /* ((2.0, #30) a song entry's sound came in: t's not back over it */
{
    uint32_t i, k = 0;
    for (i = 0; i < mom.n; i++)
        if (mom.e[i].vp < t->p || mom.e[i].vp >= t->p + P_COUNT)
            mom.e[k++] = mom.e[i];
    mom.n = (uint8_t)k;
}
/* the values LFO (fx 0) or FX's layer (fx 1) holds now (not on their way back) */
static uint32_t mom_held(int fx)
{
    uint32_t i, n = 0;
    for (i = 0; i < mom.n; i++)
        n += !(mom.e[i].t0 & 1u) && mom_fx(&mom.e[i]) == fx;
    return n;
}
/* *vp held (by LFO, or FX's layer: perf_k): it comes back when that is let go (snap: at once); the first time, what it
 * was (on its way back: held again, from where it is). 0: no room (MOMENTARY FULL) */
static int mom_hold(volatile int16_t *vp, int snap)
{
    uint32_t i, k, n = 0;
    for (i = 0; i < mom.n && mom.e[i].vp != vp; i++)
        ;
    if (i == mom.n) {
        for (k = 0; k < mom.n; k++)
            n += !mom_fx(&mom.e[k]);
        if (!(vp >= perf_k && vp < perf_k + 4) && n >= MOM_LFO)
            return 0;
        mom.e[i] = (mom_t){vp, *vp, 0, 0, 0};
        mom.n++;
    }
    mom.e[i].t0 = snap ? MOM_SNAP : 0u;
    return 1;
}
/* each pass, LFO held (lfo) and FX's layer open (fx): a value whose hold ended comes back to what it was over RETURN's
 * time, in a line; one something else wrote meanwhile (automation, a lock, an edit) stays as written. 1: LFO let go of
 * some now */
static int mom_poll(int lfo, int fx)
{
    uint32_t i, k = 0, now = fm1_ms | 1u, len = ret_beats() * (beat_samples() / 441u * 10u), d;   /* (ms) */
    int back = 0;
    thr_beats = (uint8_t)ret_beats();             /* (throw.c: the throws come back the same way, in the ISR) */
    for (i = 0; i < mom.n; i++) {
        mom_t *e = &mom.e[i];
        int f = mom_fx(e);
        if (!(e->t0 & 1u) && !(f ? fx : lfo)) {   /* (let go: from here) */
            back |= !f;
            if (e->t0 == MOM_SNAP) {
                *e->vp = e->v;
                continue;
            }
            e->t0 = (uint16_t)now;
            e->from = e->put = *e->vp;
        }
        if (e->t0 & 1u) {
            if (*e->vp != e->put)
                continue;                         /* (written meanwhile: as written) */
            d = (uint16_t)((uint16_t)now - e->t0);
            if (d >= len) {
                *e->vp = e->v;
                continue;
            }
            *e->vp = e->put = (int16_t)(e->v + (e->from - e->v) * (int32_t)((len - d) * 4096u / len) / 4096);
        }
        mom.e[k++] = *e;
    }
    mom.n = (uint8_t)k;
    return back;
}
/* OCT+ with LFO held (lfo) or FX's layer open (fx): their values stay as they are now, held or on their way back (FX:
 * also its ALL OFF, the menu: perf_k cleared by the caller); 1: some */
static int mom_keep(int lfo, int fx)
{
    uint32_t i, k = 0;
    for (i = 0; i < mom.n; i++)
        if (!(mom_fx(&mom.e[i]) ? fx : lfo))
            mom.e[k++] = mom.e[i];
    i = mom.n != k;
    mom.n = (uint8_t)k;
    return (int)i;
}
static void load_begin(track_t *t, uint32_t what)
{
    uint32_t i = trk_index(t);
    if (what & UNDO_SOUND) {
        mom_back(t);                              /* ((1.3) MOMENTARY: the sound as it was, then the load) */
        drum_mute[i] = 0;                         /* ((1.3) the lanes' mutes go with the sound) */
    }
    if (undo_depth++)
        return;
    motion_restore(t);
    if (undo_n && !undo_back && undo.keep && undo.trk == i + 1u && !(undo.what & UNDO_MOT) &&
        track_sig(t) == undo.after) {
        if ((what & UNDO_KIT) && !(undo.what & UNDO_KIT))
            memcpy(undo.dx, dx_kit_of(t), sizeof undo.dx);   /* ((phase 7) the kit as it was, if not held already) */
        undo.what |= (uint8_t)what;               /* browsing on: the copy from before the first load stays */
        undo_label = 0;
        load_motion_hold(t, what);
        return;
    }
    undo_push(what);
    undo.trk = (uint8_t)(i + 1u);
    undo.what = (uint8_t)what;
    undo.eng = t->eng_req;
    undo.preset = t->preset;
    undo.user = t->user;
    memcpy(undo.p, t->p, sizeof undo.p);
    memcpy(undo.step, t->step, sizeof undo.step);
    memcpy(undo.fm6, fm6_patch[i], FP_SIZE);
    undo.fm6_slot = fm6_slot[i];
    if (what & UNDO_KIT)
        memcpy(undo.dx, dx_kit_of(t), sizeof undo.dx);
    undo.pid = trk_pid[i];
    motion_snapshot_track(t, &undo.motion_backup);
    load_motion_hold(t, what);
}

static void load_end(track_t *t)
{
    if (--undo_depth)
        return;
    if (load_mo & 1u) {                           /* a sound load: the motion on the common parameters stays */
#if UNDERTOW_ADAPTIVE && UNDERTOW_CPU2
        part_cost_dirty |= (uint8_t)(1u << trk_index(t));
#endif
        (void)motion_sound_loaded(t, load_from, t->eng_req);
        if ((load_mo & 2u) && motion_count(t))
            motion_set_enabled(t, 1);
        load_mo = 0;
    }
    gn.event_valid[trk_index(t)]=0;
    motion_rebase(t);
    undo.after = track_sig(t);
    undo.keep = 1;
    undo.t_ms = fm1_ms;
}
