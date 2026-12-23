/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Current SID-based user sounds, sixteen records per atomic flash bank. */
#define UP_PER_BANK 16u
#define UP_PMAX 72u                              /* room for P_COUNT to grow */
#define UP_USED 0xA5u
#define UP_VER_SID 6u                            /* ((2.0) by stored id, no pattern: see the top) */
#define UP_SIDS (UP_PMAX * 2u + 32u)             /* (.. its room: the parameters' and the pattern's bytes) */
#define UP_BANK_MAGIC 0x31425055u                /* "UPB1" */
typedef struct {
    uint8_t used, ver, engine, np;               /* UP_USED, UP_VER, engine, P_COUNT when stored ((2.0) v6: the ids) */
    char name[12];                               /* ASCII 32..126, 0-padded (no 0 when 12 long) */
    uint8_t sid[UP_SIDS];
} up_rec_t;
typedef struct {
    uint32_t magic;
    uint16_t rsize, nslot;
    up_rec_t r[UP_PER_BANK];
} up_bank_t;
_Static_assert(sizeof(up_rec_t) == 192, "user preset record layout");
_Static_assert(SID_COUNT <= UP_SIDS, "user preset record: the SIDs");

#if UNDERTOW_ONDEMAND_FM6 && UNDERTOW_FLASH && !BOARD_SMK37
#define UP_CATALOGUE 1
/* The browser only needs metadata. A single foreground record is prepared
 * before entering the motion guard and borrowed until the next slot read. */
typedef struct { char name[12]; uint8_t engine, category; } up_info_t;
static up_info_t up_info[UP_SLOTS];
static up_rec_t up_cached;
static uint8_t up_cached_slot = UP_SLOTS;
static const up_rec_t *up_rec(uint32_t k);
#define UP_INFO(k) (&up_info[k])
#else
#define UP_CATALOGUE 0
static up_bank_t up_bank[UP_SLOTS / UP_PER_BANK];
#define UP_INFO(k) up_rec(k)
#endif
#if UNDERTOW_FLASH
static uint8_t up_fault;
#endif
static int up_storage_error(void)
{
#if UNDERTOW_FLASH
    return up_fault != 0;
#else
    return 0;
#endif
}

#if !UP_CATALOGUE
static up_rec_t *up_rec(uint32_t k) { return &up_bank[k / UP_PER_BANK].r[k % UP_PER_BANK]; }
#endif

static int up_valid(const up_rec_t *r)
{
    if (!(r->used == UP_USED && r->ver == UP_VER_SID && r->engine < NENGINES &&
          eng_ok(r->engine) && r->np == SID_COUNT && r->name[0])) return 0;
    for (uint32_t i = 0; i < r->np; i++) if (r->sid[i] > 191u) return 0;
    return 1;
}

#if UP_CATALOGUE
static int up_used(uint32_t k) { return k < UP_SLOTS && up_info[k].name[0]; }
#else
static int up_used(uint32_t k) { return k < UP_SLOTS && up_valid(up_rec(k)); }
#endif

/* SID 174 is reserved in this record format and maps to no sound parameter. */
#define UP_CATEGORY_SID 174u
#define UP_CATEGORY_BASE 160u
_Static_assert(SID_DCHR < UP_CATEGORY_SID && UP_CATEGORY_SID < SID_COUNT, "reserved user category SID");
#if UP_CATALOGUE
static void up_index(unsigned k, const up_rec_t *r)
{
    up_info_t *info = &up_info[k];
    memset(info, 0, sizeof *info);
    if (r && up_valid(r)) {
        memcpy(info->name, r->name, sizeof info->name);
        info->engine = r->engine;
        info->category = r->sid[UP_CATEGORY_SID];
    }
    up_cached_slot = UP_SLOTS;
}
#endif
static unsigned up_category(uint32_t k)
{
#if UP_CATALOGUE
    unsigned value = up_info[k].category;
#else
    unsigned value = up_rec(k)->sid[UP_CATEGORY_SID];
#endif
    return value > UP_CATEGORY_BASE && value < UP_CATEGORY_BASE + PC_FAVORITE
           ? value - UP_CATEGORY_BASE : PC_USER;
}

static int16_t up_value(const up_rec_t *r, uint32_t k) { return (int16_t)r->sid[k] - 64; }

/* (2.0) r as a version 6 record of the sound v (today's P_* order, each value inside its range): no pattern */
static void up_set_sound(up_rec_t *r, const int16_t *v)
{
    uint32_t s;
    r->ver = UP_VER_SID;
    r->np = (uint8_t)SID_COUNT;
    memset(r->sid, 0, sizeof r->sid);
    for (s = 0; s < SID_COUNT; s++) {                    /* ((custom) by its engine's layout: core.h sid_p_of; an id
                                                          * it leaves empty 0) */
        uint32_t k = sid_p_of(s, SID_COUNT, sid_lanes(r->engine));
        r->sid[s] = (uint8_t)((k < P_COUNT ? v[k] : 0) + 64);
    }
}

/* after loading bank b (len bytes, -1 = none): wrong shape -> empty; each record's pattern inside its fields, as
 * UP_PUT and SAVE store it (flash or a restored backup may hold anything there) */
#if !UP_CATALOGUE
static void up_bank_check(uint32_t b, int len)
{
    up_bank_t *bk = &up_bank[b];
    if (len != (int)sizeof *bk || bk->magic != UP_BANK_MAGIC || bk->rsize != sizeof(up_rec_t) || bk->nslot != UP_PER_BANK)
        memset(bk, 0, sizeof *bk);
    for (uint32_t i = 0; i < UP_PER_BANK; i++)
        if (!up_valid(&bk->r[i])) memset(&bk->r[i], 0, sizeof bk->r[i]);
}

#endif
/* the record's values in today's P_* order (mapped by count, see above; (2.0) v6 by stored id); def = the defaults */
static void up_params(const up_rec_t *r, int16_t *out, const int16_t *def)
{
    for (uint32_t i = 0; i < P_COUNT; i++) out[i] = def[i];
    for (uint32_t i = 0; i < r->np; i++) {
        uint32_t k = sid_p_of(i, r->np, sid_lanes(r->engine));
        if (k < P_COUNT) out[k] = up_value(r, i);
    }
}

static int up_name_ok(const uint8_t *s, uint32_t n)   /* 1..12 printable ASCII */
{
    uint32_t i;
    if (!n || n > 12u)
        return 0;
    for (i = 0; i < n; i++)
        if (s[i] < 32u || s[i] > 126u)
            return 0;
    return 1;
}

static void up_name(uint32_t k, char *b)
{
    const char *s = up_used(k) ? UP_INFO(k)->name : "--";
    uint32_t i;
    for (i = 0; i < 12u && s[i]; i++)
        b[i] = s[i] >= 'a' && s[i] <= 'z' ? (char)(s[i] - 32) : s[i];
    b[i] = 0;
}

/* UP_PUT arguments: slot, engine, name, P_COUNT x v14, 16 x (note, flags) [, kind, 16 x hi] -> *r, a version 6
 * record (values not yet clamped); 0 ok, 1 bad arguments (*r as it was). *slot gets the slot byte when there is one.
 * The pattern (kind 1 and its 16 bytes: a drum grid) is checked and passed over: (2.0) a user preset holds none, and
 * (2.1) past UP_PMAX * 2 values a record by count has no room left for one */
static int up_parse(const uint8_t *a, uint32_t na, up_rec_t *r, uint32_t *slot)
{
    uint32_t i, n, k, end, engine;
    int16_t v[P_COUNT];
    if (na < 3u)
        return 1;
    *slot = a[0];
    for (n = 0; 2u + n < na && a[2 + n]; n++)
        ;
    k = 3u + n;                                  /* after the name's 0 */
    end = k + 2u * P_COUNT + 32u;
    if (a[0] >= UP_SLOTS || a[1] >= NENGINES || !eng_ok(a[1]) ||
        2u + n >= na || !up_name_ok(a + 2, n) || (na != end && (na != end + 17u || a[end] > 1u)))
        return 1;                                /* ((2.0) DIGITAL: none, as up_valid) */
    for (i = 0; i < P_COUNT; i++, k += 2u) {
        int32_t value = (int32_t)((a[k] & 127u) | (a[k + 1] & 127u) << 7) - 8192;
        if (value < -64 || value > 127)
            return 1;
        v[i] = (int16_t)value;
    }
    engine = a[1];
    memset(r, 0, sizeof *r);
    r->used = UP_USED;
    r->engine = (uint8_t)engine;
    for (i = 0; i < n; i++)
        r->name[i] = (char)a[2 + i];
    up_set_sound(r, v);
    return 0;
}

#ifndef UP_HOST
static void up_values(const up_rec_t *r, int16_t *v)   /* mapped and clamped for its engine */
{
    int16_t def[P_COUNT];
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        def[i] = param_desc_of(r->engine, i)->def;
    up_params(r, v, def);
    for (i = 0; i < P_COUNT; i++)
        v[i] = (int16_t)param_fit(param_desc_of(r->engine, i), v[i]);   /* (a retired KIT: the kit it plays) */
}

#include "up_fm6.c"                            /* the FM6 user presets' patches: the same kind of store */

static void up_boot(void)                      /* persist_boot: the banks from flash */
{
#if UNDERTOW_FLASH
#if !BOARD_SMK37
    up_fault = flash_ok && upj_boot() ? 7u : 0u;
    if (!flash_ok) upf_empty();
#else
    uint32_t b;
    up_fault = 0;
    for (b = 0; b < UP_SLOTS / UP_PER_BANK; b++) {
        int n = flash_ok ? st_load(OBJ_UPRESET0 + b, &up_bank[b], sizeof up_bank[b]) : -1;
        if (n < -1) up_fault |= (uint8_t)(1u << b);
        up_bank_check(b, n);
    }
    upf_boot();                                  /* patches follow their current user preset records */
#endif
#else
    upf_boot();
#endif
#ifdef UNDERTOW_FAVORITES
    for (uint32_t k = 0; k < UP_SLOTS; k++)
        if (!up_used(k)
#if UNDERTOW_FLASH
            && !(up_fault & (1u << (k / UP_PER_BANK)))
#endif
        ) favorite_set(NENGINES, k, 0);
#endif
}

/* record k = *r (0: erase), then the bank to flash: 0 ok, 1 bad slot, 2 flash error or the transport runs (nothing
 * written), 3 no flash (kept in RAM) */
static int up_put_patch(uint32_t k, const up_rec_t *r, const uint8_t *patch)
{
#if !UP_CATALOGUE
    up_bank_t *bk;
#endif
#if UNDERTOW_FLASH
#if !BOARD_SMK37
    uint8_t packed[UPF_PK];
    const uint8_t *stored_patch = 0;
#else
    up_rec_t old;
    uint32_t magic;
    uint16_t rsize, nslot;
#endif
#endif
    if (k >= UP_SLOTS)
        return 1;
    if (transport_busy()) {                            /* no flash erase while playing (project_save) */
        ui_message("STOP TO SAVE");
        return 2;
    }
#if UP_CATALOGUE
    if (!flash_ok) return 2;
#else
    bk = &up_bank[k / UP_PER_BANK];
#endif
#if UNDERTOW_FLASH
    if (flash_ok && up_fault) return 2;
#if !BOARD_SMK37
    if (flash_ok) {
        if (r && up_valid(r) && r->engine == ENGI_FM6) {
            if (patch) {
                upf_compress(patch, packed);
                stored_patch = packed;
#if UNDERTOW_ONDEMAND_FM6
            } else if (!upj_patch_get(k, r, packed)) {
                stored_patch = packed;
#else
            } else if (upf_fm6(k) && (upf.used & (1u << k)) &&
                       upf.e[k].tag == upf_tag(r)) {
                memcpy(packed, upf.e[k].pk, sizeof packed);
                stored_patch = packed;
#endif
            }
        }
        if (upj_store(k, r, stored_patch)) return 2;
    }
#else
    old = *up_rec(k);
    magic = bk->magic;
    rsize = bk->rsize;
    nslot = bk->nslot;
#endif
#endif
#if UP_CATALOGUE
    up_index(k, r);
#else
    bk->magic = UP_BANK_MAGIC;
    bk->rsize = sizeof(up_rec_t);
    bk->nslot = UP_PER_BANK;
    if (r)
        *up_rec(k) = *r;
    else
        memset(up_rec(k), 0, sizeof(up_rec_t));
#if UNDERTOW_FLASH
#if !BOARD_SMK37
    if (flash_ok) {
#if !(UNDERTOW_ONDEMAND_FM6 && !BOARD_SMK37)
        upf.used &= ~(1u << k);
        if (stored_patch) {
            memcpy(upf.e[k].pk, stored_patch, UPF_PK);
            upf.e[k].tag = upf_tag(up_rec(k));
            upf.used |= 1u << k;
        }
#endif
    }
#else
    if (flash_ok && st_save(OBJ_UPRESET0 + k / UP_PER_BANK, bk, sizeof *bk)) {
        uint32_t b = k / UP_PER_BANK;
        int n = st_load(OBJ_UPRESET0 + b, bk, sizeof *bk);
        if (n < -1) up_fault |= (uint8_t)(1u << b);
        up_bank_check(b, n);
        if (n < -1 || magic != bk->magic || rsize != bk->rsize || nslot != bk->nslot ||
            memcmp(&old, up_rec(k), sizeof old)) up_gen++;
        return 2;
    }
#endif
#endif
#endif
    if (!r) {
#ifdef UNDERTOW_FAVORITES
        if (favorite_set(NENGINES, k, 0)) settings_save();
#endif
        uint32_t i;
        for (i = 0; i < NTRK; i++)
            if (trk[i].user == k + 1u)
                trk[i].user = 0;
    }
    up_gen++;
#if UNDERTOW_FLASH
    if (flash_ok)
        return 0;
#endif
    return 3;
}

static int up_put(uint32_t k, const up_rec_t *r) { return up_put_patch(k, r, 0); }

static void up_slot_label(char *b, uint32_t k)  /* "U07" */
{
    b[0] = 'U';
    b[1] = (char)('0' + (k + 1u) / 10u);
    b[2] = (char)('0' + (k + 1u) % 10u);
    b[3] = 0;
}

/* the automatic name of engine e's sound in slot k: engine name + slot number ("ANALOG 07"); b holds 13 */
static void up_auto_name(char *b, uint32_t e, uint32_t k)
{
    char l[4];
    e %= NENGINES;
    str_cpy(b, ENGINES[eng_ok(e) ? e : ENGI_FM6]->name, 9);   /* (a DIGITAL record plays as FM6) */
    up_slot_label(l, k);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), l + 1, 3);
}

/* the record's name = name (at most 12), 0 or "": the automatic one */
static void up_set_name(up_rec_t *r, uint32_t k, const char *name)
{
    char b[16];
    uint32_t i;
    if (!name || !name[0]) {
        up_auto_name(b, r->engine, k);
        name = b;
    }
    memset(r->name, 0, sizeof r->name);
    for (i = 0; i < 12u && name[i]; i++)
        r->name[i] = name[i];
}

static void autosave_soon(void);                       /* (project.c) */

/* the selected part's sound -> slot k (no pattern: the fields stay 0); name 0 or "": the automatic name
 * (up_auto_name); up_put's result. ((2.0, #20) Stored, the track's sound is the slot's: on it as a LOAD would put it,
 * its name on HOME, kept by a project and by RESTORE LAST, brought up to date at once) */
static int up_store(uint32_t k, const char *name)
{
    pb_close(0);
    up_rec_t r;
    int16_t v[P_COUNT];
    uint32_t i;
    memset(&r, 0, sizeof r);
    r.used = UP_USED;
    r.engine = TSEL->eng_req;
    up_set_name(&r, k, name);
    for (i = 0; i < P_COUNT; i++)
        v[i] = (int16_t)motion_base_value(TSEL, i);
    up_set_sound(&r, v);                                /* ((2.0) version 6) */
    {
        unsigned origin = user_of(TSEL);
        const engine_t *engine = ENGINES[r.engine];
        unsigned category = PC_USER;
        if (origin < UP_SLOTS && up_used(origin))
            category = up_category(origin);
        else if (TSEL->preset < engine->npresets)
            category = preset_category(&engine->presets[TSEL->preset]);
        if (category > PC_ALL && category < PC_FAVORITE)
            r.sid[UP_CATEGORY_SID] = (uint8_t)(UP_CATEGORY_BASE + category);
    }
    if (r.engine == ENGI_FM6 && TSEL->p[P_E7] == FM6_OWN && name && name[0]) {   /* (FM6 LAB) its own patch takes a
                                                         * typed name (its first 10: .syx keeps it); a factory patch
                                                         * (F n) and the automatic name leave it as it is */
        char a[16];
        up_auto_name(a, r.engine, k);
        if (!str_eq(a, name)) {
            uint32_t tr = trk_index(TSEL) % NTRK, n = str_len(name);
            uint8_t v[FP_SIZE + 1u];
            memcpy(v, fm6_patch[tr], sizeof v);
            for (i = 0; i < 10u; i++)
                v[FP_NAME + i] = (uint8_t)(i < n ? name[i] : ' ');
            fm6_set_patch(tr, v);
        }
    }
    {
        uint8_t pk[FM6_PACKED];
        const uint8_t *patch = 0;
        if (r.engine == ENGI_FM6) {
            fm6_pack(fm6_patch[(uint32_t)(TSEL - trk) % NTRK], pk);
            patch = pk;
        }
        int rc = up_put_patch(k, &r, patch);
#if !UNDERTOW_FLASH || BOARD_SMK37
        if ((rc == 0 || rc == 3) && r.engine == ENGI_FM6) {
            int u = upf_store(k, (uint32_t)(TSEL - trk));
            if (u == 2)
                rc = 2;
        }
#else
        if (rc == 3 && patch) upf_set(k, patch);
#endif
        if (rc == 0 || rc == 3) {
            for (i = 0; i < NTRK; i++)                  /* (another track on the slot plays what it had: off it) */
                if (trk[i].user == k + 1u)
                    trk[i].user = 0;
            TSEL->user = (uint8_t)(k + 1u);
            autosave_soon();
        }
        return rc;
    }
}

/* slot k renamed (name 0 or "": the automatic one), the rest as it is; up_put's result, 1 for an empty slot */
static int up_rename(uint32_t k, const char *name)
{
    up_rec_t r;
    if (!up_used(k))
        return 1;
    r = *up_rec(k);
    if (up_storage_error()) return 2;
    up_set_name(&r, k, name);
    return up_put(k, &r);
}

/* slot k -> the selected part's sound: engine and every parameter except the track's own (param_kept:
 * the mix, ARP, SCL, the pattern parameters, the SLICER). The steps stay. 0 ok, 1 empty, 2 refused: (Undertow phase 6)
 * an engine the track may not play (said; nothing changes) */
static void up_prepare_patch(uint32_t k, uint8_t *patch)
{
    const up_rec_t *r = up_rec(k);
    if (r->engine == ENGI_FM6) {
        int32_t slot = param_fit(param_desc_of(r->engine, P_E7), up_value(r, SID_E0 + 7u));
        upf_patch(k, slot, patch);
    }
}

static void up_apply_sound(track_t *t, uint32_t k, const uint8_t *patch)
{
    const up_rec_t *r = up_rec(k);
    int16_t v[P_COUNT];
    up_values(r, v);
    uint32_t guard = motion_guard();
    t->eng_req = r->engine;
    for (uint32_t i = 0; i < P_COUNT; i++)
        if (!param_kept(i))
            t->p[i] = v[i];
    t->preset = 0;
    t->user = (uint8_t)(k + 1u);
    if (r->engine == ENGI_FM6)
        upf_track_load(t, patch);
    motion_unguard(guard);
}

static int up_load(uint32_t k)
{
    track_t *t = TSEL;
    uint8_t patch[FP_SIZE + 1u];
    if (!up_used(k))
        return 1;
    if (!eng_allowed(song.sel, up_engine(k))) {
        eng_refused(up_engine(k));
        return 2;
    }
    up_prepare_patch(k, patch);
    if (up_storage_error()) {
        ui_message("SOUND READ ERROR");
        return 2;
    }
    load_begin(t, UNDO_SOUND);
    panic_req |= (uint8_t)(1u << song.sel);
    up_apply_sound(t, k, patch);
    load_end(t);
    sync_reload = 1;
    ui.force = 1;
    return 0;
}

/* the engine a used slot's sound plays on (a DIGITAL record: FM6, without 0) */
static uint32_t up_engine(uint32_t k)
{
    uint32_t e = UP_INFO(k)->engine;
    return e;   /* ((custom) a retired engine's: SYNTH, DRUM) */
}

/* the PRESETS list's user presets (ui.c preset_all_*): the used slots, (Undertow phase 6) those the selected track may
 * play (engines.c eng_allowed: no PHYS or GRAIN sound on a light track) */
static int up_listed(uint32_t k) { return up_used(k) && eng_allowed(song.sel, up_engine(k)); }
static uint32_t up_count(void)                 /* listed slots */
{
    uint32_t k, n = 0;
    for (k = 0; k < UP_SLOTS; k++)
        n += (uint32_t)up_listed(k);
    return n;
}

static uint32_t up_nth(uint32_t n)             /* slot of the n-th listed one (n < up_count()) */
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        if (up_listed(k) && !n--)
            return k;
    return 0;
}

static uint32_t up_rank(uint32_t slot)         /* listed slots before it */
{
    uint32_t k, n = 0;
    for (k = 0; k < slot && k < UP_SLOTS; k++)
        n += (uint32_t)up_listed(k);
    return n;
}

/* SAVE > USER page actions, with the message in the top bar. name: the save's or the rename's (0 or "": automatic) */
static void up_ui_named(uint32_t op, uint32_t k, const char *name)   /* 0 load, 1 erase, 2 save, 3 rename */
{
    char l[4];
    int rc;
    up_slot_label(l, k);
    if ((op < 2u || op == 3u) && !up_used(k)) {
        ui_message("EMPTY SLOT");   /* ((2.0) converted by the editor's Restore) */
        return;
    }
    if (op && (song.playing || transport_pending() == TRANSPORT_START)) {    /* (up_put refuses too) */
        ui_message(op == 1u ? "STOP TO ERASE" : op == 3u ? "STOP TO RENAME" : "STOP TO SAVE");
        return;
    }
    if (op == 0u) {
        if (!up_load(k))                                   /* ((Undertow phase 6) refused: said why) */
            ui_say("LOADED ", l);
        return;
    }
    rc = op == 1u ? up_put(k, 0) : op == 3u ? up_rename(k, name) : up_store(k, name);
    if (rc == 3)
        ui_message(op == 1u ? "ERASED UNTIL POWER OFF" : op == 3u ? "RENAMED UNTIL POWER OFF" : "SAVED UNTIL POWER OFF");
    else if (rc)
        ui_message(op == 1u ? "ERASE ERROR" : "SAVE ERROR");
    else
        ui_say(op == 1u ? "ERASED " : op == 3u ? "RENAMED " : "SAVED ", l);
    ui.force = 1;
}
static void up_ui(uint32_t op, uint32_t k) { up_ui_named(op, k, 0); }
#endif
