/* SPDX-License-Identifier: GPL-3.0-only */
/* Portable project transport, command 90. The browser owns the dependency graph.
 * Only the final SKF5 write can replace existing data; other writes require free,
 * unreferenced destinations. Reuse the backup scratch, never a whole archive in RAM. */
enum { ED_PROJECT_FILE = 90 };
static struct {
    uint32_t ms, usb, crc, length, pos, users;
    uint8_t writing, kind, id;
} epf;
static void epf_poll(void)
{
    ed_bk_poll();
    if (project_transfer_busy==1 && (usb.resets != epf.usb || fm1_ms - epf.ms > 15000u)) {
        project_transfer_busy = epf.writing = ps_importing = ps_exporting = 0;memset(ps_transfer,0,sizeof ps_transfer);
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
static uint32_t epf_size(uint32_t kind) { return kind == 4u ? SMP_USER_BYTES : kind == 0u ? PROJ_STORE5 : kind == 3u ? sizeof(up_rec_t) + FM6_PACKED : BK_REC; }
static int epf_id(uint32_t kind, uint32_t id, int write)
{
    return kind == 4u ? UNDERTOW_USER_SAMPLES && id == 0u : kind == 0u ? id < (write ? PROJECT_SLOTS : PROJECT_SLOTS + 1u) : kind == 1u ? id < NPAT : kind == 2u ? !write && id < NTRK : id < UP_SLOTS;
}
/* Compatibility covers stored layouts, builtin sounds, and parameter mappings. */
static uint32_t epf_signature(void)
{
    uint32_t h = proj_hash(UNDERTOW_VERSION, sizeof UNDERTOW_VERSION - 1u);
    for (uint32_t e = 0; e < NENGINES; e++) {
        const engine_t *engine = ENGINES[e];
        h = (h ^ proj_hash(engine->name, str_len(engine->name))) * 16777619u;
        for (uint32_t p = 0; p < engine->npresets; p++) {
            const preset_t *pr = &engine->presets[p];
            h = (h ^ proj_hash(pr->name, str_len(pr->name))) * 16777619u;
            h = (h ^ proj_hash(pr->e, sizeof pr->e)) * 16777619u;
            h = (h ^ proj_hash(pr->env, sizeof pr->env)) * 16777619u;
            h = (h ^ pr->mono) * 16777619u;
            h = (h ^ (uint8_t)pr->fenv) * 16777619u;
            h = (h ^ proj_hash(pr->fx, sizeof pr->fx)) * 16777619u;
            h = (h ^ proj_hash(pr->more, sizeof pr->more)) * 16777619u;
        }
        h = (h ^ proj_hash(engine->pext, engine->npext * sizeof(preset_ext_t))) * 16777619u;
    }
    return h;
}
static void epf_user(uint32_t id, uint8_t *out)
{
    memcpy(out, up_rec(id), sizeof(up_rec_t));
    memset(out + sizeof(up_rec_t), 0, FM6_PACKED);
    if (up_rec(id)->engine == ENGI_FM6) {
        uint8_t voice[FP_SIZE + 1u];
        upf_patch(id, up_value(up_rec(id), SID_E0 + 7u), voice);
        fm6_pack(voice, out + sizeof(up_rec_t));
    }
}
static int epf_read(uint32_t kind, uint32_t id)
{
    if (!epf_id(kind, id, 0)) return 1;
    if (kind == 0u) {
        if (!id) {
            ps_exporting=0;
            project_capture(&proj_scratch);
            return proj_pack2((project_store_t *)ED_BK_RAW, &proj_scratch, PROJ_SKF) ? 0 : 2;
        }
        if (!project_used(id - 1u)) return 2;
        memcpy(ED_BK_RAW, proj_at(id - 1u), PROJ_STORE5);
        if(PS_ENABLED&&ps_raw_local(ED_BK_RAW)){ps_copy_map(ps_transfer,ED_BK_RAW);ps_exporting=1;}
    } else if (kind == 1u) {
        if(PS_ENABLED&&ps_exporting){if(ps_read_key(ps_transfer[id],ED_BK_RAW))return 2;}
        else if (pat_read(id, ED_BK_RAW)) return 2;
    } else if (kind == 2u) {
        if (!bk_pack(ED_BK_RAW, &trk[id])) return 2;
    } else {
        if (!up_used(id)) return 2;
        epf_user(id, ED_BK_RAW);
    }
    return 0;
}
static uint32_t epf_user_refs(void)
{
    uint32_t mask = 0, k, e, s;
    for (k = 0; k < NTRK; k++) {
        if (trk[k].user && trk[k].user <= UP_SLOTS) mask |= 1u << (trk[k].user - 1u);
        for (e = 0; e < NENT; e++) if (lists.snd[k][e][0] & 128u) mask |= 1u << (lists.snd[k][e][0] & 31u);
    }
    for (s = 0; s < PROJECT_SLOTS; s++) if (project_used(s) && proj_import(&proj_scratch, proj_at(s), sizeof(project_store_t))) {
        for (k = 0; k < NTRK; k++) {
            if (proj_scratch.t[k].user && proj_scratch.t[k].user <= UP_SLOTS) mask |= 1u << (proj_scratch.t[k].user - 1u);
            for (e = 0; e < NENT; e++) if (proj_scratch.snd[k][e][0] & 128u) mask |= 1u << (proj_scratch.snd[k][e][0] & 31u);
        }
    }
    return mask;
}
static int epf_pattern_ok(const uint8_t *r)
{
    step_t step;
    motion_store_t m;
    if (!bk_ver(r[0]) || r[1] != P_COUNT || (r[7] & 127u) > MOTION_MAX) return 0;
    for (uint32_t i = 0; i < 5u; i++) if ((int32_t)r[2u + i] - 64 < TP[BK_TIME[i]].min || (int32_t)r[2u + i] - 64 > TP[BK_TIME[i]].max) return 0;
    for (uint32_t i = 0; i < NSTEP; i++) if (!step_get9(&step, r + BK_STEPS + i * 9u)) return 0;
    memset(&m, 0, sizeof m); m.count = r[7] & 127u;
    for (uint32_t i = 0; i < m.count; i++) {
        const uint8_t *v = r + BK_MOT + i * 4u;
        int32_t value = (int16_t)(v[2] | (uint16_t)v[3] << 8);
        if (value < -64 || value > 127) return 0;
        m.event[i].place = v[0] & 63u;
        m.event[i].id = (v[1] & 127u) | (v[0] & 64u) << 1;
        m.event[i].lock = v[1] >> 7; m.event[i].value = (int8_t)value;
    }
    return motion_valid(&m);
}
static int epf_validate(void)
{
    const uint8_t *raw = ED_BK_RAW;
    if (epf.kind == 4u) return 1; /* streamed samples have no RAM-only dry run */
    if (epf.pos != epf.length || st_crc32(raw, epf.length) != epf.crc) return 2;
    if (epf.kind == 1u) return epf_pattern_ok(raw) ? 0 : 2;
    if (epf.kind == 3u) {
        const up_rec_t *r = (const up_rec_t *)raw;
        if (!up_valid(r)) return 2;
        for (uint32_t i = sizeof *r; i < epf.length; i++) if (raw[i] > 127u) return 2;
        return 0;
    }
    if (epf.kind != 0u || !proj_unpack4(&proj_scratch, raw, PROJ_SKF) || !proj_engines_ok(&proj_scratch)) return 2;
    for (uint32_t k = 0; k < NTRK; k++) {
        const proj_trk_t *t = &proj_scratch.t[k];
        if (!eng_allowed(k, t->engine)) return 2;
        for (uint32_t p = 0; p < P_COUNT; p++) {
            const param_desc_t *d = param_desc_of(t->engine, p);
            if (t->p[p] < d->min || t->p[p] > d->max) return 2;
        }
    }
    return 0;
}
static int epf_commit(void)
{
    uint32_t kind = epf.kind, id = epf.id;
    uint8_t *raw = ED_BK_RAW;
    if (kind == 4u) return epf.pos != epf.length ? 2 : ed_smp_image_commit(epf.length, epf.crc);
    if (epf_validate()) return 2;
    if (kind == 1u) {
        if (!epf_pattern_ok(raw)) return 2;
        if(PS_ENABLED&&ps_importing){int key=ps_put(raw);if(key<0)return 4;ps_transfer[id]=(uint8_t)key;return 0;}
        if (pool_used(id)) return !pat_read(id, bk_buf) && !memcmp(raw, bk_buf, BK_REC) ? 0 : 4;
        if (pool_refs(id)) return 4;
        return pool_put(id, raw) ? 4 : 0;
    }
    if (kind == 3u) {
        const up_rec_t *r = (const up_rec_t *)raw;
        uint8_t pk[FM6_PACKED];
        if (!up_valid(r)) return 2;
        for (uint32_t i = sizeof *r; i < epf.length; i++) if (raw[i] > 127u) return 2;
        if (up_used(id) && !(epf.users & (1u << id))) {
            if (memcmp(up_rec(id), r, sizeof *r)) return 4;
            epf_user(id, bk_buf);
            return memcmp(bk_buf, raw, epf.length) ? 4 : 0;
        }
        if (!up_used(id) && (epf_user_refs() & (1u << id))) return 4;
        memcpy(pk, raw + sizeof *r, sizeof pk);
        int rc = up_put(id, r);
        if (rc != 0 && rc != 3) return 4;
        epf.users |= 1u << id;
        if (r->engine == ENGI_FM6) {
            upf_set(id, pk);
            if (upf_save() == 2) { upf_boot(); return 4; }
        }
        return 0;
    }
    if (kind != 0u || !proj_import(&proj_scratch, raw, PROJ_STORE5)) return 2;
    for (uint32_t k = 0; k < NTRK; k++) {
        if (proj_scratch.t[k].user && !up_used(proj_scratch.t[k].user - 1u)) return 2;
        for (uint32_t e = 0; e < NENT; e++) {
            uint32_t p = proj_scratch.ent[k][e][0], s = proj_scratch.snd[k][e][0];
            if (p && p != PAT_REST && (ps_importing?!ps_transfer[p-1u]:!pool_used(p - 1u))) return 2;
            if ((s & 128u) && !up_used(s & 127u)) return 2;
            if (s && !(s & 128u) && (!eng_ok(s - 1u) || !eng_allowed(k, s - 1u) || proj_scratch.snd[k][e][1] >= ENGINES[s - 1u]->npresets)) return 2;
        }
    }
#if UNDERTOW_FLASH
    if(PS_ENABLED){if(ps_ensure())return 4;ps_attach(raw,ps_importing?ps_transfer:ps_active);}
    if (!flash_ok || st_save(proj_object(id), raw, PROJ_STORE5)) return 4;
#endif
    memcpy(proj_at(id), raw, PROJ_STORE5);
    if (proj_cur == id) proj_cur = PROJ_NO_SLOT;
    ui.force = 1;
    return 0;
}
static void epf_handle(const uint8_t *a, uint32_t n)
{
    uint32_t op = a[0], kind = n > 1u ? a[1] : 0u, id = n > 2u ? a[2] : 0u, rc = 0;
    epf_poll();
    if (!op) {
        if (transport_busy() || project_transfer_busy || epf.writing) rc = 3;
        if (!rc && PS_ENABLED && ps_ensure())rc=4;
        if (!rc) { ps_importing=ps_exporting=0;memset(ps_transfer,0,sizeof ps_transfer);memset(&epf, 0, sizeof epf); project_transfer_busy = 1; epf.usb = usb.resets; panic_req = (1u << NTRK) - 1u; }
    } else if (project_transfer_busy!=1) rc = 5;
    else if (op == 5u) {
        project_transfer_busy = epf.writing = ps_importing = ps_exporting = 0;memset(ps_transfer,0,sizeof ps_transfer);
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
        } else { rc = op == 7u ? epf_validate() : epf_commit(); if (!rc) epf.writing = 0; }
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
