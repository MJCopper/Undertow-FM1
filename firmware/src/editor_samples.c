/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Undertow sample uploads and bounded archive streaming. */
static uint32_t ed_smp_slot(uint32_t k) { return SMP_USER_BASE + k * SMP_USER_SIZE; }
static void ed_smp_inval(uint32_t k)
{
    fm1_irq_off();
    fl_inval(ed_smp_slot(k), SMP_USER_SIZE);
    fm1_irq_on();
}
static int ed_smp_sector(uint32_t off)
{
    uint32_t took;
    audio_silence();
    if (fl_erase4k(off, &took)) return 1;
    fm1_wdt_feed();
    return 0;
}
static int ed_smp_erase(uint32_t k, uint32_t all)  /* header sector, or the whole slot */
{
    uint32_t i;
    int rc = 0;
#if BOARD_SMK37
    if (!SMP_USER_HAS(k))
        return -8;                                 /* SMK: USR2 / USR3 have no flash */
    st_stock_release();                            /* before the first erase in USRFLASH: storage.c */
#endif
    usr_nz[k] = 0;
    for (i = 0; i < 16u; i++)
        usr_zone[k][i].n = 0;                     /* a sounding voice ends instead of reading 0xFF */
    for (i = 0; i < (all ? SMP_USER_SIZE / 0x1000u : 1u) && !rc; i++) {
        audio_silence();
        rc = ed_smp_sector(ed_smp_slot(k) + i * 0x1000u);
        fm1_wdt_feed();
    }
    ed_smp_inval(k);
    return rc;
}
static int ed_flash_stop(void);
static int ed_smp_end(uint32_t k, const uint8_t *a, uint32_t na)
{
    const smp_user_hdr_t *h = (const smp_user_hdr_t *)proj_wire_u.raw;
#if BOARD_SMK37
    if (!SMP_USER_HAS(k))
        return 4;                                  /* SMK: USR2 / USR3 have no flash */
#endif
    proj_wire_gen++;
    if (ed_unpack7(a, na, proj_wire_u.raw, sizeof(smp_user_hdr_t)) != sizeof(smp_user_hdr_t))
        return 1;
    if (!smp_header_valid(h)) return 2;
    if (usr_nz[k])                                     /* published zones may still be read by live voices */
        return memcmp(h, smp_user_xip(k), sizeof *h) ? 2 : 0;
    if (ed_flash_stop())                               /* (only a header that will be written stops the transport) */
        return 1;
    ed_smp_inval(k);
    if (st_crc32(smp_user_xip(k) + SMP_USER_DATA, h->data_len) != h->crc)
        return 3;
    if (fl_write(ed_smp_slot(k), proj_wire_u.raw, sizeof(smp_user_hdr_t)))
        return 4;
    ed_smp_inval(k);
    smp_user_scan(k);
    return usr_nz[k] ? 0 : 5;
}

static int ed_smp_image_write(uint32_t off, const uint8_t *data, uint32_t n)
{
    if (off > SMP_USER_BYTES || n > SMP_USER_BYTES - off) return 1;
    if (off < SMP_USER_DATA) {
        uint32_t k = SMP_USER_DATA - off; if (k > n) k = n;
        memcpy(proj_wire_u.raw + off, data, k); off += k; data += k; n -= k;
    }
    while (n) {
        uint32_t k = 4096u - (off & 4095u); if (k > n) k = n;
        if (!(off & 4095u) && ed_smp_sector(SMP_USER_BASE + off)) return 4;
        if (fl_write(SMP_USER_BASE + off, data, k)) return 4;
        off += k; data += k; n -= k;
    }
    return 0;
}
static int ed_smp_image_commit(uint32_t length, uint32_t crc)
{
    const smp_user_hdr_t *h = (const smp_user_hdr_t *)proj_wire_u.raw;
    ed_smp_inval(0);
    uint32_t c = crc32_update(0xffffffffu, proj_wire_u.raw, SMP_USER_DATA);
    c = crc32_update(c, smp_user_xip(0) + SMP_USER_DATA, SMP_USER_BYTES - SMP_USER_DATA);
    if (length != SMP_USER_BYTES || ~c != crc || !smp_header_valid(h) ||
        st_crc32(smp_user_xip(0) + SMP_USER_DATA, h->data_len) != h->crc) return 2;
    if (fl_write(SMP_USER_BASE + sizeof *h, proj_wire_u.raw + sizeof *h, SMP_USER_DATA - sizeof *h) ||
        fl_write(SMP_USER_BASE, (const uint8_t *)h, sizeof *h)) return 4;
    ed_smp_inval(0); smp_user_scan(0); return usr_nz[0] ? 0 : 2;
}

