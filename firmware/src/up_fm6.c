/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The user presets' FM6 patches (since 1.0.3): an FM6 user preset carries its track's patch, as a project does.
 * FM-1 stores each patch with its sound in user_journal.c; SMK-37 retains the bank described below.
 * The RAM mirror (the pool) holds each 128-byte packed patch with its 7-bit bytes packed 8 to the byte (112 bytes),
 * and a tag. SMK-37 persists the mirror as one A/B storage.c object (OBJ_UPFM6).
 *
 * The tag ties an entry to its record: a hash of the user preset record (upreset.c up_rec_t) without its name. An
 * entry counts only while its record is an FM6 sound and still has that hash, so a rename keeps the patch, and any
 * other change without a patch leaves the record without one. Such a record loads as before 1.0.3: SLOT F n -> that
 * factory patch, OWN -> the init voice. On SMK-37 a cut between the two bank commits can omit the patch.
 *
 * Included by upreset.c. */
#define UPF_MAGIC 0x36465055u                    /* "UPF6" */
#define UPF_PK 112u                              /* 128 x 7 bits */
typedef struct {
    uint32_t tag;                                /* upf_tag of the record it belongs to */
    uint8_t pk[UPF_PK];
} upf_ent_t;
typedef struct {
    uint32_t magic;
    uint16_t ver, nslot;                         /* 1, UP_SLOTS */
    uint32_t used;                               /* bit k: e[k] holds a patch */
    uint32_t rsv;
    upf_ent_t e[UP_SLOTS];
} upf_t;
_Static_assert(sizeof(upf_t) == 3728u, "user preset FM6 patches layout (at most ST_PAYLOAD_MAX, 3840)");
_Static_assert(sizeof(up_rec_t) == 192u && sizeof(((up_rec_t *)0)->name) == 12u, "upf_tag: the name at bytes 4..15");
#if UNDERTOW_ONDEMAND_FM6 && UNDERTOW_FLASH && !BOARD_SMK37
static uint8_t upf_pending[UPF_PK];
static uint32_t upf_pending_slot = UP_SLOTS, upf_pending_tag;
#else
static upf_t upf __attribute__((section(".pool")));
#endif

static int upf_valid(const upf_t *u) { return u->magic == UPF_MAGIC && u->ver == 1u && u->nslot == UP_SLOTS; }

static void upf_empty(void)
{
#if UNDERTOW_ONDEMAND_FM6 && UNDERTOW_FLASH && !BOARD_SMK37
    memset(upf_pending, 0, sizeof upf_pending);
    upf_pending_slot = UP_SLOTS;
    upf_pending_tag = 0;
#else
    memset(&upf, 0, sizeof upf);
    upf.magic = UPF_MAGIC;
    upf.ver = 1;
    upf.nslot = UP_SLOTS;
#endif
}

static uint32_t upf_tag(const up_rec_t *r)       /* FNV-1a of the record without its name (bytes 4..15) */
{
    const uint8_t *b = (const uint8_t *)r;
    uint32_t h = 2166136261u, i;
    for (i = 0; i < sizeof *r; i++)
        if (i < 4u || i >= 16u)
            h = (h ^ b[i]) * 16777619u;
    return h;
}

static int upf_fm6(uint32_t k);

#if UNDERTOW_FLASH && !BOARD_SMK37
#include "user_journal.c"
_Static_assert(UJ_SLOTS == UP_SLOTS && UJ_PAYLOAD == sizeof(up_rec_t) + UPF_PK, "user journal payload");

#if UP_CATALOGUE
static const up_rec_t *up_rec(uint32_t k)
{
    if (up_cached_slot != k) {
        uint8_t raw[UJ_PAYLOAD];
        int n = uj_read(k, raw, sizeof raw);
        memset(&up_cached, 0, sizeof up_cached);
        up_cached_slot = UP_SLOTS;
        if (n == sizeof up_cached || n == UJ_PAYLOAD)
            memcpy(&up_cached, raw, sizeof up_cached);
        else if (n != 0) { up_fault = 7u; return &up_cached; }
        up_cached_slot = k;
    }
    return &up_cached;
}
#endif

static int upj_load(uint32_t k)
{
    uint8_t raw[UJ_PAYLOAD];
    int n = uj_read(k, raw, sizeof raw);
    if (n < 0 || (n && n != sizeof(up_rec_t) && n != UJ_PAYLOAD)) return 1;
#if UP_CATALOGUE
    const up_rec_t *r = (const up_rec_t *)raw;
    up_index(k, n ? r : 0);
#else
    up_rec_t *r = up_rec(k);
    memset(r, 0, sizeof *r);
#if !(UNDERTOW_ONDEMAND_FM6 && UNDERTOW_FLASH && !BOARD_SMK37)
    upf.used &= ~(1u << k);
#endif
    if (!n) return 0;
    memcpy(r, raw, sizeof *r);
#endif
    if (n == UJ_PAYLOAD && (!up_valid(r) || r->engine != ENGI_FM6)) return 1;
#if !(UNDERTOW_ONDEMAND_FM6 && UNDERTOW_FLASH && !BOARD_SMK37)
    if (n == UJ_PAYLOAD) {
        memcpy(upf.e[k].pk, raw + sizeof *r, UPF_PK);
        upf.e[k].tag = upf_tag(r);
        upf.used |= 1u << k;
    }
#endif
    return 0;
}

static int upj_boot(void)
{
#if UP_CATALOGUE
    up_cached_slot = UP_SLOTS;
    memset(up_info, 0, sizeof up_info);
#else
    memset(up_bank, 0, sizeof up_bank);
#endif
    upf_empty();
    if (uj_boot()) return 1;
    for (uint32_t k = 0; k < UP_SLOTS; k++)
        if (upj_load(k)) return 1;
#if !UP_CATALOGUE
    for (uint32_t b = 0; b < UP_SLOTS / UP_PER_BANK; b++) {
        up_bank[b].magic = UP_BANK_MAGIC;
        up_bank[b].rsize = sizeof(up_rec_t);
        up_bank[b].nslot = UP_PER_BANK;
    }
#endif
    return 0;
}

static int upj_store(uint32_t k, const up_rec_t *r, const uint8_t *packed)
{
    uint8_t payload[UJ_PAYLOAD];
    unsigned n = 0;
    if (r) {
        memcpy(payload, r, sizeof *r);
        n = sizeof *r;
        if (packed) { memcpy(payload + n, packed, UPF_PK); n += UPF_PK; }
    }
    if (!up_fault && !uj_put(k, payload, n)) {
#if UNDERTOW_ONDEMAND_FM6
        if (upf_pending_slot == k) upf_empty();
#endif
        return 0;
    }
    up_fault = upj_boot() ? 7u : 0u;
    up_gen++;
    return 2;
}

#if UNDERTOW_ONDEMAND_FM6
/* Return the packed patch bytes from the same atomic record as its sound. */
static int upj_patch_get(uint32_t k, const up_rec_t *expected, uint8_t *packed)
{
    uint8_t raw[UJ_PAYLOAD];
    int n = uj_read(k, raw, sizeof raw);
    if (n < 0) { up_fault = 7u; return -1; }
    if (n != UJ_PAYLOAD) return 1;
    const up_rec_t *r = (const up_rec_t *)raw;
    if (!up_valid(r) || r->engine != ENGI_FM6) { up_fault = 7u; return -1; }
    if (expected && upf_tag(expected) != upf_tag(r)) return 1;
    memcpy(packed, raw + sizeof *r, UPF_PK);
    return 0;
}

#endif
#if UNDERTOW_ONDEMAND_FM6 && UNDERTOW_FLASH && !BOARD_SMK37
static int upf_export(upf_t *out)
{
    uint8_t packed[UPF_PK];
    memset(out, 0, sizeof *out);
    out->magic = UPF_MAGIC;
    out->ver = 1u;
    out->nslot = UP_SLOTS;
    for (uint32_t k = 0; k < UP_SLOTS; k++) {
        if (!upf_fm6(k)) continue;
        int rc = upj_patch_get(k, up_rec(k), packed);
        if (rc < 0) return 1;
        if (!rc) {
            memcpy(out->e[k].pk, packed, sizeof packed);
            out->e[k].tag = upf_tag(up_rec(k));
            out->used |= 1u << k;
        }
    }
    return up_fault ? 1 : 0;
}
#endif
#endif

static int upf_fm6(uint32_t k) { return up_used(k) && UP_INFO(k)->engine == ENGI_FM6; }

/* slot k's patch -> pk (128 bytes), 0 = it has one */
static int upf_get(uint32_t k, uint8_t *pk)
{
#if UNDERTOW_ONDEMAND_FM6 && UNDERTOW_FLASH && !BOARD_SMK37
    uint8_t d[UPF_PK];
    if (k >= UP_SLOTS || !upf_fm6(k) || upj_patch_get(k, up_rec(k), d))
        return 1;
#else
    uint32_t i, acc = 0, n = 0, o = 0;
    const uint8_t *d;
    if (k >= UP_SLOTS || !upf_valid(&upf) || !((upf.used >> k) & 1u) || !upf_fm6(k) ||
        upf.e[k].tag != upf_tag(up_rec(k)))
        return 1;
    d = upf.e[k].pk;
#endif
#if UNDERTOW_ONDEMAND_FM6 && UNDERTOW_FLASH && !BOARD_SMK37
    uint32_t i, acc = 0, n = 0, o = 0;
#endif
    for (i = 0; i < FM6_PACKED; i++) {
        while (n < 7u) {
            acc |= (uint32_t)d[o++] << n;
            n += 8u;
        }
        pk[i] = (uint8_t)(acc & 127u);
        acc >>= 7;
        n -= 7u;
    }
    return 0;
}

/* slot k's patch = pk (128 bytes; every value into its range), tagged with the record as it is now. RAM only */
static void upf_compress(const uint8_t *pk, uint8_t *out)
{
    uint8_t v[FP_SIZE + 1u], c[FM6_PACKED];
    uint32_t i, acc = 0, n = 0, o = 0;
    fm6_unpack(pk, v);
    fm6_pack(v, c);
    for (i = 0; i < FM6_PACKED; i++) {
        acc |= (uint32_t)(c[i] & 127u) << n;
        n += 7u;
        while (n >= 8u) {
            out[o++] = (uint8_t)acc;
            acc >>= 8;
            n -= 8u;
        }
    }
}

static void upf_set(uint32_t k, const uint8_t *pk)
{
#if UNDERTOW_FLASH
    if (up_fault) return;
#endif
    if (k >= UP_SLOTS)
        return;
#if UNDERTOW_ONDEMAND_FM6 && UNDERTOW_FLASH && !BOARD_SMK37
    upf_compress(pk, upf_pending);
    upf_pending_tag = upf_tag(up_rec(k));
    upf_pending_slot = k;
#else
    if (!upf_valid(&upf))
        upf_empty();
    upf_compress(pk, upf.e[k].pk);
    upf.e[k].tag = upf_tag(up_rec(k));
    upf.used |= 1u << k;
#endif
}

static void upf_boot(void);

/* Commit the current object: 0 ok, 2 flash error, 3 no flash (kept in RAM). */
static int upf_save(uint32_t k)
{
#if UNDERTOW_FLASH
    if (!flash_ok) return 3;
    if (up_fault) return 2;
#if !BOARD_SMK37
#if UNDERTOW_ONDEMAND_FM6
    uint8_t packed[UPF_PK];
    const up_rec_t *r = up_used(k) ? up_rec(k) : 0;
    const uint8_t *pk = 0;
    if (r && upf_fm6(k)) {
        if (upf_pending_slot == k && upf_pending_tag == upf_tag(r))
            pk = upf_pending;
        else if (!upj_patch_get(k, r, packed))
            pk = packed;
    }
    if (up_fault) return 2;
    int rc = upj_store(k, r, pk);
    if (!rc && upf_pending_slot == k) upf_empty();
    return rc;
#else
    const uint8_t *pk = upf_fm6(k) && (upf.used & (1u << k)) &&
                        upf.e[k].tag == upf_tag(up_rec(k)) ? upf.e[k].pk : 0;
    return upj_store(k, up_used(k) ? up_rec(k) : 0, pk);
#endif
#else
    (void)k;
    if (st_save(OBJ_UPFM6, &upf, sizeof upf)) {
        upf_boot();
        return 2;
    }
    return 0;
#endif
#else
    (void)k;
    return 3;
#endif
}

static void upf_boot(void)                       /* up_boot, after the user preset banks */
{
#if UNDERTOW_FLASH
#if !BOARD_SMK37
    up_fault = flash_ok && upj_boot() ? 7u : 0u;
#else
    int n = flash_ok ? st_load(OBJ_UPFM6, &upf, sizeof upf) : -1;
    if (n < -1) up_fault |= 4u;
    else up_fault &= (uint8_t)~4u;
    if (n == (int)sizeof upf && upf_valid(&upf))
        return;
    upf_empty();
#endif
#else
    upf_empty();
#endif
}

/* slot k's patch into v (unpacked); without one, as before 1.0.3: SLOT s F n that factory patch, OWN the init voice */
static void upf_patch(uint32_t k, int32_t s, uint8_t *v)
{
    uint8_t pk[FM6_PACKED];
    if (upf_get(k, pk))
        memcpy(pk, s >= 0 && s < (int32_t)FM6_NFACTORY ? FM6_FACTORY[s] : FM6_INIT, FM6_PACKED);
    fm6_unpack(pk, v);
}
/* Install a patch prepared before entering the audio critical section. */
static void upf_track_load(track_t *t, const uint8_t *v)
{
    uint32_t tr = (uint32_t)(t - trk);
    if (tr >= NTRK || t->eng_req != ENGI_FM6)
        return;
    fm6_set_patch(tr, v);
    fm6_adopt(tr);
}

/* up_store: slot k (its record just written from track tr) gets that track's patch; upf_save's result */
static int upf_store(uint32_t k, uint32_t tr)
{
    uint8_t pk[FM6_PACKED];
    fm6_pack(fm6_patch[tr % NTRK], pk);
    upf_set(k, pk);
    return upf_save(k);
}
