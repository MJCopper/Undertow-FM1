/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Engine table (order = PRESETS browsing order and the engine numbers of the editor protocol), the
 * the parts' sounds at power-on. */
/* Undertow: the parts' shared engine memory (eng_mem, after the engines): each engine's per-part state lives in its
 * part's area, never in arrays of its own for all the parts */
static void *eng_part(const track_t *t);
static uint8_t uni_tight; /* audio.c: hysteresis for expensive voices */
#include "dsp.c"
/* Stored IDs identify editing banks. The four SYNTH banks share one
 * voice interface and keep their own knob layouts and preset indexes. */
static void synth_note_on(track_t *, voice_t *);
static void synth_render(track_t *, voice_t *, int32_t *, uint32_t, const vmod_t *);
#include "eng_phase.c"
#include "eng_lofi.c"
#include "eng_resynth.c"
#include "eng_formant.c"
#include "eng_phys.c"           /* PHYS: DaisySP physical models (phys_dsp.c, MIT) */
#include "eng_drum.c"           /* DRUM: the 8-lane kit (drum_voice.c) */
#include "eng_drumx.c"          /* (Undertow) DRUM-X: JIANT FM's drum engine (drumx_voice.c, GPL-3.0-only) */
#include "flt.c"                /* (custom) the filter library: the track FILTER (fx.c), SYNTH's per voice */
#include "eng_fmini.c"          /* (custom) FMINI: FMini-1's Minimoog voice (Guilherme Ruppert, GPL-3.0-only) */
#include "eng_synth.c"          /* (custom) SYNTH: two oscillators (VA WAVE ADD NOISE) into a filter per voice */
#include "retire.c"             /* (custom) ANALOG TRIO WHEEL NOISE retired: their sounds load as SYNTH */
#include "eng_fm6.c"            /* FM6: 6-operator FM, msfa ported (fm6_core.c, Apache-2.0) */

/* Every track can play any model. PHYS overlays its first voice on the same
 * memory as the other engines. Additional physical voices use the shared pool. */
typedef union {
    phys_slot_t phys;
    drum_lane_t drum[DV_NLANE];
    fm6_note_t fm6[FM6_POLY];
    synth_vc_t synth[NVOICE];
} eng_mem_t;
static eng_mem_t eng_mem[NTRK] __attribute__((section(".pool")));
static void *eng_part(const track_t *t) { return &eng_mem[(uint32_t)(t - trk) % NTRK]; }
static uint32_t eng_size(const track_t *t) { (void)t; return sizeof(eng_mem_t); }

/* the editor protocol, user presets and projects store these indices: append, never reorder */
static const engine_t *const ENGINES[NENGINES] = {
    &ENG_RETIRED,                /* 0: ANALOG, (custom) retired (retire.c) */
    &ENG_RETIRED,
    &ENG_PHASE,                  /* 2 */
    &ENG_LOFI,                   /* 3 */
    &ENG_ACOUSTIC,                 /* 4 */
    &ENG_FORMANT,                /* 5 VOICE (eng_formant.c: "voice" is a sounding note in voice.c) */
    &ENG_RETIRED,                /* 6: TRIO, (custom) retired */
    &ENG_RETIRED,                /* 7: WHEEL, (custom) retired */
    &ENG_CLOUD,                  /* 8 */
    &ENG_PHYS,                   /* 9 (ENGI_PHYS) */
    &ENG_DRUM,                   /* 10 (ENGI_DRUM) */
    &ENG_RETIRED,                /* 11: NOISE, (custom) retired */
    &ENG_FM6,                    /* 12 (ENGI_FM6) */
    &ENG_RETIRED,                /* 13: reserved (UNDERTOW_SLICE=0 builds without SLICE: never offered, eng_ok; (custom) its
                                  * sounds load as DRUM's kit, retire.c) */
    &ENG_RETIRED,                /* 14: DRUM-X (Undertow), (custom) retired: DRUM's DX kits */
    &ENG_SYNTH,                  /* 15 (ENGI_SYNTH, custom) */
    &ENG_FMINI,                  /* 16 (ENGI_FMINI, custom) */
};

/* a track's engine number as an index (the audio paths: a compare, cheaper than % NENGINES; a bad number: 0) */
static inline uint32_t eng_idx(uint32_t e) { return e < NENGINES ? e : 0u; }


#include "engine_catalog.c"

static const uint8_t TRK_DEF[NPART][2] = {{ENGI_SYNTH, 4}, {ENGI_FM6, 4}, {3, 0}, {ENGI_DRUM, 0},
                                          {ENGI_SYNTH, 14}, {ENGI_DRUM, 0}};
static uint32_t trk_def_engine(uint32_t i) { return TRK_DEF[i % NPART][0]; }
