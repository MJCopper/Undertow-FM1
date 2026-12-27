/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* the order the engines are shown in (PRESETS browsing and its ENG knob, the EDIT layer's keys, the editor's list):
 * engine indices, never DIGITAL's reserved 1 (with 0 it follows FM6). The indices stay as they are (the
 * stores and the protocol hold them); only this table orders them */
static const uint8_t ENGINE_ORDER[NENG_SHOWN] = {
    15,                          /* (custom) SYNTH (ANALOG's place: it makes ANALOG TRIO WHEEL NOISE's sounds) */
    ENGI_ACOUSTIC, ENGI_CLOUD,     /* SYNTH R and SYNTH C */
    16,                          /* (custom) FMINI */
    12,                          /* FM6 */
    2, 3,                        /* PHASE LOFI */
    5,
    9,
    10,                          /* DRUM ((custom) DRUM-X's voice its DX kits) */
};

/* the engines one can pick (engine 1 only with 0), in ENGINE_ORDER: eng_ok(e), the n-th of them
 * eng_vis(n), e's place among them eng_rank(e), the next / previous one eng_step(e, dir) (wraps) */
static int eng_ok(uint32_t e) { return e < NENGINES && e != ENGI_DIGITAL && (UNDERTOW_SLICE || e != ENGI_SLICE) &&
                                        !eng_retired(e); }
static uint32_t eng_vis(uint32_t n) { return ENGINE_ORDER[n % NENG_SHOWN]; }
static uint32_t eng_rank(uint32_t e)
{
    uint32_t n;
    if (!eng_ok(e))
        e = ENGI_SYNTH;   /* (DIGITAL without 0: its sounds play as FM6; (custom) a
                                                 * retired one's as SYNTH) */
    for (n = 0; n < NENG_SHOWN && ENGINE_ORDER[n] != e; n++)
        ;
    return n < NENG_SHOWN ? n : 0u;
}
static uint32_t eng_step(uint32_t e, int32_t dir)
{
    return eng_vis((eng_rank(e % NENGINES) + (dir > 0 ? 1u : NENG_SHOWN - 1u)) % NENG_SHOWN);
}
static int eng_allowed(uint32_t k, uint32_t e) { (void)e; return k < NTRK; }
static uint32_t eng_step_for(uint32_t k, uint32_t e, int32_t dir)
{
    (void)k;
    return eng_step(e, dir);
}

/* Bank IDs carry the editing layout and stored preset number independently
 * of the renderer. Skip reserved acoustic aliases when listing the bank. */
static uint32_t preset_orig(const engine_t *e, uint32_t k)
{
    return e->presets == RS_PRESET_TABLE && k < RS_NSETS ? RS_SET_ORIG[k] : k;
}

/* the presets of engine e that browsing shows before preset k (k = npresets: all of them) */
static uint32_t preset_rank(const engine_t *e, uint32_t k)
{
    uint32_t i, n = 0;
    if (e->presets != RS_PRESET_TABLE)
        return k;
    for (i = 0; i < k; i++)
        n += preset_orig(e, i) == i;
    return n;
}

#define preset_shown(e) (ENGINES[e]->npresets - (ENGINES[e]->presets == RS_PRESET_TABLE ? RS_NALIAS : 0u))

typedef struct { uint8_t engine, slot; } preset_ref_t;
typedef struct { uint8_t engine_rank, slot; } preset_iter_t;

static int factory_next(preset_iter_t *it, unsigned bank, preset_ref_t *ref)
{
    while (it->engine_rank < NENG_SHOWN) {
        unsigned e = eng_vis(it->engine_rank);
        const engine_t *en = ENGINES[e];
        if (bank == NENGINES || bank == e) {
            while (it->slot < en->npresets) {
                unsigned k = it->slot++;
                if (preset_orig(en, k) == k) {
                    *ref = (preset_ref_t){e, k};
                    return 1;
                }
            }
        }
        it->engine_rank++;
        it->slot = 0;
    }
    return 0;
}
