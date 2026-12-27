/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static int project_apply_runtime(const project_t *input)
{
    project_t *p = &proj_scratch;
    uint32_t i, k;
    if (!proj_ok(input) || !proj_engines_ok(input)) return 1;
    if (p != input) memcpy(p, input, sizeof *p);
    if(PS_ENABLED&&p->local_patterns&&!ps_map_ok(p->pattern))return 1;
    transport_request(TRANSPORT_STOP);
    panic_req = (1u << NTRK) - 1u;
    fm1_irq_off();                                      /* the audio ISR must not see half a project */
#if UNDERTOW_ADAPTIVE && defined(UNDERTOW_DEVICE_CPU_TIMING)
    sched_reset();
    part_cost_dirty = (1u<<NPART)-1u;
#endif
    arp_preview.active = 0;
    memset(arp_seq_profile, 0, sizeof arp_seq_profile);
    memset(&arp_live, 0, sizeof arp_live);
    seq_stop();
    gen_exit();
    launch_drop();                                      /* (Undertow) the bank's staged patterns: not over it (launch.c) */
    transport_request(TRANSPORT_IDLE);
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
    return 0;
}
