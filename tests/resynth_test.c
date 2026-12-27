/* SPDX-License-Identifier: GPL-3.0-only */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <assert.h>

static void check_profile(unsigned zone)
{
    int32_t clock = 0, rng = 7, filter = 0, block[CTL];
    static const int roots[]={36,48,60,72,84,72,84,96,46,58,70};
    uint32_t phase = 0, rate = pitch_inc(roots[zone]*16);
    uint64_t energy = 0, tail = 0;
    for (unsigned i = 0; i < 3 * FS; i += CTL) {
        rs_render(zone, &phase, &clock, &rng, &filter, rate, 1, 32767, block, CTL);
        for (unsigned j = 0; j < CTL; j++) {
            assert(abs(block[j]) <= 32767);
            energy += abs(block[j]);
            if (i >= 2 * FS) tail += abs(block[j]);
        }
    }
    assert(energy > FS);
    assert((tail > 0) == (zone >= RS_SETS[2].z0));
}

static void check_voice(unsigned engine, unsigned preset)
{
    host_tracks_init();
    memset(trk[0].v, 0, sizeof trk[0].v);
    memset(eng_mem, 0, sizeof eng_mem);
    host_preset(&trk[0], engine, preset);
    trk[0].p[P_REV] = trk[0].p[P_DLY] = trk[0].p[P_CHOR] = 0;
    trk_note_on(&trk[0], 60, 100);
    uint64_t energy = 0;
    for (unsigned i = 0; i < FS; i += CTL) {
        int32_t output[2 * CTL];
        mix_block(output, CTL);
        for (unsigned j = 0; j < 2 * CTL; j++)
            energy += abs(output[j]);
    }
    printf("%s %u energy %llu\n", ENGINES[engine]->name, preset, (unsigned long long)energy);
    assert(energy > FS);
}

int main(void)
{
    assert(ENG_ACOUSTIC.render == ENG_CLOUD.render && ENG_CLOUD.render != ENG_SYNTH.render);
    assert(eng_allowed(5, ENGI_CLOUD));
    for (unsigned i = 14; i < 22; i++)
        check_voice(ENGI_SYNTH, i);
    uni_tight = 1;
    check_voice(ENGI_CLOUD, 0);
    check_voice(ENGI_ACOUSTIC, 0);
    uni_tight = 0;
    for (unsigned i = 0; i < NELEM(RS_PROFILES); i++)
        check_profile(i);
    for (unsigned i = 0; i < ENG_CLOUD.npresets; i++)
        check_voice(ENGI_CLOUD, i);
    for (unsigned i = 0; i < ENG_ACOUSTIC.npresets; i++)
        if (i >= RS_NSETS || RS_SET_ORIG[i] == i)
            check_voice(ENGI_ACOUSTIC, i);
    return 0;
}
