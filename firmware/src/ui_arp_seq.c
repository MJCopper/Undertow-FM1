/* SPDX-License-Identifier: GPL-3.0-only */
#include "arp_pattern.c"

static struct {
    uint32_t seed, original;
    uint8_t open, amount, row;
} arp_seq_ui;
static unsigned arp_seq_mode(void)
{
    return TSEL->p[P_AMODE] == AM_RND && arp_seq_profile[song.sel] ?
        arp_seq_profile[song.sel] : (unsigned)TSEL->p[P_AMODE];
}

static const char *const ARP_SEQ_PROFILE[9] = {
    "SHORT 1", "SHORT 2", "LONG 1", "LONG 2", "LONG 3", "POLY 1", "POLY 2", "POLY 3", "POLY 4"
};
static int arp_seq_page(void)
{
    return !ui.home && !ui.menu && !ui.confirm && !name_on() && cur_page()->graph == GR_ARPSEQ;
}
static uint32_t arp_seq_source_sig(const track_t *t)
{
    static const uint8_t ids[] = {P_AOCT, P_AORDER, P_APROB, P_ROOT, P_SCALE, P_TRANS, P_QUANT};
    uint32_t k = trk_index(t), h = steps_sig(t), i;
    h = fnv(h, &arp_pat[k], sizeof arp_pat[k]);
    for (i = 0; i < sizeof ids; i++)
        h = fnv(h, &t->p[ids[i]], sizeof t->p[0]);
    return h;
}
static int arp_seq_matches(void)
{
    track_t *t = &trk[arp_preview.track % NTRK];
    return arp_seq_ui.open && arp_seq_page() && !gn.visible && !layer_open() && song.sel == arp_preview.track &&
           trk_pid[song.sel] == arp_preview.pid && t->p[P_SLEN] == arp_preview.len &&
           t->eng_req == arp_preview.engine && !(song.rec & (1u << song.sel)) &&
           !project_transfer_busy && arp_seq_source_sig(t) == arp_seq_ui.original;
}
static int arp_seq_valid(void)
{
    return arp_preview.active == 1u && arp_seq_matches();
}

/* Lane hits belong to the source pattern. Keep them on apply, but audition the
 * generated notes alone. Where a generated pitch overlaps a lane, keep one hit. */
static void arp_seq_apply_steps(track_t *t)
{
    for (unsigned i = 0; i < arp_preview.len; i++) {
        step_t *s = &eu_from[i];
        s->hit = t->step[i].hit;
        s->acc = t->step[i].acc;
        if (!s->hit)
            continue;
        s->time = ST_NOTE;
        if (t->p[P_QUANT] == QN_SEQ || t->p[P_QUANT] == QN_SEQT)
            continue;
        unsigned n = 0;
        for (unsigned j = 0; j < s->n; j++) {
            unsigned note = s->note[j], lane = drum_lane(note);
            if (!(s->hit >> lane & 1u) || DRUM_LANE_NOTE[lane] != note)
                s->note[n++] = (uint8_t)note;
        }
        s->n = (uint8_t)n;
    }
    memcpy(t->step, eu_from, sizeof t->step);
}

static void arp_seq_close(int apply)
{
    track_t *t = &trk[arp_preview.track % NTRK];
    uint32_t f;
    if (!arp_seq_ui.open)
        return;
    f = motion_guard();
    if (apply && arp_seq_valid()) {
        tl_undo_take(t, "ARP WRITE");
        arp_seq_apply_steps(t);
        t->p[P_SGATE] = t->p[P_AGATE];
        unsigned track = trk_index(t);
        if (motion_base_valid >> track & 1u)
            motion_base[track][P_SGATE] = t->p[P_SGATE];
        undo.after = track_sig(t);
        ui_message("ARP APPLIED");
    } else {
        ui_message(apply ? "ARP CHANGED - CANCELLED" : "ARP CANCELLED");
    }
    arp_preview.active = 0;
    arp_seq_ui.open = 0;
    motion_unguard(f);
    ui.force = 1;
}
static void arp_seq_off(void)
{
    arp_seq_close(0);
    arp_seq_profile[song.sel] = 0;
    TSEL->p[P_AMODE] = AM_OFF;
    motion_capture(TSEL, P_AMODE, AM_OFF);
    arp_keys_page = 0;
    ui.force = 1;
}
static void arp_seq_refresh(void);

static void arp_seq_poll(void)
{
    if (arp_seq_ui.open && (!arp_seq_mode() || !arp_preview.active || !arp_seq_valid()))
        arp_seq_close(0);
    arp_keys_page = arp_seq_mode() && arp_seq_page() && !pb.open && !layer_open() && !gn.visible &&
                    !project_transfer_busy && !(song.rec & (1u << song.sel)) && !drum_track(TSEL);
    uint32_t keys = arp_keys_page ? fm1_in.notes & 0x7ffffffu : 0;
    uint32_t wanted = keys;
    if (arp_keys_page && arp_seq_hold && (arp_keys_down || !keys))
        wanted |= arp_keys_mask;
    uint32_t fresh = wanted & ~arp_keys_mask;
    int new_chord = keys && !arp_keys_down && arp_seq_hold;
    arp_keys_down = keys;
    if (wanted == arp_keys_mask && !new_chord)
        return;
    unsigned count = 0;
    for (unsigned i = 0; i < arp_keys_count; i++)
        if (!new_chord && (wanted >> arp_keys_order[i] & 1u))
            arp_keys_order[count++] = arp_keys_order[i];
    if (new_chord)
        fresh = keys;
    for (; fresh; fresh &= fresh - 1u)
        arp_keys_order[count++] = (uint8_t)__builtin_ctz(fresh);
    arp_keys_mask = wanted;
    arp_keys_count = (uint8_t)count;
    if (arp_keys_page && (count || arp_seq_ui.open))
        arp_seq_refresh();
}
static int arp_seq_publish(void)
{
    uint32_t f = motion_guard();
    int valid = arp_preview.active == 2u && arp_seq_matches();
    arp_preview.active = valid ? 1u : 0u;
    motion_unguard(f);
    if (!valid)
        arp_seq_close(0);
    return valid;
}

static void arp_seq_refresh(void)
{
    track_t *t = TSEL;
    uint32_t f;
    unsigned mode = arp_seq_mode();
    if (!mode)
        return;
    if (drum_track(t)) {
        ui_message("MELODIC TRACKS ONLY");
        return;
    }
    if (song.rec & (1u << song.sel)) {
        ui_message("DISARM TRACK FIRST");
        return;
    }
    f = motion_guard();
    if (arp_seq_ui.open && !arp_seq_valid()) {
        motion_unguard(f);
        arp_seq_close(0);
        return;
    }
    if (!arp_seq_ui.open) {
        arp_preview.track = song.sel;
        arp_preview.pid = trk_pid[song.sel];
        arp_preview.len = (uint8_t)clamp(t->p[P_SLEN], 1, NSTEP);
        arp_preview.engine = t->eng_req;
        arp_seq_ui.original = arp_seq_source_sig(t);
        arp_seq_ui.open = 1;
    }
    if (!arp_seq_matches()) {
        motion_unguard(f);
        arp_seq_close(0);
        return;
    }
    arp_preview.active = 2u;
    seq_release(t);
    t->rat_left = 0;
    motion_unguard(f);
    if (!arp_seq_generate(t, t->step, eu_from, mode, arp_seq_ui.seed)) {
        arp_seq_close(0);
        ui_message("ARP GENERATION FAILED");
        return;
    }
    if (arp_seq_publish())
        ui.force = 1;
}
static const uint8_t arp_settings[2][4] = {
    {P_COUNT, P_ARATE, P_AOCT, P_AGATE},
    {P_ASWING, P_APROB, P_AHOLD, P_AORDER}
};

static void arp_seq_knob(uint32_t k, int32_t s)
{
    unsigned row = arp_seq_ui.row;
    if (row == 3) {
        arp_step_knob(k, s);
        return;
    }
    if (row) {
        unsigned id = arp_settings[row - 1u][k];
        if (id == P_COUNT) {
            arp_seq_spice = (uint8_t)clamp((int32_t)arp_seq_spice + s, 0, 100);
            if (arp_seq_ui.open)
                arp_seq_refresh();
            ui.force = 1;
            return;
        }
        if (id == P_AHOLD) {
            arp_seq_hold = s > 0;
            ui.force = 1;
            return;
        }
        track_t *t = TSEL;
        const param_desc_t *d = track_desc(t, id);
        int16_t old = t->p[id];
        int reroll = id == P_AOCT && arp_seq_valid();
        t->p[id] = (int16_t)param_turn(d, t->p[id], accel(EN_K1 + k, s, d->fmt == F_ENUM ? 0 : d->max - d->min));
        motion_capture(t, id, t->p[id]);
        ml_knob(t, id);
        if (reroll && t->p[id] != old) {
            arp_seq_ui.original = arp_seq_source_sig(t);
            arp_seq_ui.seed = (arp_seq_ui.seed + 0x9e3779b9u) | 1u;
            arp_seq_refresh();
        } else if (id == P_ARATE && arp_seq_ui.open) {
            arp_seq_refresh();
        }
        ui.force = 1;
        return;
    }
    if (k == 0u) {
        unsigned mode = (unsigned)clamp((int32_t)arp_seq_mode() + (s > 0 ? 1 : -1), AM_OFF, AM_CHORD + 9);
        if (!mode) {
            arp_seq_off();
            return;
        }
        arp_seq_profile[song.sel] = mode > AM_CHORD ? (uint8_t)mode : 0;
        TSEL->p[P_AMODE] = mode <= AM_CHORD ? (int16_t)mode : AM_RND;
        motion_capture(TSEL, P_AMODE, TSEL->p[P_AMODE]);
        ml_knob(TSEL, P_AMODE);
        arp_seq_ui.seed = (arp_seq_ui.seed + 0x9e3779b9u) | 1u;
        arp_seq_refresh();
    } else if (k == 1u) {
        arp_seq_ui.seed = (arp_seq_ui.seed + 0x9e3779b9u) | 1u;
        arp_seq_refresh();
    } else if (k == 2u) {
        arp_seq_ui.amount = (uint8_t)clamp((int32_t)arp_seq_ui.amount + s, 0, 100);
    } else if (arp_seq_valid()) {
        uint32_t f = motion_guard();
        if (!arp_seq_valid()) {
            motion_unguard(f);
            arp_seq_close(0);
            return;
        }
        arp_preview.active = 2u;
        motion_unguard(f);
        arp_seq_mutate(eu_from, arp_preview.len, arp_seq_ui.amount, &arp_seq_ui.seed);
        if (arp_seq_publish())
            ui.force = 1;
    } else {
        ui_message("CREATE PREVIEW FIRST");
    }
}
static const char *arp_seq_title(void) { return arp_seq_ui.open ? "ARP PREVIEW" : arp_seq_mode() ? "ARP LIVE" : "ARP OFF"; }
static uint32_t arp_seq_sig(void)
{
    return (ui.hot_t ? (ui.hot_col+1u)*65537u : 0) ^ arp_step_sig() ^ steps_sig(TSEL) ^ arp_seq_ui.seed ^
           (arp_seq_ui.amount << 8) ^ (arp_seq_mode() << 16) ^
           (arp_seq_ui.row << 24) ^ (arp_seq_ui.open << 28) ^
           ((uint32_t)TSEL->p[arp_seq_ui.open ? P_AGATE : P_SGATE] << 8) ^ (song.playing ? TSEL->seq_idx + 1u : 0u);
}
static void arp_seq_cards(void) {}
static void graph_arp_seq(const track_t *t, uint16_t c)
{
    static const char *const labels[2][4] = {
        {"MODE", "REROLL", "AMOUNT", "MUTATE"},
        {"STEPS", "STEP", "TRANSPOSE", "STATE"}
    };
    uint32_t mode = arp_seq_mode();
    uint32_t a = arp_ui_trk(), step = arp_step_index();
    int32_t numbers[] = {(int32_t)arp_len(a), (int32_t)step + 1, arp_pat[a].tr[step]};
    cv_oy = 0;
    cv_begin(240, 100, 0);
    for (unsigned row = 0; row < 4; row++) {
        int32_t y = (int32_t)row * 25;
        cv_bg = row == arp_seq_ui.row ? T_RAISE : T_SURF;
        for (unsigned k = 0; k < 4; k++) {
            char value[24];
            const char *label, *unit, *shown = value;
            if (row == 0) {
                label = labels[0][k];
                if (k == 0)
                    shown = mode <= AM_CHORD ? N_AMODE[mode] : ARP_SEQ_PROFILE[mode - AM_CHORD - 1u];
                else if (k == 2)
                    fmt_int(value, arp_seq_ui.amount);
                else
                    shown = "TURN";
            } else if (row == 3) {
                label = labels[1][k];
                if (k == 3)
                    shown = ARP_ST_NAME[arp_pat[a].st[step] % AS_N];
                else
                    fmt_int(value, numbers[k]);
            } else {
                unsigned id = arp_settings[row - 1u][k];
                if (id == P_COUNT) {
                    label = "SPICE";
                    fmt_int(value, arp_seq_spice);
                } else {
                    const param_desc_t *d = track_desc(t, id);
                    label = d->label;
                    param_format(d, id == P_AHOLD ? arp_seq_hold : t->p[id], value, &unit);
                }
            }
            panel_cell(k, y, row == arp_seq_ui.row, label, shown, 0);
        }
    }
    cv_blit(0, Y_LABEL);
    cv_begin(240, foot_y() - (Y_LABEL + 100u), 0);
    cv_rect(3, 0, 232, (int32_t)cv_h - 2, T_SURF);
    unsigned len = (unsigned)clamp(t->p[P_SLEN], 1, NSTEP);
    const step_t *steps = arp_seq_ui.open && arp_seq_valid() ? eu_from : t->step;
    uint8_t lanes[128] = {0};
    unsigned count = 0;
    for (unsigned i = 0; i < len; i++)
        for (unsigned j = 0; steps[i].time == ST_NOTE && j < steps[i].n && j < 4u; j++)
            lanes[steps[i].note[j] & 127u] = 1;
    for (unsigned note = 0; note < 128; note++)
        count += lanes[note];

    int32_t bottom = (int32_t)cv_h - 9;
    int32_t spacing = clamp((bottom - 7) / (int32_t)(count > 1 ? count - 1u : 1u), 1, 13);
    int32_t height = clamp(spacing - 1, 2, 7);
    int32_t left = spacing >= 10 ? 25 : 8, span = 232 - left;
    int32_t range = (int32_t)(count ? count - 1u : 0) * spacing;
    range = clamp(range, 0, bottom - 7);
    int32_t base = (bottom + 7 + range) / 2;
    unsigned rank = 0;
    unsigned current = song.playing ? t->seq_idx : NSTEP;
    if (current < len) {
        int32_t x = left + current * span / len;
        cv_rect(x, 3, (int32_t)(left + (current + 1u) * span / len) - x, bottom - 1, T_RAISE);
    }
    for (unsigned note = 0; note < 128; note++) {
        if (!lanes[note])
            continue;
        int32_t y = base - (int32_t)rank++ * range / (int32_t)(count > 1 ? count - 1u : 1u);
        lanes[note] = (uint8_t)y;
        for (int32_t x = left; x < 232; x += 3)
            cv_pset(x, y, T_LINE);
        if (spacing >= 10)
            pg_text(7, y + 4, N_NOTE[note % 12u], T_DIM);
        y -= spacing;
    }
    int32_t gate = t->p[steps == eu_from ? P_AGATE : P_SGATE];
    for (unsigned i = 0; i < len; i++) {
        const step_t *s = &steps[i];
        int32_t x = left + i * span / len;
        int32_t cell = (int32_t)(left + (i + 1u) * span / len) - x;
        int32_t width = 1 + (cell - 2) * gate / 127;
        uint16_t color = i == current || !(i & 3u) ? T_TEXT : c;
        if (s->time == ST_NOTE && s->n) {
            for (unsigned j = 0; j < s->n && j < 4u; j++)
                cv_rect(x, lanes[s->note[j] & 127u] - height / 2, width, height, color);
        } else if (s->time == ST_TIE) {
            cv_rect(x, bottom + 3, cell - 1, 1, c);
        } else {
            cv_pset(x, bottom + 3, T_DIM);
        }
    }
    cv_blit(0, Y_LABEL + 100u);
}
