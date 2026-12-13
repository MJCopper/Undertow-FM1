/* SPDX-License-Identifier: GPL-3.0-only */
/* FM-1 host UI tests: exercise real input, transport and sound paths. */
#include "practice_fixture.h"
static void practice_test_edge(uint32_t k, int down)
{
    if (down)
        fm1_in.notes |= 1u << k;
    else
        fm1_in.notes &= ~(1u << k);
    keyboard_block();
}
static int test_practice(void)
{
    int bad = 0;
    uint32_t i, j, pos, v;
    step_t steps[NSTEP];
    int16_t saved[NELEM(trk[0].p)];
    ui_power_on();
    bad += check("practice: embedded factory scores pass CRC",
                 pr_crc(practice_bank_data + 16, PRACTICE_BANK_BYTES - 16u) == PRACTICE_BANK_CRC);
    {
        uint32_t bpm = song.g[G_BPM];
        ui_prefs &= (uint8_t)~PREF_BPM_LOCK;
        seq_start();
        press(B_HOME);
        bad += check("practice: first HOME tap cycles Tracks to Scope while playing", ui.home_scope == HOME_VIEW_SCOPE && song.playing);
        press(B_HOME);
        bad += check("practice: second HOME tap cycles Scope to Practice without starting a lesson", home_practice() && !practice.on && song.playing);
        press(B_HOME);
        bad += check("practice: third HOME tap cycles Practice back to Tracks", ui.home_scope == HOME_VIEW_TRACKS && song.playing);
        host_enc[panel.enc[EN_SELECT]] = panel.dir[EN_SELECT]; frame();
        bad += check("practice: HOME SELECT first opens scope without changing tempo", ui.home_scope == HOME_VIEW_SCOPE && song.g[G_BPM] == bpm && song.playing);
        host_enc[panel.enc[EN_SELECT]] = panel.dir[EN_SELECT]; frame();
        bad += check("practice: preview is reached without stopping playback", home_practice() && !practice.on && song.playing && oct_leds() == OCT_BREATH);
        host_enc[panel.enc[EN_SELECT]] = 100 * panel.dir[EN_SELECT]; frame();
        bad += check("practice: HOME view selection clamps at Practice", home_practice());
        int8_t octave = song.octave;
        press(B_OCTUP);
        bad += check("practice: OCT+ starts from HOME and stops playback without transposing", practice.on && !song.playing && song.octave == octave);
        press(B_HOME); frames(300);
        bad += check("practice: HOME returns to the launcher with playback stopped", home_practice() && !practice.on && !song.playing);
        press(B_OCTUP);
        bad += check("practice: returning to the launcher permits immediate restart", practice.on);
        press(B_HOME); frames(300);
        host_enc[panel.enc[EN_SELECT]] = -100 * panel.dir[EN_SELECT]; frame();
        bad += check("practice: HOME SELECT returns to Tracks", ui.home_scope == HOME_VIEW_TRACKS && !practice.on);
    }
    ui_power_on();
    fm1_in.notes = kb_prev = kb_boot_hold = kb_asleep = 0;
    /* A session configured to transform notes must still teach exact pitches. */
    trk[0].p[P_AMODE] = 1;
    trk[0].p[P_CHRD] = 1;
    trk[0].p[P_QUANT] = QN_WHITE;
    trk[0].p[P_TRANS] = 7;
    trk[0].p[P_AHOLD] = 1;
    trk[0].p[P_STRUM] = 100;
    trk[0].step[0].n = 1;
    trk[0].step[0].note[0] = 65;
    song.octave = 2;
    memcpy(steps, trk[0].step, sizeof steps);
    memcpy(saved, trk[0].p, sizeof saved);
    song.rec = 5;
    seq_start();
    ui.home_scope = HOME_VIEW_PRACTICE;
    ui.home = 1; ui.menu = 0;
    press(B_OCTUP);
    bad += check("practice: Home shortcut enters, stops transport and suspends recording",
                 practice.on && !song.playing && !seq_counting() && !song.rec && !ui.menu);
    bad += check("practice: session pattern and parameters preserved on entry",
                 !memcmp(steps, trk[0].step, sizeof steps) && !memcmp(saved, trk[0].p, sizeof saved));
    bad += check("practice: octave LEDs are inactive during the lesson", oct_leds() == 0u);
    scrn.idle = fm1_ms - 3600000u;
    ui_draw();
    bad += check("practice: screen stays awake while waiting for a note", scrn.st == SCR_ON && scrn.idle == fm1_ms);
    practice_test_edge(8, 1);                    /* C#4, wrong note sounds as itself */
    bad += check("practice: wrong pitch sounds without advancing", practice.next == 0 && kb_note[8] == 61);
    practice_test_edge(8, 0);
    practice_test_edge(7, 1);                    /* middle C */
    v = 0;
    for (i = 0; i < NVOICE; i++)
        if (trk[0].v[i].gate && trk[0].v[i].note == 60)
            v++;
    bad += check("practice: exact C4 bypasses scale, transpose, chord, arp and strum", practice.next == 1 && v == 1 && !trk[0].nheld);
    keyboard_block();
    bad += check("practice: holding a repeated note advances only once", practice.next == 1);
    practice_test_edge(7, 0);
    bad += check("practice: hold setting does not sustain released lesson keys", kb_note[7] == KB_SILENT);
    practice_test_edge(7, 1);
    practice_test_edge(7, 0);
    bad += check("practice: re-press advances the repeated note", practice.next == 2);
    {
        uint32_t br;
        /* Host KEYMAP is empty: install distinct LED positions for this check. */
        uint8_t original_positions[LED_NID];ui_leds();memcpy(original_positions,led_pos,sizeof led_pos);
        for(unsigned id=0;id<LED_NID;id++)led_pos[id]=(uint8_t)id;
        for(unsigned variant=0;variant<2;variant++) {
            settings_leds=variant?LEDS_DIM_LO:LEDS_DIM;ui_leds();int correct=1;
            for(unsigned key=0;key<27;key++) {
                unsigned q=led_pos[LED_KEY0+key];
                correct&=((fm1_led_dim[q>>3]>>(q&7u))&1u)!=0;
                correct&=((fm1_led[q>>3]>>(q&7u))&1u)==(key==14);
            }
            bad+=check("practice: all keys dim with only the target fully lit",correct);
        }
        memcpy(led_pos,original_positions,sizeof led_pos);
        settings_leds = LEDS_INV;
        bad += check("practice: target key map overrides scale and inversion", keys_own() && key_leds(&br) == (1u << 14));
    }
    press(B_EDIT);
    bad += check("practice: EDIT cycles from notation to Range", practice.options && !practice.option_page);
    host_enc[panel.enc[EN_K2]] = -panel.dir[EN_K2]; frame();
    uint16_t pending_last = practice.edit_last;
    press(B_EDIT);
    bad += check("practice: EDIT cycles Range to Reading and preserves pending changes", practice.options && practice.option_page == 1 && practice.edit_last == pending_last);
    host_enc[panel.enc[EN_K1]] = -panel.dir[EN_K1]; frame();
    press(B_EDIT);
    bad += check("practice: EDIT cycles Reading back to notation without applying or restarting", !practice.options && !practice_key_guide_off && practice.last_bar != pending_last && practice.next == 2);
    /* Reading preference is staged, explicitly applied, and independent of note matching. */
    press(B_EDIT);
    host_enc[panel.enc[EN_SELECT]] = panel.dir[EN_SELECT]; frame();
    host_enc[panel.enc[EN_K1]] = -panel.dir[EN_K1]; frame();
    bad += check("practice: reading options stage KEY GUIDE OFF", practice.option_page && practice.edit_guide_off && !practice_key_guide_off);
    press(B_OCTDN);
    bad += check("practice: cancelled reading options keep guidance and position", !practice_key_guide_off && practice.next == 2);
    press(B_EDIT);
    host_enc[panel.enc[EN_SELECT]] = panel.dir[EN_SELECT]; frame();
    host_enc[panel.enc[EN_K1]] = -panel.dir[EN_K1]; frame();
    press(B_OCTUP);
    {
        uint32_t br;
        bad += check("practice: applied KEY GUIDE OFF suppresses target LEDs", practice_key_guide_off && !key_leds(&br) && !br && !practice.next);
    }
    practice_test_edge(8, 1); practice_test_edge(8, 0);
    bad += check("practice: guide OFF still rejects a wrong pitch", !practice.next);
    practice_test_edge(7, 1); practice_test_edge(7, 0);
    bad += check("practice: guide OFF still accepts the correct pitch", practice.next == 1);
    press(B_EDIT);
    bad += check("practice: reopening options retains saved guide preference", practice.edit_guide_off);
    host_enc[panel.enc[EN_SELECT]] = panel.dir[EN_SELECT]; frame();
    host_enc[panel.enc[EN_K1]] = panel.dir[EN_K1]; frame();
    press(B_OCTUP);
    {
        uint32_t br;
        bad += check("practice: KEY GUIDE ON restores target LEDs", !practice_key_guide_off && key_leds(&br) == (1u << 7));
    }
    practice_test_edge(7, 1); practice_test_edge(7, 0);
    practice_test_edge(7, 1); practice_test_edge(7, 0);
    /* Song picker must not restart, change tempo, or accept lesson input until confirmed. */
    host_enc[panel.enc[EN_SELECT]] = panel.dir[EN_SELECT];
    frame();
    bad += check("practice: SELECT opens bounded song list", practice.pick && practice.choice == practice_picker_index(0) + 1 && practice.song == 0 && oct_leds() == (1u | OCT_BREATH));
    practice_test_edge(14, 1);
    practice_test_edge(14, 0);
    bad += check("practice: song browsing does not advance lesson", practice.next == 2);
    press(B_OCTDN);
    bad += check("practice: cancel preserves current lesson position", !practice.pick && practice.song == 0 && practice.next == 2);
    host_enc[panel.enc[EN_SELECT]] = 100 * panel.dir[EN_SELECT];
    frame();
    bad += check("practice: selection clamps at last song", practice.choice == NELEM(PRACTICE_SONGS) - 1);
    press(B_OCTUP);
    bad += check("practice: confirming selects and restarts song", !practice.pick && practice.song == practice_song_order[NELEM(PRACTICE_SONGS) - 1] && !practice.next);
    pos = practice.next;
    press(B_PLAY); press(B_REC);
    press(B_EDIT);
    bad += check("practice: EDIT opens range options", practice.options);
    press(B_OCTDN);
    host_enc[panel.enc[EN_ALGO]] = panel.dir[EN_ALGO];
    frame();
    bad += check("practice: transport, record, page and track controls cannot escape", practice.on && !song.playing && !song.rec && song.sel == 0 && practice.next == pos);
    midi_enqueue(0x09u | 0x90u << 8 | 67u << 16 | 100u << 24, 1);
    midi_enqueue(0x0Fu | 0xFBu << 8, 1);
    transport_req = 1;
    events_block(HALF_FRAMES);
    bad += check("practice: incoming MIDI cannot advance or sound a lesson note", practice.next == pos && kb_note[14] == KB_SILENT);
    seq_start();
    midi_clock_transport(0xFAu, fm1_ms);
    midi_clock_transport(0xFBu, fm1_ms);
    bad += check("practice: queued and direct transport starts are blocked", !song.playing && !transport_req);
    /* Preset changes release held notes without changing lesson position or steps. */
    v = practice_target() - 53u;
    practice_test_edge(v, 1);
    host_enc[panel.enc[EN_PRESET]] = panel.dir[EN_PRESET];
    frame();
    bad += check("practice: changing preset clears held notes and keeps progress", kb_note[v] == KB_SILENT && practice.next == pos + 1);
    practice_test_edge(v, 0);
    bad += check("practice: preset browsing preserves the session pattern", !memcmp(steps, trk[0].step, sizeof steps));

    for (j = 0; j < NELEM(PRACTICE_SONGS); j++) {
        const uint8_t *file = practice_file(j);
        int valid = file && pr_file_ok(file, pr_u32(file + 56));
        bad += check("practice: compact factory score validates", valid);
        practice.choice = (uint8_t)j;
        v = practice_pick_first();
        bad += check("practice: scrolling picker keeps selection in its four rows",
                     v <= j && j < v + 4u && v + 4u <= NELEM(PRACTICE_SONGS));
        practice_select(j);
        valid = 1;
        for (i = 0; i < practice_count(j); i++) {
            practice_note_t note = practice_note(j, i);
            if (note.pitch == PR_REST || (note.flags & PR_TIE_IN)) continue;
            valid &= practice.next == i;
            uint32_t k = note.pitch - 53u;
            practice_test_edge(k, 1);
            practice_test_edge(k, 0);
        }
        bad += check("practice: catalogue melody can be completed", valid && practice_target() == KB_SILENT && oct_leds() == OCT_BREATH);
        press(B_OCTUP);
        bad += check("practice: OCT+ restarts completed song", practice.next < practice_count(j) && practice_target() != KB_SILENT);
    }
    practice_sort_songs();
    int ordered = practice_song_count() == NELEM(PRACTICE_SONGS);
    uint64_t seen = 0;
    for (i = 0; i < practice_song_count(); i++) {
        uint32_t id = practice_song_order[i];
        ordered &= id < NELEM(PRACTICE_SONGS) && !(seen & (UINT64_C(1) << id));
        seen |= UINT64_C(1) << id;
        if (i) ordered &= practice_name_compare(practice_song_order[i-1], id) <= 0;
    }
    bad += check("practice: picker contains built-in songs exactly once in alphabetical order", ordered);
    {
        /* Audited against Open Hymnal's soprano melody, excluding tied continuations. */
        static const uint8_t melody[] = {
            62,67,71,67,71,69,67,64,62,62,67,71,67,71,69,74,
            71,74,71,74,71,67,62,64,67,67,64,62,62,67,71,67,71,69,67
        };
        uint32_t attack = 0, total = 0, holds = 0;
        int correct = 1;
        for (i = 0; i < practice_count(12); i++) {
            practice_note_t note = practice_note(12, i); const practice_note_t *n = &note; total += n->ticks;
            if (n->flags & PR_TIE_IN) { holds++; continue; }
            correct &= attack < 6 * NELEM(melody) && n->pitch == melody[attack % NELEM(melody)]; attack++;
        }
        bad += check("practice: Amazing Grace matches the full familiar melody and two held phrase endings",
                     correct && attack == 6 * NELEM(melody) && holds == 12 && total == 6u*16u*3u*PR_PPQN);
    }
    bad += check("practice: Hot Cross Buns uses its complete four-bar rhythm", practice_bars(2) == 4);
    bad += check("practice: Silent Night retains three complete verses and written breaths",
                 practice_bars(5) == 36 && practice_note(5, 4).pitch == PR_REST &&
                 practice_note(5, practice_count(5)-1).pitch == PR_REST);
    {
        static const uint16_t bars[] = {8,72,102,68,85,75,152,306,51,150};
        int complete = NELEM(PRACTICE_SONGS) == 36;
        for (i = 0; i < NELEM(bars); i++) complete &= practice_bars(10 + i) == bars[i];
        bad += check("practice: all ten additional complete forms retain their bars and pickups", complete);
    }
    bad += check("practice: both 1929 pop songs include their contrasting verses and complete refrains",
                 practice_bars(20) == 89 && practice_bars(21) == 48);
    bad += check("practice: Australian anthem includes both complete verses and second-verse marker",
                 practice_bars(34) == 42 && practice_count(34) == 140 &&
                 practice_bar(34, 21).section && practice_bar(34, 21).first == 70 &&
                 practice_note(34, 70).pitch == 62 && practice_note(34, 139).pitch == 67);
    bad += check("practice: Waltzing Matilda has four verses with choruses and verse markers",
                 practice_bars(35) == 64 && practice_count(35) == 364 &&
                 practice_bar(35, 48).section && practice_bar(35, 48).first == 273 &&
                 practice_note(35, 273).pitch == 64 && practice_note(35, 363).pitch == 60);
    /* Full forms, including pickups; do not silently regress to opening excerpts. */
    bad += check("practice: Jingle Bells has four verses and choruses (128 bars)", practice_bars(4) == 128);
    bad += check("practice: four Christmas caroling rounds", practice_bars(6) == 100);
    bad += check("practice: Ode to Joy includes its contrasting middle (16 bars)", practice_bars(3) == 16);
    bad += check("practice: Happy Birthday has all four phrases (pickup + 8 bars)",
                 practice_count(9) == 25 && practice_bars(9) == 9);
    {
        /* Full ballad exceeds an 8-bit bar index: test actual range navigation. */
        practice_select(17);
        practice.options = 1; practice.option_page = 0;
        practice.edit_first = 0; practice.edit_last = practice_bars(17) - 1;
        for (i = 0; i < 17; i++) { host_enc[panel.enc[EN_K4]] = panel.dir[EN_K4]; frame(); }
        bad += check("practice: section navigation reaches verse 18 beyond bar 255",
                     practice.edit_first == 289 && practice_bar(17, 289).section);
        practice.edit_loop = 1;
        press(B_OCTUP);
        uint32_t verse_start = practice.next;
        int loop_ok = verse_start == 17u * 73u;
        for (i = verse_start; i < practice_count(17); i++) {
            practice_note_t n = practice_note(17, i);
            if (n.pitch == PR_REST || (n.flags & PR_TIE_IN)) continue;
            loop_ok &= practice.next == i;
            practice_test_edge(n.pitch - 53u, 1); practice_test_edge(n.pitch - 53u, 0);
        }
        bad += check("practice: last verse range loops at the correct full-song event index",
                     loop_ok && practice.next == verse_start && practice.first_bar == 289 && practice.last_bar == 305);
    }
    bad += check("practice: complete synthetic notation validates", pr_file_ok(practice_score_fixture, sizeof practice_score_fixture));
    bad += check("practice: no external song IDs resolve", !practice_file(NELEM(PRACTICE_SONGS)));
    practice_select(0);
    practice_test_edge(7, 1);
    press(B_HOME);
    frames(300);
    bad += check("practice: HOME exits safely, stays stopped and restores record arming", !practice.on && home_practice() && !ui.menu && !song.playing && song.rec == 5);
    practice_test_edge(7, 0);
    bad += check("practice: original track settings survive the lesson", saved[P_AMODE] == trk[0].p[P_AMODE] && saved[P_CHRD] == trk[0].p[P_CHRD] &&
                 saved[P_QUANT] == trk[0].p[P_QUANT] && saved[P_TRANS] == trk[0].p[P_TRANS] &&
                 saved[P_AHOLD] == trk[0].p[P_AHOLD]);
    ui_power_on();
    return bad;
}
