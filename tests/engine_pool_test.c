/* SPDX-License-Identifier: GPL-3.0-only */
#define C1_ON() 1
#define C1_RUN(fn,arg) ((fn)(arg),1)
#define C1_WAIT() 0
#define main host_main
#include "hostsim.c"
#undef main
#include <assert.h>

static unsigned check_bindings(void)
{
    phys_slot_t *seen[NTRK * PHYS_POLY];
    unsigned count = 0;
    for (unsigned k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        if (t->engine != ENGI_PHYS) continue;
        for (unsigned v = 0; v < PHYS_POLY; v++) {
            if (!t->v[v].active) continue;
            phys_slot_t *slot = phys_slot_of(t, &t->v[v], 0);
            assert(slot);
            for (unsigned j = 0; j < count; j++) assert(seen[j] != slot);
            seen[count++] = slot;
        }
    }
    assert(count <= NTRK + PHYS_SHARED);
    return count;
}

int main(void)
{
    host_tracks_init();
    unsigned families = 0, synth_banks = 0;
    for (unsigned i = 0; i < NENGINES; i++) {
        if (!eng_ok(i)) continue;
        synth_banks += ENGINES[i]->render == synth_render;
        unsigned j = 0;
        while (j < i && (!eng_ok(j) || ENGINES[j]->render != ENGINES[i]->render)) j++;
        families += j == i;
    }
    assert(families == 6 && synth_banks == 4);
    assert(ENG_ACOUSTIC.render == resynth_render && ENG_CLOUD.render == resynth_render);
    assert(ENG_ACOUSTIC.note_on == resynth_note_on && ENG_CLOUD.note_on == resynth_note_on);
    preset_iter_t it = {0};
    preset_ref_t ref;
    unsigned total = 0;
    while (factory_next(&it, NENGINES, &ref)) {
        assert(eng_ok(ref.engine));
        assert(ref.slot < ENGINES[ref.engine]->npresets);
        total++;
    }
    assert(total == 415);
    for (unsigned k = 0; k < NTRK; k++) {
        assert(eng_allowed(k, ENGI_PHYS));
        host_preset(&trk[k], ENGI_PHYS, 0);
        trk[k].p[P_VOICE] = V_POLY;
        trk_note_on(&trk[k], 48 + k, 95);
    }
    assert(check_bindings() == 6);
    for (unsigned k = 4; k < 6; k++) {
        trk_note_on(&trk[k], 64, 100);
        trk_note_on(&trk[k], 71, 100);
    }
    assert(check_bindings() == 10 && !phys_available());
    trk_note_on(&trk[2], 66, 90);
    assert(check_bindings() == 10 && trk[2].v[0].note == 66);
    trk[3].p[P_VOICE] = V_UNISON;
    trk_note_on(&trk[3], 77, 100);
    assert(check_bindings() == 10 && uni_nvoice(&trk[3]) == 1);
    int32_t block[2 * CTL];
    for (int i = 0; i < 12; i++) mix_block(block, CTL);
    trk[4].eng_req = ENGI_SYNTH;
    engine_block(&trk[4]);
    assert(!phys_available()); /* engine fade still owns its resonators */
    for (int i = 0; i < XF_BLOCKS + 3; i++) mix_block(block, CTL);
    assert(phys_available() == 2);
    trk_note_off(&trk[3], 77); /* a fresh unison starts with the new capacity */
    trk_note_on(&trk[3], 82, 100);
    assert(uni_nvoice(&trk[3]) == 3 && check_bindings() == 9);
    puts("Six-track PHYS allocation, exhaustion, fade and reuse passed");
    return 0;
}
