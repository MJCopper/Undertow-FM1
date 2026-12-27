/* SPDX-License-Identifier: GPL-3.0-only */
/* Dry stereo loudness probe for tools/preset_levels.py. */
#define C1_ON() 1
#define C1_RUN(fn, arg) ((fn)(arg), 1)
#define C1_WAIT() 0
#define BACKUP_TEST_NO_MAIN 1
#include "backup_test.c"

int main(int argc, char **argv)
{
    reset();
    dx_kits_reset();
    for (unsigned e = 0; e < NENGINES; ++e) {
        if (!eng_ok(e)) continue;
        for (unsigned p = 0; p < ENGINES[e]->npresets; ++p) {
            int drum = drum_engine(e);
            printf("%u %u %d %u %s", e, p, drum, preset_orig(ENGINES[e], p), ENGINES[e]->presets[p].name);
            for (unsigned j = 0; j < (drum ? NLANE * 2 : 8); ++j) {
                memset(trk, 0, sizeof trk);
                memset(eng_mem, 0, sizeof eng_mem);
                memset(&song, 0, sizeof song);
                rng_state = 0x81238a7u;
                host_tracks_init();
                lim_env = LIM_T;
                dc_l = dc_r = dce_l = dce_r = 0;
                track_t *t = trk;
                t->engine = t->eng_req = e;
                apply_preset_sound(t, p, drum ? drum_pkit(p) : 0);
                t->p[P_LEVEL] = argc > 1 ? atoi(argv[1]) : 72;
                t->p[P_CHOR] = t->p[P_REV] = t->p[P_DLY] = 0;
                unsigned vel = j % 2 ? 127 : 76;
                if (drum) trk_note_on(t, DRUM_LANE_NOTE[j / 2], vel);
                else if (j < 6) trk_note_on(t, 40 + 15 * (j / 2), vel);
                else {
                    trk_note_on(t, 48, vel);
                    trk_note_on(t, 55, vel);
                    trk_note_on(t, 64, vel);
                }
                double power = 0, weighted = 0;
                double low[2] = {0}, mid[2] = {0};
                int peak = 0;
                unsigned blocks = FS / (CTL * (drum ? 4 : 2));
                for (unsigned k = 0; k < blocks; ++k) {
                    int32_t out[CTL*2];
                    mix_block(out, CTL);
                    for (unsigned i = 0; i < CTL*2; ++i) {
                        double x = out[i];
                        if (abs(out[i]) > peak) peak = abs(out[i]);
                        unsigned ch = i & 1;
                        low[ch] += .006 * (x - low[ch]);
                        mid[ch] += .21 * (x - mid[ch]);
                        double y = x - low[ch] + .5 * (x - mid[ch]);
                        power += x*x;
                        weighted += y*y;
                    }
                }
                double count = blocks * CTL * 2.;
                printf("|%.2f %.2f %d", sqrt(power/count), sqrt(weighted/count), peak);
            }
            puts("");
        }
    }
}
