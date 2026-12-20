/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <assert.h>

static void timeout_at(unsigned elapsed)
{
    fm1_ms = pb.at + elapsed - 16;
    frame();
}

int main(void)
{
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
    turn(EN_ALGO, 1);
    assert(!pb.open && song.sel == 1);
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
