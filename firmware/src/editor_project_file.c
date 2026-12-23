/* SPDX-License-Identifier: GPL-3.0-only */
/* Portable project transport, command 90. The browser owns the dependency graph.
 * Only the final SKF5 write can replace existing data; other writes require free,
 * unreferenced destinations. Reuse the backup scratch, never a whole archive in RAM. */
enum { ED_PROJECT_FILE = 90 };
static struct {
    uint32_t ms, usb, crc, length, pos, users;
    uint8_t writing, kind, id;
} epf;
static void epf_end_transfer(void)
{
    project_transfer_busy = epf.writing = ps_importing = ps_exporting = 0;
    memset(ps_transfer, 0, sizeof ps_transfer);
}
static void epf_poll(void)
{
    ed_bk_poll();
    if (project_transfer_busy==1 && (usb.resets != epf.usb || fm1_ms - epf.ms > 15000u)) {
        epf_end_transfer();
    }
    if (project_transfer_busy) autosave_hold();
}
static int epf_args(const uint8_t *a, uint32_t n)
{
    if (!n) return 0;
    switch (a[0]) {
    case 0: case 5: case 8: return n == 1u;
    case 9: return n == 2u && a[1] < PROJECT_SLOTS;
    case 6: return n == 3u && a[1] < NENGINES && a[2] < ENGINES[a[1]]->npresets;
    case 1: return n == 5u && a[1] <= 4u;
    case 2: return n == 10u && a[1] <= 4u && a[9] <= 15u;
    case 3: return n >= 7u && n <= 298u && a[1] <= 4u;
    case 4: case 7: return n == 3u && a[1] <= 4u;
    }
    return 0;
}
#include "project_transfer.c"

static void epf_handle(const uint8_t *a, uint32_t n)
{
    uint32_t op = a[0], kind = n > 1u ? a[1] : 0u, id = n > 2u ? a[2] : 0u, rc = 0;
    epf_poll();
    if (!op) {
        if (transport_busy() || project_transfer_busy || epf.writing) rc = 3;
#if UNDERTOW_FLASH
        if (!rc && up_fault) rc = 4;
#endif
        if (!rc && PS_ENABLED && ps_ensure())rc=4;
        if (!rc) { ps_importing=ps_exporting=0;memset(ps_transfer,0,sizeof ps_transfer);memset(&epf, 0, sizeof epf); project_transfer_busy = 1; epf.usb = usb.resets; panic_req = (1u << NTRK) - 1u; }
    } else if (project_transfer_busy!=1) rc = 5;
    else if (op == 5u) {
        epf_end_transfer();
    }
    else if (op == 9u) {
        if(!PS_ENABLED||epf.writing)rc=1;else{memset(ps_transfer,0,sizeof ps_transfer);ps_importing=1;ps_exporting=0;}
        ed_b(op);ed_b(rc);return;
    }
    else if (op != 6u && op != 8u && !epf_id(kind, id, op >= 2u)) rc = 1;
    if (project_transfer_busy) { epf.ms = fm1_ms; autosave_hold(); }
    if (op == 6u) {
        esnd_t sound;
        const uint8_t reference[2] = {(uint8_t)(kind + 1u), (uint8_t)id};
        memset(&sound, 0, sizeof sound);
        for (uint32_t i = 0; i < P_COUNT; i++) sound.p[i] = param_desc_of(kind, i)->def;
        if (!rc && (epf.writing || !esnd_make(0, reference, &sound))) rc = 2;
        ed_b(op); ed_b(rc); ed_b(kind); ed_b(id);
        if (!rc) {
            up_rec_t *r = (up_rec_t *)ED_BK_RAW;
            memset(r, 0, sizeof *r); r->used = UP_USED; r->engine = (uint8_t)kind;
            str_cpy(r->name, ENGINES[kind]->presets[id].name, sizeof r->name);
            up_set_sound(r, sound.p);
            memset(ED_BK_RAW + sizeof *r, 0, FM6_PACKED);
            if (sound.fm6) memcpy(ED_BK_RAW + sizeof *r, sound.f6, FM6_PACKED);
            ed_bk_pack(ED_BK_RAW, sizeof *r + FM6_PACKED);
        }
        return;
    }
    if (!rc && op == 1u) {
        uint32_t off = a[3] | (uint32_t)a[4] << 7, len = epf_size(kind);
        if (epf.writing || off >= len) rc = 1;
        else rc = kind == 4u ? (usr_nz[0] ? 0 : 2) : epf_read(kind, id);
        const uint8_t *image = kind == 4u ? smp_user_xip(0) : ED_BK_RAW;
        ed_b(op); ed_b(rc); ed_b(kind); ed_b(id); ed_b(a[3]); ed_b(a[4]);
        if (!rc) { ed_v((int32_t)len - 8192); ed_bk_u32(st_crc32(image, len)); ed_bk_pack(image + off, len - off > 256u ? 256u : len - off); }
        return;
    }
    if (!rc && op == 2u) {
        uint32_t len = a[3] | (uint32_t)a[4] << 7;
        if (epf.writing || len != epf_size(kind)) rc = 1;
        else if (kind == 4u && (usr_nz[0] || ed_smp_erase(0, 0))) rc = 4;
        else { epf.writing = 1; epf.kind = (uint8_t)kind; epf.id = (uint8_t)id; epf.length = len; epf.crc = ed_bk_r32(a + 5); epf.pos = 0; }
    }
    if (!rc && (op == 3u || op == 4u || op == 7u)) {
        if (!epf.writing || kind != epf.kind || id != epf.id) rc = 5;
        else if (op == 3u) {
            uint32_t off = a[3] | (uint32_t)a[4] << 7, len = ed_unpack7(a + 5, n - 5u, ed_smp_buf, 256u);
            if (!len || off != epf.pos || len > epf.length - epf.pos) rc = 1;
            else {
                if (kind == 4u) rc = ed_smp_image_write(epf.pos, ed_smp_buf, len);
                else memcpy(ED_BK_RAW + epf.pos, ed_smp_buf, len);
                if (!rc) epf.pos += len;
            }
        } else {
            rc = op == 7u ? epf_validate() : epf_commit();
            if (!rc) {
                epf.writing = 0;
                if (op == 4u && kind == 0u) ui.force = 1;
            }
        }
    }
    ed_b(op); ed_b(rc);
    if (rc || op) return;
    ed_b(1); ed_b(P_COUNT & 127u); ed_b(P_COUNT >> 7); ed_b(P_E0 & 127u); ed_b(P_E0 >> 7);
    ed_b(SID_COUNT & 127u); ed_b(SID_COUNT >> 7); ed_b(SMP_NSETS); ed_b(SMP_SHOWN);
    ed_bk_u32(epf_signature());
    for (uint32_t k = 0; k < NTRK; k++) {
        ed_b(lists.cur[k] % NENT);
        ed_b(bank_cur(k) != BK_NONE || !seq_is_empty(&trk[k]) || motion_count(&trk[k]));
    }
    for (uint32_t k = 0; k < NPAT; k++) ed_b(pool_used(k) ? 1u : pool_refs(k) ? 2u : 0u);
    uint32_t refs = epf_user_refs();
    for (uint32_t k = 0; k < UP_SLOTS; k++) ed_b(up_used(k) ? 1u : (refs >> k) & 1u ? 2u : 0u);
    ed_b(PS_ENABLED?1u:0u); ed_b(UNDERTOW_USER_SAMPLES && usr_nz[0] ? 1u : 0u);
}
