/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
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
static unsigned ps_map_key(const uint8_t *b,unsigned i){return b[PS_MAP_AT+4+i]|(unsigned)((b[PS_MAP_HIGH_AT+i/8u]>>(i%8u))&1u)<<8;}
static void ps_copy_map(uint16_t *out,const uint8_t *b){for(unsigned i=0;i<NPAT;i++)out[i]=(uint16_t)ps_map_key(b,i);}
static void ps_attach(uint8_t *b,const uint16_t *map){
 uint32_t magic=PS_MAP_MAGIC;memcpy(b+PS_MAP_AT,&magic,4);
 memset(b+PS_MAP_HIGH_AT,0,NPAT/8u);
 for(unsigned i=0;i<NPAT;i++){b[PS_MAP_AT+4+i]=(uint8_t)map[i];b[PS_MAP_HIGH_AT+i/8u]|=(uint8_t)((map[i]>>8)<<(i%8u));}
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
        if (pos + 1u + sizeof q->dx_other > (q->local_patterns?PS_MAP_HIGH_AT:PROJ_NAME_AT(f))) return 0;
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

static int proj_unpack2(project_t *q, const uint8_t *b, const proj_fmt_t *f)
{
    return f == PROJ_SKF && proj_unpack4(q, b, f);
}

