/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <assert.h>

static void timeout_at(unsigned elapsed)
{
    fm1_ms = pb.at + elapsed - 16;
    frame();
}

static void footer_fits(void)
{
    ui_power_on();
    turn(EN_PRESET, 1);
    uint16_t last_row[240];
    memcpy(last_row, host_screen + 205 * 240, sizeof last_row);
    assert(text_w(&AF_S, "OCT+ LOAD    OCT- BACK") <= 147);
    cv_begin(240, 16, T_BG);
    cv_free_text(6, 0, &AF_S, "OCT+ LOAD    OCT- BACK", T_TEXT, T_BG, 147);
    for (unsigned y = 0; y < 16; y++)
        for (unsigned x = 0; x < 153; x++)
            assert(host_screen[(210 + y) * 240 + x] == cv_px[y * 240 + x]);
    assert(host_screen[217 * 240 + 160] == swap16(T_ACCENT));
    assert(host_screen[217 * 240 + 230] == swap16(T_ACCENT));
    timeout_at(1500);
    assert(pb.open);
    assert(host_screen[217 * 240 + 160] == swap16(T_ACCENT));
    assert(host_screen[217 * 240 + 230] == swap16(T_SURF));
    assert(!memcmp(last_row, host_screen + 205 * 240, sizeof last_row));
    unsigned hints=0;
    for (unsigned y = 226; y < 238; y++)
        for (unsigned x=0;x<240;x++) hints += host_screen[y*240+x]!=swap16(T_BG);
    assert(hints);
    for (unsigned y = 239; y < 240; y++)
        for (unsigned x = 0; x < 240; x++)
            assert(host_screen[y * 240 + x] == swap16(T_BG));
    press(B_OCTDN);
}

static void category_positions(void)
{
    ui_power_on();
    turn(EN_PRESET, 1);
    unsigned initial = pb.category;
    turn(EN_SELECT, -20);
    assert(pb.category == PC_ALL);
    turn(EN_PRESET, 3);
    unsigned all_row = pb.row[PC_ALL];
    pb_ref_t all_ref;
    pb_rows(all_row, &all_ref, 1);

    int category_steps = 1;
    turn(EN_SELECT, 1);
    if (pb.category == initial) {
        turn(EN_SELECT, 1);
        category_steps++;
    }
    unsigned category = pb.category;
    assert(category != initial && pb.count[category] > 4);
    turn(EN_PRESET, 3);
    unsigned category_row = pb.row[category];
    pb_ref_t category_ref;
    pb_rows(category_row, &category_ref, 1);

    turn(EN_SELECT, -category_steps);
    assert(pb.category == PC_ALL && pb.row[PC_ALL] == all_row);
    assert(pb_original.ref.engine == all_ref.engine && pb_original.ref.slot == all_ref.slot);
    turn(EN_SELECT, category_steps);
    assert(pb.category == category && pb.row[category] == category_row);
    assert(pb_original.ref.engine == category_ref.engine && pb_original.ref.slot == category_ref.slot);

    press(B_OCTDN);
    assert(!pb.open);
    turn(EN_PRESET, 1);
    turn(EN_SELECT, -20);
    turn(EN_SELECT, category_steps);
    assert(pb.category == category && pb.row[category] == 0);
    press(B_OCTDN);
}

static void explicit_category_keeps_legacy_filter(void)
{
    const unsigned slot = 6;
    ui_power_on();
    assert(!strcmp(ENGINES[ENGI_FMINI]->presets[slot].name, "CS-80 BRASS"));
    assert(preset_category(&ENGINES[ENGI_FMINI]->presets[slot]) == PC_WIND);
    ui_ptag = PT_LEAD;
    assert(preset_in_list(ENGI_FMINI, slot));
    ui_ptag = PT_BASS;
    assert(!preset_in_list(ENGI_FMINI, slot));
}

static void simultaneous_browser_open(int performance)
{
    ui_power_on();
    if (performance) {
        gen_enter();
        gn.visible = 1;
    }
    host_enc[panel.enc[EN_PRESET]] += panel.dir[EN_PRESET];
    host_enc[panel.enc[EN_ALGO]] -= 20 * panel.dir[EN_ALGO];
    frame();
    assert(pb.open && song.sel == 0 && pb.track == 0 && pb.category == PC_ALL);
    press(B_OCTDN);
    turn(EN_ALGO, 1);
    assert(!pb.open && song.sel == 1);
}

static void browser_octave_gestures(void)
{
    ui_power_on();
    unsigned octave = song.octave;
    int preset = TSEL->preset;
    turn(EN_PRESET, 1);
    for (unsigned order = 0; order < 2; order++) {
        unsigned first = order ? B_OCTUP : B_OCTDN;
        unsigned second = order ? B_OCTDN : B_OCTUP;
        btn_down(first); frame();
        assert(pb.open);
        btn_down(second); frame();
        btn_up(first); frame();
        btn_up(second); frame();
        assert(pb.open && song.octave == octave);
    }
    btn_down(B_OCTDN); frame();
    timeout_at(PB_IDLE_MS);
    assert(pb.open);
    btn_up(B_OCTDN); frame();
    assert(!pb.open && TSEL->preset == preset && song.octave == octave);

    turn(EN_PRESET, 1);
    btn_down(B_OCTUP); frame();
    assert(pb.open);
    press(B_HOME);
    assert(!pb.open && TSEL->preset == preset);
    btn_up(B_OCTUP); frame();
    assert(song.octave == octave);
}

static void tempo_and_track_routing(void)
{
    ui_power_on();
    ui_prefs &= ~PREF_BPM_LOCK;
    int bpm = song.g[G_BPM];
    btn_down(B_FX); frames(800);
    assert(layer_held());
    turn(EN_SELECT, 1);
    assert(song.g[G_BPM] == bpm);
    btn_up(B_FX); frame();

    btn_down(B_GLO); frames(800);
    turn(EN_SELECT, 1);
    assert(song.g[G_BPM] != bpm);
    btn_up(B_GLO); frame();

    turn(EN_ALGO, 3);
    assert(song.sel == 3);
    turn(EN_ALGO, 20);
    assert(song.sel == NTRK - 1);
    turn(EN_ALGO, -3);
    assert(song.sel == NTRK - 4);
    turn(EN_ALGO, -20);
    assert(song.sel == 0);
}

static void routing_ownership(void)
{
    ui_power_on();
    unsigned encoder = panel.enc[EN_ALGO];
    (void)control_begin();
    assert(control_take(EN_ALGO) == 0);
    host_enc[encoder] += panel.dir[EN_ALGO];
    assert(control_take(EN_ALGO) == 0);
    control_end();
    (void)control_begin();
    assert(control_take(EN_ALGO) == 1);
    control_end();

    uint16_t pending = 0;
    unsigned page = control_button_bit(B_ENV);
    control_page_context(&pending, 1, 0);
    pending = (uint16_t)page;
    control_page_context(&pending, 2, 0);
    assert(!control_page_releases(&pending));
    pending = (uint16_t)page;
    control_page_context(&pending, 2, 1);
    assert(!control_page_releases(&pending));

    fm1_in.buttons |= page;
    control_suspend_buttons();
    (void)control_begin();
    assert(!control_button_held(B_ENV));
    control_end();
    fm1_in.buttons &= ~page;
    (void)control_begin();
    control_end();
    fm1_in.buttons |= page;
    (void)control_begin();
    assert(control_button_held(B_ENV));
    control_end();
    fm1_in.buttons &= ~page;

    unsigned oct = 1u << panel.btn[B_OCTUP];
    fm1_in.buttons |= oct;
    assert(!oct_taps(oct, 1));
    fm1_in.buttons &= ~oct;
    assert(!oct_taps(0, 2));
    fm1_in.buttons |= oct;
    assert(!oct_taps(oct, 2));
    fm1_in.buttons &= ~oct;
    assert(oct_taps(0, 2) == 2);
}

static void button_navigation_ownership(void)
{
    ui_power_on();
    btn_down(B_SAVE); frame();
    go_page(GR_ARPSEQ); frame();
    btn_up(B_SAVE); frame();
    assert(!ui.home && cur_page()->graph == GR_ARPSEQ);

    ui_power_on();
    btn_down(B_FX); frame();
    go_page(GR_ARPSEQ); frame();
    btn_up(B_FX); frame();
    assert(!ui.home && cur_page()->graph == GR_ARPSEQ);

    ui_power_on();
    btn_down(B_SAVE); frame();
    ui.confirm = CF_NEW_PROJ; frame();
    ui.confirm = 0; frame();
    btn_up(B_SAVE); frame();
    assert(ui.home);
}

int main(void)
{
    routing_ownership();
    button_navigation_ownership();
    browser_octave_gestures();
    tempo_and_track_routing();
    simultaneous_browser_open(0);
    simultaneous_browser_open(1);
    const unsigned arp_pages[] = {GR_ARPSEQ};
    for (unsigned i = 0; i < sizeof arp_pages / sizeof arp_pages[0]; i++) {
        ui_power_on();
        go_page(arp_pages[i]);
        frame();
        unsigned step = arp_ui_step, mode = arp_seq_mode();
        turn(EN_PRESET, 1);
        assert(pb.open && arp_ui_step == step && arp_seq_mode() == mode && !arp_seq_ui.open);
        press(B_OCTDN);
        assert(!pb.open && cur_page()->graph == arp_pages[i]);
    }

    footer_fits();
    category_positions();
    explicit_category_keeps_legacy_filter();
    ui_power_on();
    my_steps(TSEL);
    track_t before = *TSEL;
    int octave = song.octave;
    turn(EN_PRESET, 1);
    assert(pb.open && pb.count[PC_ALL] > 400);
    assert(!pb.count[PC_USER] && !pb.count[PC_FAVORITE]);
    assert(memcmp(before.p, TSEL->p, sizeof before.p));
    assert(!undo_n && !memcmp(before.step, TSEL->step, sizeof before.step));
    unsigned total = 0;
    for (unsigned i = PC_BASS; i < PC_FAVORITE; i++)
        total += pb.count[i];
    assert(total == pb.count[PC_ALL]);
    timeout_at(2999);
    assert(pb.open && pb_original.active && !undo_n);
    turn(EN_SELECT, 1);
    timeout_at(2999);
    assert(pb.open && pb_original.active && !undo_n);
    pb_ref_t picked;
    pb_rows(pb.row[pb.category], &picked, 1);
    timeout_at(3000);
    assert(!pb.open && TSEL->preset == picked.slot && TSEL->eng_req == picked.engine);
    assert(!memcmp(TSEL->step, before.step, sizeof before.step));
    assert(undo_n == 1 && undo.preset == before.preset);

    track_t committed = *TSEL;
    turn(EN_PRESET, 1);
    assert(memcmp(TSEL->p, committed.p, sizeof committed.p));
    press(B_OCTDN);
    assert(!memcmp(TSEL->p, committed.p, sizeof committed.p));
    assert(!pb.open && song.octave == octave && TSEL->preset == picked.slot);
    turn(EN_PRESET, -1);
    pb_rows(pb.row[pb.category], &picked, 1);
    press(B_OCTUP);
    assert(!pb.open && song.octave == octave && TSEL->preset == picked.slot);

    turn(EN_PRESET, 1);
    turn(EN_ALGO, -20);
    assert(pb.open && song.sel == 0 && pb.category == PC_ALL);
    esnd_revision[0]++;
    frame();
    assert(pb.open && song.sel == 0 && pb.track == 0);
    turn(EN_ALGO, -20);
    timeout_at(2999);
    turn(EN_ALGO, 1);
    assert(pb.open && song.sel == 0 && pb.category != PC_ALL);
    turn(EN_SELECT, -1);
    assert(pb.open && song.sel == 0 && pb.category == PC_ALL);
    press(B_OCTDN);
    turn(EN_ALGO, 1);
    assert(!pb.open && song.sel == 1);
    track_select(0);
    track_select(NTRK - 1);
    turn(EN_PRESET, 1);
    pb_iter_t it = {0};
    pb_ref_t ref;
    while (pb_next(&it, &ref))
        assert(eng_allowed(song.sel, ref.engine == NENGINES ? up_engine(ref.slot) : ref.engine));
    press(B_OCTDN);

    track_select(0);
    apply_preset_to(TSEL, 0);
    unsigned inherited = preset_category(&ENGINES[TSEL->eng_req]->presets[TSEL->preset]);
    up_store(0, "BROWSER");
    assert(up_used(0) && inherited && up_category(0) == inherited);
    favorite_set(NENGINES, 0, 1);
    turn(EN_PRESET, 1);
    assert(pb.category == PC_USER && pb.count[PC_USER] && pb.count[PC_FAVORITE]);
    assert(pb_matches((pb_ref_t){NENGINES, 0}, inherited));
    turn(EN_SELECT, -1);
    assert(pb.category == PC_FAVORITE);
    pb_rows(pb.row[pb.category], &picked, 1);
    assert(picked.engine == NENGINES && picked.slot == 0);
    press(B_OCTDN);

    gen_enter();
    gn.visible = 1;
    song.playing = 1;
    int bpm = song.g[G_BPM];
    turn(EN_PRESET, 1);
    turn(EN_SELECT, 1);
    assert(pb.open && gn.visible && song.playing && song.g[G_BPM] == bpm);
    turn(EN_ALGO, -20);
    assert(pb.open && song.sel == 0 && pb.category == PC_ALL);
    turn(EN_ALGO, 1);
    assert(pb.open && gn.visible && song.playing && song.sel == 0 &&
           pb.category != PC_ALL && song.g[G_BPM] == bpm);
    unsigned key = 0;
    while (kb_map(TSEL, key) == KB_SILENT && key < 26) key++;
    assert(kb_map(TSEL, key) < 128);
    gen_silent_keys = 0;
    fm1_in.notes = 1u << key;
    keyboard_block();
    assert(kb_audition & (1u << key));
    press(B_OCTUP);
    assert(!pb.open && gn.visible && song.playing && (kb_audition & (1u << key)));
    fm1_in.notes = 0;
    keyboard_block();
    assert(!kb_audition);
    turn(EN_SELECT, 1);
    assert(song.g[G_BPM] != bpm);
    turn(EN_PRESET, 1);
    int16_t original = pb_original.values[P_E0];
    project_t project;
    project_capture(&project);
    assert(!pb.open && project.t[song.sel].p[P_E0] == original);
    puts("Preset browser: audible audition, confirmation, undo, cancellation, and project isolation passed");
    return 0;
}
