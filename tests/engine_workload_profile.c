/* SPDX-License-Identifier: GPL-3.0-only */
/* Host cost and PCM comparisons. Host times are not FM-1 deadlines. */
/* Keep the pre-calibration engine PCM reference independent of mix trims. */
#define UNDERTOW_UNTRIMMED_PROBE 1
#define C1_ON() 1
#define C1_RUN(fn, arg) ((fn)(arg), 1)
#define C1_WAIT() 0
#define BACKUP_TEST_NO_MAIN 1
#include "backup_test.c"

static uint64_t hash_pcm(uint64_t hash, const int32_t *pcm, unsigned count)
{
    for (unsigned i = 0; i < count; i++)
        hash = (hash ^ (uint32_t)pcm[i]) * 1099511628211ull;
    return hash;
}

static int presets(int selectable)
{
    static const unsigned notes[] = {48, 55, 60};
    for (unsigned engine = 0; engine < NENGINES; engine++) {
        if (!eng_ok(engine))
            continue;
        for (unsigned preset = 0; preset < ENGINES[engine]->npresets; preset++) {
            memset(trk, 0, sizeof trk);
            memset(eng_mem, 0, sizeof eng_mem);
            memset(&song, 0, sizeof song);
            rng_state = 0x81238a7u;
            host_tracks_init();
            track_t *t = &trk[0];
            if (selectable) {
                if (preset_orig(ENGINES[engine], preset) != preset) continue;
                t->engine = t->eng_req = engine;
                apply_preset_sound(t, preset, drum_engine(engine) ? drum_pkit(preset) : 0);
            } else {
                host_preset(t, engine, preset);
            }
            uint64_t total = 0;
            uint64_t hash = 1469598103934665603ull, window = 0, peak = 0;
            for (unsigned block = 0; block < 512; block++) {
                if (!(block % 128u)) {
                    for (unsigned i = 0; i < NELEM(notes); i++)
                        trk_note_on(t, drum_engine(engine) ? DRUM_LANE_NOTE[i] : notes[i] + ((block >> 7) & 1u) * 2, 96);
                }
                if (block % 128u == 96u && !drum_engine(engine))
                    trk_all_off(t);
                int32_t pcm[CTL];
                uint64_t start = now_ns();
                track_render(t, pcm, CTL);
                window += now_ns() - start;
                if ((block & 31u) == 31u) {
                    total += window;
                    if (window > peak)
                        peak = window;
                    window = 0;
                }
                hash = hash_pcm(hash, pcm, CTL);
            }
            if (selectable) printf("%llu ", (unsigned long long)total);
            printf("preset %u %u %s %016llx %llu\n", engine, preset, ENGINES[engine]->presets[preset].name,
                   (unsigned long long)hash, (unsigned long long)peak);
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 1)
        return presets(0);
    if (argc == 2 && !strcmp(argv[1], "--selectable"))
        return presets(1);
    if (argc != 3)
        return 1;
    reset();
    dx_kits_reset();
    if (PS_ENABLED && ps_ensure())
        return 2;
    FILE *input = fopen(argv[1], "rb");
    uint8_t bytes[PROJ_STORE5], pattern[BK_REC];
    if (!input || fread(bytes, 1, sizeof bytes, input) != sizeof bytes)
        return 3;
    int count = fgetc(input);
    if (count < 1 || count > NTRK * 2)
        return 4;
    for (int i = 0; i < count; i++) {
        int id = fgetc(input);
        if (id < 0 || id >= NPAT || fread(pattern, 1, sizeof pattern, input) != sizeof pattern || pool_put(id, pattern))
            return 5;
    }
    fclose(input);
    project_t project;
    if (!proj_import(&project, bytes, sizeof bytes) || project_restore_runtime(&project))
        return 6;

    track_t *pad = &trk[3];
    unsigned original_engine = pad->engine, original_preset = pad->preset;
    if (!strcmp(argv[2], "muted"))
        pad->p[P_MUTE] = 1;
    else if (!strcmp(argv[2], "reference"))
        host_preset(pad, ENGI_SYNTH, 0);
    else if (strcmp(argv[2], "original"))
        return 7;

    transport_req = panic_req = 0;
    seq_start();
    uint64_t hash = 1469598103934665603ull, peak = 0, boundary_peak = 0;
    unsigned peak_active = 0, peak_released = 0;
    enum { BOUNDARY_BLOCKS = FS / CTL / 4 };
    uint64_t recent[BOUNDARY_BLOCKS] = {0};
    unsigned recent_pos = 0, last_pass = 0, boundary = 0;
    for (unsigned at = 0; at < FS * 120u && take_pass[3] < 4; at += CTL) {
        int32_t pcm[CTL * 2];
        bank_poll();
        song_poll();
        uint64_t start = now_ns();
        mix_block(pcm, CTL);
        uint64_t elapsed = now_ns() - start;
        if (take_pass[3] != last_pass) {
            last_pass = take_pass[3];
            boundary = BOUNDARY_BLOCKS;
            for (unsigned i = 0; i < BOUNDARY_BLOCKS; i++)
                if (recent[i] > boundary_peak)
                    boundary_peak = recent[i];
        }
        recent[recent_pos] = elapsed;
        if (++recent_pos == BOUNDARY_BLOCKS)
            recent_pos = 0;
        if (boundary) {
            if (elapsed > boundary_peak)
                boundary_peak = elapsed;
            boundary--;
        }
        if (elapsed > peak) {
            peak = elapsed;
            peak_active = peak_released = 0;
            for (unsigned i = 0; i < NVOICE; i++) {
                peak_active += pad->v[i].active != 0;
                peak_released += pad->v[i].active && !pad->v[i].gate;
            }
        }
        hash = hash_pcm(hash, pcm, CTL * 2);
    }
    printf("loop %s %016llx passes %u original_T4 %u/%u peak_ns %llu boundary_peak_ns %llu T4_voices %u release %u\n",
           argv[2], (unsigned long long)hash, take_pass[3], original_engine, original_preset,
           (unsigned long long)peak, (unsigned long long)boundary_peak, peak_active, peak_released);
    return take_pass[3] < 4;
}
