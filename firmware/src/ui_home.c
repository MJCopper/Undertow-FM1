/* SPDX-License-Identifier: GPL-3.0-only */
/* HOME uses the Performance track colours and note shapes with room for sound names. */
static void step_highlight(int centre, int top, int height, uint16_t peak)
{
    for (int dx = -4; dx <= 4; dx++) {
        int strength = 4 - (dx < 0 ? -dx : dx);
        cv_rect(centre + dx, top, 1, height, ux_mix(T_SURF, peak, strength * 25));
    }
}

/* the bar track k shows: the one its sequencer is in (from its first step), and how many of its cells exist */
static uint32_t hl_bar(const track_t *t, uint32_t *n)
{
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 16u, first = (t->seq_idx % len) / 16u * 16u;
    *n = len - first > 16u ? 16u : len - first;
    return first;
}

/* what the overview shows: a change of it redraws the panel (draw_graph's signature) */
static uint32_t home_sig(void)
{
    uint32_t h = 2166136261u ^ song.sel * 7919u ^ (uint32_t)song.playing * 104729u ^ ux.gen * 131u, k, i, n;
    for (k = 0; k < NTRK; k++) {
        const track_t *t = &trk[k];
        const step_t *s = t->step;
        uint32_t first = hl_bar(t, &n);
        h = (h ^ (first + 977u * n + 7u * (uint32_t)t->p[P_MUTE] + 31u * t->eng_req + 257u * t->preset + 65537u * t->user +
                  (uint32_t)midi_mark(k) * 0x40000000u)) * 16777619u;
        if (song.playing)
            h = (h ^ (t->seq_idx + 1u)) * 16777619u;
        for (i = 0; i < n; i++)
            h = (h ^ (s[first + i].n | (uint32_t)s[first + i].hit << 8 | (uint32_t)s[first + i].time << 16 | (uint32_t)step_tie(&s[first + i]) << 24)) * 16777619u;
    }
    return h;
}

static void home_track(unsigned k, int y)
{
    const track_t *t = &trk[k];
    unsigned count, first = hl_bar(t, &count);
    uint16_t colour = T_TRK(k);
    int muted = t->p[P_MUTE] != 0;
    char number[] = {(char)('1' + k), 0}, name[16];
    cv_rect(2, y, 236, HOME_ROW_H - 2, T_SURF);
    if (k == song.sel) cv_frame(4, y + 3, 15, 18, colour);
    cv_text_in(4, y + 2, 15, &AF_M, number, colour, T_SURF);
    if (midi_mark(k)) cv_rect(9, y + 18, 5, 2, T_THEME);
    sound_name(t, name);
    cv_text_fit(21, y + 4, &AF_S, name[0] ? name : "--", muted ? T_DIM : T_TEXT, T_SURF, 55);
    if (song.playing && t->seq_idx >= first && t->seq_idx - first < count)
        step_highlight(81 + 10 * (t->seq_idx - first), y, HOME_ROW_H - 2, T_RAISE);
    for (unsigned i = 0; i < count; i++) {
        const step_t *step = &t->step[first + i];
        int x = 78 + 10 * i;
        if (step_tie(step)) {
            cv_rect(x, y + 11, 8, 2, muted ? T_DIM : colour);
        } else if (step_on(step) || step->hit) {
            if (muted) cv_frame(x, y + 6, 8, 12, T_DIM);
            else {
                cv_rect(x, y + 7, 8, 10, colour);
                cv_rect(x + 1, y + 6, 6, 12, colour);
            }
        }
    }
}

static void graph_tracks(void)
{
    /* The full grid exceeds the canvas. Keep the TAKE overlay in the first section. */
    enum { FIRST_ROWS = 4 };
    _Static_assert(TB_Y + TB_H + 1 <= FIRST_ROWS * HOME_ROW_H, "take box fits");
    cv_oy = 0;
    for (unsigned first = 0; first < NTRK; first += FIRST_ROWS) {
        unsigned rows = NTRK - first < FIRST_ROWS ? NTRK - first : FIRST_ROWS;
        cv_begin(240, rows * HOME_ROW_H, T_BG);
        for (unsigned i = 0; i < rows; i++) home_track(first + i, i * HOME_ROW_H);
        if (!first && ui.take_t) take_box_draw();
        cv_blit(0, graph_y() + first * HOME_ROW_H);
    }
}
