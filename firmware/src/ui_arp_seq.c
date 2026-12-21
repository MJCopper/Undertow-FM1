/* SPDX-License-Identifier: GPL-3.0-only */
/* Offline ARP pattern generation. The source and destination must not overlap. */
static uint32_t arp_seq_random(uint32_t *seed, uint32_t n)
{
    return n ? arp_pick_random(seed) % n : 0u;
}

static uint32_t arp_keys_down, arp_keys_mask;
static uint8_t arp_seq_hold = 1, arp_seq_spice;
static uint8_t arp_keys_order[27], arp_keys_count;

static uint32_t arp_seq_pool(const track_t *t, const step_t *src, uint32_t len, uint32_t *list,
                             uint32_t *last, uint32_t *seed)
{
    uint32_t i, j, k, n = 0;
    if (arp_preview.active == 2u && arp_keys_count) {
        for (i = 0; i < arp_keys_count; i++) {
            uint32_t note = kb_map(t, arp_keys_order[i]);
            if (note > 127u)
                continue;
            *last = note;
            for (j = 0; j < n && list[j] != note; j++)
                ;
            if (j == n)
                list[n++] = note;
        }
        if (n)
            return n;
    }
    for (i = 0; i < len; i++) {
        const step_t *s = &src[i];
        if (s->time != ST_NOTE)
            continue;
        uint32_t hits = s->hit, notes = s->n < 4u ? s->n : 4u;
        for (j = 0; j < notes || hits; j++) {
            uint32_t x;
            if (j < notes) {
                x = s->note[j];
            } else {
                x = DRUM_LANE_NOTE[__builtin_ctz(hits)];
                hits &= hits - 1u;
            }
            if (x > 127u)
                continue;
            *last = x;
            for (k = 0; k < n && list[k] != x; k++)
                ;
            if (k == n && n < 64u)
                list[n++] = x;
        }
    }
    if (!n) {
        uint32_t mask = scale_mask(t);
        uint32_t root = (uint32_t)t->p[P_ROOT] % 12u;
        uint32_t candidates[24], count = 0;
        for (i = 48u; i < 72u; i++)
            if ((mask >> ((i + 120u - root) % 12u)) & 1u)
                candidates[count++] = i;
        while (count && n < 3u) {
            k = arp_seq_random(seed, count);
            list[n++] = candidates[k];
            candidates[k] = candidates[--count];
        }
        if (!n)
            list[n++] = 60u + root;
        *last = list[n - 1u];
    }
    return n;
}

static void arp_seq_sort(uint32_t *list, uint32_t n)
{
    uint32_t i, j, x;
    for (i = 1; i < n; i++)
        for (j = i; j && list[j - 1u] > list[j]; j--) {
            x = list[j];
            list[j] = list[j - 1u];
            list[j - 1u] = x;
        }
}

/* mode is AM_* for a basic pattern, or AM_CHORD + 1 through + 9 for a profile. */
static int arp_seq_generate(const track_t *t, const step_t *src, step_t *dst, uint32_t mode, uint32_t seed)
{
    uint32_t list[65], n, base, oct, i, j, last = 0, len, p, left = 0;
    uint8_t walk = 0;
    if (drum_track(t) || mode <= AM_OFF || mode > AM_CHORD + 9u || src == dst)
        return 0;
    /* Stored pitches already include any keyboard transpose. SEQ+T still
     * applies its own transpose at playback, as it does to the source. */
    seed = seed ? seed : 1u;
    len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    n = arp_seq_pool(t, src, len, list, &last, &seed);
    if (!t->p[P_AORDER])
        arp_seq_sort(list, n);
    base = n;
    oct = (uint32_t)clamp(t->p[P_AOCT], 1, 8);
    for (i = 1u; i < oct; i++)
        for (j = 0; j < base && n < 64u; j++)
            list[n++] = (uint32_t)clamp((int32_t)list[j] + 12 * (int32_t)i, 0, 127);
    if (mode == AM_REPEAT)
        list[0] = last, n = 1u;
    uint32_t grid = div_samples((uint32_t)t->p[P_SDIV]);
    uint32_t rate = arp_period((uint32_t)t->p[P_ARATE]);
    if (rate < grid)
        rate = grid;
    uint32_t next = 0, event = 0;
    memcpy(dst, src, sizeof(step_t) * NSTEP);
    for (i = 0; i < len; i++) {
        step_t *s = &dst[i];
        uint32_t count = 1u, selected = 0, st = AS_ON;
        int32_t transpose = 0;
        s->n = 0;
        s->probability = 0;
        s->cond = TC_NONE;
        s->flags &= SF_ACCENT;
        s->hit = s->acc = 0;
        s->nudge = 0;
        s->time = ST_REST;
        if (i * grid + grid / 2u < next && !left)
            continue;
        uint32_t tick = event;
        if (i * grid + grid / 2u >= next) {
            next += rate;
            event++;
        }
        if (mode <= AM_CHORD) {
            uint32_t a = trk_index(t), sp = tick % arp_len(a);
            st = arp_pat[a].st[sp] % AS_N;
            transpose = arp_pat[a].tr[sp];
            if (mode == AM_CHORD) {
                count = base < 4u ? base : 4u;
            } else {
                selected = arp_pick_from(mode, tick, oct, &walk, list, n, &seed);
            }
            if (st == AS_OFF || (arp_seq_random(&seed, 128u) > (uint32_t)t->p[P_APROB]))
                continue;
        } else {
            p = mode - AM_CHORD - 1u;
            if (left) {
                s->time = ST_TIE;
                left--;
                continue;
            }
            if (arp_seq_random(&seed, 100u) >= arp_profile_density[p])
                continue;
            selected = arp_seq_random(&seed, n);
            if (p >= 5u && base > 1u &&
                arp_seq_random(&seed, 100u) < (p == 5u ? 20u : 70u + 10u * (p - 6u)))
                count = 2u + (p >= 7u && base > 2u);
            if ((p == 3u && arp_seq_random(&seed, 4u) == 0u) ||
                (p == 4u && arp_seq_random(&seed, 4u) != 0u) ||
                (p >= 7u && arp_seq_random(&seed, 100u) < (p == 7u ? 70u : 90u)))
                left = 1u + (p == 8u ? 1u + arp_seq_random(&seed, 3u) :
                             p >= 4u && arp_seq_random(&seed, 3u) == 0u);
        }
        for (j = 0; j < count && j < 4u; j++) {
            uint32_t at = mode == AM_CHORD ? j : mode <= AM_CHORD ? selected : (selected + j) % n;
            int32_t shift = mode == AM_CHORD ? 12 * (int32_t)(tick % oct) : 0;
            uint32_t note = (uint32_t)clamp((int32_t)list[at] + transpose + shift, 0, 127), k;
            for (k = 0; k < s->n && s->note[k] != note; k++)
                ;
            if (k == s->n)
                s->note[s->n++] = (uint8_t)note;
        }
        if (s->n) {
            unsigned variation = (unsigned)((seed + i * 2654435761u) >> 24);
            if (arp_seq_spice && variation < arp_seq_spice) {
                if (variation & 1u)
                    s->flags |= SF_ACCENT;
                else
                    s->n = 0;
            }
            if (s->n)
                s->time = ST_NOTE;
        }
    }
    return 1;
}

static void arp_seq_mutate(step_t *steps, uint32_t len, uint32_t amount, uint32_t *seed)
{
    uint8_t positions[NSTEP], notes[4], count;
    uint32_t i, n = 0, chosen;
    for (i = 0; i < len && i < NSTEP; i++)
        if (steps[i].time == ST_NOTE && steps[i].n)
            positions[n++] = (uint8_t)i;
    chosen = n * (amount > 100u ? 100u : amount) / 100u;
    if (chosen < 2u)
        return;
    for (i = 0; i < chosen; i++) {
        uint32_t j = i + arp_seq_random(seed, n - i);
        uint8_t p = positions[i];
        positions[i] = positions[j];
        positions[j] = p;
    }
    memcpy(notes, steps[positions[0]].note, sizeof notes);
    count = steps[positions[0]].n;
    for (i = 0; i + 1u < chosen; i++) {
        step_t *dst = &steps[positions[i]], *src = &steps[positions[i + 1u]];
        memcpy(dst->note, src->note, sizeof dst->note);
        dst->n = src->n;
    }
    memcpy(steps[positions[chosen - 1u]].note, notes, sizeof notes);
    steps[positions[chosen - 1u]].n = count;
}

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
static const char *arp_seq_title(void) { return "ARP TO SEQUENCER"; }
static uint32_t arp_seq_sig(void)
{
    return arp_step_sig() ^ steps_sig(TSEL) ^ arp_seq_ui.seed ^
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
            int32_t x = 3 + 59 * (int32_t)k;
            cv_rect(x, y, 55, 23, cv_bg);
            char fit[24];
            text_fit(fit, sizeof fit, label, &AF_S, 51);
            cv_text_in(x + 2, y - 2, 51, &AF_S, fit, row == arp_seq_ui.row ? c : T_DIM, cv_bg);
            text_fit(fit, sizeof fit, shown, &AF_S, 51);
            cv_text_in(x + 2, y + 8, 51, &AF_S, fit, T_TEXT, cv_bg);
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
