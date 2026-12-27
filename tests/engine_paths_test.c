/* SPDX-License-Identifier: GPL-3.0-only */
/* Live parameter edits while a chord sounds, including release and retrigger.
 * Golden hashes are from the unmodified renderers. */
#define BACKUP_TEST_NO_MAIN 1
#include "backup_test.c"
#include <assert.h>

static uint64_t exercise(unsigned engine, unsigned slot, unsigned param, int value)
{
    host_tracks_init();
    track_t *t = &trk[0];
    t->engine = t->eng_req = engine;
    apply_preset_sound(t, slot, drum_engine(engine) ? drum_pkit(slot) : 0);
    int original = t->p[param];
    uint64_t hash = 1469598103934665603ull;
    for (unsigned b = 0; b < 600; b++) {
        if (!b || b == 390)
            for (unsigned i = 0; i < 3; i++)
                trk_note_on(t, drum_engine(engine) ? DRUM_LANE_NOTE[i] : 39 + 15*i, 52 + 35*i);
        if (b == 120 || b == 400) t->p[param] = value;
        if (b == 240 || b == 490) t->p[param] = original;
        if (b == 320 || b == 510) trk_all_off(t);
        int32_t pcm[CTL];
        track_render(t, pcm, CTL);
        for (unsigned i = 0; i < CTL; i++)
            hash = (hash ^ (uint32_t)pcm[i]) * 1099511628211ull;
    }
    return hash;
}

int main(void)
{
    static const struct { unsigned bank, slot, param; int value; } cases[] = {
        {ENGI_PHASE, 0, P_E6, 80}, {3, 0, P_E3, 60},
        {ENGI_ACOUSTIC, 0, P_E6, 90}, {ENGI_FORMANT, 0, P_E5, 0},
        {ENGI_CLOUD, 0, P_E7, 0}, {ENGI_PHYS, 0, P_E7, 0},
        {ENGI_DRUM, 0, P_E0, 0}, {ENGI_FM6, 0, P_E1, 6},
        {ENGI_SYNTH, 14, P_E2, 127}, {ENGI_FMINI, 0, P_E1, 0}
    };
    static const uint64_t original[] = {
        0xc4b0e6f27e9f9894ull,
        0xe9934bdf90f5927full,
        0x0aed37695f1e1941ull,
        0x14aa1c06336e8738ull,
        0x099883e9e8399d03ull,
        0xa0a828cfd0d4203cull,
        0xe5c5a97218166271ull,  /* DRUM with factory lane trims */
        0x0c0ec2ee7b201c6cull,
        0xb613ec6f160606baull,
        0xa1d2a6d5ccbf34ddull,
    };
    _Static_assert(NELEM(original) == NELEM(cases), "every bank needs a reference");
    for (unsigned i = 0; i < NELEM(cases); i++) {
        uint64_t hash = exercise(cases[i].bank, cases[i].slot, cases[i].param, cases[i].value);
        printf("%s live edits %016llx\n", ENGINES[cases[i].bank]->name, (unsigned long long)hash);
        assert(hash == original[i]);
    }
}
