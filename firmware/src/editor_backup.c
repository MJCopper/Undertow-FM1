/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */

#define ED_BK_N (29u + (PROJECT_SLOTS > 4u ? 16u : 0u) + (PS_ENABLED ? PS_SECTORS : 0u))
static unsigned ed_bk_index(unsigned i) { return i < 10u ? i : i < 29u ? i + 6u : i < 35u ? i - 19u : i; }
#define ED_BK_PROJECT(id) (((id) >= 2u && (id) <= 5u) || (PROJECT_SLOTS > 4u && (((id) >= 10u && (id) <= 15u) || ((id) >= 35u && (id) <= 44u))))
static uint32_t ed_bk_slot(uint32_t id) { return id <= 5u ? id - 2u : id <= 15u ? id - 6u : id - 25u; }
#define ED_BK_PATTERN_STORE(id) (PS_ENABLED && (id)>=45u && (id)<45u+PS_SECTORS)
#define ED_BK_SAMPLE(id) (UNDERTOW_USER_SAMPLES && (id) == 32u)
#define ED_BK_RESERVED(id) ((!UNDERTOW_USER_SAMPLES && (id) == 32u) || (id) == 33u || (id) == 34u)
#define ED_BK_BANK(id) ((id) >= 16u && (id) < 32u)   /* (Undertow) the pattern bank's chunks */
#define ED_BK_MAX ((uint32_t)sizeof proj_wire_u.raw)
#define ED_BK_RAW (proj_wire_u.raw)  /* reuse the existing serialized main-loop scratch */
_Static_assert(sizeof proj_wire_u.raw >= sizeof(upf_t), "backup staging");
static sks_t ed_bk_settings;
static uint8_t ed_bk_valid, ed_bk_put, ed_bk_id, ed_bk_gen;
static uint32_t ed_bk_len, ed_bk_crc, ed_bk_pos, ed_bk_ms, ed_bk_usb;
static int ed_bk_read_error(uint32_t id)
{
#if UNDERTOW_ONDEMAND_FM6 && UNDERTOW_FLASH && !BOARD_SMK37
    return (id == 6u || id == 7u || id == 9u) && up_fault;
#else
    (void)id;
    return 0;
#endif
}
/* Lease owner 2 blocks panel/MIDI edits while a complete restore replaces records. */
static void ed_bk_release(int failed){
 if(project_transfer_busy==2){project_transfer_busy=0;ps_restore_end();if(failed&&PS_ENABLED){(void)ps_select(0);ui_message("RESTORE INCOMPLETE");}}
}
static void ed_bk_poll(void){
 if(project_transfer_busy==2&&(usb.resets!=ed_bk_usb||fm1_ms-ed_bk_ms>15000u)){ed_bk_put=0;ed_bk_release(1);}
}

static void ed_bk_u32(uint32_t n) { for (uint32_t i = 0; i < 5u; i++) ed_b((n >> (i * 7u)) & 127u); }
static uint32_t ed_bk_r32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 7 | (uint32_t)p[2] << 14 | (uint32_t)p[3] << 21 | (uint32_t)p[4] << 28;
}
static void ed_bk_pack(const uint8_t *p, uint32_t n)
{
    while (n) {
        uint32_t k = n > 7u ? 7u : n, mask = 0;
        for (uint32_t i = 0; i < k; i++) mask |= (uint32_t)(p[i] >> 7) << i;
        ed_b(mask);
        for (uint32_t i = 0; i < k; i++) ed_b(p[i]);
        p += k; n -= k;
    }
}
static const uint8_t *ed_bk_object(uint32_t id, uint32_t *len)
{
    *len = 0;
    if (id == 0u) {project_capture(&proj_scratch);if(!proj_pack2((project_store_t*)ED_BK_RAW,&proj_scratch,PROJ_SKF))return 0;*len = PROJ_SKF->size; return ED_BK_RAW; }
    if (id == 1u) { *len = sizeof ed_bk_settings; return (const uint8_t *)&ed_bk_settings; }
    if (ED_BK_PROJECT(id)) {
        const proj_fmt_t *f = proj_fmt_of(proj_at(ed_bk_slot(id)), sizeof proj_slot[0]);
        if (project_used(ed_bk_slot(id))) *len = f ? f->size : sizeof proj_slot[0];
        return (const uint8_t *)proj_at(ed_bk_slot(id));
    }
    if (id == 6u || id == 7u) {
#if UP_CATALOGUE
        up_bank_t *bank = (up_bank_t *)ED_BK_RAW;
        bank->magic = UP_BANK_MAGIC;
        bank->rsize = sizeof(up_rec_t);
        bank->nslot = UP_PER_BANK;
        for (unsigned i = 0; i < UP_PER_BANK; i++) {
            bank->r[i] = *up_rec((id-6u)*UP_PER_BANK + i);
            if (up_fault) return 0;
        }
        *len = sizeof *bank;
        return ED_BK_RAW;
#else
        if (up_bank[id - 6u].magic == UP_BANK_MAGIC) *len = sizeof up_bank[0];
        return (const uint8_t *)&up_bank[id - 6u];
#endif
    }
    if (id == 8u)                                   /* the retired FM6 patch bank: always empty */
        return ED_BK_RAW;
    if (id == 9u) {                                 /* the user presets' FM6 patches */
#if UNDERTOW_ONDEMAND_FM6 && UNDERTOW_FLASH && !BOARD_SMK37
        if (upf_export((upf_t *)ED_BK_RAW)) return 0;
        *len = sizeof(upf_t);
        return ED_BK_RAW;
#else
        if (upf_valid(&upf)) *len = sizeof upf;
        return (const uint8_t *)&upf;
#endif
    }
    if(ED_BK_PATTERN_STORE(id)){
#if PS_ENABLED
        return ps_backup(id-45u,len);
#endif
    }
    if (PS_ENABLED&&ED_BK_BANK(id))return 0;
    if (ED_BK_BANK(id))                             /* (Undertow) a bank chunk, read into bank.c's buffer */
        return bank_chunk(id - 16u, len);

    if (ED_BK_SAMPLE(id)) { if (usr_nz[0]) *len = SMP_USER_BYTES; return smp_user_xip(0); }
    return 0;
}
static uint32_t ed_bk_capture(void)
{
    if(project_transfer_busy==1)return 3;
    ed_bk_release(0);
#if UNDERTOW_FLASH
    if(up_fault)return 4;
#endif
    if (ed_flash_stop()) return 3;
    if(PS_ENABLED&&ps_ensure())return 4;
    if(keep_all())return 4;                         /* (phase 5) the tracks' patterns written: the chunks hold them */
    project_capture(&proj_scratch);
    if (!proj_pack2((project_store_t *)ED_BK_RAW, &proj_scratch, PROJ_SKF)) return 2;
    ed_bk_gen = ++proj_wire_gen;
#if UNDERTOW_FLASH
    ed_bk_settings = persist_saved;                 /* fields absent from this build survive */
#else
    memset(&ed_bk_settings, 0, sizeof ed_bk_settings);
#endif
    settings_export(&ed_bk_settings);
    ed_bk_put = 0; ed_bk_valid = 1; ed_bk_usb = usb.resets;
    return 0;
}
static int ed_bk_set_ok(uint32_t palette, uint32_t lowcut, uint32_t zoom, uint32_t bold, uint32_t filter,
                        const panel_t *panel)
{
    return palette_stored_ok(palette) && lowcut <= 2u && leds_stored_ok(zoom) && hold_stored_ok(bold) && filter <= 1u &&
           panel_valid(panel);
}
static uint32_t ed_bk_commit(void)
{
    uint8_t *raw = ED_BK_RAW;
    uint32_t obj;
    if (ED_BK_RESERVED(ed_bk_id)) return ed_bk_len ? 1 : 0;
    if (ED_BK_SAMPLE(ed_bk_id)) {
        if (ed_bk_pos != ed_bk_len) return 2;
        return ed_bk_len ? ed_smp_image_commit(ed_bk_len, ed_bk_crc) : ed_smp_erase(0, 1) ? 4 : 0;
    }
    if (ed_bk_pos != ed_bk_len || st_crc32(raw, ed_bk_len) != ed_bk_crc) return 2;
    if(ED_BK_PATTERN_STORE(ed_bk_id)){
#if PS_ENABLED
        return ps_backup_restore(ed_bk_id-45u,raw,ed_bk_len);
#endif
    }
    if (ed_bk_id == 0u || (ED_BK_PROJECT(ed_bk_id))) {
        if (ed_bk_len && !proj_import(&proj_scratch, raw, (int)ed_bk_len)) return 2;
        if (ed_bk_len && PS_ENABLED && ps_restore_project(raw)) return 2;
        if (ed_bk_len && !proj_import(&proj_scratch, raw, (int)ed_bk_len)) return 2;
        if (ed_bk_len) {
            const proj_fmt_t *f = proj_fmt_of(raw, (int)ed_bk_len);   /* ranges */
            proj_bound(&proj_scratch);
            if (!proj_pack2((project_store_t *)raw, &proj_scratch, f))
                return 2;
            ed_bk_len = f->size;
        }
        if (ed_bk_id == 0u) {                       /* (the last object of a restore: fm1backup.js) */
            if (!ed_bk_len)return 2;
            if(PS_ENABLED&&!proj_scratch.local_patterns){
                ps_local=0;
#if UNDERTOW_FLASH
                if(st_save(OBJ_AUTOSAVE,raw,ed_bk_len))return 4;
                bank_boot();if(ps_ensure())return 4;
                if(st_load(OBJ_AUTOSAVE,raw,PROJ_STORE5)!=PROJ_STORE5||!proj_import(&proj_scratch,raw,PROJ_STORE5))return 2;
#endif
            }
            if(project_restore_runtime(&proj_scratch))return 2;
            return 0;
        }
        if(PS_ENABLED&&ed_bk_len&&!ps_raw_local(raw))ps_local=0;
        obj = proj_object(ed_bk_slot(ed_bk_id));
    } else if (ed_bk_id == 1u) {
        const sks_t *s = (const sks_t *)raw;
        if (ed_bk_len != sizeof *s || s->magic != SKS_MAGIC ||
            !ed_bk_set_ok(s->palette, s->lowcut, s->zoom, s->bold, s->fav_filter, &s->panel)) return 2;
        obj = OBJ_SETTINGS;
    } else if (ed_bk_id == 6u || ed_bk_id == 7u) {
        const up_bank_t *p = (const up_bank_t *)raw;
        if (ed_bk_len && (ed_bk_len != sizeof *p || p->magic != UP_BANK_MAGIC ||
            p->rsize != sizeof(up_rec_t) || p->nslot != UP_PER_BANK)) return 2;
        /* Unknown record versions remain inert bytes, preserving future/older bank data. */
#if UNDERTOW_FLASH && !BOARD_SMK37
        if (!flash_ok || up_fault) return 4;
        for (uint32_t i = 0; i < UP_PER_BANK; i++) {
            const up_rec_t *r = ed_bk_len ? &p->r[i] : 0;
            if (r) {
                const uint8_t *bytes = (const uint8_t *)r;
                uint32_t n = 0;
                while (n < sizeof *r && !bytes[n]) n++;
                if (n == sizeof *r) r = 0;
            }
            if (up_put((ed_bk_id - 6u) * UP_PER_BANK + i, r) != 0) return 4;
        }
        sync_reload = 1; ui.force = 1;
        return 0;
#else
        obj = OBJ_UPRESET0 + ed_bk_id - 6u;
#endif
    } else if (ed_bk_id == 8u) {                    /* reserved archive object: only empty is current */
        if (!ed_bk_len) return 0;
        return 2;
    } else if (ed_bk_id == 9u) {                    /* the user presets' FM6 patches (0: none) */
        const upf_t *u = (const upf_t *)raw;
        if (ed_bk_len && (ed_bk_len != sizeof *u || !upf_valid(u) || (u->used >> (UP_SLOTS - 1u) >> 1))) return 2;
#if UNDERTOW_FLASH
        if (up_fault) return 4;
#endif
#if UNDERTOW_FLASH && !BOARD_SMK37
        if (!flash_ok) return 4;
#if UNDERTOW_ONDEMAND_FM6
        for (uint32_t k = 0; k < UP_SLOTS; k++) {
            if (!upf_fm6(k)) continue;
            const uint8_t *pk = ed_bk_len && (u->used & (1u << k)) &&
                                u->e[k].tag == upf_tag(up_rec(k)) ? u->e[k].pk : 0;
            if (upj_store(k, up_rec(k), pk)) return 4;
        }
#else
        for (uint32_t k = 0; k < UP_SLOTS; k++) {
            if (!upf_fm6(k)) { upf.used &= ~(1u << k); continue; }
            const uint8_t *pk = ed_bk_len && (u->used & (1u << k)) &&
                                u->e[k].tag == upf_tag(up_rec(k)) ? u->e[k].pk : 0;
            if (upj_store(k, up_rec(k), pk)) return 4;
            upf.used &= ~(1u << k);
            if (pk) { upf.e[k] = u->e[k]; upf.used |= 1u << k; }
        }
#endif
        sync_reload = 1; ui.force = 1;
        return 0;
#else
        if (ed_bk_len) memcpy(&upf, raw, sizeof upf); else upf_empty();
        sync_reload = 1; ui.force = 1;
        return upf_save(0) == 2 ? 4u : 0u;
#endif
    } else if (ED_BK_BANK(ed_bk_id)) {              /* (Undertow) a bank chunk: every pattern checked, then written */
        if (!bank_chunk_ok(raw, ed_bk_len)) return 2;
        sync_reload = 1; ui.force = 1;
        return bank_restore(ed_bk_id - 16u, raw, ed_bk_len) ? 4u : 0u;
    } else return 1;
#if UNDERTOW_FLASH
    if (!flash_ok || st_save(obj, raw, ed_bk_len)) return 4;
#else
    (void)obj;
#endif
    if (ED_BK_PROJECT(ed_bk_id)) {
        memset(proj_at(ed_bk_slot(ed_bk_id)), 0, sizeof proj_slot[0]);
        if (proj_cur == ed_bk_slot(ed_bk_id))
            proj_cur = PROJ_NO_SLOT;                     /* (another project there now: the music keeps its name) */
        if (ed_bk_len)
            memcpy(proj_at(ed_bk_slot(ed_bk_id)), raw, ed_bk_len);
    } else if (ed_bk_id == 1u) {
        memcpy(&ed_bk_settings, raw, sizeof ed_bk_settings);
        settings_import(&ed_bk_settings, sizeof ed_bk_settings);
        panel_init(); settings_init();
#if UNDERTOW_FLASH
        persist_saved = ed_bk_settings; persist_pending = 0;
#endif
        if (usb_level_migrate())
            settings_save();
        usb_level_apply();
#if !UP_CATALOGUE
    } else {
        uint32_t b = ed_bk_id - 6u;
        memset(&up_bank[b], 0, sizeof up_bank[b]);
        if (ed_bk_len) memcpy(&up_bank[b], raw, ed_bk_len);
        up_bank_check(b, (int)ed_bk_len); up_gen++;
#endif
    }
    sync_reload = 1; ui.force = 1;
    return 0;
}

static int proj_store_len(uint32_t len)
{
    return len == PROJ_STORE5;
}
static uint32_t ed_bk_write(const uint8_t *a, uint32_t n)
{
    /* the arguments first: a malformed request never stops the transport */
    if (n < 2u || a[0] > 3u || (a[1] > 9u && !ED_BK_BANK(a[1]) && !ED_BK_PROJECT(a[1]) && !ED_BK_PATTERN_STORE(a[1]) && !ED_BK_SAMPLE(a[1]) && !ED_BK_RESERVED(a[1]))) return 1;
    if (a[0] == 0u) {
        if (n != 12u || a[6] > 15u || a[11] > 15u) return 1;
        uint32_t len = ed_bk_r32(a + 2);
        if ((len > ED_BK_MAX && !ED_BK_SAMPLE(a[1])) ||
            (ED_BK_SAMPLE(a[1]) && len && len != SMP_USER_BYTES) || (ED_BK_RESERVED(a[1]) && len) || (a[1] == 0u && !proj_store_len(len)) ||
            (a[1] == 1u && len != sizeof(sks_t)) ||
            (ED_BK_PROJECT(a[1]) && len && !proj_store_len(len)) ||
            ((a[1] == 6u || a[1] == 7u) && len && len != sizeof(up_bank_t)) ||
            (a[1] == 8u && len) ||
            (a[1] == 9u && len && len != sizeof(upf_t)) ||
            (ED_BK_BANK(a[1]) && len && len != BK_LEN) || (ED_BK_PATTERN_STORE(a[1]) && !len)) return 1;
        if (ed_flash_stop()) return 3;
        if (ED_BK_SAMPLE(a[1]) && ed_smp_erase(0, 0)) return 4;
        ed_bk_valid = 0; ed_bk_put = 1; ed_bk_id = a[1]; ed_bk_len = len; ed_bk_gen = ++proj_wire_gen;
        ed_bk_crc = ed_bk_r32(a + 7); ed_bk_pos = 0;
        ed_bk_usb = usb.resets; ed_bk_ms = fm1_ms;project_transfer_busy=2;
        if (ED_BK_PATTERN_STORE(a[1])) ps_restore_begin();
        return 0;
    }
    if (!ed_bk_put || ed_bk_id != a[1] || ed_bk_usb != usb.resets || fm1_ms - ed_bk_ms > 15000u ||
        ed_bk_gen != proj_wire_gen) {                 /* (a project save / load reused the staging RAM) */
        ed_bk_put = 0; return 5;
    }
    ed_bk_ms = fm1_ms;
    if (a[0] == 3u) { ed_bk_put = 0;ed_bk_release(1); return n == 2u ? 0u : 1u; }
    if (a[0] == 2u) {
        if (n != 2u) return 1;
        if (ed_flash_stop()) return 3;
        uint32_t rc = ed_bk_commit(); ed_bk_put = 0;if(!ed_bk_id&&!rc)ed_bk_release(0); return rc;
    }
    if (n < 9u || a[6] > 15u || ed_bk_r32(a + 2) != ed_bk_pos) return 1;
    uint32_t count = ed_unpack7(a + 7, n - 7u, ed_smp_buf, 256u);
    if (!count || count > ed_bk_len - ed_bk_pos) return 1;
    if (ed_flash_stop()) return 3;
    if (ED_BK_SAMPLE(ed_bk_id)) {
        if (ed_smp_image_write(ed_bk_pos, ed_smp_buf, count)) return 4;
    } else memcpy(ED_BK_RAW + ed_bk_pos, ed_smp_buf, count);
    ed_bk_pos += count;
    return 0;
}
static int ed_backup_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    if (cmd == ED_BACKUP_LIST) {
        uint32_t rc = n ? 1u : ed_bk_capture();
        uint32_t start = ed_n;
        ed_b(PS_ENABLED ? 5 : 1); ed_b(rc); ed_b(rc ? 0u : ED_BK_N);
        if (!rc) for (uint32_t i = 0; i < ED_BK_N; i++) {
            uint32_t len, id = ed_bk_index(i);
            const uint8_t *p = ed_bk_object(id, &len);
            if ((ED_BK_PATTERN_STORE(id) && !p) || ed_bk_read_error(id)) {
                ed_n = start; ed_b(PS_ENABLED ? 5 : 1); ed_b(4); ed_b(0); ed_bk_valid = 0; return 1;
            }
            ed_b(id); ed_bk_u32(len); ed_bk_u32(st_crc32(p, len));
            fm1_wdt_feed();
        }
        return 1;
    }
    if (cmd == ED_BACKUP_GET) {
        uint32_t len = 0, off = n >= 6u ? ed_bk_r32(a + 1) : 0u;
        uint32_t count = n == 8u ? (uint32_t)a[6] | (uint32_t)a[7] << 7 : 0u;
        const uint8_t *p = n ? ed_bk_object(a[0], &len) : 0;
        uint32_t rc = (!ed_bk_valid || ed_bk_usb != usb.resets || (n && !a[0] && ed_bk_gen != proj_wire_gen)) ? 5u :
            (n && ed_bk_read_error(a[0])) ? 4u : transport_busy() ? 3u :
            n != 8u || a[5] > 15u || !p || !count || count > 256u || off > len || count > len - off ? 1u : 0u;
        ed_b(n ? a[0] : 127u); ed_b(rc); ed_bk_u32(off); ed_b(rc ? 0u : count & 127u); ed_b(rc ? 0u : count >> 7);
        if (!rc) ed_bk_pack(p + off, count);
        return 1;
    }
    if (cmd == ED_BACKUP_PUT) {
        uint32_t rc = ed_bk_write(a, n);
        if(rc)ed_bk_release(1);
        ed_b(n ? a[0] : 127u); ed_b(n >= 2u ? a[1] : 127u); ed_b(rc);
        return 1;
    }
    return 0;
}
