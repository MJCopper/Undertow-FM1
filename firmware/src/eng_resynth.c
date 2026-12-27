/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Adaptive Lite. Each 1280-sample frame contains (level, phase) pairs
 * followed by a noise level. Keep the carrier running across frame edges. */
#define RS_NSETS 5
#define RS_NPRESETS 10
#define RS_NALIAS 2
#define RS_PICK_MAX 4
static const char *const RS_ALL_NAMES[]={"PIANO","PIANO","FLUTE","SAX","PIANO"};
typedef struct { uint8_t z0,nz; } rs_set_t;
static const rs_set_t RS_SETS[]={{0,5},{0,5},{5,3},{8,3},{0,5}};
static const struct { uint8_t hi; } RS_ZONES[]={{42},{54},{66},{78},{127},{78},{90},{127},{52},{64},{127}};
#include "eng_profiles.c"

#define RS_HOP 1280u
_Static_assert(FS == 44100 && RS_HOP % CTL == 0, "profile timing");

static uint32_t rs_zone(uint32_t src, uint32_t note)
{
    const rs_set_t *set = &RS_SETS[src];
    uint32_t i = set->z0;
    while (i + 1u < set->z0 + set->nz && note > RS_ZONES[i].hi)
        i++;
    return i;
}

/* Both moving spectra and windowed snapshots use the same packed frames. */
static inline unsigned rs_count(const struct rs_profile *p, unsigned frame)
{
    return frame < p->split ? p->attack : p->sustain;
}
static inline const uint8_t *rs_frame(const struct rs_profile *p, unsigned frame)
{
    unsigned early = frame < p->split ? frame : p->split;
    return RS_DATA + p->offset + frame + 2u * (early * p->attack + (frame - early) * p->sustain);
}

/* Output one oscillator block. Wind loops hold a stable sustain spectrum.
 * One-shots fade over the last four frames before retiring the voice. */
static int rs_render(uint32_t zone, uint32_t *phase, int32_t *clock, int32_t *rng,
                     int32_t *filter, uint32_t rate, int loop, int32_t brightness, int32_t *out, uint32_t n)
{
    const struct rs_profile *p = &RS_PROFILES[zone];
    uint32_t time = (uint32_t)*clock;
    uint32_t end = (p->frames - 1u) * RS_HOP;
    int wind = zone >= RS_SETS[2].z0;
    int sax = zone >= RS_SETS[3].z0;
    int hold = wind && loop;
    uint32_t sustain = (p->frames - 6u) * RS_HOP;
    if (hold && time > sustain)
        time = sustain;
    while (n) {
        if (time >= end) {
            memset(out, 0, n * sizeof *out);
            return 0;
        }
        uint32_t frame = time / RS_HOP, pos = time % RS_HOP;
        uint32_t len = n < RS_HOP - pos ? n : RS_HOP - pos;
        uint32_t count = rs_count(p, frame);
        const uint8_t *a = rs_frame(p, frame);
        const uint8_t *b = hold && time == sustain ? a : a + 2u * count + 1u;
        unsigned next = rs_count(p, frame + 1u);
        int32_t noise = RS_GAIN[a[2 * count]];
        int32_t step = (RS_GAIN[b[2 * next]] - noise) * 32768 / (int32_t)RS_HOP;
        int32_t level = noise * 32768 + step * (int32_t)pos;
        for (uint32_t i = 0; i < len; i++, level += step) {
            int32_t x = mulq15((int32_t)(noise32(rng) >> 16) - 32768, level >> 15);
            if (sax) {
                *filter += (x - *filter) >> 2;
                x = *filter;
            }
            out[i] = x;
        }
        uint32_t harmonic = rate;
        uint32_t active = brightness < 0 && count > 6u ? 6u : count;
        for (uint32_t h = 0; h < active; h++, harmonic += rate) {
            if (harmonic > 0x70000000u)
                break;
            int32_t from = RS_GAIN[a[2*h]];
            int32_t to = h < next ? RS_GAIN[b[2*h]] : 0;
            if (brightness < 0 && from < 8 && to < 8)
                continue;
            if (h && brightness >= 0 && brightness != 32767) {
                from = mulq15(from, brightness);
                to = mulq15(to, brightness);
            }
            if (!from && !to) continue;
            uint32_t start = *phase * (h+1u) + ((uint32_t)a[2*h+1] << 24) + 0x40000000u;
            int32_t delta = (to - from) * 32768 / (int32_t)RS_HOP;
            int32_t amp = from * 32768 + delta * (int32_t)pos;
            int32_t drift = h < next ? (int8_t)(b[2*h+1] - a[2*h+1]) : 0;
            /* 2^24 / 1280 = 65536 / 5 phase units per sample. */
            uint32_t change = (uint32_t)(drift * 65536 / 5);
            uint32_t ph = start + pos * change;
            uint32_t inc = harmonic + change;
            for (uint32_t i = 0; i < len; i++, ph += inc, amp += delta)
                out[i] += mulq15(SINE[ph >> 22], amp >> 15);
        }
        for (uint32_t i = 0; i < len; i++) {
            int32_t x = out[i];
            if (!hold && end - time - i < 4u * RS_HOP)
                x = x * (int32_t)(end - time - i) / (4 * (int32_t)RS_HOP);
            out[i] = clamp(x, -32767, 32767);
        }
        *phase += rate * len;
        if (!hold || time < sustain)
            time += len;
        *clock = (int32_t)time;
        out += len;
        n -= len;
    }
    return 1;
}

/* Two editing banks share profile decoding, voice lifecycle and dispatch.
 * The SYNTH oscillator can also read the moving spectrum directly. */
static void resynth_note_on(track_t *t, voice_t *v)
{
    if (t->engine == ENGI_ACOUSTIC) {
        v->s[5] = v->env ? clamp(v->s[7] + v->s[5], -32767, 32767) : 0;
        v->s[4] = rs_zone((uint32_t)t->p[P_E0] % RS_NSETS, v->note);
        v->ph[0] = 0;
        v->s[0] = 7;
        v->s[1] = v->s[2] = v->s[6] = v->s[7] = 0;
        v->s[3] = uni_tight; /* latch at note start, avoiding mid-note changes */
    } else {
        memset(v->s, 0, sizeof v->s);
        v->s[0] = (int32_t)(v->age * 2654435761u + v->note + 1u);
        v->ph[0] = 0;
        v->ph[1] = 0x80000000u;
        v->s[4] = t->p[P_E1];
    }
}

static void resynth_render(track_t *, voice_t *, int32_t *, uint32_t, const vmod_t *);
#include "eng_acoustic.c"
#include "eng_cloud.c"

static void resynth_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    if (t->engine == ENGI_CLOUD)
        cloud_render(t, v, out, n, m);
    else
        acoustic_render(t, v, out, n, m);
}
