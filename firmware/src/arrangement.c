/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static struct {
    uint8_t ent[NTRK][NENT][2];
    uint8_t snd[NTRK][NENT][2];
    uint8_t cur[NTRK];
    uint8_t song;                /* SONG_* (core.h): off, on, ((2.0, #47) once through) */
    uint8_t scene[PROJ_SCENES];
} lists __attribute__((section(".pool")));
_Static_assert(sizeof lists <= sizeof ((undo_t *)0)->step, "(2.5) an undo copy holds the song's lists (UNDO_LISTS)");
static uint32_t ent_pat(uint32_t k, uint32_t e)        /* entry e of track k: its pattern id, PAT_NONE: empty (a REST) */
{
    uint32_t v = lists.ent[k % NTRK][e % NENT][0];
    return v && v <= NPAT ? v - 1u : PAT_NONE;
}
static int ent_rest(uint32_t k, uint32_t e) { return lists.ent[k][e][0] == PAT_REST; }   /* ((#28) k, e in range) */
static uint32_t ent_reps(uint32_t k, uint32_t e)       /* its REPS, 1..16 ((2.0, #44) on CHAIN: once) */
{
    uint32_t r = lists.ent[k % NTRK][e % NENT][1];
    return r < 16u ? r + 1u : 1u;
}
static uint32_t trk_pat(uint32_t k) { return trk_pid[k % NTRK] ? trk_pid[k % NTRK] - 1u : PAT_NONE; }
static void lists_clear(void)                          /* no lists, no patterns on the tracks */
{
    memset(&lists, 0, sizeof lists);
    memset(trk_pid, 0, sizeof trk_pid);
}
