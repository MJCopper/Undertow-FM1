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
    return arp_seq_ui.open && song.sel == arp_preview.track &&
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
    memcpy(t->step, eu_from, arp_preview.len * sizeof *eu_from);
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
        t->p[P_SDIV] = arp_live.div;
        unsigned track = trk_index(t);
        if (motion_base_valid >> track & 1u) {
            motion_base[track][P_SGATE] = t->p[P_SGATE];
            motion_base[track][P_SDIV] = t->p[P_SDIV];
        }
        undo.after = track_sig(t);
        ui_message("ARP APPLIED");
    } else {
        ui_message(apply ? "ARP CHANGED - CANCELLED" : "ARP CANCELLED");
    }
    if (arp_preview.active == 1 && arp_preview_steps(t) == eu_from)
        arp_clock_change(t,arp_live.div,t->p[P_SDIV]);
    arp_live.pending = arp_live.ready = arp_live.left = arp_live.started = arp_live.audition = arp_live.gate = 0;
    /* Consume the captured chord. Key-up still releases its normal owner,
     * but a held key must not reopen the preview or start the classic ARP. */
    if (apply || !t->arp_phys) t->nheld = 0;
    if (t->arp_note) arp_silence(t);
    arp_chord_count = arp_keys_count = 0;
    arp_preview.active = 0;
    arp_seq_ui.open = 0;
    motion_unguard(f);
    ui.force = 1;
}
static void arp_seq_off(void)
{
    arp_seq_close(0);
    arp_seq_profile[song.sel] = 0;
    TSEL->p[P_AHOLD] = 0; /* Otherwise HOLD latches ordinary keyboard notes. */
    motion_capture(TSEL, P_AHOLD, 0);
    TSEL->p[P_AMODE] = AM_OFF;
    motion_capture(TSEL, P_AMODE, AM_OFF);
    arp_keys_page = 0;
    ui.force = 1;
}
static void arp_seq_build(int reroll, unsigned when);
static void arp_seq_refresh(void) { arp_seq_build(0, ARP_STEP); }
static void arp_seq_reroll(void) { arp_seq_build(1, ARP_BAR); }

static void arp_stage(unsigned when, unsigned gate, unsigned div)
{
    uint32_t f = motion_guard();
    if (!arp_preview.active || !arp_seq_matches()) {
        motion_unguard(f);
        arp_seq_close(0);
        return;
    }
    arp_live.ready = 0;
    if (gate) arp_live.gate = gate;
    if (song.playing && arp_preview.active == 1 && when) {
        arp_live.next_div = div;
        memcpy(arp_live.next, arp_live.work, sizeof arp_live.next);
        if (arp_live.pending < when) arp_live.pending = when;
    } else {
        arp_clock_change(TSEL,arp_preview.active == 1 ? arp_live.div : TSEL->p[P_SDIV],div);
        arp_live.div = div;
        memcpy(eu_from, arp_live.work, sizeof eu_from);
        if (arp_live.gate) TSEL->p[P_AGATE] = arp_live.gate;
        arp_live.pending = arp_live.gate = 0;
        arp_preview.active = 1;
        arp_live.revision++;
    }
    motion_unguard(f);
    ui.force = 1;
}

static void arp_copy_latest(void)
{
    uint32_t f = motion_guard();
    memcpy(arp_live.work, arp_live.pending ? arp_live.next : eu_from, sizeof arp_live.work);
    motion_unguard(f);
}

static void arp_slots(void)
{
    if (!arp_keys_page) {
        arp_live.down = arp_live.saved = 0;
        return;
    }
    for (unsigned i=0; i<4; i++) {
        unsigned b = 1u<<i;
        if (fm1_in.notes >> GN_BLACK[7+i] & 1u) {
            if (!(arp_live.down & b)) {
                arp_live.down |= b;
                arp_live.slot_time[i] = fm1_ms;
            } else if (!(arp_live.saved & b) && fm1_ms-arp_live.slot_time[i] >= 600u && arp_seq_valid()) {
                uint32_t f = motion_guard();
                memcpy(arp_live.slot[i],eu_from,sizeof eu_from);
                arp_live.slot_div[i] = arp_live.div;
                arp_live.slot_gate[i] = TSEL->p[P_AGATE];
                motion_unguard(f);
                arp_live.slot_track[i] = song.sel;
                arp_live.slot_len[i] = arp_preview.len;
                arp_live.occupied |= b;
                arp_live.saved |= b;
                ui_message("ARP STORED");
            }
        } else if (arp_live.down & b) {
            arp_live.down &= ~b;
            if (!(arp_live.saved & b) && (arp_live.occupied & b)) {
                if (song.sel != arp_live.slot_track[i] || TSEL->p[P_SLEN] != arp_live.slot_len[i])
                    ui_message("TRACK OR LENGTH CHANGED");
                else {
                    if (!arp_seq_valid()) arp_seq_refresh();
                    if (arp_seq_valid()) {
                        memcpy(arp_live.work,arp_live.slot[i],sizeof arp_live.work);
                        /* As with a RATE knob edit, the control reflects the queued
                         * clock, while arp_live.div remains audible until the bar. */
                        TSEL->p[P_ARATE] = arp_live.slot_div[i];
                        motion_capture(TSEL,P_ARATE,TSEL->p[P_ARATE]);
                        arp_stage(ARP_BAR,arp_live.slot_gate[i],arp_live.slot_div[i]);
                    }
                }
            }
            arp_live.saved &= ~b;
        }
    }
}

static void arp_prepare_evolve(void)
{
    if (!song.playing && arp_live.pending) {
        uint32_t f = motion_guard();
        arp_live.pending = ARP_STEP;
        arp_boundary(ARP_STEP);
        motion_unguard(f);
    }
    if (!song.playing || !arp_live.evolve || arp_live.pending || arp_live.ready || !arp_seq_ui.amount)
        return;
    unsigned rev = arp_live.revision;
    memcpy(arp_live.evolved_order,arp_live.order,sizeof arp_live.order);
    memcpy(arp_live.evolved,eu_from,sizeof eu_from);
    arp_seq_mutate(arp_live.evolved,arp_preview.len,arp_seq_ui.amount,&arp_seq_ui.seed);
    if (rev == arp_live.revision) arp_live.ready = 1;
}

static void arp_seq_poll(void)
{
    if (arp_seq_ui.open && (!arp_seq_mode() || !arp_preview.active || !arp_seq_valid()))
        arp_seq_close(0);
    arp_keys_page = arp_seq_mode() && arp_seq_page() && !pb.open && !layer_open() && !gn.visible &&
                    !project_transfer_busy && !(song.rec & (1u << song.sel)) && !drum_track(TSEL);
    arp_slots();
    if (arp_seq_ui.open) arp_prepare_evolve();
    if (!arp_keys_page && !arp_seq_ui.open)
        return;

    /* arp_add/remove have already routed panel, MIDI and sustain events,
     * excluding snapshot keys and controls. Copy only the held pitches under
     * the interrupt guard. Generation and transposition stay on the UI thread. */
    track_t *t = TSEL;
    uint8_t notes[sizeof t->held];
    uint32_t f = motion_guard();
    unsigned count = t->nheld;
    if (!t->p[P_AHOLD] && !t->arp_phys) count = 0;
    memcpy(notes,t->held,count);
    motion_unguard(f);
    if (count == arp_keys_count && !memcmp(notes,arp_input,count))
        return;

    int shift = count == 1 && arp_chord_count && t->p[P_AHOLD] && arp_seq_valid();
    memcpy(arp_input,notes,count);
    arp_keys_count = count;
    arp_live.audition = count != 0;
    if (!count) arp_live.started = 0;
    if (shift) {
        int root = arp_chord[0];
        for (unsigned i=1; i<arp_chord_count; i++)
            if (arp_chord[i] < root) root = arp_chord[i];
        int delta = (int)notes[0] - root;
        for (unsigned i=0; i<arp_chord_count; i++)
            arp_chord[i] = clamp(arp_chord[i]+delta,0,127);
        arp_copy_latest();
        for (unsigned i=0; i<arp_preview.len; i++)
            for (unsigned j=0; j<arp_live.work[i].n && j<4; j++)
                arp_live.work[i].note[j] = clamp(arp_live.work[i].note[j]+delta,0,127);
        arp_stage(ARP_STEP,0,arp_live.pending ? arp_live.next_div : arp_live.div);
        return;
    }
    memcpy(arp_chord,notes,count);
    arp_chord_count = count;
    if (count || arp_seq_ui.open)
        arp_seq_refresh();
}

static void arp_seq_build(int reroll, unsigned when)
{
    track_t *t = TSEL;
    uint32_t f;
    unsigned mode = arp_seq_mode();
    if (arp_seq_ui.open && !arp_preview.active)
        arp_seq_close(0);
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
    if (!arp_preview.active) {
        arp_preview.active = 2u;
        arp_live.left = arp_live.evolve;
        arp_live.audition = arp_keys_count != 0;
        seq_release(t);
        t->rat_left = 0;
    }
    motion_unguard(f);
    int reset = reroll || arp_preview.active == 2;
    if (reroll)
        arp_seq_ui.seed = (arp_seq_ui.seed + 0x9e3779b9u) | 1u;
    if (reset) {
        arp_live.pattern_seed = arp_seq_ui.seed;
        for (unsigned i=0; i<NSTEP; i++) arp_live.order[i]=i;
    }
    if (!arp_seq_generate(t, t->step, arp_live.work, mode, arp_live.pattern_seed)) {
        arp_seq_close(0);
        ui_message("ARP GENERATION FAILED");
        return;
    }
    if (!reset && arp_seq_ui.amount) {
        for (unsigned i=0; i<arp_preview.len; i++) {
            memcpy(arp_live.pitches[i],arp_live.work[i].note,4);
            arp_live.pitches[i][4]=arp_live.work[i].n;
        }
        for (unsigned i=0; i<arp_preview.len; i++) {
            const uint8_t *notes = arp_live.pitches[arp_live.order[i]];
            if (arp_live.work[i].n && notes[4]) {
                memcpy(arp_live.work[i].note,notes,4);
                arp_live.work[i].n=notes[4];
            }
        }
    }
    /* Publish once, after both stages, so playback never sees an intermediate pattern. */
    if (reroll && arp_seq_ui.amount)
        arp_seq_mutate(arp_live.work, arp_preview.len, arp_seq_ui.amount, &arp_seq_ui.seed);
    arp_stage(when,0,t->p[P_ARATE]);
}
static const uint8_t arp_settings[2][4] = {
    {P_COUNT, P_ARATE, P_AOCT, P_AGATE},
    {P_ASWING, P_APROB, P_AHOLD, P_AORDER}
};

static void arp_seq_knob(uint32_t k, int32_t s)
{
    unsigned row = arp_seq_ui.row;
    if (row == 3) {
        if (!k) {
            arp_step_knob(0,s);
            if (arp_seq_ui.open) arp_seq_ui.original = arp_seq_source_sig(TSEL);
            arp_seq_refresh();
        } else if (k == 1) {
            arp_live.evolve = s > 0 ? (arp_live.evolve ? clamp(arp_live.evolve*2,1,16) : 1) : arp_live.evolve/2;
            arp_live.ready = 0;
            arp_live.left = arp_live.evolve;
        } else if (k == 2) {
            int8_t *tr = &arp_live.transpose[song.sel];
            int next = clamp(*tr+s,-24,24);
            if (*tr != next) {
                *tr = next;
                arp_seq_build(1,ARP_STEP);
            }
        } else {
            arp_live.repeat = clamp((int)arp_live.repeat+s,0,100);
            arp_seq_refresh();
        }
        ui.force = 1;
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
            TSEL->p[P_AHOLD] = s > 0;
            motion_capture(TSEL, P_AHOLD, TSEL->p[P_AHOLD]);
            ui.force = 1;
            return;
        }
        track_t *t = TSEL;
        const param_desc_t *d = track_desc(t, id);
        int16_t old = t->p[id];
        int reroll = (id == P_AOCT || id == P_ARATE) && (!arp_seq_ui.open || arp_seq_valid());
        t->p[id] = (int16_t)param_turn(d, t->p[id], accel(EN_K1 + k, s, d->fmt == F_ENUM ? 0 : d->max - d->min));
        motion_capture(t, id, t->p[id]);
        ml_knob(t, id);
        if (id == P_AGATE) arp_live.gate = 0;
        if (id != P_AGATE && t->p[id] != old && (reroll || arp_seq_ui.open)) {
            if (arp_seq_ui.open)
                arp_seq_ui.original = arp_seq_source_sig(t);
            arp_seq_build(reroll,reroll ? ARP_BEAT : ARP_STEP);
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
        if (!arp_seq_mode()) {
            TSEL->p[P_AHOLD] = 1;
            motion_capture(TSEL, P_AHOLD, 1);
        }
        arp_seq_profile[song.sel] = mode > AM_CHORD ? (uint8_t)mode : 0;
        TSEL->p[P_AMODE] = mode <= AM_CHORD ? (int16_t)mode : AM_RND;
        motion_capture(TSEL, P_AMODE, TSEL->p[P_AMODE]);
        ml_knob(TSEL, P_AMODE);
        arp_seq_reroll();
    } else if (k == 1u) {
        arp_seq_reroll();
    } else if (k == 2u) {
        unsigned previous = arp_seq_ui.amount;
        arp_seq_ui.amount = (uint8_t)clamp((int32_t)arp_seq_ui.amount + s, 0, 100);
        arp_live.ready = 0;
        if (previous && !arp_seq_ui.amount && arp_seq_valid()) {
            /* Restore the original ordering without rerolling the seed. */
            for (unsigned i = 0; i < NSTEP; i++) arp_live.order[i] = i;
            arp_seq_refresh();
        }
        ui.force = 1;
    } else if (arp_seq_valid()) {
        arp_copy_latest();
        arp_seq_mutate(arp_live.work, arp_preview.len, arp_seq_ui.amount, &arp_seq_ui.seed);
        arp_stage(ARP_BAR,0,arp_live.pending ? arp_live.next_div : arp_live.div);
    } else {
        ui_message("CREATE PREVIEW FIRST");
    }
}
static const char *arp_seq_title(void) { return arp_seq_ui.open ? "ARP PREVIEW" : arp_seq_mode() ? "ARP LIVE" : "ARP OFF"; }
static uint32_t arp_seq_sig(void)
{
    return arp_live.revision * 7919u ^ arp_live.pending * 101u ^ arp_live.left * 509u ^ arp_keys_count ^
           (arp_live.started ? (arp_live.cursor+1u)*37u : 0u) ^ (ui.hot_t ? (ui.hot_col+1u)*65537u : 0) ^ arp_step_sig() ^ steps_sig(TSEL) ^ arp_seq_ui.seed ^
           (arp_seq_ui.amount << 8) ^ (arp_seq_mode() << 16) ^
           (arp_seq_ui.row << 24) ^ (arp_seq_ui.open << 28) ^
           ((uint32_t)TSEL->p[arp_seq_ui.open ? P_AGATE : P_SGATE] << 8) ^ (song.playing ? TSEL->seq_idx + 1u : 0u);
}
static void arp_seq_cards(void) {}
static void graph_arp_seq(const track_t *t, uint16_t c)
{
    static const char *const labels[2][4] = {
        {"MODE", "REROLL", "AMOUNT%", "MUTATE"},
        {"STEPS", "EVOLVE", "TRANSPOSE", "REPEAT%"}
    };
    uint32_t mode = arp_seq_mode();
    uint32_t a = arp_ui_trk();
    int32_t numbers[] = {(int32_t)arp_len(a), arp_live.evolve, arp_live.transpose[a], arp_live.repeat};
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
                if (k == 1 && !arp_live.evolve)
                    shown = "OFF";
                else
                    fmt_int(value, numbers[k]);
            } else {
                unsigned id = arp_settings[row - 1u][k];
                if (id == P_COUNT) {
                    label = "SPICE%";
                    fmt_int(value, arp_seq_spice);
                } else {
                    const param_desc_t *d = track_desc(t, id);
                    label = d->label;
                    param_format(d, t->p[id], value, &unit);
                }
            }
            panel_cell(k, y, row == arp_seq_ui.row, label, shown, 0);
        }
    }
    cv_blit(0, Y_LABEL);
    cv_begin(240, foot_y() - (Y_LABEL + 100u), 0);
    cv_rect(3, 0, 232, (int32_t)cv_h - 2, T_SURF);
    unsigned len = (unsigned)clamp(t->p[P_SLEN], 1, NSTEP);
    const step_t *steps = t->step;
    if (arp_seq_ui.open && arp_seq_valid()) {
        /* The audio clock may publish another phrase between the two drawing passes. */
        uint32_t f = motion_guard();
        memcpy(arp_live.work,eu_from,sizeof eu_from);
        motion_unguard(f);
        steps = arp_live.work;
    }
    uint8_t lanes[128] = {0};
    unsigned count = 0;
    for (unsigned i = 0; i < len; i++)
        for (unsigned j = 0; steps[i].time == ST_NOTE && j < steps[i].n && j < 4u; j++)
            lanes[steps[i].note[j] & 127u] = 1;
    for (unsigned note = 0; note < 128; note++)
        count += lanes[note];

    unsigned root = 128, mask = 0;
    for (unsigned note=0; note<128; note++) if (lanes[note]) {
        if (root == 128) root = note;
        mask |= 1u << ((note-root)%12);
    }
    if (root < 128) {
        char name[12];
        chord_name(name,root,mask);
        pg_text(7,12,name,T_TEXT);
    }
    if (arp_live.pending) {
        static const char *const queue[] = {"","NEXT STEP","NEXT BEAT","NEXT BAR"};
        pg_text(82,12,queue[arp_live.pending],UI_EFFECT_KNOBS[1]);
    }
    if (arp_live.evolve && arp_seq_ui.open) {
        char bars[12];
        fmt_int(bars,arp_live.left);
        pg_text(165,12,"EVOLVE",T_MID);
        pg_text(217,12,bars,T_TEXT);
    }
    int32_t bottom = (int32_t)cv_h - 9;
    int32_t spacing = clamp((bottom - 20) / (int32_t)(count > 1 ? count - 1u : 1u), 1, 13);
    int32_t height = clamp(spacing - 1, 2, 7);
    int32_t left = spacing >= 10 ? 25 : 8, span = 232 - left;
    int32_t range = (int32_t)(count ? count - 1u : 0) * spacing;
    range = clamp(range, 0, bottom - 20);
    int32_t base = (bottom + 20 + range) / 2;
    unsigned rank = 0;
    unsigned current = song.playing ? t->seq_idx : arp_live.started ? arp_live.cursor : NSTEP;
    if (current < len) {
        int32_t x = left + current * span / len;
        step_highlight(x+span/(2*len),15,bottom-10,T_RAISE);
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
    int32_t gate = t->p[steps == arp_live.work ? P_AGATE : P_SGATE];
    for (unsigned i = 0; i < len; i++) {
        const step_t *s = &steps[i];
        int32_t x = left + i * span / len;
        int32_t cell = (int32_t)(left + (i + 1u) * span / len) - x;
        int32_t width = 1 + (cell - 2) * gate / (s->probability == STEP_STACC ? 508 : 127);
        unsigned hits = step_ratchet(s);
        const step_t *src = &t->step[i];
        uint16_t color = i == current ? T_TEXT : hits>1 ? UI_EFFECT_KNOBS[2] :
                         s->flags & SF_ACCENT ? UI_EFFECT_KNOBS[1] : c;
        if (s->time == ST_NOTE && s->n) {
            for (unsigned j = 0; j < s->n && j < 4u; j++) {
                int y = lanes[s->note[j] & 127u] - height / 2;
                for (unsigned h=0; h<hits; h++) {
                    int px = x+h*cell/hits, w = clamp(width/(int)hits,1,cell);
                    if (!src->n && w>3 && height>3) cv_frame(px,y,w,height,color);
                    else cv_rect(px,y,w,height,color);
                }
                if (!j && src->n && cell>=8 && src->note[0]!=s->note[0]) {
                    int d = s->note[0]>src->note[0] ? -2 : 2;
                    cv_line(x+1,bottom+4,x+3,bottom+4+d,T_TEXT);
                    cv_line(x+3,bottom+4+d,x+5,bottom+4,T_TEXT);
                }
            }
        } else if (src->time==ST_NOTE && src->n && s->time==ST_REST) {
            cv_line(x,bottom+4,x+cell-2,bottom+1,UI_EFFECT_KNOBS[3]);
        } else if (s->time == ST_TIE) {
            cv_rect(x, bottom + 3, cell - 1, 1, c);
        } else {
            cv_pset(x, bottom + 3, T_DIM);
        }
    }
    cv_blit(0, Y_LABEL + 100u);
}
