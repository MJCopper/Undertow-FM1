/* SPDX-License-Identifier: GPL-3.0-only */
/* Context-specific handoff between the preset browser and the underlying view. */
/* Resolve the owner at dispatch time. PRESETS can open the browser in
 * this frame, after the modal input pass has already run. */
static void track_turn(int32_t steps)
{
    track_select((uint32_t)clamp((int32_t)song.sel + steps, 0, NTRK - 1));
}

static void algorithm_turn(int32_t steps)
{
    if (pb.open)
        pb_select(steps);
    else
        track_turn(steps);
}

static void tempo_turn(int32_t steps)
{
    song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + accel(EN_SELECT, steps, 200), GP[G_BPM].min, GP[G_BPM].max);
}

/* Own only the modal controls. Existing note input and transport still run. */
static int pb_input(uint32_t *pressed)
{
    if (!pb.open)
        return 0;
    uint32_t down = control_button_bit(B_OCTDN), up = control_button_bit(B_OCTUP);
    int32_t category = control_take(EN_SELECT), preset = control_take(EN_PRESET);
    int32_t algorithm = control_take(EN_ALGO);
    preset += control_take(EN_K1);
    int engine = control_take(EN_K2), mark = control_take(EN_K3), list = control_take(EN_K4);
    uint32_t buttons = *pressed;
    *pressed &= ~(down | up);
    uint32_t oct = oct_taps(buttons, 353);
    if ((buttons & ~(down | up)) || !pb_same_context() || (oct & 1u)) {
        pb_close(0);
        return 1;
    }
    if (pb.users != up_gen || !pb_still_audible()) {
        pb_close(0);
        pb_turn(0);
    }
    if (!pb.open)
        return 1;
    if (category || algorithm)
        pb_select(category + algorithm);
    if (preset)
        pb_turn(preset);
    if (engine || mark || list) pb_library(engine, mark, list);
    if (control_buttons() & (down | up))
        pb.at = fm1_ms;
    if ((oct & 2u) || (!pb.paused && fm1_ms - pb.at >= PB_IDLE_MS))
        pb_close(1);
    return 1;
}


static void control_page_turns(uint32_t lay, uint32_t glo, uint32_t kq, int32_t sel, uint8_t *home_long)
{
    /* #102: the knobs a layer took above are not read again here. The TIMER5 scan (10 kHz) counts detents while this
     * pass runs, so one landing after the layer's read went to the page as well: KNOB 1..4 edited the layer's control
     * and the page under it (HOME's sound, motion recorded), PRESETS could load a sound. They stay for the next pass */
    int32_t s;
    unsigned k;
    static uint32_t lock_ms;
    kq |= lay | pb.open;
    if (!lay && (s = control_take(EN_PRESET)) != 0) {
        if (shift_held() && !ui.home && cur_page()->fam == FAM_SAVE) {
            shift_mark();
            pb_turn(0);
            pb.paused = 1;
        } else if (shift_held() && sel_shift(s)) {             /* ((2.0) SHIFT + PRESETS on NOTES, FEEL: the selection, a */
            shift_mark();                               /* SHIFT combo) */
            *home_long = 0;
        } else {
            presets_turn(s);
        }
    }
    kq |= pb.open;
    if (!lay && (s = control_take(EN_ALGO)) != 0)
        algorithm_turn(s);
    if ((s = glo ? sel : control_take(EN_SELECT)) != 0) {   /* SELECT: the tempo with GLO held (or BPM LOCK OFF, Undertow's
                                                         * way); (Undertow phase 8, rule 3) else the pages */
        if (pb.open) { pb_select(s); s = 0; }
        int sheet = !lay && !ui.home && (cur_page()->editor || sheet_of(cur_page()->graph));   /* (Undertow U1) a sheet's rows: SELECT is their
                                                                        * only way, BPM LOCK or not */
        if (!s) {
            /* SELECT was consumed by the preset browser. */
        } else if (!BOARD_SMK37 && ui.home && !lay && !glo) {
            ui.home_scope = (uint8_t)clamp((int32_t)ui.home_scope + s, HOME_VIEW_TRACKS, HOME_VIEW_SCOPE);
            if (!ui_hints_off) ui_message(ui.home_scope ? "SCOPE" : "TRACKS");
            ui.force = 1;
        } else if (glo || (!lay && !(ui_prefs & PREF_BPM_LOCK) && !sheet)) {
            tempo_turn(s);
            ui.bpm_t = 40;                              /* the header's BPM lights up; no message over the header */
        } else if (lay) {
            ;                                           /* (another layer held: not the page under it) */
        } else if (!ui.home) {
            select_turn(s);
        } else {                                        /* MENU > BPM LOCK ON (#58), on HOME (no pages): only with GLO
                                                         * held (and on GLO > GLOBAL, GLO's G4 TAP); says so once a burst */
            if (!lock_ms || fm1_ms - lock_ms > 1000u)
                ui_way("BPM LOCKED", "GLO + SELECT: TEMPO");   /* ((Undertow U4) and how) */
            lock_ms = fm1_ms | 1u;
        }
    }
    for (k = 0; k < 4u && !kq; k++) {
        const page_t *pg = cur_page();
        int16_t *hv;
        uint64_t held;
        if ((s = control_take(EN_K1 + k)) == 0)
            continue;
        if (mom_down())                                 /* ((1.3) LFO + a knob, MOMENTARY or not: LFO's release opens no
                                                         * page) */
            ui.pg_down &= (uint16_t)~(control_button_bit(B_LFO));
        if ((held = lock_held()) != 0u) {               /* a step held on NOTES: KNOB k locks (parameter locks) */
            lock_turn(k, s, held);
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
            continue;
        }
        if (mom_down() && mom_turn(k, s)) {             /* ((1.3) MOMENTARY: LFO held; no automation, no undo) */
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
            continue;
        }
        if (ui.home || pg->scope == SC_STEP || pg->scope == SC_TRK || page_desc(pg, k, &hv) ||
            ((pg->graph == GR_USER || pg->graph == GR_BANK || pg->graph == GR_MOD) && k == 0u)
            || (pg->graph == GR_SLICES && k < 2u) || pg->graph == GR_SONG || sheet_of(pg->graph)) {   /* (not an empty
                                                         * column; (Undertow) SONG's four; a sheet's four) */
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
        if (ui.home) {
            int16_t *vp;
            const param_desc_t *d = home_param(k, &vp);
            *vp = (int16_t)param_turn(d, *vp, accel(EN_K1 + k, s, d->fmt == F_ENUM ? 0 : d->max - d->min));
            motion_capture(TSEL, (uint32_t)(vp - TSEL->p), *vp);
            ml_knob(TSEL, (uint32_t)(vp - TSEL->p));
        } else {
            edit_param(k, s);
        }
    }
}

/* A held layer gets its turns before page actions are considered. */
static unsigned control_layer_turns(uint32_t glo, int32_t ks[4], int32_t *sel)
{
    unsigned combo = 0;
    int32_t s;
    for (unsigned k = 0; k < 4u; k++)                        /* KNOB 1..4: the layer's (ui_layer.c layer_knob) */
        if ((ks[k] = control_take(EN_K1 + k)) != 0)
            combo = 1;
    if (ui.ly == LAYER_PERF) {                      /* (Undertow) PERFORM: SELECT the LAUNCH point, PRESETS the */
        int32_t ls = control_take(EN_SELECT), lp = control_take(EN_PRESET);   /* KEYS (ui_layer.c) */
        if (ls || lp) {
            combo = 1;
            perf_encoders(ls, lp);
        }
    } else {
        control_take(EN_PRESET);                       /* (a stray turn would load another sound) */
    }
    if ((s = control_take(EN_ALGO)) != 0 && (ui.ly == LAYER_PERF || ui.ly == LAYER_GLO)) {   /* (one read: #102) */
        track_turn(s);
        combo = 1;                                  /* (Undertow U1) PERFORM, GLO: ALGORITHM the track (its keys,
                                                     * GLO's four LEVELs follow; their OCT-: no one track's).
                                                     * The others drop it (OCT- puts back the layer's track) */
    }
    if (glo && (*sel = control_take(EN_SELECT)) != 0)   /* GLO + SELECT: the tempo, a combo (OCT- puts it back) */
        combo = 1;
    return combo;
}

/* An octave tap accepted by a dialog must not become an apply/cancel on
 * another screen after navigation. Zero leaves normal octave handling alone. */
static unsigned control_oct_context(void)
{
    if (ui.menu)
        return 256u + ui.menu;
    if (ui.confirm)
        return 272u + ui.confirm;
    if (name_on())
        return 320;
    if (fr.on)
        return 321;
    if (layer_set_open())
        return 336u + ui.ly;
    if (ui.ml.on)
        return 352;
    return act_cols() || arp_seq_page() ? 1u + ui.page : 0;
}

/* Dispatch ordinary button presses once their modal and layer owners have
 * claimed their shortcuts. Page buttons are armed on press, fired on release. */
static void control_page_buttons(uint32_t pressed, uint32_t lay, int rec_own, uint8_t *home_long)
{
    unsigned id, b;
    control_page_context(&ui.pg_down, ui.home ? NPAGES : ui.page, lay != 0);
    for (id = 0; id < FM1_NBTN; id++) {
        if (!((pressed >> id) & 1u))
            continue;
        b = panel_btn_of(id);
        switch (b) {
        case B_PLAY:
            if (shift_held() && !ui.home && cur_page()->graph == GR_SONG && !ui.menu && !ui.confirm && !name_on()) {
                shift_mark();                           /* ((2.5) SHIFT + PLAY on SONG: the song from the entry, */
                *home_long = 0;                          /* bank.c song_from) */
                song_from();
            } else
                play_press();
            break;
        case B_REC:                                     /* (Undertow U2) arms / disarms on the press, in a layer too; */
            if (!rec_own)                               /* SHIFT + REC: its layer, locked (above) */
                rec_tap();
            break;
        case B_SEQ:
        case B_SAVE:
        case B_FX:                                      /* the layers' buttons: ui_layer.c */
        case B_GLO:
        case B_SCL:
        case B_EDIT:
        case B_HOME:
            break;
        case B_OCTDN:
        case B_OCTUP: {
            uint32_t both = (control_button_bit(B_OCTDN)) | (control_button_bit(B_OCTUP));
            if (arp_seq_page())
                break;
            if (act_cols() || layer_set_open() || ui.ml.on)   /* action pages: enter / back (below); SET layers: OCT-;
                                                         * ((1.3) MIDI LEARN: below) */
                break;

            if (shift_held() && song.seq_mode && !ui.home &&   /* ((2.0) SHIFT + OCT- / OCT+ on NOTES, FEEL: COPY, */
                (step_page(cur_page()->graph) || cur_page()->graph == GR_FEEL)) {   /* PASTE (a SHIFT combo) */
                shift_mark();
                *home_long = 0;
                if (b == B_OCTDN)
                    sel_copy(TSEL);
                else
                    sel_paste(TSEL);
                break;
            }
            if (ui.undo_w) {                            /* (Undertow) the undo window: OCT- further back, OCT+ redo */
                undo_step(b == B_OCTUP);
                break;
            }
            if ((control_buttons() & both) == both)
                song.octave = 0;
            else
                song.octave += b == B_OCTDN ? (song.octave > -3 ? -1 : 0) : (song.octave < 3 ? 1 : 0);
            break;
        }
        default:                                        /* page buttons (GLO SCL ENV LFO EDIT ARP): when let go */
            if (!lay)                                   /* (with FX held: swallowed) */
                ui.pg_down |= (uint16_t)(1u << id);
            break;
        }
    }
    b = control_page_releases(&ui.pg_down);
    for (id = 0; b; id++, b >>= 1)
        if (b & 1u)
            page_tap(panel_btn_of(id));
}
