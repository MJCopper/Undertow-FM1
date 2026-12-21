/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Current SKF5 projects. Six track lists reference the shared pattern bank.
 * Parameters use stored IDs; each project owns its FM6 patches and drum kits.
 * Flash saves use storage.c's atomic A/B records. Incompatible records are empty. */
#include "project_patterns.h"
#define PROJ_MAGIC 0x534B4631u /* decoded runtime object */
#define PROJ_PHYS 2u
#define PROJ_PARTS 4u
#define PROJ_NAME_LEN 12u
typedef struct {                               /* one track */
    int16_t p[P_COUNT];
    uint8_t engine, preset;
    uint8_t user;
} proj_trk_t;
typedef struct {
    uint32_t magic, size;
    int16_t g[G_COUNT];
    uint8_t sel;                               /* the selected track */
    uint8_t parts;                             /* PROJ_PARTS; 0: track 4 is the old GM drum part (see the top) */
    uint8_t phys;                              /* PROJ_PHYS: PHYS MODEL values as today; 1: MODEL 4 was DRUM;
                                                * 0 (a reserved byte before 1.0): MODEL 2 was DUST */
    uint8_t rsv;
    proj_trk_t t[NTRK];
    uint8_t fm6[NTRK][FM6_PACKED];             /* each track's FM6 patch, packed (eng_fm6.c) */
    char name[PROJ_NAME_LEN];                  /* the project's name: upper-case ASCII 32..126, 0-padded; "" = none */
    uint8_t ent[NTRK][NENT][2];
    uint8_t snd[NTRK][NENT][2];
    uint8_t cur[NTRK];
    uint8_t song;
    uint8_t scene[PROJ_SCENES];
    uint8_t dx_on;                             /* (Undertow phase 7) 1: dx is the project's DRUM-X kit; 0 none (the factory's) */
    dx_lane_t dx[DV_NLANE];
    uint8_t dx_per_track;                      /* SKF5: dx is T1; dx_other holds T2..T6 */
    dx_lane_t dx_other[NTRK - 1u][DV_NLANE];
    uint8_t arp[NTRK][16];
    uint8_t pattern[NPAT];
    uint8_t local_patterns;
    uint32_t sum;
} project_t;
_Static_assert(FM6_PACKED >= 128u, "ARP STEP: 16 steps of 8 bits in a track's FM6 bytes' top bits");
#define PROJ_MAGIC5 0x534B4635u
#define PROJ_STORE5 3072u
#define PROJ_LAYOUT4 1u
#define PROJ_ENT4 10u
#define PROJ_DX_MARK 0x58u
#define PROJ_DEF_SOUND 0xFFu
#define PROJ_DEF_KEEP 0xFEu
/* The serialized record owns six kits and patches, lists, scenes and SID parameters. */
typedef struct { uint32_t magic, size, nt, sc, dx; } proj_fmt_t;
static const proj_fmt_t PROJ_SKF5 = {PROJ_MAGIC5, PROJ_STORE5, NTRK, PROJ_SCENES, 1u};
#define PROJ_SKF (&PROJ_SKF5)
#define PROJ_NAME_AT(f) ((f)->size - 4u - PROJ_NAME_LEN)
typedef union { uint32_t align; uint8_t raw[PROJ_STORE5]; } project_store_t;
_Static_assert(PROJ_ENT4 + NTRK * (NENT * 4u + 1u) + PROJ_SCENES + 3u + DV_NLANE * 11u + NTRK * FM6_PACKED +
               1u + 2u * GSID_COUNT + NTRK * (4u + SID_COUNT) + 1u + (NTRK - 1u) * DV_NLANE * 11u +
               PROJ_NAME_LEN + 4u <= PROJ_STORE5, "SKF5 holds six tracks and kits");
/* Four retained warm-reset copies; additional flash slots share one read buffer. */
#if UNDERTOW_FLASH
project_store_t proj_slot[4] __attribute__((section(".noinit")));
static project_store_t proj_extra __attribute__((section(".pool")));
static project_store_t *proj_at(uint32_t slot)
{
    if (slot < 4u) return &proj_slot[slot];
    memset(&proj_extra, 0, sizeof proj_extra);
    if (slot < PROJECT_SLOTS && flash_ok)
        if (st_load(proj_object(slot), &proj_extra, sizeof proj_extra) != sizeof proj_extra)
            memset(&proj_extra, 0, sizeof proj_extra);
    return &proj_extra;
}
#else
project_store_t proj_slot[PROJECT_SLOTS] __attribute__((section(".noinit")));
static project_store_t *proj_at(uint32_t slot) { return &proj_slot[slot % PROJECT_SLOTS]; }
#endif

static uint32_t proj_hash(const void *p, uint32_t n)   /* FNV-1a over n bytes */
{
    const uint8_t *b = (const uint8_t *)p;
    uint32_t i, s = 0x811C9DC5u;
    for (i = 0; i < n; i++)
        s = (s ^ b[i]) * 16777619u;
    return s;
}
static uint32_t proj_sum(const project_t *p) { return proj_hash(p, sizeof *p - 4u); }
static int ps_raw_local(const uint8_t *b){uint32_t v;memcpy(&v,b+PS_MAP_AT,4);return v==PS_MAP_MAGIC;}
static void ps_copy_map(uint8_t *out,const uint8_t *b){for(unsigned i=0;i<NPAT;i++)out[i]=b[PS_MAP_AT+4+i];}
static void ps_attach(uint8_t *b,const uint8_t *map){
 uint32_t magic=PS_MAP_MAGIC;memcpy(b+PS_MAP_AT,&magic,4);
 for(unsigned i=0;i<NPAT;i++){b[PS_MAP_AT+4+i]=map[i];}
 uint32_t sum=proj_hash(b,PROJ_STORE5-4);memcpy(b+PROJ_STORE5-4,&sum,4);
}

static int proj_ok(const project_t *q) { return q->magic == PROJ_MAGIC && q->size == sizeof *q &&
    q->sum == proj_sum(q)
    ; }

/* (Undertow phase 6) tracks from .. NTRK - 1 as at power-on, for a format holding fewer: the engine's defaults, its
 * power-on sound (PROJ_DEF_SOUND: project_restore_runtime loads it), no steps, the init patch, no list */
static void proj_power_on_trk(project_t *q, uint32_t i)
{
    uint32_t k;
    for (k = 0; k < P_COUNT; k++)
        q->t[i].p[k] = param_desc_of(trk_def_engine(i), k)->def;
    q->t[i].engine = (uint8_t)trk_def_engine(i);
    q->t[i].preset = PROJ_DEF_SOUND;
    memcpy(q->fm6[i], FM6_INIT, FM6_PACKED);
    memset(q->arp[i], 0, sizeof q->arp[i]);            /* ((custom) ARP STEP: the default) */
}

static int proj_import_any(project_t *q, const void *b, int n);
static const proj_fmt_t *proj_fmt_of(const void *b, int n);

static int proj_engines_ok(const project_t *q)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++)
        if (!eng_ok(q->t[t].engine))
            return 0;
    return 1;
}

static int proj_import(project_t *q, const void *b, int n)
{
    uint32_t k;
    if (!proj_import_any(q, b, n) || !proj_engines_ok(q))
        return 0;
    for (k = NHEAVY; k < NTRK; k++)                /* (Undertow phase 6) a light track holding PHYS or GRAIN (no firmware */
        if (!eng_allowed(k, q->t[k].engine)) {     /* writes one): as at power-on, its list kept */
            proj_power_on_trk(q, k);
            q->sum = proj_sum(q);
        }
    return 1;
}
static int proj_unpack2(project_t *q, const uint8_t *b, const proj_fmt_t *f);

static const proj_fmt_t *proj_fmt_of(const void *b, int n)
{
    const uint32_t *w = (const uint32_t *)b;
    const proj_fmt_t *f = n < 8 ? 0 : w[0] == PROJ_MAGIC5 ? &PROJ_SKF5 : 0;
    return f && n >= (int)f->size && w[1] == f->size ? f : 0;
}

static int proj_import_any(project_t *q, const void *b, int n)
{
    const proj_fmt_t *f = proj_fmt_of(b, n);
    if (f)
        return proj_unpack2(q, b, f);              /* (Undertow phase 5, 6) */
    return 0;
}

/* 12 stored name bytes -> d (PROJ_NAME_LEN + 1): up to the first 0, upper case; a byte outside 32..126 makes it
 * no name (a damaged tail never refuses the project) */
static uint32_t proj_name_get(char *d, const uint8_t *s)   /* its length */
{
    uint32_t i;
    for (i = 0; i < PROJ_NAME_LEN && s[i]; i++) {
        if (s[i] < 32u || s[i] > 126u) { i = 0; break; }
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32u : s[i]);
    }
    d[i] = 0;
    return i;
}

static int step_put9(uint8_t *b, const step_t *s)
{
    uint32_t r = step_ratchet(s) - 1u, j;
    if (s->n > 4u || s->time > ST_REST || (s->flags & ~(3u | SF_RATCH | SF_FLAM)) || s->probability > 101u ||
        s->cond >= TC_COUNT || s->nudge < NUDGE_MIN || s->nudge > NUDGE_MAX)
        return 0;
    if ((s->cond & 16u) && s->time != ST_NOTE && s->n == 4u && s->hit)   /* ((custom) NEI's bit 4: nowhere to keep */
        return 0;                                                         /* it, see below) */
    for (j = 0; j < 4u; j++)
        b[j] = (uint8_t)((s->note[j] > 127u ? 127u : s->note[j]) | ((s->cond >> j) & 1u) << 7);
    if (s->time != ST_NOTE && s->n < 4u && (b[3] & 127u) == 1u)   /* ((custom) a tie's or a rest's condition's bit 4: an unused 4th note */
        b[3] &= 0x80u;                                /* byte of 1 (firmware before plays no note past n; one left there
                                                       * at 1 is written 0) .. */
    if ((s->cond & 16u) && s->time != ST_NOTE && s->n < 4u)
        b[3] = (uint8_t)((b[3] & 0x80u) | 1u);
    b[4] = (uint8_t)(s->n | s->time << 3 | (s->flags & 3u) << 5 | ((s->flags & SF_FLAM) ? 128u : 0u));
    if ((s->cond & 16u) && s->time == ST_NOTE)       /* ((custom) a note's condition's bit 4: its TIME 3 (none before) */
        b[4] |= 3u << 3;
    b[5] = (uint8_t)((s->vel > 127u ? 127u : s->vel) | (r & 1u) << 7);
    b[6] = s->hit;
    b[7] = (uint8_t)(s->hit ? s->acc & s->hit : step_ties(s));   /* ((2.0, #25) no hits: the per-note ties) */
    if ((s->cond & 16u) && s->time != ST_NOTE && s->n == 4u)   /* .. a tie or a rest of four notes, no hits: bit 7 of
                                                                * the ties (firmware before refuses those patterns) */
        b[7] |= 128u;
    b[8] = (uint8_t)(s->probability | (r >> 1) << 7);
    return 1;
}
/* 9 stored bytes -> *s (its nudge untouched): 0 for bytes no firmware wrote (FLAM with RATCH x2.., n above 4, ..) */
static int step_get9(step_t *s, const uint8_t *b)
{
    uint32_t meta = b[4], j, c4 = 0;
    memcpy(s->note, b, 4);
    s->n = meta & 7u; s->time = (meta >> 3) & 3u; s->flags = (meta >> 5) & 3u;
    if (s->time == 3u) {                                /* ((custom) a note's condition's bit 4: step_put9) */
        s->time = ST_NOTE;
        c4 = 1;
    }
    s->vel = b[5] & 127u; meta |= (b[5] & 128u) << 1u;   /* (RATCH bit 0 at bit 8 of meta) */
    s->hit = b[6]; s->acc = b[7];
    s->probability = b[8] & 127u; meta |= (b[8] & 128u) << 2u;   /* (bit 1 at bit 9) */
    if (((meta & 128u) && (meta >> 8)) || s->n > 4u || s->time > ST_REST || s->probability > 101u)
        return 0;                                       /* ((Undertow) FLAM: bit 7 of meta, with RATCH x1 only) */
    s->cond = 0;                                        /* (Undertow) the trig condition: bit 7 of the note bytes */
    for (j = 0; j < 4u; j++) {
        s->cond |= (uint8_t)((s->note[j] >> 7) << j);
        s->note[j] &= 127u;
    }
    if (c4) {
        s->cond |= 16u;
    } else if (s->time != ST_NOTE && s->n < 4u && s->note[3] == 1u) {   /* ((custom) its bit 4: step_put9) */
        s->cond |= 16u;
        s->note[3] = 0;
    } else if (s->time != ST_NOTE && s->n == 4u && !s->hit && (s->acc & 128u)) {
        s->cond |= 16u;
        s->acc &= 127u;
    }
    if (s->cond >= TC_COUNT || (s->acc & ~(s->hit ? s->hit : (1u << s->n) - 1u)))   /* ((2.0) no hits: ties of its */
        return 0;                                                                   /* notes; 1.4 refuses them) */
    step_set_ratchet(s, (meta >> 8) + 1u);
    if (meta & 128u)
        s->flags |= SF_FLAM;
    return 1;
}

/* (Undertow phase 9) a track's values p -> the PROJ_NP bytes a store holds (+ 64, by count: the first PROJ_NP - 8 ids,
 * then P_E0..P_E7; see PROJ_NP): 0 for a value no format holds */

#define PROJ_NP_SK25 148u                     /* ((custom) Undertow 2.5's P_COUNT: its STRUM DIR at P_FNOTE + 1, + 2) */

/* (Undertow phase 5) the lists: id + 1 up to the pool (0 none; (#28) PAT_REST a REST: firmware before refuses a project
 * holding one), repeats - 1 up to 15 ((2.0) or REPS_CHAIN), each track on one of its entries, SONG 0 / 1 ((2.0) 2
 * ONCE; both refused before) */
static int proj_ent_ok(const project_t *q)
{
    uint32_t t, e;
    if (q->song > SONG_ONCE)
        return 0;
    for (t = 0; t < NTRK; t++) {
        if (q->cur[t] >= NENT)
            return 0;
        for (e = 0; e < NENT; e++)
            if (q->ent[t][e][0] > PAT_REST || (q->ent[t][e][1] > 15u && q->ent[t][e][1] != REPS_CHAIN))
                return 0;
    }
    return 1;
}

static int proj_pack4(project_store_t *out, const project_t *q, const proj_fmt_t *f)
{
    uint8_t *b = out->raw;
    uint32_t pos = PROJ_ENT4, t, e, n, sum;
    for (t = 0; t < NTRK; t++)
        for (e = 0; e < FM6_PACKED; e++)
            if (q->fm6[t][e] > 127u) return 0;
    if (!proj_ent_ok(q)) return 0;
    memset(out, 0, sizeof *out); memcpy(b, &f->magic, 4); memcpy(b + 4, &f->size, 4);
    b[8] = PROJ_LAYOUT4;
    for (t = 0; t < NTRK; t++)
        for (e = 0; e < NENT; e++, pos += 4u) {            /* (+2, +3: the entry's sound, #30) */
            b[pos] = q->ent[t][e][0];
            b[pos + 1u] = q->ent[t][e][1];
            b[pos + 2u] = q->snd[t][e][0];
            b[pos + 3u] = q->snd[t][e][1];
        }
    memcpy(b + pos, q->cur, NTRK); pos += NTRK;
    memcpy(b + pos, q->scene, PROJ_SCENES); pos += PROJ_SCENES;
    b[pos++] = q->sel; b[pos++] = q->song;
    if (q->dx_on && dx_kit_ok(q->dx)) {
        b[pos] = PROJ_DX_MARK;
        memcpy(b + pos + 1u, q->dx, sizeof q->dx);
    }
    pos += 1u + sizeof q->dx;
    memcpy(b + pos, q->fm6, sizeof q->fm6);
    for (t = 0; t < NTRK; t++)                             /* ((custom) ARP STEP: a step's 8 bits in 8 bytes' bit 7) */
        for (e = 0; e < 128u; e++)
            b[pos + t * FM6_PACKED + e] |= (uint8_t)(((q->arp[t][e >> 3] >> (e & 7u)) & 1u) << 7);
    pos += sizeof q->fm6;
    pos += gsid_put(b + pos, q->g);
    for (t = 0; t < NTRK; t++) {
        b[pos] = q->t[t].engine; b[pos + 1u] = q->t[t].preset; b[pos + 2u] = q->t[t].user; pos += 3u;   /* (#20) */
        if (!(n = sid_put(b + pos, q->t[t].p, sid_lanes(q->t[t].engine)))) return 0;
        pos += n;
    }
    if (f == &PROJ_SKF5) {
        if (pos + 1u + sizeof q->dx_other > (q->local_patterns?PS_MAP_AT:PROJ_NAME_AT(f))) return 0;
        b[pos++] = q->dx_per_track ? 1u : 0u;
        if (q->dx_per_track) {
            for (t = 0; t < NTRK - 1u; t++)
                if (!dx_kit_ok(q->dx_other[t])) return 0;
            memcpy(b + pos, q->dx_other, sizeof q->dx_other);
        }
    } else if (q->dx_per_track) return 0;  /* Never silently discard independent kits. */
    if (q->local_patterns) ps_attach(b,q->pattern);
    {
        char nm[PROJ_NAME_LEN + 1u];
        memcpy(b + PROJ_NAME_AT(f), nm, proj_name_get(nm, (const uint8_t *)q->name));
    }
    sum = proj_hash(b, f->size - 4u); memcpy(b + f->size - 4u, &sum, 4);
    return 1;
}

static int proj_unpack4(project_t *q, const uint8_t *b, const proj_fmt_t *f)
{
    uint32_t pos = PROJ_ENT4, end = PROJ_NAME_AT(f), t, e, n, sum;
    memcpy(&sum, b + f->size - 4u, 4);
    if (b[8] != PROJ_LAYOUT4 || sum != proj_hash(b, f->size - 4u)) return 0;
    memset(q, 0, sizeof *q); q->magic = PROJ_MAGIC; q->size = sizeof *q;
    q->parts = PROJ_PARTS; q->phys = PROJ_PHYS;
    for (t = 0; t < NTRK; t++)
        for (e = 0; e < NENT; e++, pos += 4u) {
            q->ent[t][e][0] = b[pos];
            q->ent[t][e][1] = b[pos + 1u];
            q->snd[t][e][0] = b[pos + 2u];             /* ((#30) as it is: one no longer there plays none, esnd_make) */
            q->snd[t][e][1] = b[pos + 3u];
        }
    memcpy(q->cur, b + pos, NTRK); pos += NTRK;
    memcpy(q->scene, b + pos, PROJ_SCENES); pos += PROJ_SCENES;
    q->sel = b[pos++]; q->song = b[pos++];
    if (!proj_ent_ok(q)) return 0;
    if (f == &PROJ_SKF5 && ((b[pos] != 0u && b[pos] != PROJ_DX_MARK) ||
        (b[pos] == PROJ_DX_MARK && !dx_kit_ok((const dx_lane_t *)(b + pos + 1u))))) return 0;
    if (b[pos] == PROJ_DX_MARK && dx_kit_ok((const dx_lane_t *)(b + pos + 1u))) {
        memcpy(q->dx, b + pos + 1u, sizeof q->dx);
        q->dx_on = 1;
    }
    pos += 1u + sizeof q->dx;
    for (t = 0; t < NTRK; t++)
        for (e = 0; e < FM6_PACKED; e++) {
            q->arp[t][e >> 3] |= (uint8_t)((b[pos] >> 7) << (e & 7u));   /* ((custom) ARP STEP, as proj_pack4 */
            q->fm6[t][e] = b[pos++] & 0x7Fu;
        }
    for (e = 0; e < G_COUNT; e++)
        q->g[e] = GP[e].def;
    if (!(n = gsid_get(q->g, b + pos, end - pos))) return 0;
        pos += n;
    for (t = 0; t < NTRK; t++) {
        if (end - pos < 3u) return 0;
        q->t[t].engine = b[pos]; q->t[t].preset = b[pos + 1u];
        q->t[t].user = b[pos + 2u] <= UP_SLOTS ? b[pos + 2u] : 0u;   /* ((#20) past the slots: none, the project still loads) */
        pos += 3u;
        if (q->t[t].engine >= NENGINES) return 0;
        for (e = 0; e < P_COUNT; e++)
            q->t[t].p[e] = param_desc_of(q->t[t].engine, e)->def;
        if (!(n = sid_get(q->t[t].p, b + pos, end - pos, sid_lanes(q->t[t].engine)))) return 0;
        pos += n;
    }
    if (f == &PROJ_SKF5) {
        if (pos + 1u + sizeof q->dx_other > end || b[pos] > 1u) return 0;
        q->dx_per_track = b[pos++];
        if (q->dx_per_track) {
            memcpy(q->dx_other, b + pos, sizeof q->dx_other);
            for (t = 0; t < NTRK - 1u; t++)
                if (!dx_kit_ok(q->dx_other[t])) return 0;
        }
    }
    {
        char nm[PROJ_NAME_LEN + 1u];
        memcpy(q->name, nm, proj_name_get(nm, b + end));
    }
    q->local_patterns=ps_raw_local(b);
    if(q->local_patterns)ps_copy_map(q->pattern,b);
    q->sum = proj_sum(q);
    return 1;
}

static int proj_pack2(project_store_t *out, const project_t *q, const proj_fmt_t *f)
{
    return f == PROJ_SKF && proj_pack4(out, q, f);
}

static uint32_t proj_slot_refs(uint32_t id)
{
    uint32_t sl, i, n = 0;
    if(ps_local)return 0;
    for (sl = 0; sl < PROJECT_SLOTS; sl++) {
        const uint8_t *b = proj_at(sl)->raw;
        if (!proj_fmt_of(b, sizeof(project_store_t))) continue;
        for (i = 0; i < NTRK * NENT; i++) n += b[PROJ_ENT4 + 4u * i] == id + 1u;
    }
    return n;
}

static int proj_unpack2(project_t *q, const uint8_t *b, const proj_fmt_t *f)
{
    return f == PROJ_SKF && proj_unpack4(q, b, f);
}

#ifndef PROJ_HOST

static project_t proj_scratch;              /* decoded main-loop work, never audio ISR */
static char proj_name[PROJ_NAME_LEN + 1u]    /* the name of the music as it is now (loaded, saved, the editor's */
    __attribute__((section(".pool")));       /* runtime restore); "" = none. A save takes it unless one is given */
#define PROJ_NO_SLOT 0xFFu
static uint8_t proj_cur = PROJ_NO_SLOT;      /* the slot the music was loaded from or last saved to (a rename of it
                                              * renames the music too); PROJ_NO_SLOT none (the editor's restore) */
static union {                               /* serialized main-loop work; no retained expansion */
    project_store_t s;
    uint8_t raw[3840];                         /* (the staging of a backup object, up to a storage object: editor_backup.c) */
} proj_wire_u;
#define proj_wire (proj_wire_u.s)
static uint8_t proj_wire_gen;                /* +1 whenever proj_wire is rewritten (a backup's runtime copy lives there) */

static void proj_bound(project_t *q)
{
    uint32_t t, i;
    for (t = 0; t < NTRK; t++) {
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(q->t[t].engine % NENGINES, i);
            q->t[t].p[i] = (int16_t)param_fit(d, q->t[t].p[i]);   /* (a retired KIT: the kit it plays) */
        }
    }
    q->sum = proj_sum(q);
}

#if UNDERTOW_FLASH

static void proj_fetch(uint32_t slot)
{
    project_store_t *q = proj_at(slot);
    const proj_fmt_t *f;
    int n;
    proj_wire_gen++;
    n = st_load(proj_object(slot), proj_wire_u.raw, sizeof proj_wire_u.raw);   /* ((2.0) a longer one too) */
    f = proj_fmt_of(proj_wire_u.raw, n);
    if (!proj_import(&proj_scratch, proj_wire_u.raw, n))
        q->align = 0;
    else {
        proj_bound(&proj_scratch);
        if (!proj_pack2(q, &proj_scratch, f))
            memset(q->raw, 0, 4);
    }
}
#endif

static void project_capture(project_t *p)
{
    pb_close(0);
    uint32_t i;
    uint32_t f = motion_guard();
    memset(p, 0, sizeof *p);
    p->magic = PROJ_MAGIC;
    p->size = sizeof *p;
    for (i = 0; i < G_COUNT; i++)
        p->g[i] = song.g[i];
    p->sel = song.sel;
    p->parts = PROJ_PARTS;
    p->phys = PROJ_PHYS;
    for (i = 0; i < NTRK; i++) {
        for (uint32_t j = 0; j < P_COUNT; j++) p->t[i].p[j] = motion_base_value(&trk[i], j);
        p->t[i].engine = trk[i].eng_req;
        p->t[i].preset = trk[i].preset;
        p->t[i].user = (uint8_t)(user_of(&trk[i]) < UP_SLOTS ? user_of(&trk[i]) + 1u : 0u);   /* ((2.0, #20)) */
        fm6_pack(fm6_patch[i], p->fm6[i]);
        arp_pat_put(i, p->arp[i]);                    /* ((custom) ARP STEP) */
    }
    motion_unguard(f);
    memcpy(p->name, proj_name, str_len(proj_name));
    memcpy(p->ent, lists.ent, sizeof p->ent);      /* (phase 5) each track's list, the entry it is on, SONG */
    memcpy(p->snd, lists.snd, sizeof p->snd);      /* ((2.0, #30) the entries' sounds) */
    memcpy(p->cur, lists.cur, sizeof p->cur);
    p->song = lists.song;
    memcpy(p->scene, lists.scene, sizeof p->scene);  /* (the scenes too: the project's) */
    for (i = 1; i < NTRK; i++)
        if (memcmp(dx_kits[0], dx_kits[i], sizeof DX_KIT_DEF)) p->dx_per_track = 1;
    if (p->dx_per_track) memcpy(p->dx_other, dx_kits + 1, sizeof p->dx_other);
    if (memcmp(dx_kits[0], DX_KIT_DEF, sizeof DX_KIT_DEF)) {   /* (phase 7) the DRUM-X kit, when not the factory's (none: */
        p->dx_on = 1;                              /* the factory's when loaded; a project of before as it was) */
        memcpy(p->dx, dx_kits[0], sizeof p->dx);
    }
    if(ps_local){p->local_patterns=1;memcpy(p->pattern,ps_active,sizeof p->pattern);}
    p->sum = proj_sum(p);
}

/* the music as it is now -> slot, named `name` (0: the current name; "" none); 0 saved, nonzero refused or failed.
 * The current name becomes the saved one */
static void project_clean(void);
static int project_save_as(uint32_t slot, const char *name)
{
    if (slot >= PROJECT_SLOTS) { return 1; }
#if UNDERTOW_FLASH
    if (slot >= 4u && !flash_ok) { ui_message("NO PROJECT FLASH"); return 1; }
#endif
    project_t *p = &proj_scratch;
    int kr;
    if (transport_busy()) {                            /* a flash erase silences the audio and stalls the */
        ui_message("STOP TO SAVE");                     /* sequencer (storage_hw.c): only while stopped */
        return 1;
    }
    if (PS_ENABLED && ps_ensure()) {ui_message("PROJECT STORAGE ERROR");return 2;}
    if ((kr = keep_all()) != 0) {                      /* (phase 5) the tracks' patterns first: a project names them */
        ui_way(kr == 1 ? "PATTERNS FULL" : "SAVE ERROR", kr == 1 ? WAY_PATTERNS : "");
        return kr;
    }
    project_capture(p);
    if (name) {
        memset(p->name, 0, sizeof p->name);
        memcpy(p->name, name, str_len(name) < PROJ_NAME_LEN ? str_len(name) : PROJ_NAME_LEN);
    }
    proj_wire_gen++;
    if (!proj_pack2(&proj_wire, p, PROJ_SKF)) { ui_message("SAVE FORMAT ERROR"); return 2; }
    if(PS_ENABLED && ps_snapshot(proj_wire.raw,1)){ui_message("PROJECT STORAGE FULL");return 2;}

#if UNDERTOW_FLASH
    if (flash_ok) {
        if (st_save(proj_object(slot), &proj_wire, PROJ_SKF->size)) {
            ui_message("SAVE ERROR");
            return 2;
        }
        memcpy(proj_at(slot), &proj_wire, sizeof proj_wire);
        proj_name_get(proj_name, (const uint8_t *)p->name);
        proj_cur = (uint8_t)(slot % PROJECT_SLOTS);
        project_clean();
        ui_message("SAVED");
        return 0;
    }
#endif
    memcpy(proj_at(slot), &proj_wire, sizeof proj_wire);
    proj_name_get(proj_name, (const uint8_t *)p->name);
    proj_cur = (uint8_t)(slot % PROJECT_SLOTS);
    project_clean();
    ui_message("SAVED UNTIL POWER OFF");
    return 0;
}
static int project_save(uint32_t slot) { return project_save_as(slot, 0); }
static void project_cur_name(char *b) { str_cpy(b, proj_name, PROJ_NAME_LEN + 1u); }   /* b: 13 bytes */

static int project_name(uint32_t slot, char *b)
{
    if (slot >= PROJECT_SLOTS) { b[0] = 0; return 0; }
    b[0] = 0;
    if (!proj_import(&proj_scratch, proj_at(slot), sizeof(project_store_t))) {
        return 0;
    }
    proj_name_get(b, (const uint8_t *)proj_scratch.name);
    return 1;
}

/* a stored project renamed in place (nothing else of it changes; the music playing is not touched, but the slot
 * it was loaded from / saved to: its name is the new one, the next SAVE's prefill): 0 done, 1 refused (playing,
 * an empty slot), 2 failed (the slot as it was) */
static int project_rename(uint32_t slot, const char *name)
{
    if (slot >= PROJECT_SLOTS) { return 1; }
    project_t *p = &proj_scratch;
    const proj_fmt_t *f = proj_fmt_of(proj_at(slot), sizeof(project_store_t));
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return 1;
    }
    if (!proj_import(p, proj_at(slot), sizeof(project_store_t))) {
        ui_message("EMPTY SLOT");
        return 1;
    }
    memset(p->name, 0, sizeof p->name);
    memcpy(p->name, name, str_len(name) < PROJ_NAME_LEN ? str_len(name) : PROJ_NAME_LEN);
    proj_wire_gen++;
    if (!proj_pack2(&proj_wire, p, f)) { ui_message("SAVE FORMAT ERROR"); return 2; }
#if UNDERTOW_FLASH
    if (flash_ok && st_save(proj_object(slot), &proj_wire, f ? f->size : sizeof proj_wire)) {
        ui_message("SAVE ERROR");
        return 2;
    }
#endif
    memcpy(proj_at(slot), &proj_wire, sizeof proj_wire);
    if (proj_cur == (slot % PROJECT_SLOTS)) {                      /* (the music's name too: as it was, saved or not) */
        int was = !project_changed();
        proj_name_get(proj_name, (const uint8_t *)p->name);
        if (was)
            project_clean();
    }
#if UNDERTOW_FLASH
    if (flash_ok) { ui_message("RENAMED"); return 0; }
#endif
    ui_message("RENAMED UNTIL POWER OFF");
    return 0;
}

static int project_restore_runtime(const project_t *input)
{
    project_t *p = &proj_scratch;
    uint32_t i, k;
    if (!proj_ok(input) || !proj_engines_ok(input)) return 1;
    if (p != input) memcpy(p, input, sizeof *p);
    if(PS_ENABLED&&p->local_patterns&&!ps_map_ok(p->pattern))return 1;
    transport_req = 2;
    panic_req = (1u << NTRK) - 1u;
    fm1_irq_off();                                      /* the audio ISR must not see half a project */
    arp_preview.active = 0;
    memset(arp_seq_profile, 0, sizeof arp_seq_profile);
    seq_stop();
    gen_exit();
    launch_drop();                                      /* (Undertow) the bank's staged patterns: not over it (launch.c) */
    transport_req = 0;
    memset(&motion, 0, sizeof motion);                  /* ((2.0) the patterns hold it: each track's, as it loads) */
    memset(motion_active, 0, sizeof motion_active);
    motion_base_valid = 0;
    memcpy(lists.ent, p->ent, sizeof lists.ent);       /* (phase 5) the lists; the tracks on no pattern yet */
    memcpy(lists.snd, p->snd, sizeof lists.snd);       /* ((2.0, #30) the entries' sounds) */
    memcpy(lists.cur, p->cur, sizeof lists.cur);
    lists.song = p->song;
    memcpy(lists.scene, p->scene, sizeof lists.scene);
    scene_forget();
    memset(trk_pid, 0, sizeof trk_pid);
    motion_lost = 0;
    for (i = 0; i < G_COUNT; i++)                       /* ((Undertow U3, R8) not the unit's CLOCK MIDI IN TUNE: ui.c) */
        if (i != G_SLOT && i != G_LOAD && i != G_SAVE && !unit_g_id(i))
            song.g[i] = (int16_t)clamp(p->g[i], GP[i].min, GP[i].max);
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        const proj_trk_t *s = &p->t[k];
        uint32_t e = s->engine;                         /* (< NENGINES: proj_engines_ok) */
        t->eng_req = (uint8_t)e;
        t->user = s->user && up_used(s->user - 1u) && up_engine(s->user - 1u) == e ? s->user : 0u;   /* ((2.0, #20)
                                                         * the user sound it came from, while that slot still holds one
                                                         * of its engine: HOME and EDIT name it; else none, as before) */
        for (i = 0; i < P_COUNT; i++) {                 /* every value back inside its range (param_fit) */
            const param_desc_t *d = param_desc_of(e, i);
            t->p[i] = (int16_t)param_fit(d, s->p[i]);
        }
        t->preset = (uint8_t)(ENGINES[e]->npresets ? (s->preset >= PROJ_DEF_KEEP ? 0u : s->preset) % ENGINES[e]->npresets : 0u);
        memset(t->step, 0, sizeof t->step);             /* ((2.0) none until its pattern loads, below) */
        for (i = 0; i < NSTEP; i++)
            t->step[i].time = ST_REST;
        {   /* the project's own FM6 patch, never reloaded from SLOT: F n if it is that factory patch, else OWN */
            uint8_t v[FP_SIZE + 1u];
            fm6_unpack(p->fm6[k], v);
            fm6_set_patch(k, v);
            fm6_adopt(k);
        }
        arp_pat_get(k, p->arp[k]);                      /* ((custom) ARP STEP) */
        arp_spos[k] = 0;
    }
    sel_set((uint8_t)(p->sel < NTRK ? p->sel : 0u));
    for (i = 0; i < NTRK; i++) {
        const dx_lane_t *kit = p->dx_on && dx_kit_ok(p->dx) ? p->dx : DX_KIT_DEF;
        if (i && p->dx_per_track && dx_kit_ok(p->dx_other[i - 1u])) kit = p->dx_other[i - 1u];
        memcpy(dx_kits[i], kit, sizeof DX_KIT_DEF);
    }
    fm1_irq_on();
    if(PS_ENABLED && p->local_patterns){if(!proj_pack2(&proj_wire,p,PROJ_SKF)||ps_select(proj_wire.raw))return 1;}
    proj_name_get(proj_name, (const uint8_t *)p->name);
    proj_cur = PROJ_NO_SLOT;                            /* (project_load: its slot) */
    undo_clear();                                       /* (ui.c) the undo copies belong to the old project */
    undo_depth++;                                       /* and these loads take none */
    for (k = 0; k < NTRK; k++) {                        /* the power-on sounds: format 1 (tracks 2..4), old drums */
        track_t *t = &trk[k];
        if (p->t[k].preset == PROJ_DEF_SOUND) {
            apply_preset_to(t, TRK_DEF[k][1]);
            track_defaults_steps(t);
        }
        {
            uint32_t id = ent_pat(k, lists.cur[k]);
            if (id != PAT_NONE && pool_used(id))
                (void)pat_load(t, id);
        }
    }
    undo_depth--;
    sync_reload = 1;
    ui.force = 1;
    ui_message("LOADED");
    memset(snd_said, 0, sizeof snd_said);               /* a missing sample is said again, after LOADED */
    return 0;
}
static void project_load(uint32_t slot)
{
    if (slot >= PROJECT_SLOTS) { return; }
    pb_close(0);
    if(PS_ENABLED&&ps_ensure()){ui_message("PROJECT STORAGE ERROR");return;}
    mom_back(0);                                  /* ((1.3) MOMENTARY: the values as they were, then the load) */
    memset(drum_mute, 0, sizeof drum_mute);       /* ((1.3) the DRUM lanes' mutes, performance state) */
#if UNDERTOW_FLASH
    if (flash_ok) proj_fetch(slot);
#endif
    if (!proj_import(&proj_scratch, proj_at(slot), sizeof(project_store_t))) {
        ui_message("EMPTY SLOT");   /* ((2.0) converted by the editor's Restore) */
        return;
    }
    proj_bound(&proj_scratch);                          /* a retained RAM slot of an older format: as from flash */
    transport_stop_now();                               /* (phase 5) stopped first (the ISR swaps nothing more, the */
    (void)stage_cancel();                               /* steps are still while kept), nothing staged comes in; */
                                                        /* what the tracks have kept (a swap made: what went out) */
    if (keep_all() == 1) {
        ui_way("PATTERNS FULL", WAY_PATTERNS);
        return;
    }
    if (!project_restore_runtime(&proj_scratch)) {
        proj_cur = (uint8_t)(slot % PROJECT_SLOTS);
        project_clean();
    }else ui_message("PATTERN DATA ERROR");
}

/* settings + learned panel table: one flash object. The flash copy wins at
 * boot (the .noinit copies are garbage after a power-off). */
#include "settings_persist.c"
#if UNDERTOW_FLASH && UNDERTOW_SLICE
#include "slice_store.c"                          /* SLICE's MAN slices, kept in the user slots */
#endif
#if UNDERTOW_FLASH
static sks_t persist_saved;
static uint8_t persist_pending;                 /* 1 requested, 2 waiting after a flash error */
static uint32_t persist_retry_ms;              /* last settings edit or failed attempt */
#define SETTINGS_IDLE_MS 1000u
#endif

static void persist_boot(void)                    /* before settings_init / panel_init */
{
#if UNDERTOW_FLASH
    sks_t p;
    uint32_t f = irq_save();
#if BOARD_SMK37
    flash_ok = FL_JEDEC_OK(FL_FAR(fl_jedec_ram)());      /* the SMK-37's part (or the FM-1's): fm1_flash_map.h */
#else
    {   /* the Puya P25Q80, or ((2.2, #96) newer FM-1s) the UC25HQ80: else stay RAM-only (fm1_flash_map.h FL_JEDEC_OK,
         * which the builds without the flash map, the web emulator and converter, don't see) */
        uint32_t id = FL_FAR(fl_jedec_ram)();
        flash_ok = id == 0x856014u || id == 0xB36014u;
    }
#endif
    irq_restore(f);
    if (!flash_ok)
        return;
#if !BOARD_SMK37
    { /* Mirrored owners live outside the sample bank. A settings save erases
       * only one, and stamps it again before its A/B commit header. */
        const uint32_t owner[2] = {FL_LAYOUT_TAG_OFF, FL_LAYOUT_TAG2_OFF};
        uint32_t tag[2] = {0, 0};
        _Static_assert(sizeof(sks_t) <= ST_PAYLOAD_MAX - 256u, "settings must leave their owner footer free");
        for (uint32_t i=0;i<2;i++) if (st_read(owner[i], &tag[i], 4)) {flash_ok=0;return;}
        if (tag[0] != FL_LAYOUT_TAG_MAGIC && tag[1] != FL_LAYOUT_TAG_MAGIC) {
            for (uint32_t off=FL_DATA_LO; off<FL_GLOB_HI; off+=ST_SECTOR) {
                if (!FL_STORE_OK(off, ST_SECTOR)) continue;
                if (st_erase(off)) {flash_ok=0;return;}
                fm1_wdt_feed();
            }
            tag[0]=tag[1]=0;
        }
        for (uint32_t i=0;i<2;i++) if (tag[i] != FL_LAYOUT_TAG_MAGIC) {
            uint32_t marker=FL_LAYOUT_TAG_MAGIC;
            if (st_erase(owner[i] & ~4095u) || st_prog(owner[i], &marker, 4)) {flash_ok=0;return;}
            fm1_wdt_feed();
        }
    }
#endif
    fl_plain_window_init();                        /* flash above 0x97000 (SMK 0x9D000) reads as plaintext through XIP
                                                    * (user sample sets are played from there) */
#if BOARD_SMK37
    st_owner_check();                              /* never parse another firmware's store (storage.c) */
#endif
#if UNDERTOW_SLICE
    slc_store_boot();                              /* (the scans read each slot's stored slices) */
#endif
    {
        int n = st_load(OBJ_SETTINGS, &p, sizeof p);
        if (settings_import(&p, n)) {
            persist_saved = p;
            settings_export(&persist_saved);
        }
    }
    {   /* Flash commits are authoritative, including after an interrupted warm reset. */
        uint32_t i;
        for (i = 0; i < 4u; i++)proj_fetch(i);
    }
    { uint32_t k; for (k = 0; k < SMP_USER_SLOTS; k++) smp_user_scan(k); }
    up_boot();                                     /* user presets */
#endif
}

static int project_used(uint32_t slot)
{
    if (slot >= PROJECT_SLOTS) { return 0; }
    return proj_import(&proj_scratch, proj_at(slot), sizeof(project_store_t));
}

static int autosave_quiet(void);
static void settings_poll(void)
{
#if UNDERTOW_FLASH
    sks_t p;
#if UNDERTOW_SLICE
    slc_store_poll();                              /* SLICE's slices edited on the SLICES page */
#endif
    if (!persist_pending || !flash_ok || transport_busy())
        return;
    p = persist_saved;
    settings_export(&p);
    if (!memcmp(&p, &persist_saved, sizeof p)) {
        persist_pending = 0;
        return;                                    /* unchanged: no erase cycle */
    }
    /* Boot-critical CPU/clock changes must be durable before RESTART is shown.
     * Failed writes always retain the retry delay, including these exceptions. */
    int urgent = (p.s.cpu ^ persist_saved.s.cpu) & 1u;
    if ((uint32_t)(fm1_ms - persist_retry_ms) < SETTINGS_IDLE_MS &&
        (persist_pending == 2u || !urgent)) return;
    if (!urgent && !autosave_quiet()) return;
    if (st_save(OBJ_SETTINGS, &p, sizeof p) == 0) {
        persist_saved = p;
        persist_pending = 0;
    } else {
        persist_pending = 2;
        persist_retry_ms = fm1_ms;
    }
#endif
}

static void settings_save(void)
{
#if UNDERTOW_FLASH
    persist_pending = 1;
    persist_retry_ms = fm1_ms;
#endif
    settings_poll();
}

/* The autosave (1.2, Discussion #130): the music as it is (what a project holds: every track's sound, steps, LEN DIV
 * SWING GATE, mix, the song, the automation and locks, the FM6 patches, the name) kept in its own storage object
 * (OBJ_AUTOSAVE, A/B at 0xE5000 / 0xE6000, separate from the project slots), and put back at power-on
 * (autosave_boot) with MENU > SYSTEM > RESTORE LAST ON (the default). Flash wear: a 4 KiB erase per write, the two
 * sectors taking turns, so a write only when
 *   - something a project holds changed since the last one (autosave_sig: a hash of those values, no copy; not the
 *     selected track, nor the PROJECT page's own controls),
 *   - and it has stayed the same for AS_IDLE_MS (2 s) with the transport stopped, no key or button down, no voice
 *     sounding and no editor transfer (a backup or a sample: autosave_hold); an erase stops the audio for its
 *     ~40 ms, as every save does, so it never happens while anything plays,
 *   - and at least AS_GAP_MS (20 s) after the one before (AS_RETRY_MS after a failed write);
 *   - (2.0) after a save, a load or NEW (autosave_soon): idle AS_SOON_MS (1 s), no gap.
 * So at most three writes a minute while editing, none while playing or idle: about 100,000 erase cycles per sector
 * give over 200,000 writes, three a minute for 8 hours a day for over four months, far more with real pauses. ((2.0,
 * the user's pick on the unit, 2026-10-24: a DRUM-X switch and a pan, the unit off two seconds on, both lost; 1.2 had
 * 10 s and a minute: a minute's edits lost, a year's wear at the worst).
 * RESTORE LAST OFF writes none (and restores none). Never after a crash, a hang or a failed boot (main.c): the music
 * that was playing then could be what crashed. Checked every AS_POLL_MS; the main loop only (never the audio ISR).
 * (Undertow phase 5) The steps are the patterns' (bank.c): each write is a round, the patterns the tracks changed kept
 * first (a chunk of them a poll, each an erase in the pool's rotating sectors), then the project; RESTORE LAST OFF
 * keeps the patterns all the same. Patterns waiting with no slot free for another: the round does not wait its gap */
#define AS_POLL_MS 250u
#define AS_IDLE_MS 2000u
#define AS_GAP_MS 20000u
#define AS_RETRY_MS 30000u
#define AS_SOON_MS 1000u
static struct {
    uint32_t saved, seen;                        /* the signature written last (or loaded at power-on), seen last */
    uint32_t t, last, poll;                      /* fm1_ms: seen changed / busy, the last round, the last check */
    uint32_t writes;                             /* (written since power-on: the host tests count them) */
    uint8_t wrote, err;                          /* a round since power-on (last is valid); the last one failed */
    uint8_t round;                               /* (phase 5) a round going on: the patterns, then the project */
    uint8_t soon;                                /* (2.0) a save asked for one: idle AS_SOON_MS, no gap */
} as __attribute__((section(".pool")));
/* (2.0, the unit 2026-10-24: a user sound saved on T1, the unit switched off at once, T1 came back ACID) a save, a load
 * or NEW (SAVE > USER, SAVE > PROJECT) brings the autosave up to date within a second: the music as it is then comes
 * back at power-on. The user's own act, a flash write already: no wear to speak of */
static void autosave_soon(void) { as.soon = 1; }

static uint32_t as_mix(uint32_t h, const void *p, uint32_t n)   /* FNV-1a, continued */
{
    const uint8_t *b = p;
    while (n--) {
        h ^= *b++;
        h *= 16777619u;
    }
    return h;
}

/* what an autosave would hold, hashed (no copy, no RAM): project_capture's values */
#ifndef AS_HASH_TRACE
#define AS_HASH_TRACE() ((void)0)
#endif
static uint32_t autosave_sig(void)
{
    AS_HASH_TRACE();
    uint32_t h = 2166136261u, i, j;
    for (i = 0; i < NTRK; i++) {
        const track_t *t = &trk[i];
        for (j = 0; j < P_COUNT; j++) {
            int16_t v = motion_base_value(t, j);
            h = as_mix(h, &v, sizeof v);
        }
        h = as_mix(h, &t->eng_req, 1);
        h = as_mix(h, &t->preset, 1);
        h = as_mix(h, &t->user, 1);
        h = as_mix(h, t->step, sizeof t->step);
        h = as_mix(h, fm6_patch[i], sizeof fm6_patch[i]);
    }
    h = as_mix(h, dx_kits, sizeof dx_kits);             /* (phase 7) the DRUM-X kit */
    for (i = 0; i < G_COUNT; i++)                       /* ((Undertow U3) not the unit's CLOCK MIDI IN TUNE, ui.c) */
        if (i != G_SLOT && i != G_NAME && i != G_LOAD && i != G_SAVE && !unit_g_id(i))
            h = as_mix(h, &song.g[i], sizeof song.g[i]);
    h = as_mix(h, &motion, sizeof motion);
    h = as_mix(h, &lists, sizeof lists);              /* (phase 5) the lists, the patterns the tracks are on */
    h = as_mix(h, trk_pid, sizeof trk_pid);
    if(ps_local)h=as_mix(h,ps_active,sizeof ps_active);
    i = (ui_prefs & PREF_RESTORE_OFF) != 0;           /* (RESTORE LAST back ON: a round, the project written) */
    h = as_mix(h, &i, sizeof i);
    return as_mix(h, proj_name, sizeof proj_name);
}

/* (Undertow U3, the review's A2) the project the music is: the slot it was saved to or loaded from (proj_cur), and whether
 * it changed since (autosave_sig against its value then, looked at every 250 ms): the header's letter and dot
 * (ui_blocks.c), and the LOAD dialog asks only then (ui_input.c). Kept over a power cycle with the autosave in settings
 * bytes no engine uses ((2.0) SKS1's restore_slot, restore_clean): [15][0] the slot + 1 (0 none), [15][1..4] the value.
 * Unknown (none kept, another slot's music restored): changed, so nothing is lost without a question */
static uint32_t pj_clean __attribute__((section(".pool")));
static uint32_t pj_at __attribute__((section(".pool")));    /* fm1_ms | 1 of the last look; 0 none */
static uint8_t pj_dirty __attribute__((section(".pool")));
static void project_clean(void)                     /* a save or a load: the music is proj_cur's */
{
    pj_clean = autosave_sig();
    pj_dirty = 0;
    pj_at = fm1_ms | 1u;
    favorites.factory[15][0] = (uint8_t)(proj_cur < PROJECT_SLOTS ? proj_cur + 1u : 0u);
    memcpy(&favorites.factory[15][1], &pj_clean, 4);
    settings_save();
    autosave_soon();
}
static int project_dirty(void)
{
    if (!pj_at || fm1_ms - pj_at >= 250u) {
        pj_at = fm1_ms | 1u;
        pj_dirty = autosave_sig() != pj_clean;
    }
    return pj_dirty;
}
static int project_changed(void)                    /* (now, not as last looked: a dialog's question) */
{
    pj_at = 0;
    return project_dirty();
}
static uint32_t project_mark(void)
{
    return proj_cur < PROJECT_SLOTS ? ('A' + proj_cur) | (uint32_t)project_dirty() << 8 : 0u;
}
/* power-on, the autosave back (autosave_boot): the slot it was and its value then; nothing restored: the music as it is
 * now (nothing there to lose) */
static void project_mark_boot(int restored)
{
    uint32_t k = favorites.factory[15][0];
    pj_at = 0;
    if (!restored) {
        pj_clean = autosave_sig();
        return;
    }
    pj_clean = 0;
    if (k >= 1u && k <= PROJECT_SLOTS && project_used(k - 1u)) {
        proj_cur = (uint8_t)(k - 1u);
        memcpy(&pj_clean, &favorites.factory[15][1], 4);
    }
}

/* (1.2.1, #6) SAVE > PROJECT's DELETE: the slot emptied, in flash (an empty record: st_load reads 0) and in its RAM copy
 * (.noinit, kept over a warm reset; persist_boot and project_load read the flash only when it is empty). The music
 * playing stays; if it was this slot's it is on no slot now, and unknown counts as changed (project_dirty: nothing is
 * lost without a question). Patterns only it named stay in the pool, unused (PATTERNS can clear them).
 * 0 done, 1 refused (playing, an empty slot), 2 failed (the slot as it was) */
static int project_erase(uint32_t slot)
{
    if (slot >= PROJECT_SLOTS) { return 1; }
    slot %= PROJECT_SLOTS;
    if (transport_busy()) {
        ui_message("STOP TO DELETE");
        return 1;
    }
    if (!project_used(slot)) {
        ui_message("EMPTY SLOT");
        return 1;
    }
#if UNDERTOW_FLASH
    if (flash_ok && st_save(proj_object(slot), &proj_wire, 0)) {
        ui_message("DELETE ERROR");
        return 2;
    }
#endif
    memset(proj_at(slot), 0, sizeof(project_store_t));
    if (proj_cur == slot) {
        proj_cur = PROJ_NO_SLOT;
        pj_clean = autosave_sig() + 1u;
        pj_at = 0;
    }
#if UNDERTOW_FLASH
    if (flash_ok) { ui_message("PROJECT DELETED"); return 0; }
#endif
    ui_message("DELETED UNTIL POWER OFF");
    return 0;
}

/* (1.2.1, #6) SAVE > PROJECT's NEW (KNOB 3 on an empty slot): the power-on project (undertow_init: the tracks' default
 * sounds, no steps, no lists, no motion, no scenes, the default DRUM-X kit), the way a load puts one in (stopped, the
 * tracks' patterns kept first, the ISR kept out while the sequencer's state changes). The unit's CLOCK MIDI IN TUNE and
 * SAVE's slot stay; unnamed and on no slot until SAVE writes one, with nothing to lose (clean) */
static void project_new(void)
{
    uint32_t i, k;
    mom_back(0);                                  /* ((1.3) MOMENTARY: as project_load) */
    memset(drum_mute, 0, sizeof drum_mute);
    transport_stop_now();
    if(PS_ENABLED&&ps_ensure()){ui_message("PROJECT STORAGE ERROR");return;}
    (void)stage_cancel();
    if (keep_all() == 1) {
        ui_way("PATTERNS FULL", WAY_PATTERNS);
        return;
    }
    transport_req = 2;
    panic_req = (1u << NTRK) - 1u;
    fm1_irq_off();
    seq_stop();
    gen_exit();
    launch_drop();
    transport_req = 0;
    memset(&motion, 0, sizeof motion);
    memset(motion_active, 0, sizeof motion_active);
    motion_base_valid = 0;
    motion_lost = 0;
    lists_clear();
    if(PS_ENABLED)(void)ps_select(0);
    scene_forget();
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_LOAD && i != G_SAVE && !unit_g_id(i))
            song.g[i] = GP[i].def;
    dx_kits_reset();
    sel_set(0);
    fm1_irq_on();
    undo_clear();
    undo_depth++;                                       /* (no undo copies of these loads) */
    fm6_init();
    for (k = 0; k < NTRK; k++) {                        /* (as undertow_init; the engine switch is the ISR's, faded) */
        track_t *t = &trk[k];
        track_defaults(t);
        t->user = 0;
        set_engine_of(t, TRK_DEF[k][0]);
        apply_preset_to(t, TRK_DEF[k][1]);
        track_defaults_steps(t);
    }
    undo_depth--;
    proj_name[0] = 0;
    proj_cur = PROJ_NO_SLOT;
    project_clean();
    sync_reload = 1;
    ui.force = 1;
    ui_message("NEW PROJECT");
    memset(snd_said, 0, sizeof snd_said);
}

/* nothing going on that an erase (the audio stopped ~40 ms) would be heard in, or would race */
static __attribute__((noinline,minsize)) int autosave_quiet(void)
{
    uint32_t k, i;
    if (pb.open || project_transfer_busy || transport_busy() || fm1_in.notes || fm1_in.buttons)
        return 0;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NVOICE; i++)
            if (trk[k].v[i].active)
                return 0;
    return 1;
}

static void autosave_hold(void) { as.t = fm1_ms; }   /* the editor's transfers: their staging RAM is proj_wire */

/* main loop, every pass (after settings_poll) */
static void autosave_poll(void)
{
#if UNDERTOW_FLASH
    uint32_t sig, w;
    int rc;
    if (!flash_ok || fm1_ms - as.poll < AS_POLL_MS)
        return;
    as.poll = fm1_ms;
    /* Every mutation is still covered by the fallback hash once quiet. */
    if (!autosave_quiet()) { as.t = fm1_ms; return; }
    sig = autosave_sig();
    if (sig != as.seen) {
        as.seen = sig;
        as.t = fm1_ms;
        return;
    }
    if (fm1_ms - as.t < (as.soon ? AS_SOON_MS : AS_IDLE_MS))
        return;
    if (!as.round) {                                   /* (phase 5) a round: the patterns kept, one erase a poll; */
        w = keep_waiting();                            /* then the project, RESTORE LAST ON */
        if (sig == as.saved && !w) {
            as.soon = 0;                               /* ((2.0) nothing new for it: the next change waits its 2 s) */
            return;
        }
        if (w < 2u && as.wrote && !as.soon && fm1_ms - as.last < (as.err ? AS_RETRY_MS : AS_GAP_MS))
            return;                                    /* (no slot free to wait in: not the gap) */
        as.round = 1;
        as.soon = 0;
        as.last = fm1_ms;
        as.wrote = 1;
    }
    rc = keep_poll();
    sig = as.seen = autosave_sig();                    /* (the round's own change, a new pattern named: no edit) */
    if (rc == 1)
        return;
    as.round = 0;
    as.err = rc != 0;
    if (as.err)
        return;
    if (!(ui_prefs & PREF_RESTORE_OFF)) {
        project_capture(&proj_scratch);
        proj_wire_gen++;
        as.err = !proj_pack2(&proj_wire, &proj_scratch, PROJ_SKF) || (PS_ENABLED && ps_snapshot(proj_wire.raw,1)) || st_save(OBJ_AUTOSAVE, &proj_wire, PROJ_SKF->size) != 0;
        if (as.err)
            return;
        as.writes++;
    }
    as.saved = sig;
#endif
}

/* power-on, after the defaults (main.c): the autosave becomes the music when `allowed` (no crash, hang or failed boot
 * before) and RESTORE LAST is ON; an autosave that does not load (none, torn, damaged, another format) is ignored.
 * The music now (restored or not) is what is saved: nothing is written until it changes. 1 = restored */
static int autosave_boot(int allowed)
{
    int rc = 0;
#if UNDERTOW_FLASH
    if(PS_ENABLED&&flash_ok&&ps_ensure()){ui_message("PROJECT STORAGE ERROR");allowed=0;}
    if (flash_ok && allowed && !(ui_prefs & PREF_RESTORE_OFF)) {
        int n;
        proj_wire_gen++;
        n = st_load(OBJ_AUTOSAVE, &proj_wire, sizeof proj_wire);
        if (n > 0 && proj_import(&proj_scratch, &proj_wire, n)) {
            proj_bound(&proj_scratch);
            if (!project_restore_runtime(&proj_scratch)) {
                ui_message("RESTORED");
                rc = 1;
            }
        }
    }
    if (flash_ok && !allowed && !(ui_prefs & PREF_RESTORE_OFF))   /* ((Undertow U4, F5) a crash, a hang or a failed boot
                                                         * before: skipped on purpose, and said) */
        ui_way("SESSION NOT RESTORED", "IT STOPPED BEFORE");
#else
    (void)allowed;
#endif
    as.saved = as.seen = autosave_sig();
    as.t = fm1_ms;
    project_mark_boot(rc);                              /* ((Undertow U3, A2) the project it is, changed or not) */
    return rc;
}

#if UNDERTOW_FLASH
_Static_assert(sizeof(project_store_t) <= ST_PAYLOAD_MAX, "project does not fit one flash sector");
_Static_assert(sizeof(sks_t) <= ST_PAYLOAD_MAX, "settings do not fit one flash sector");
#endif
#endif /* PROJ_HOST */
