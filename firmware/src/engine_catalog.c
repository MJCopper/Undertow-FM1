/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* the order the engines are shown in (PRESETS browsing and its ENG knob, the EDIT layer's keys, the editor's list):
 * engine indices, never DIGITAL's reserved 1 (with 0 it follows FM6). The indices stay as they are (the
 * stores and the protocol hold them); only this table orders them */
static const uint8_t ENGINE_ORDER[NENG_SHOWN] = {
    15,                          /* (custom) SYNTH (ANALOG's place: it makes ANALOG TRIO WHEEL NOISE's sounds) */
    16,                          /* (custom) FMINI */
    12,                          /* FM6 */
    2, 3,                        /* PHASE LOFI */
#if UNDERTOW_SAMPLER
    4,                           /* SAMPLE ((custom) with the sampler only) */
#endif
    5, 8, 9,                     /* VOICE GRAIN PHYS ((custom) TRIO WHEEL NOISE retired) */
#if UNDERTOW_SLICE
    13,                          /* SLICE */
#endif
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
/* (Undertow phase 6) engine e on track k: every one on the first NHEAVY, the light ones after (no PHYS, no GRAIN: core.h
 * NHEAVY). The one rule: picking, presets, user presets, the editor, projects ask it */
static int eng_allowed(uint32_t k, uint32_t e)
{
    return k < NHEAVY || (e % NENGINES != ENGI_PHYS && e % NENGINES != ENGI_GRAIN);
}
static uint32_t eng_step_for(uint32_t k, uint32_t e, int32_t dir)   /* eng_step past what track k may not play */
{
    uint32_t n = 0;
    do
        e = eng_step(e, dir);
    while (!eng_allowed(k, e) && ++n < NENG_SHOWN);
    return e;
}
