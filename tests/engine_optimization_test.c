/* SPDX-License-Identifier: GPL-3.0-only */
/* Bit-exact engine corpus captured before the broader engine optimizations. */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <assert.h>

static uint64_t hash;
static uint32_t nonzero;

static void put(uint32_t x)
{
    for (uint32_t j = 0; j < 4; j++) {
        hash ^= (x >> (j * 8)) & 255u;
        hash *= 1099511628211ull;
    }
}

static void output(const int32_t *out, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        nonzero += out[i] != 0;
        put((uint32_t)out[i]);
    }
}

static void voice_state(const voice_t *v)
{
    for (uint32_t i = 0; i < NELEM(v->ph); i++)
        put(v->ph[i]);
    for (uint32_t i = 0; i < NELEM(v->s); i++)
        put((uint32_t)v->s[i]);
    put(v->active);
}

static void phase_corpus(void)
{
    track_t *t = &trk[0];
    vmod_t m = {0};
    m.amp0 = 24000;
    m.amp1 = 22000;
    m.pitch16 = 60 * 16;
    m.inc = pitch_inc(m.pitch16);
    for (uint32_t w = 0; w < 8; w++) {
        memset(t->v, 0, sizeof t->v);
        host_preset(t, 2, 0);
        voice_t *v = &t->v[0];
        v->active = 1;
        t->p[P_E0] = (int16_t)w;
        phase_note_on(t, v);
        for (uint32_t b = 0; b < 160; b++) {
            int32_t out[CTL] = {0};
            t->p[P_E1] = (int16_t)(b % 4 == 0 ? 0 : b % 4 == 1 ? w + 1 : (w + 4) % 8 + 1);
            t->p[P_E2] = (int16_t)((b * 7) % 128);
            t->p[P_E4] = (int16_t)(b % 3 ? 0 : 17);
            t->p[P_E5] = (int16_t)(b % 5 == 0);
            t->p[P_E6] = (int16_t)(b % 3 ? 0 : 40);
            t->p[P_E7] = (int16_t)(b % 7 ? 0 : 50);
            m.shape = (64 << 8) + ((int32_t)(b % 19) - 9) * 100;
            m.cutoff = ((int32_t)(b % 11) - 5) * 300;
            phase_dispatch(t, v, out, CTL, &m);
            output(out, CTL);
            voice_state(v);
        }
    }
}

static void fmini_corpus(void)
{
    static const uint32_t edges[] = {0, 1, 0x1C71C71Cu, 0x55555555u, 0x80000000u,
                                     0xaaaaaaabu, 0xe38e38e4u, 0xfffffff0u};
    uint32_t rng = 0x92734acdu;
    for (uint32_t w = 2; w <= 5; w++) {
        uint32_t pw = w == 3 ? 0x80000000u : w == 4 ? 0x55555555u : 0x1C71C71Cu;
        for (uint32_t k = 0; k < 10000; k++) {
            int32_t out[CTL], ref[CTL];
            rng = rng * 1664525u + 1013904223u;
            uint32_t ph = k < NELEM(edges) * 8 ? edges[k / 8] + k % 8 - 4u : rng;
            uint32_t start = ph, inc = k % 7 == 0 ? rng : (rng & 0x00ffffffu);
            uint32_t n = k % (CTL + 1u);
            int32_t gain = k % 3 == 0 ? 0 : k % 3 == 1 ? 16384 : 32767;
            for (uint32_t i = 0; i < CTL; i++)
                out[i] = ref[i] = (int32_t)i - 20;
            fmini_wave(w, &ph, inc, gain, out, n);
            for (uint32_t i = 0; i < n; i++, start += inc) {
                int32_t s = w == 2 ? osc_saw(start, inc) : osc_pulse(start, inc, pw);
                ref[i] += mulq15(s, gain);
            }
            assert(ph == start && memcmp(out, ref, sizeof out) == 0);
            output(out, CTL);
            put(ph);
        }
    }
}

static void memb_reciprocal_test(void)
{
    uint32_t f0 = pitch_inc(24 * 16);
    for (int32_t h = 0; h < 130; h++) {
        int32_t harm = h < 128 ? h * 516 : h == 128 ? 12345 : 65533;
        int32_t pos = h * 499, w[6], pm = pos + (pos >> 1);
        px_modal_t state = {0};
        px_modal_blk_t coeff;
        w[0] = 65536 - px_m(pos, 39322, 16);
        w[1] = pm > 65536 ? 65536 : pm;
        for (unsigned i = 2; i < 6; i++)
            w[i] = px_m(w[i - 1], w[1], 16);
        px_memb_block(&coeff, &state, f0, harm, 32000, 30000, 20000, pos, 0);
        assert(coeff.n == PX_NMEMB);
        for (unsigned i = 0; i < PX_NMEMB; i++) {
            uint32_t r = PX_MEMB_IDEAL[i] +
                (uint32_t)px_m((int32_t)(PX_MEMB_LOADED[i] - PX_MEMB_IDEAL[i]), harm, 16);
            uint64_t mf = ((uint64_t)f0 * r) >> 16;
            int32_t inv = (int32_t)(((uint64_t)1 << 32) / r);
            int32_t expected = px_m(px_m(w[PX_MEMB_M[i]] << 14, 65536 - (int32_t)(mf >> 15), 18),
                                    px_m(inv, inv, 16), 16);
            assert(coeff.m[i].a == expected);
        }
    }
}

static void lofi_wram_sum_test(void)
{
    for (unsigned one = 0; one < 2; one++)
        for (unsigned wave = 0; wave < 16; wave++) {
            int32_t sum = 0;
            for (unsigned i = 0; i < 16; i++) {
                uint32_t b = WRAM[wave][i];
                sum += one ? (int32_t)(((b >> 7) + ((b >> 3) & 1u)) * 2u) - 2
                           : (int32_t)(b >> 4) + (int32_t)(b & 15u) - 15;
            }
            assert(WRAM_SUM[one][wave] == sum);
        }
}

static void fm6_corpus(void)
{
    track_t *t = &trk[0];
    vmod_t m = {0};
    m.amp0 = m.amp1 = 24000;
    m.shape = 64 << 8;
    m.pitch16 = 60 * 16;
    host_preset(t, ENGI_FM6, 0);
    for (uint32_t alg = 1; alg <= 32; alg++) {
        memset(eng_mem, 0, sizeof eng_mem);
        memset(t->v, 0, sizeof t->v);
        voice_t *v = &t->v[0];
        v->active = v->gate = 1;
        v->note = 60;
        v->vel = 120;
        t->p[P_E0] = (int16_t)alg;
        t->p[P_E1] = 7;
        fm6_note_on(t, v);
        for (uint32_t b = 0; b < 40; b++) {
            int32_t out[CTL] = {0};
            if (b == 20)
                v->gate = 0;
            if (b == 25)
                t->p[P_E0] = (int16_t)(alg % 32 + 1);
            fm6_block(t);
#ifndef CAPTURE_BASELINE
            assert(fm6_eff[0].car == fm6_carriers(fm6_eff[0].alg));
#endif
            fm6_render(t, v, out, CTL, &m);
            output(out, CTL);
            fm6_note_t *note = fm6_note_of(t, v);
            for (uint32_t k = 0; k < 6; k++) {
                put((uint32_t)note->op[k].phase);
                put((uint32_t)note->op[k].gain_out);
            }
            put((uint32_t)note->fb[0]);
            put((uint32_t)note->fb[1]);
            put((uint32_t)fm6_done(t, v));
        }
    }
}

static void fm6_feedback_test(void)
{
    uint32_t rng = 0x4ab57219u;
    for (uint32_t k = 0; k < 2000; k++) {
        int32_t out[FM6_N], ref[FM6_N], fb[2], expected_fb[2];
        rng = rng * 1664525u + 1013904223u;
        int32_t phase = (int32_t)rng, freq = (int32_t)(rng & 0x00ffffffu);
        int32_t g1 = (int32_t)(rng & 0x000fffffu), g2 = (int32_t)((rng >> 8) & 0x000fffffu);
        int32_t shift = (int32_t)(k % 8), add = (int32_t)(k & 1);
        int32_t dg = (g2 - g1 + (FM6_N >> 1)) >> FM6_LG_N, gain = g1;
        fb[0] = expected_fb[0] = (int32_t)(rng & 0xffffu) - 32768;
        fb[1] = expected_fb[1] = (int32_t)(rng >> 16) - 32768;
        for (uint32_t i = 0; i < FM6_N; i++)
            out[i] = ref[i] = (int32_t)i * 37 - 500;
        fm6_op_fb(out, phase, freq, g1, g2, fb, shift, add);
        for (uint32_t i = 0; i < FM6_N; i++) {
            int32_t s = (expected_fb[0] + expected_fb[1]) >> (shift + 1);
            gain += dg;
            expected_fb[0] = expected_fb[1];
            expected_fb[1] = (int32_t)(((int64_t)fm6_sin(phase + s) * gain) >> 15);
            ref[i] = add ? ref[i] + expected_fb[1] : expected_fb[1];
            phase = (int32_t)((uint32_t)phase + (uint32_t)freq);
        }
        assert(memcmp(out, ref, sizeof out) == 0 && memcmp(fb, expected_fb, sizeof fb) == 0);
    }
}


int main(void)
{
    static const uint64_t expected[3] = {0x131ac6b34c32cca5ull, 0xc65f3fcdf459f3c2ull,
                                         0x503a17fc64c9aacfull};
    void (*const tests[3])(void) = {phase_corpus, fmini_corpus, fm6_corpus};
    const char *names[3] = {"PHASE", "FMINI", "FM6"};
    host_tracks_init();
    memb_reciprocal_test();
    lofi_wram_sum_test();
    for (uint32_t i = 0; i < 3; i++) {
        hash = 1469598103934665603ull;
        nonzero = 0;
        tests[i]();
        assert(nonzero);
        printf("%s %016llx\n", names[i], (unsigned long long)hash);
#ifndef CAPTURE_BASELINE
        assert(hash == expected[i]);
#else
        (void)expected;
#endif
    }
    fm6_feedback_test();
    return 0;
}
