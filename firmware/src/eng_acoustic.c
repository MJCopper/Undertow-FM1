/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static const char *const N_ONOFF_E[] = {"OFF", "ON"};
#include "../hal/fm1_xip.h"   /* relative: hostsim includes this file too */
#include "../hal/fm1_flash_map.h"
#include "crc32.h"
static uint32_t pow2_q16(int32_t d16)
{
    uint32_t u = (uint32_t)(d16 + 192 * 16), oct = u / 192u;     /* no loop for negative d16 */
    uint32_t r = pitch_inc(1600 + u % 192u) / (pitch_inc(1600) >> 16);   /* 2^(d/192) via the pitch table */
    return oct >= 16u ? r << (oct - 16u) : r >> (16u - oct);
}

static __attribute__((noinline)) void acoustic_declick(voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    int32_t off = v->s[5];
    uint32_t i;
    for (i = 0; i < n && off; i++) {
        out[i] += voice_amp2(off, m, i);
        off -= (off >> 5) + (off > 0);
    }
    v->s[5] = off;
}

static void acoustic_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    if (v->s[6]) {
        v->active = 0;
        return;
    }
    int32_t bits = p[P_E2], lp = 4000 + ((clamp((p[P_E4] << 8) + m->cutoff, 0, 127 << 8) * 28767) >> 15);
    int32_t drv = p[P_E6], sh = bits / 10;
    if ((uint32_t)v->s[4] < NELEM(RS_PROFILES)) {
        int32_t block[CTL];
        if (!v->s[0])
            v->s[0] = 7;
        uint32_t rate = pitch_inc(clamp(m->pitch16 + p[P_E1] * 16, 0, 2047));
        if (!rs_render(v->s[4], &v->ph[0], &v->s[2], &v->s[0], &v->s[1], rate, p[P_E3], v->s[3] ? -1 : 32767, block, n))
            v->s[6] = 1;
        /* Clean profiles feed the smoothing filter directly. */
        if (sh || drv) {
            for (uint32_t i = 0; i < n; i++) {
                int32_t x = (block[i] >> sh) * (1 << sh);
                block[i] = drv ? softclip(x + (((x >> 2) * (drv * 150)) >> 11)) : x;
            }
        }
        for (uint32_t i = 0; i < n; i++) {
            int32_t x = block[i];
            v->s[7] += mulq15(x - v->s[7], lp);
            out[i] += voice_amp2(v->s[7], m, i);
        }
        if (v->s[5])
            acoustic_declick(v, out, n, m);
        return;
    }
}

static const engine_t ENG_ACOUSTIC = {
    .name = "SYNTH R",
    .page_title = {"RESYNTH", "TONE"},
    .edit = {
        {"SET", RS_ALL_NAMES, 0, RS_PICK_MAX, 0, F_ENUM, 0},
        {"PITCH", 0, -24, 24, 0, F_SEMI, 0},
        {"BITS", 0, 0, 127, 0, F_INT, 0},
        {"LOOP", N_ONOFF_E, 0, 1, 1, F_ENUM, 0},
        {"CUTOFF", 0, 0, 127, 127, F_INT, 0},
        {"-", 0, 0, 0, 0, F_INT, 0},
        {"DRIVE", 0, 0, 127, 0, F_PCT, 0},
        {"-", 0, 0, 0, 0, F_INT, 0},
    },
    .presets = RS_PRESET_TABLE,
    .npresets = RS_NPRESETS,
    .note_on = resynth_note_on,
    .render = resynth_render,
    .knob = {P_E0, P_E4, P_ATK, P_REL},
    .fixed_attack = 1,
};
