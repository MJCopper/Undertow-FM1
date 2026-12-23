/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static void track_defaults_steps(track_t *t)
{
    uint32_t i;
    motion_reset(t);
    for (i = 0; i < NSTEP; i++)
        step_clear(&t->step[i]);
}

/* a retired preset kept as an alias, so stored preset numbers stay valid: SAMPLE 1, once TRANH, is PIANO
 * (tools/gen_samples.py SMP_SET_ORIG). It loads as the original; browsing skips it. -> the preset k stands for.
 * (SAMPLE 4, once PERC: apply_preset_to loads it as DRUM; (Undertow phase 9) SAMPLE's variations follow it, so it is an
 * alias among the presets, skipped as 1 is) */
static uint32_t preset_orig(const engine_t *e, uint32_t k)
{
    return e->presets == SMP_PRESET_TABLE && k < SMP_NSETS ? SMP_SET_ORIG[k] : k;
}

/* the presets of engine e that browsing shows before preset k (k = npresets: all of them) */
static uint32_t preset_rank(const engine_t *e, uint32_t k)
{
    uint32_t i, n = 0;
    if (e->presets != SMP_PRESET_TABLE)
        return k;
    for (i = 0; i < k; i++)
        n += preset_orig(e, i) == i;
    return n;
}

#define preset_shown(e) (ENGINES[e]->npresets - (ENGINES[e]->presets == SMP_PRESET_TABLE ? SMP_NALIAS : 0u))

static void track_defaults(track_t *t)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    track_defaults_steps(t);
}

/* e's preset pi (preset_orig's) into the values p: all but param_kept's ((2.0, #30) bank.c esnd_make's too) */
static void preset_fill(int16_t *p, const engine_t *e, uint32_t pi)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)                        /* the rest of the sound to its defaults: a preset */
        if (!param_kept(i))                           /* sounds the same after any edit */
            p[i] = TP[i].def;
    for (i = 0; i < 8u; i++)
        p[P_E0 + i] = (int16_t)e->presets[pi].e[i];
    p[P_ATK] = e->presets[pi].env[0];
    p[P_DEC] = e->presets[pi].env[1];
    p[P_SUS] = e->presets[pi].env[2];
    p[P_REL] = e->presets[pi].env[3];
    p[P_ED_FLT] = e->presets[pi].fenv;
    p[P_VOICE] = e->presets[pi].mono ? V_LEGATO : V_POLY;   /* mono presets keep the legato feel */
    {   /* the sends */
        static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
        const preset_t *pr = &e->presets[pi];
        for (i = 0; i < 4u; i++)
            if (!param_kept(P_DIST + i))              /* ((2.5) KEEP SENDS ON: CHORUS DELAY REVERB the track's) */
                p[P_DIST + i] = (int16_t)(pr->fx[i] ? pr->fx[i] - 1 : FX_DEF[i]);
        for (i = 0; pr->more && i < PRESET_MORE_N && pr->more[i].id; i++)
            if (pr->more[i].id < P_COUNT && !param_kept(pr->more[i].id))
                p[pr->more[i].id] = pr->more[i].v;
        for (i = 0; i < e->npext; i++)                    /* additional sound parameters: core.h preset_ext_t */
            if (e->pext[i].pi == pi) {
                uint32_t j;
                for (j = 0; j < PEXT_N && e->pext[i].kv[j].id; j++)
                    if (e->pext[i].kv[j].id < P_COUNT && !param_kept(e->pext[i].kv[j].id))
                        p[e->pext[i].kv[j].id] = e->pext[i].kv[j].v;
                break;
            }
    }
}
/* Apply the sound itself. The caller owns interrupt protection and undo. */
static void apply_preset_sound(track_t *t, uint32_t pi, uint32_t kit)
{
    const engine_t *e = ENGINES[t->eng_req];
    t->user = 0;
    if (!e->npresets)
        return;
    pi = preset_orig(e, pi % e->npresets);
    t->preset = (uint8_t)pi;
    preset_fill(t->p, e, pi);
    if (kit)
        memcpy(dx_kit_of(t), DX_KITS[kit - 1u], sizeof DX_KIT_DEF);
    fm6_track_loaded(t);
}

/* preset pi of the engine the track asked for: the sound only */
static void apply_preset_to(track_t *t, uint32_t pi)
{
    if (!eng_ok(t->eng_req)) return;
    uint32_t kit = t->eng_req == ENGI_DRUM ? drum_pkit(pi) : 0u;
    load_begin(t, UNDO_SOUND | (kit ? UNDO_KIT : 0u));
    panic_req |= (uint8_t)(1u << trk_index(t));
    if (t == TSEL)
        sync_reload = 1;
    apply_preset_sound(t, pi, kit);
    load_end(t);
}
