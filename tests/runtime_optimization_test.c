/* SPDX-License-Identifier: GPL-3.0-only */
static unsigned profile_tick;
#define UNDERTOW_PROFILE 1
#define OPT_TICKS() (++profile_tick)
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static int sparse_motion(void)
{
    int bad = 0, ok = 1;
    track_t *t = &trk[0];
    motion_store_t m = {0};
    ui_power_on();
    memset(motion_active, 0, sizeof motion_active);
    memset(motion_locked, 0, sizeof motion_locked);
    for (unsigned id = 0; id < P_COUNT; id++) {
        t->p[id] = -1;
        motion_base[0][id] = (int16_t)(id + 1);
        if (!(id % 32u) || id % 32u == 31u || id == P_COUNT - 1u)
            motion_active[0][id / 32u] |= 1u << (id % 32u);
    }
    if (P_COUNT % 32u) motion_active[0][P_COUNT / 32u] |= 1u << 31;
    thr[0].id = 32; thr_on = 1u;
    motion_restore(t);
    for (unsigned id = 0; id < P_COUNT; id++) {
        int marked = !(id % 32u) || id % 32u == 31u || id == P_COUNT - 1u;
        ok &= t->p[id] == (marked ? (int16_t)(id + 1) : -1);
    }
    for (unsigned w = 0; w < NELEM(motion_active[0]); w++) ok &= !motion_active[0][w] && !motion_locked[0][w];
    bad += check("OPT: sparse motion restore covers word boundaries and clears throws", ok && !thr_on);
    host_preset(t, ENGI_SYNTH, 0); t->engine = ENGI_SYNTH;
    motion_base[0][P_PAN] = -20; motion_base[0][P_REV] = 43; motion_base[0][P_E7] = -17;
    t->p[P_PAN] = t->p[P_REV] = t->p[P_E7] = 0;
    motion_locked[0][P_PAN / 32u] |= 1u << (P_PAN % 32u);
    motion_locked[0][P_REV / 32u] |= 1u << (P_REV % 32u);
    motion_locked[0][P_E7 / 32u] |= 1u << (P_E7 % 32u);
    m.count = 6;
    m.event[0] = (motion_event_t){.place = 4, .id = P_PAN, .value = 100};
    m.event[1] = (motion_event_t){.place = 1, .id = P_PAN, .value = 10};
    m.event[2] = (motion_event_t){.place = 6, .id = P_PAN, .value = -30};
    m.event[3] = (motion_event_t){.place = 5, .lock = 1, .id = P_PAN, .value = -10};
    m.event[4] = (motion_event_t){.place = 64 + 5, .id = P_PAN, .value = -40};
    m.event[5] = (motion_event_t){.place = 4, .id = P_PAN, .value = 0};
    thr[0].id = P_PAN; thr_on = 1u;
    motion_unlock(t, 5, &m);
    ok = t->p[P_PAN] == 63 && t->p[P_REV] == 43 && t->p[P_E7] == -17 && !thr_on;
    for (unsigned w = 0; w < NELEM(motion_locked[0]); w++) ok &= !motion_locked[0][w];
    bad += check("OPT: sparse unlock restores bases and the latest eligible fitted event", ok);

    ui_power_on(); host_preset(t, ENGI_SYNTH, 0); t->engine = ENGI_SYNTH;
    t->p[P_PAN] = -20;
    ok = !motion_set_event(t, 1, P_PAN, 10) && !motion_set_event(t, 4, P_PAN, 30) &&
         !motion_set_lock(t, 5, P_PAN, -40);
    motion_begin();
    motion_step(t, 1, &motion, 1); ok &= t->p[P_PAN] == 10;
    motion_step(t, 4, &motion, 1); ok &= t->p[P_PAN] == 30;
    motion_step(t, 5, &motion, 1); ok &= t->p[P_PAN] == -40;
    motion_step(t, 6, &motion, 1); ok &= t->p[P_PAN] == 30;
    motion_step(t, 0, &motion, 1); ok &= t->p[P_PAN] == -20;
    motion_end();
    bad += check("OPT: motion locks and automation restore through a complete loop", ok);
    return bad;
}
static int follow_order(void)
{
    int ok;
    ui_power_on();
    for (uint32_t i = 0; i < NTRK; i++)
        trk[i].p[P_FOLLOW] = 0;
    ok = fol_order() == 0x543210u;
    trk[0].p[P_FOLLOW] = 1;
    trk[1].p[P_FOLLOW] = NTRK + 1;
    ok &= fol_order() == 0x543210u;
    trk[0].p[P_FOLLOW] = 6;
    trk[2].p[P_FOLLOW] = 2;
    ok &= fol_order() == 0x432051u;
    trk[0].p[P_FOLLOW] = trk[2].p[P_FOLLOW] = 0;
    ok &= fol_order() == 0x543210u;
    return check("OPT: track order follows leaders and returns to default", ok);
}
static int performance_effect_selection(void)
{
    uint32_t saved[PF_N];
    int ok;
    memcpy(saved, perf_ord, sizeof saved);
    ok = perf_pick(0) == PF_N && perf_pick(PF_BIT(PF_LPF) | PF_BIT(PF_M1)) == PF_N;
    for (uint32_t e = 0; e < PF_M1; e++)
        if (PF_BUF & PF_BIT(e))
            ok &= perf_pick(PF_BIT(e) | PF_BIT(PF_LPF)) == e;
    perf_ord[PF_R8] = UINT32_MAX - 1u;
    perf_ord[PF_TAPE] = perf_ord[PF_FRZ] = 2;
    perf_ord[PF_VIN] = 1;
    ok &= perf_pick(PF_BIT(PF_R8) | PF_BIT(PF_TAPE) | PF_BIT(PF_FRZ) | PF_BIT(PF_VIN)) == PF_FRZ;
    ok &= perf_pick(PF_BIT(PF_R8) | PF_BIT(PF_TAPE) | PF_BIT(PF_VIN)) == PF_TAPE;
    ok &= perf_pick(PF_BIT(PF_R8) | PF_BIT(PF_VIN)) == PF_VIN;
    memcpy(perf_ord, saved, sizeof saved);
    return check("OPT: performance effects select active effects in press order across wrap", ok);
}
static int synced_envelopes(void)
{
    static const uint8_t engines[] = {ENGI_SYNTH, ENGI_FM6, ENGI_DRUM};
    static const uint16_t tempos[] = {60, 120, 240};
    track_t *t = &trk[0];
    int ok = 1;
    ui_power_on();
    song.g[G_CLOCK] = 0;
    t->p[P_ESYNC] = 1;
    for (unsigned e = 0; e < NELEM(engines); e++) {
        t->engine = engines[e];
        for (unsigned b = 0; b < NELEM(tempos); b++) {
            song.g[G_BPM] = tempos[b];
            uint32_t q = beat_samples();
            for (int v = 0; v < 128; v++) {
                uint32_t decay = esync_one(q, v, 1);
                uint32_t release = esync_one(q, v, 2);
                if ((ENGINES[t->engine]->ownenv || ENGINES[t->engine]->oneshot) && release > 63208u)
                    release = 63208u;
                t->p[P_DEC] = t->p[P_REL] = (int16_t)v;
                esync_coef(t);
                ok &= t->esync_k[1] == decay && t->esync_k[2] == release;
                t->p[P_REL] = (int16_t)((v + 7) & 127);
                release = esync_one(q, t->p[P_REL], 2);
                if ((ENGINES[t->engine]->ownenv || ENGINES[t->engine]->oneshot) && release > 63208u)
                    release = 63208u;
                esync_coef(t);
                ok &= t->esync_k[1] == decay && t->esync_k[2] == release;
            }
        }
    }
    midi_beat_samples = 18000;
    song.g[G_CLOCK] = 1;
    t->engine = ENGI_SYNTH;
    t->p[P_ATK] = 30;
    t->p[P_DEC] = 25;
    t->p[P_REL] = 0;
    esync_coef(t);
    uint32_t attack = esync_one(midi_beat_samples, t->p[P_ATK], 0);
    ok &= t->esync_k[0] == attack && t->esync_k[2] == ENV_EXP[0];
    t->p[P_ESYNC] = 0;
    esync_coef(t);
    t->p[P_ESYNC] = 1;
    t->engine = ENGI_DRUM;
    esync_coef(t);
    ok &= t->esync_k[0] == attack && t->esync_k[2] == 63208u;
    midi_beat_samples *= 2;
    esync_coef(t);
    ok &= t->esync_k[0] != attack;
    song.g[G_CLOCK] = 0;
    midi_beat_samples = 0;
    return check("OPT: synced envelopes match across rate, clock, bypass and engine changes", ok);
}
static int drum_filter_envelope(void)
{
    int bad = 0, ok;
    track_t *t = &trk[0];
    int32_t before;
    ui_power_on(); host_preset(t, ENGI_DRUM, 0); t->engine = ENGI_DRUM;
    t->p[P_ESYNC] = 0; t->p[P_ATK] = 40; t->p[P_REL] = 40;
    t->p[P_LD_FLT] = 10; t->p[P_ED_FLT] = 40; t->lfo_blk = 12345;
    t->v[NVOICE - 1].active = t->v[NVOICE - 1].gate = 1;
    t->fenv_st = 0; t->fenv = 12345;
    int32_t out = trk_fenv(t);
    bad += check("OPT: idle drum filter envelope resets and retains LFO modulation",
                 !t->fenv && !t->fenv_st && out == ((t->lfo_blk * t->p[P_LD_FLT] >> 7) >> 5));

    t->fenv_st = 3; t->fenv = before = 1 << 23;
    out = trk_fenv(t);
    ok = t->fenv_st == 3 && t->fenv == before - mulq16(before, ENV_EXP[40]);
    ok &= out == (((t->lfo_blk * t->p[P_LD_FLT] >> 7) + ((t->fenv >> 9) * t->p[P_ED_FLT] >> 7)) >> 5);
    t->fenv_st = 3; t->fenv = 4095;
    trk_fenv(t);
    ok &= !t->fenv && !t->fenv_st;
    bad += check("OPT: drum filter release continues with a held voice and ends at silence", ok);

    t->fenv_st = 1; t->fenv = 0;
    trk_fenv(t);
    ok = t->fenv_st == 1 && t->fenv == (int32_t)ENV_LIN[40];
    t->v[NVOICE - 1].active = 0;
    before = t->fenv;
    trk_fenv(t);
    ok &= t->fenv_st == 3 && t->fenv == before - mulq16(before, ENV_EXP[40]);
    bad += check("OPT: drum filter attack follows held and released voice gates", ok);
    return bad;
}
static int synth_scheduler(void)
{
    int bad = 0, ok;
    track_t *t = &trk[0];
    int32_t out[2 * CTL];
    ui_power_on();
    host_preset(t, ENGI_SYNTH, 0);
    t->engine = ENGI_SYNTH;
    t->p[P_E0] = SY_VA; t->p[P_E3] = SYB_OFF;
    t->p[P_E7] = t->p[P_SYXMOD] = t->p[P_SYPMB] = 0;
    t->p[P_FTYPE] = t->p[P_SYF2] = 0;
    unsigned simple = part_estimate(t, 2);
    t->p[P_E0] = SY_SWARM;
    unsigned swarm = part_estimate(t, 2);
    t->p[P_E3] = SYB_CHORD;
    ok = swarm > simple && part_estimate(t, 2) == swarm;
    t->p[P_E7] = 40;
    unsigned dual = part_estimate(t, 2);
    ok &= dual > swarm;
    t->p[P_E7] = 0; t->p[P_SYXMOD] = 30;
    ok &= part_estimate(t, 2) == dual;
    t->p[P_FTYPE] = FT_LPMG;
    unsigned filtered = part_estimate(t, 2);
    t->p[P_SYF2] = 1;
    ok &= filtered > dual && part_estimate(t, 2) > filtered;
    t->p[P_E0] = SY_MODAL;
    ok &= part_estimate(t, 2) > filtered;
    bad += check("OPT: SYNTH cost accounts for active oscillators, modulation and filters", ok);

    t->p[P_E0] = SY_VA; t->p[P_E3] = SYB_OFF; t->p[P_SYXMOD] = 0;
    t->p[P_FTYPE] = t->p[P_SYF2] = 0;
    simple = part_estimate(t, 2);
    t->p[P_E0] = SY_SWARM;
    swarm = part_estimate(t, 2);
    memset(part_cost, 0, sizeof part_cost);
    part_cost[0] = swarm; part_cost[1] = part_cost[2] = simple;
    unsigned first_split = mix_split();
    part_cost[0] = simple; part_cost[1] = swarm;
    unsigned second_split = mix_split();
    bad += check("OPT: scheduler rebalances when expensive SYNTH patch moves between tracks",
                 first_split == 6u && second_split == 5u);

    t->p[P_E0] = SY_VA;
    trk_note_on(t, 60, 100);
    mix_block(out, CTL);
    simple = part_cost[0];
    t->p[P_E0] = SY_SWARM;
    mix_block(out, CTL);
    swarm = part_cost[0];
    t->p[P_E0] = SY_VA;
    mix_block(out, CTL);
    bad += check("OPT: live patch changes refresh cost after the next rendered block",
                 swarm > simple && part_cost[0] == simple);
    return bad;
}
static int engine_scheduler(void)
{
    track_t *t = &trk[0];
    ui_power_on();
    host_preset(t, ENGI_FM6, 0);
    t->p[P_E1] = -7;
    unsigned clean = part_estimate(t, 2);
    t->p[P_E1] = 7;
    unsigned feedback = part_estimate(t, 2);
    int bad = check("OPT: FM6 feedback and additional rendering voices raise estimated cost",
                    feedback > clean && part_estimate(t, 3) > feedback);
    host_preset(t, ENGI_CLOUD, 0);
    bad += check("OPT: CLOUD cost scales with active voices", part_estimate(t, 3) > part_estimate(t, 2));
    return bad;
}
int main(void){
 int bad=sparse_motion()+follow_order()+performance_effect_selection()+synced_envelopes()+drum_filter_envelope()+synth_scheduler()+engine_scheduler();ui_power_on();
 track_t*t=&trk[0];host_preset(t,ENGI_SYNTH,0);t->engine=ENGI_SYNTH;
 t->p[P_ITYPE]=t->p[P_FTYPE]=0;t->spread_on=t->lpan_on=0;
 unsigned cheap=part_estimate(t,2);t->p[P_ITYPE]=1;t->spread_on=1;
 bad+=check("OPT: enabled track effects contribute to scheduler cost",part_estimate(t,2)>cheap);
 part_cost_dirty=0;trk_note_on(t,60,100);
 bad+=check("OPT: new notes invalidate cost estimates before handoff",part_cost_dirty&1u);
 c1_refresh_cost();bad+=check("OPT: first-block work is counted before rendering",part_cost[0]>0&&!part_cost_dirty);
 ui_power_on();
 t = &trk[0];
 t->p[P_DIST] = t->p[P_ITYPE] = t->p[P_FTYPE] = 0;
 t->tail = 16;
 int32_t out[2*CTL];
 mix_block(out, CTL);
 bad += check("OPT: a dry stopped track clears its tail and worker estimate", !t->tail && !part_cost[0]);
 memset(&opt_profile,0,sizeof opt_profile);
 for(unsigned i=0;i<128;i++)mix_block(out,CTL);
 bad+=check("OPT: optional profiler samples one block in sixty-four",opt_profile.samples==2&&opt_profile.max[0]&&opt_profile.max[1]&&opt_profile.max[2]);
 printf("Runtime optimizations: %s\n",bad?"FAILED":"passed");return !!bad;
}
