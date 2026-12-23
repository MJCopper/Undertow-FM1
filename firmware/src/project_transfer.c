/* SPDX-License-Identifier: GPL-3.0-only */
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
            preset_more_t more[PRESET_MORE_N] = {{0}};
            for (uint32_t i = 0; pr->more && i < PRESET_MORE_N && pr->more[i].id; i++)
                more[i] = pr->more[i];
            h = (h ^ proj_hash(more, sizeof more)) * 16777619u;
        }
        h = (h ^ proj_hash(engine->pext, engine->npext * sizeof(preset_ext_t))) * 16777619u;
    }
    return h;
}
static int epf_user(uint32_t id, uint8_t *out)
{
    memcpy(out, up_rec(id), sizeof(up_rec_t));
    if (up_storage_error()) return 1;
    memset(out + sizeof(up_rec_t), 0, FM6_PACKED);
    if (up_rec(id)->engine == ENGI_FM6) {
        uint8_t voice[FP_SIZE + 1u];
        upf_patch(id, up_value(up_rec(id), SID_E0 + 7u), voice);
        if (up_storage_error()) return 1;
        fm6_pack(voice, out + sizeof(up_rec_t));
    }
    return 0;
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
        if (epf_user(id, ED_BK_RAW)) return 4;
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
        if(PS_ENABLED&&ps_importing){int key=ps_put(raw);if(key<0)return 4;ps_transfer[id]=(uint16_t)key;return 0;}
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
            if (epf_user(id, bk_buf)) return 4;
            return memcmp(bk_buf, raw, epf.length) ? 4 : 0;
        }
        if (!up_used(id) && (epf_user_refs() & (1u << id))) return 4;
        memcpy(pk, raw + sizeof *r, sizeof pk);
#if UNDERTOW_FLASH && !BOARD_SMK37
        int rc = up_put_patch(id, r, r->engine == ENGI_FM6 ? pk : 0);
#else
        int rc = up_put(id, r);
#endif
        if (rc != 0 && rc != 3) return 4;
        epf.users |= 1u << id;
#if !UNDERTOW_FLASH || BOARD_SMK37
        if (r->engine == ENGI_FM6) {
            upf_set(id, pk);
            if (upf_save(id) == 2) return 4;
        }
#else
        if (rc == 3 && r->engine == ENGI_FM6) upf_set(id, pk);
#endif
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
    return 0;
}
