/* SPDX-License-Identifier: GPL-3.0-only */
/* ARP STEP controls for the bottom settings row of ARP TO SEQUENCER. */
static uint8_t arp_ui_step;
static const char *const ARP_ST_NAME[AS_N] = {"ON", "OFF", "STACC"};

static uint32_t arp_ui_trk(void) { return (uint32_t)(TSEL - trk) % NTRK; }
static uint32_t arp_step_index(void)
{
    uint32_t last = arp_len(arp_ui_trk()) - 1u;
    return arp_ui_step < last ? arp_ui_step : last;
}
static void arp_step_knob(uint32_t k, int32_t s)
{
    uint32_t a = arp_ui_trk(), i;
    arp_pat_t *P = &arp_pat[a];
    int32_t d = s > 0 ? 1 : -1;
    i = arp_step_index();
    switch (k & 3u) {
    case 0:                                             /* STEPS */
        P->len = (uint8_t)clamp((int32_t)arp_len(a) + accel(EN_K1, s, 15), 1, (int32_t)ARP_NS);
        if (arp_ui_step >= P->len)
            arp_ui_step = (uint8_t)(P->len - 1u);
        break;
    case 1:                                             /* STEP */
        arp_ui_step = (uint8_t)clamp((int32_t)arp_step_index() + accel(EN_K1 + 1u, s, 15), 0, (int32_t)arp_len(a) - 1);
        break;
    case 2:                                             /* TRANSPOSE */
        P->tr[i] = (int8_t)clamp(P->tr[i] + accel(EN_K1 + 2u, s, 48), -24, 24);
        break;
    default:                                            /* STATE */
        P->st[i] = (uint8_t)clamp((int32_t)(P->st[i] % AS_N) + d, 0, AS_N - 1);
        break;
    }
}

static uint32_t arp_step_sig(void)
{
    uint32_t a = arp_ui_trk(), h = arp_ui_step * 31u + arp_len(a) * 977u + arp_spos[a] * 7919u, i;
    for (i = 0; i < ARP_NS; i++)
        h = (h ^ (uint32_t)arp_pat[a].st[i] << 8 ^ (uint8_t)arp_pat[a].tr[i]) * 16777619u;
    return h;
}
