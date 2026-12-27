/* SPDX-License-Identifier: GPL-3.0-only
 * Two staggered Hann windows. Each reads one harmonic snapshot, so no
 * sample buffer, decoder or random-access index is needed. */
static __attribute__((noinline)) void cloud_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    const struct rs_profile *profile = &RS_PROFILES[rs_zone((uint32_t)p[P_E0] % RS_NSETS, v->note)];
    uint32_t duration = (441u * pow2_q16(p[P_E2] * 8)) >> 16;
    uint32_t speed = UINT32_MAX / duration;
    uint32_t rate = pitch_inc(clamp(m->pitch16 + 16 * p[P_E4], 0, 2047));
    int32_t mix[CTL] = {0};
    for (unsigned layer = 0; layer < 2; layer++) {
        uint32_t window = v->ph[layer];
        uint32_t phase = (uint32_t)v->s[1 + layer];
        unsigned elapsed = 0;
        while (elapsed < n) {
            if (!window) {
                int32_t random = (int32_t)(noise32(&v->s[0]) >> 16) - 32768;
                int32_t pos = clamp(p[P_E1] + ((m->shape - 16384) >> 8) +
                                    ((random * p[P_E5]) >> 16), 0, 127);
                v->s[3 + layer] = pos;
                int32_t cents = (random * p[P_E6] >> 15) * p[P_E6] / 16;
                v->s[5 + layer] = cents;
                phase = noise32(&v->s[0]);
                /* Change partial count only at the silent edge of a window. */
                v->s[7] = (v->s[7] & ~(1 << layer)) | ((int32_t)uni_tight << layer);
            }
            unsigned frame = (uint32_t)v->s[3 + layer] * (profile->frames - 2u) / 127u;
            const uint8_t *a = rs_frame(profile, frame);
            int32_t cents = v->s[5 + layer];
            uint32_t inc = rate + (rate >> 12) * (uint32_t)(cents * 2 + (layer ? 6 : -6));
            unsigned count = rs_count(profile, frame);
            unsigned limit = (v->s[7] & (1 << layer)) ? 2u : 4u;
            if (count > limit) count = limit;
            /* Pitch and the safe partial count are constant until the next window. */
            unsigned audible = 0;
            for (uint32_t freq = inc; audible < count && freq < 0x70000000u; freq += inc)
                audible++;
            count = audible;
            if (layer && !p[P_E3]) break;
            /* Zero tone mutes all overtones without stopping the window. */
            if (!p[P_E7] && count > 1) count = 1;
            int32_t gain[4];
            for (unsigned h = 0; h < count; h++) {
                gain[h] = RS_GAIN[a[2*h]];
                if (h) gain[h] = gain[h] * p[P_E7] >> 7;
            }
            while (count && !gain[count - 1]) count--;
            do {
                int32_t sum = 0;
                /* At most four partials. Avoid a nested sample loop. */
                switch (count) {
                case 4: sum += mulq15(SINE[(phase * 4u) >> 22], gain[3]); /* fall through */
                case 3: sum += mulq15(SINE[(phase * 3u) >> 22], gain[2]); /* fall through */
                case 2: sum += mulq15(SINE[(phase * 2u) >> 22], gain[1]); /* fall through */
                case 1: sum += mulq15(SINE[phase >> 22], gain[0]); break;
                }
                int32_t weight = (32767 - SINE[((window >> 22) + 256u) & 1023u]) >> 1;
                if (layer) weight = weight * p[P_E3] >> 7;
                mix[elapsed++] += mulq15(clamp(sum, -32767, 32767), weight);
                phase += inc;
                window += speed;
                if (window < speed) { window = 0; break; }
            } while (elapsed < n);
        }
        v->ph[layer] = window;
        v->s[1 + layer] = (int32_t)phase;
    }
    for (unsigned i = 0; i < n; i++)
        out[i] += voice_amp2(clamp(mix[i], -32767, 32767), m, i);
}

static const preset_t CLOUD_PRESETS[] = {
    /* name, {SRC, POS, SIZE, DENS, PTCH, SPRD, RAND, TONE}, {A D S R}, fenv, mono */
    {"CLOUD PAD", {2, 50, 92, 88, 0, 40, 14, 100}, {70, 90, 120, 90}, 0, 0, FX(0, 40, 25, 85), TAG(PT_PAD)},
    {"GLITCH", {3, 64, 24, 112, 0, 100, 90, 127}, {0, 70, 100, 30}, 0, 0, FX(10, 0, 50, 25), TAG(PT_FX)},
    {"FROZEN", {2, 40, 108, 72, 0, 0, 10, 92}, {50, 100, 127, 100}, 0, 0, FX(0, 30, 20, 95), TAG(PT_PAD)},
    {"SHIMMER", {2, 30, 70, 100, 12, 30, 24, 110}, {30, 90, 110, 90}, 0, 0, FX(0, 50, 40, 90), TAG(PT_PAD)},
    /* (Undertow) for the themes: CRYPT (dungeon synth), NEON (synthwave), QUARK (particles) */
    {"QUARK CLOUD", {2, 70, 6, 124, 12, 120, 70, 115}, {50, 90, 120, 95}, 0, 0, FX(0, 30, 45, 85), TAG(PT_PAD)},
    /* (Undertow phase 9) more for every engine: basses, kits */
    {"FLUTE HAZE", {2, 20, 100, 80, -12, 50, 20, 90}, {70, 90, 120, 100}, 0, 0, FX(0, 50, 30, 90), CATEGORY(PT_PAD, PC_WIND)},
    {"SAX DRONE", {3, 60, 120, 90, -12, 20, 10, 80}, {90, 90, 127, 100}, 0, 0, FX(0, 40, 20, 90), CATEGORY(PT_PAD, PC_WIND)},
    {"SCATTER", {2, 64, 40, 70, 12, 50, 0, 110}, {0, 70, 100, 50}, 0, 0, FX(0, 20, 45, 60), TAG(PT_FX)},
};

static const engine_t ENG_CLOUD = {
    .name = "SYNTH C",
    .page_title = {"CLOUD", "SPRAY"},
    .edit = {
        {"SOURCE", RS_ALL_NAMES, 0, RS_PICK_MAX, 0, F_ENUM, 0},
        {"POS", 0, 0, 127, 32, F_PCT, 0},
        {"SIZE", 0, 0, 127, 80, F_PCT, 0},
        {"DENSITY", 0, 0, 127, 80, F_PCT, 0},
        {"PITCH", 0, -24, 24, 0, F_SEMI, 0},
        {"SPREAD", 0, 0, 127, 30, F_PCT, 0},
        {"RANDOM", 0, 0, 127, 10, F_PCT, 0},
        {"TONE", 0, 0, 127, 127, F_PCT, 0},
    },
    .presets = CLOUD_PRESETS,
    .npresets = NELEM(CLOUD_PRESETS),
    .note_on = resynth_note_on,
    .render = resynth_render,
    .knob = {P_E1, P_E2, P_E3, P_E5},
    .poly = 4,
};
