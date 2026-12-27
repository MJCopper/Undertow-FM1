/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

/* Mute voice allocation so both paths see the same ARP RNG stream. */
static int live_events_match(track_t *t, const step_t *source, step_t *output)
{
    unsigned ok = 1;
    t->p[P_SLEN] = 64;
    t->p[P_MUTE] = 1;
    t->p[P_AOCT] = 2;
    t->p[P_APROB] = 83;
    t->nheld = 3;
    t->held[0] = 67; t->held[1] = 60; t->held[2] = 64;
    memset(held_key[0], 0, sizeof held_key[0]);
    arp_pat[0].len = 3;
    arp_pat[0].st[0] = AS_ON;
    arp_pat[0].st[1] = AS_OFF;
    arp_pat[0].st[2] = AS_STACC;
    arp_pat[0].tr[0] = -5;
    arp_pat[0].tr[2] = 12;
    for (unsigned order = 0; order < 2; order++) {
        t->p[P_AORDER] = (int16_t)order;
        for (unsigned mode = AM_UP; mode <= AM_CHORD; mode++) {
            uint32_t seed = 0x1234567u;
            t->p[P_AMODE] = (int16_t)mode;
            arp_silence(t);
            t->arp_idx = UINT32_MAX;
            t->arp_walk = arp_spos[0] = 0;
            rng_state = seed;
            ok &= arp_seq_generate(t, source, output, mode, seed) && rng_state == seed;
            for (unsigned i = 0; i < 64; i++) {
                unsigned n = 0;
                uint8_t heard[4];
                arp_fire(t, 128);
                if (t->arp_note) heard[n++] = t->arp_note - 1u;
                for (unsigned k = 0; k < 3; k++)
                    if (t->arp_ch[k]) heard[n++] = t->arp_ch[k] - 1u;
                ok &= n == output[i].n && !memcmp(heard, output[i].note, n);
                if (n && i % 3u == 2u)
                    ok &= t->arp_off == (128u * t->p[P_AGATE] / 128u) / 4u + 1u;
            }
        }
    }
    return ok;
}

int main(void)
{
    step_t source[NSTEP], a[NSTEP], b[NSTEP], before[NSTEP];
    track_t *t;
    uint32_t i, mode, seed, ok;
    int bad = 0;
    ui_power_on();
    t = &trk[0];
    t->p[P_SLEN] = 16;
    t->p[P_AOCT] = 1;
    t->p[P_AORDER] = 0;
    t->p[P_APROB] = 127;
    for (i = 0; i < NSTEP; i++) {
        step_clear(&source[i]);
        source[i].probability = 33;
    }
    source[0].time = source[1].time = source[2].time = ST_NOTE;
    source[0].n = source[1].n = source[2].n = 1;
    source[0].note[0] = 67;
    source[1].note[0] = 60;
    source[2].note[0] = 64;
    memcpy(before, source, sizeof source);
    bad += check("ARP writer makes an ascending pattern without changing its source",
                 arp_seq_generate(t, source, a, AM_UP, 1) &&
                 a[0].note[0] == 60 && a[1].note[0] == 64 && a[2].note[0] == 67 &&
                 !memcmp(source, before, sizeof source));
    /* A fifth above an octave must not precede the next octave's root. */
    memcpy(b, source, sizeof b);
    b[0].note[0] = 79;
    b[2].note[0] = 72;
    t->p[P_AOCT] = 2;
    static const uint8_t ascending[] = {60,72,79,84,91};
    ok = arp_seq_generate(t, b, a, AM_UP, 123);
    for (i = 0; i < 16; i++)
        ok &= a[i].note[0] == ascending[i % NELEM(ascending)];
    bad += check("UP merges overlapping octave spans without jumps or duplicate roots",ok);
    t->p[P_AOCT] = 1;
    t->p[P_ARATE] = 1;
    bad += check("ARP 1/8 writes successive events independent of track DIV",
                 arp_seq_generate(t, source, b, AM_UP, 1) &&
                 b[0].n == 1 && b[0].note[0] == 60 && b[1].note[0] == 64 &&
                 b[2].n == 1 && b[2].note[0] == 67);
    t->p[P_ARATE] = 2;
    t->p[P_AORDER] = 1;
    bad += check("ARP writer honors the original order of first appearance",
                 arp_seq_generate(t, source, a, AM_ORD, 1) &&
                 a[0].note[0] == 67 && a[1].note[0] == 60 && a[2].note[0] == 64);
    t->p[P_AORDER] = 0;
    t->p[P_TRANS] = 12;
    t->p[P_QUANT] = QN_OFF;
    source[0].flags = SF_FLAM | SF_SLIDE | SF_RATCH;
    source[0].cond = TC_FILL;
    source[0].probability = 101;
    source[0].nudge = -9;
    ok = arp_seq_generate(t, source, a, AM_UP, 1) && a[0].note[0] == 60 &&
         step_chance(&a[0]) == 100 && !a[0].cond && !a[0].nudge && !a[0].flags;
    ok &= arp_seq_generate(t, a, b, AM_UP, 1) && b[0].note[0] == 60;
    t->p[P_QUANT] = QN_SEQT;
    ok &= arp_seq_generate(t, source, a, AM_UP, 1) && a[0].note[0] == 60;
    memcpy(t->step, a, sizeof a);
    seq_fire(t, 0, div_samples(2), 0);
    ok &= t->seq_n == 1 && t->seq_notes[0] == scale_snap(t, 72);
    seq_release(t);
    bad += check("write preserves stored pitches and SEQ+T transposes once at playback", ok);
    t->p[P_QUANT] = QN_OFF;
    t->p[P_TRANS] = -12;
    t->p[P_AOCT] = 3;
    for (i = 0; i < NSTEP; i++)
        step_clear(&b[i]);
    b[0].time = ST_NOTE;
    b[0].n = 1;
    b[0].note[0] = (uint8_t)kb_pitch(t, 26, 3);
    bad += check("a recorded high key retains the live ARP's octave run",
                 arp_seq_generate(t, b, a, AM_UP, 1) &&
                 a[0].note[0] == 103 && a[1].note[0] == 115 && a[2].note[0] == 127);
    t->p[P_AOCT] = 1;
    source[0] = before[0];
    t->p[P_TRANS] = t->p[P_QUANT] = 0;
    arp_pat[0].len = 2;
    arp_pat[0].st[1] = AS_OFF;
    arp_pat[0].tr[0] = 12;
    bad += check("ARP STEP rests and transposes are written",
                 arp_seq_generate(t, source, a, AM_UP, 1) &&
                 a[0].note[0] == 72 && a[1].time == ST_REST && a[2].note[0] == 79);
    arp_pat[0].st[1] = AS_ON;
    arp_pat[0].tr[0] = 0;
    source[5].hit = source[5].acc = 2;
    source[5].time = ST_NOTE;
    bad += check("preview excludes original lane hits and accents",
                 arp_seq_generate(t, source, a, AM_UP, 1) &&
                 !a[5].hit && !a[5].acc && a[5].time == ST_NOTE);
    source[5].hit = source[5].acc = 0;
    source[5].time = ST_REST;
    for (i = 0; i < NSTEP; i++)
        step_clear(&b[i]);
    b[0].time = ST_NOTE;
    b[0].hit = b[0].acc = 1u << 3;
    bad += check("a lane-only melodic pattern uses its hit pitch without doubling the hit",
                 arp_seq_generate(t, b, a, AM_UP, 1) &&
                 !a[0].hit && !a[0].acc && a[0].n == 1 && a[0].note[0] == DRUM_LANE_NOTE[3] &&
                 a[1].n == 1 && a[1].note[0] == DRUM_LANE_NOTE[3]);
    for (mode = AM_CHORD + 1u, ok = 1; mode <= AM_CHORD + 9u; mode++) {
        ok &= arp_seq_generate(t, source, a, mode, 42);
        ok &= arp_seq_generate(t, source, b, mode, 42);
        ok &= !memcmp(a, b, sizeof a);
        for (i = 0; i < NSTEP; i++)
            ok &= a[i].n <= 4u && step_chance(&a[i]) == (i < 16u ? 100u : 33u);
        for (i = 0; i < 16u; i++)
            if (a[i].time == ST_TIE)
                ok &= i && (a[i - 1u].time == ST_TIE ||
                            (a[i - 1u].time == ST_NOTE && a[i - 1u].n));
    }
    bad += check("nine profiles are repeatable and keep steps outside the active range", ok);
    {
        uint32_t triggers[9] = {0}, chords[9] = {0}, tails[9] = {0}, p, r;
        t->p[P_SLEN] = 64;
        for (p = 0; p < 9u; p++)
            for (r = 1; r <= 32u; r++) {
                arp_seq_generate(t, source, a, AM_CHORD + 1u + p, r * 1337u);
                for (i = 0; i < 64u; i++) {
                    triggers[p] += a[i].time == ST_NOTE && a[i].n != 0u;
                    chords[p] += a[i].time == ST_NOTE && a[i].n > 1u;
                    tails[p] += a[i].time == ST_TIE;
                }
            }
        bad += check("profile densities, chords and long tails follow their descriptions",
                     triggers[0] == 32u * 64u && triggers[0] > triggers[1] && triggers[1] > triggers[2] &&
                     chords[5] < chords[6] && chords[6] * 2u > triggers[6] &&
                     chords[7] * 2u > triggers[7] && tails[8] > tails[7]);
        t->p[P_SLEN] = 16;
    }
    arp_seq_generate(t, source, a, AM_CHORD + 1u, 42);
    memcpy(b, a, sizeof a);
    seed = 123;
    arp_seq_mutate(a, 16, 0, &seed);
    bad += check("zero mutation leaves the preview unchanged", !memcmp(a, b, sizeof a));
    arp_seq_mutate(a, 16, 100, &seed);
    for (i = 0, ok = 1; i < NSTEP; i++)
        ok &= a[i].time == b[i].time && a[i].probability == b[i].probability;
    bad += check("mutation retains timing and step metadata", ok);
    for (i = 0; i < 8u; i++) {
        step_clear(&a[i]);
        a[i].time = ST_NOTE;
        a[i].n = 1;
        a[i].note[0] = (uint8_t)(60u + i);
    }
    memcpy(b, a, sizeof a);
    arp_seq_mutate(a, 8, 50, &seed);
    for (i = 0, ok = 0; i < 8u; i++)
        ok += a[i].note[0] != b[i].note[0];
    bad += check("50 percent mutation shuffles four of eight unique positions", ok == 4u);
    for (mode = 1u, ok = 1; mode <= 64u; mode = mode == 1u ? 16u : mode == 16u ? 17u : 64u + 1u) {
        t->p[P_SLEN] = (int16_t)mode;
        ok &= arp_seq_generate(t, source, a, AM_UP8, 987);
        for (i = mode; i < NSTEP; i++)
            ok &= !memcmp(&a[i], &source[i], sizeof a[i]);
    }
    t->p[P_SLEN] = 64;
    ok &= arp_seq_generate(t, source, a, AM_UP8, 987);
    bad += check("pattern length boundaries preserve steps outside the pattern", ok);
    bad += check("all writer modes match live ARP events with both orders, octaves, chance and ARP STEP",
                 live_events_match(t, source, a));
    t->p[P_APROB] = 127;
    arp_pat[0].len = 1;
    arp_pat[0].st[0] = AS_ON;
    arp_pat[0].tr[0] = 0;
    for (i = 0; i < NSTEP; i++)
        step_clear(&source[i]);
    t->p[P_SLEN] = 16;
    bad += check("an empty pattern gets a scale-aware seed",
                 arp_seq_generate(t, source, a, AM_UP, 11) && a[0].n &&
                 scale_snap(t, a[0].note[0]) == a[0].note[0]);
    bad += check("empty UP keeps its scale chord across seeds",
                 arp_seq_generate(t, source, b, AM_UP, 98765) && !memcmp(a,b,sizeof a));
    t->eng_req = ENGI_DRUM;
    memcpy(a, source, sizeof a);
    bad += check("drum tracks cannot be generated",
                 !arp_seq_generate(t, source, a, AM_UP, 1) && !memcmp(a, source, sizeof a));
    ui_power_on();
    t = &trk[0];
    t->p[P_SLEN] = 4;
    t->p[P_AOCT] = 1;
    t->p[P_APROB] = 127;
    for (i = 0; i < NSTEP; i++)
        step_clear(&t->step[i]);
    t->step[0].time = t->step[1].time = ST_NOTE;
    t->step[0].n = t->step[1].n = 1;
    t->step[0].note[0] = 67;
    t->step[1].note[0] = 60;
    memcpy(source, t->step, sizeof source);
    motion_set_lock(t, 3, P_REV, 50);
    for (i = 0; i < NPAGES && PAGES[i].graph != GR_ARPSEQ; i++)
        ;
    ui.home = 0;
    ui.page = (uint8_t)i;
    t->p[P_AMODE] = AM_UP;
    arp_seq_ui.seed = 123;
    int16_t original_gate = t->p[P_SGATE];
    t->p[P_AGATE] = 24;
    arp_seq_refresh();
    bad += check("preview is selected for playback without modifying the pattern",
                 arp_seq_valid() && arp_preview_steps(t) == eu_from && eu_from[0].note[0] == 60 &&
                 !memcmp(source, t->step, sizeof source));
    t->seq_idx = 0;
    seq_fire(t, 0, div_samples(2), 0);
    bad += check("sequencer fires the preview note rather than the original",
                 t->seq_n && t->seq_notes[0] == 60);
    uint32_t short_gate = t->seq_off;
    t->p[P_AGATE] = 100;
    seq_fire(t, 0, div_samples(2), 0);
    bad += check("ARP GATE changes the running preview while keeping the original sequence gate",
                 t->seq_off > short_gate && t->p[P_SGATE] == original_gate);
    seq_release(t);
    gn.on = gn.running = 1;
    seq_fire(t, 0, div_samples(2), 0);
    bad += check("performance processing receives the preview rather than the original",
                 t->seq_n && t->seq_notes[0] == 60);
    seq_release(t);
    gn.on = gn.running = 0;
    t->seq_idx = 3;
    launch_q[0] = (launch_t){.armed=1, .adv=1, .mode=LAUNCH_LOOP};
    bad += check("automatic chain advances stay queued while auditioning ARP",
                 !launch_ahead(t,4) && !launch_step(t,4,div_samples(2)) &&
                 launch_q[0].armed && arp_seq_valid() && !memcmp(source,t->step,sizeof source));
    launch_q[0].adv = 0;
    bad += check("manual launches still override ARP",launch_due(t,4,div_samples(2)));
    launch_q[0].adv = 1;
    arp_seq_close(0);
    bad += check("queued chain resumes after closing ARP",launch_ahead(t,4) && launch_due(t,4,div_samples(2)));
    memset(launch_q,0,sizeof launch_q);
    t->seq_idx = 0;
    bad += check("cancelling preview retains the original pattern",
                 !arp_preview.active && !memcmp(source, t->step, sizeof source));
    arp_seq_refresh();
    memcpy(a, eu_from, sizeof a);
    arp_seq_close(1);
    {
        int16_t v = 0;
        bad += check("applying preview writes notes and preserves locks",
                     !memcmp(a, t->step, sizeof a) && t->p[P_SGATE] == 100 && motion_lock_get(t, 3, P_REV, &v) && v == 50);
    }
    undo_step(0);
    bad += check("applying is one undoable edit", !memcmp(source, t->step, sizeof source) && t->p[P_SGATE] == original_gate);
    arp_seq_refresh();
    arp_preview.active = 0;
    arp_seq_close(1);
    bad += check("an invalidated preview cannot apply even with unchanged source",
                 !arp_preview.active && !memcmp(source, t->step, sizeof source));
    arp_seq_refresh();
    project_transfer_busy = 1;
    bad += check("a project transfer silences preview and bars applying it",
                 arp_preview_steps(t) == t->step && !arp_seq_valid());
    arp_seq_poll();
    project_transfer_busy = 0;
    bad += check("transfer cancellation preserves the saved pattern",
                 !arp_preview.active && !memcmp(source, t->step, sizeof source));
    arp_seq_refresh();
    t->step[0].note[0] = 70;
    arp_seq_close(1);
    bad += check("a conflicting edit cannot be overwritten",
                 !arp_preview.active && t->step[0].note[0] == 70);
    arp_seq_refresh();
    trk[1].step[0].note[0] ^= 1u;
    bad += check("edits on another track do not invalidate preview", arp_seq_valid());
    t->p[P_AOCT] = 2;
    arp_seq_poll();
    bad += check("changing ARP source settings cancels the preview", !arp_preview.active);
    ui_power_on();
    t = &trk[0];
    memcpy(source, t->step, sizeof source);
    t->p[P_SLEN] = 64;
    go_page(GR_ARPSEQ);
    frame();
    bad += check("ARP panels separate settings and the pattern with black gutters",
                 host_screen[(Y_LABEL + 1u) * 240u + 59u] == 0 &&
                 host_screen[(Y_LABEL + 23u) * 240u + 4u] == 0 &&
                 host_screen[(Y_LABEL + 100u) * 240u + 4u] == swap16(T_SURF) &&
                 host_screen[(Y_LABEL + 100u) * 240u + 1u] == 0);
    unsigned clean_gutters = 1;
    for (unsigned row = 0; row < 4; row++)
        for (unsigned y = 23; y < 25; y++)
            for (unsigned x = 0; x < 240; x++)
                clean_gutters &= host_screen[(Y_LABEL + row * 25u + y) * 240u + x] == 0;
    bad += check("ARP setting labels and values stay above the horizontal gutters", clean_gutters);
    turn(EN_K1, 1);
    turn(EN_SELECT, 1);
    int16_t live_mode = t->p[P_AMODE], old_div = t->p[P_SDIV];
    turn(EN_K1, 1);
    bad += check("row 2 knob 1 changes Spice while preserving track division",
                 arp_seq_ui.row == 1 && arp_seq_spice == 1 && t->p[P_SDIV] == old_div &&
                 t->p[P_AMODE] == live_mode && arp_seq_valid());
    uint32_t old_seed = arp_seq_ui.seed;
    int16_t old_oct = t->p[P_AOCT];
    turn(EN_K3, 1);
    bad += check("changing octave rerolls an open preview without editing the source",
                 t->p[P_AOCT] != old_oct && arp_seq_ui.seed != old_seed && arp_seq_valid() &&
                 !memcmp(source, t->step, sizeof source));
    turn(EN_SELECT, -1);
    turn(EN_SELECT, 3);
    bad += check("SELECT reaches the last row without committing the preview",
                 arp_seq_ui.row == 3 && cur_page()->graph == GR_ARPSEQ && arp_preview.active &&
                 !memcmp(source, t->step, sizeof source));
    turn(EN_SELECT, 1);
    bad += check("SELECT stops at the final row on the unified ARP page",
                 cur_page()->graph == GR_ARPSEQ && arp_seq_ui.row == 3);
    turn(EN_SELECT, -4);
    bad += check("SELECT stops at the first row on the unified ARP page",
                 cur_page()->graph == GR_ARPSEQ && arp_seq_ui.row == 0);
    press(B_OCTDN);
    bad += check("OCT- cancels the preview and sets MODE to OFF",
                 !arp_preview.active && !arp_seq_mode() && !memcmp(source, t->step, sizeof source));
    turn(EN_K1, 1);
    press(B_OCTUP);
    bad += check("OCT+ applies the preview",
                 !arp_preview.active && memcmp(source, t->step, sizeof source) && undo_n);
    memcpy(source, t->step, sizeof source);
    turn(EN_K2, 1);
    turn(EN_ALGO, 1);
    bad += check("changing tracks cancels preview without modifying the original",
                 song.sel == 1u && !arp_preview.active && !memcmp(source, trk[0].step, sizeof source));
    set_engine_of(TSEL, ENGI_DRUM);
    TSEL->engine = TSEL->eng_req;
    memcpy(source, TSEL->step, sizeof source);
    turn(EN_K2, 1);
    bad += check("ARP WRITE controls do not generate on a drum track",
                 !arp_preview.active && !memcmp(source, TSEL->step, sizeof source));
    ui_power_on();
    t = TSEL;
    t->p[P_SLEN] = 4;
    t->p[P_AOCT] = 1;
    t->p[P_APROB] = 127;
    t->step[0].time = t->step[1].time = ST_NOTE;
    t->step[0].n = t->step[1].n = 1;
    t->step[0].note[0] = 67;
    t->step[1].note[0] = 60;
    memcpy(source, t->step, sizeof source);
    go_page(GR_ARPSEQ);
    t->p[P_AMODE] = AM_UP;
    arp_seq_refresh();
    ok = arp_preview.active == 1u && !song.playing;
    transport_req = 1;
    events_block(CTL);
    bad += check("starting playback during preview plays its first event",
                 ok && song.playing && t->seq_n && t->seq_notes[0] == 60);
    seq_stop();
    project_save(0);
    project_load(0);
    bad += check("saving during preview writes the original pattern",
                 !arp_preview.active && !memcmp(source, t->step, sizeof source));
    go_page(GR_ARPSEQ);
    frame();
    t->p[P_AMODE] = AM_UP;
    arp_seq_refresh();
    bad += check("fresh preview opens after project reload",arp_seq_valid());
    memcpy(a,eu_from,sizeof a);
    memset(eu_source,0,sizeof eu_source);
    hold(B_SEQ);
    bad += check("a SEQ layer gesture preserves the independent ARP buffer",
                 arp_seq_valid() && !memcmp(a,eu_from,sizeof a) && !memcmp(source,t->step,sizeof source));
    arp_seq_off();
    ui_power_on();
    t = TSEL;
    go_page(GR_ARPSEQ);
    frame();
    arp_seq_ui.row=0;
    arp_seq_knob(0,1);
    bad += check("enabling ARP turns on shared HOLD", t->p[P_AHOLD]);
    arp_seq_ui.row = 2;
    turn(EN_K3, -1);
    unsigned key = 7u;
    unsigned pitch = kb_map(t, key);
    key_down(key);
    frame();
    bad += check("a held panel key opens a preview from its mapped pitch",
                 pitch < 128u && arp_seq_valid() && eu_from[0].n == 1 &&
                 eu_from[0].note[0] == pitch && kb_note[key] == pitch);
    events_block(CTL);
    bad += check("held keys use the live arpeggiator on the ARP page with transport stopped",
                 !song.playing && !t->seq_n && t->arp_note == pitch + 1u);
    seq_fire(t, 0, div_samples(2), 0);
    bad += check("the generated preview does not double the live keys",
                 t->arp_note == pitch + 1u && !t->seq_n);
    key_up(key);
    frame();
    bad += check("releasing the last key restores the pattern-based source",
                 arp_seq_valid() && !arp_keys_count);
    turn(EN_K3, 1);
    key_down(key);
    frame();
    key_up(key);
    frame();
    bad += check("HOLD keeps the keyboard chord after release",
                 arp_seq_valid() && arp_keys_count == 1 && eu_from[0].note[0] == pitch);
    key_down(key);
    frame();
    press(B_OCTDN);
    events_block(CTL);
    bad += check("OCT- clears a held audition and leaves fresh keys available for normal playing",
                 !arp_seq_mode() && !arp_preview.active && !t->seq_n && !t->arp_note && !arp_keys_page);
    key_up(key);
    frame();
    key_down(key);
    bad += check("MODE OFF plays the key normally", kb_note[key] == pitch && !arp_preview.active);
    key_up(key);
    press(B_OCTDN);
    for (unsigned profile = 0; profile < 2; profile++) {
        ui_power_on();
        t = TSEL;
        go_page(GR_ARPSEQ);
        arp_seq_ui.row = 0;
        if (profile) {
            t->p[P_AMODE] = AM_CHORD;
            arp_seq_ui.row=2;
            turn(EN_K3,1);
            arp_seq_ui.row=0;
        }
        turn(EN_K1, 1);
        press(B_HOME);
        key_down(key); frame();
        events_block(CTL);
        bad += check(profile ? "SHORT profile continues as a live arpeggio on HOME" :
                               "standard mode continues as a live arpeggio on HOME",
                     ui.home && arp_seq_valid() && t->nheld && arp_keys_count && arp_live.started &&
                     arp_seq_mode() == (profile ? AM_CHORD + 1u : AM_UP));
        key_up(key); frame();
        memcpy(a,eu_from,sizeof a);
        unsigned pages[]={B_FX,B_ENV,B_EDIT,B_ARP};
        ok=1;
        for(i=0;i<4;i++){
            press(pages[i]);
            events_block(CTL);
            ok &= arp_seq_valid() && arp_keys_count && !memcmp(a,eu_from,sizeof a);
        }
        bad += check("latched phrase survives FX, ENV, EDIT and return to ARP",ok && arp_seq_page());
        arp_seq_off();
    }
    ui_power_on();
    t = TSEL;
    go_page(GR_ARPSEQ);
    t->p[P_AMODE] = AM_UP;
    t->p[P_APROB] = 127;
    t->p[P_SLEN] = 64;
    t->p[P_AOCT] = 1;
    t->p[P_ARATE] = 2;
    for (i = 0; i < 4; i++)
        t->step[i] = (step_t){.time=ST_NOTE, .n=1, .note={48 + i*3}, .vel=100};
    memcpy(source, t->step, sizeof source);
    arp_seq_ui.seed = 123;
    arp_seq_ui.amount = 50;
    arp_seq_refresh();
    static const struct { int row, knob; const char *label; } edits[] = {
        {0, EN_K2, "manual reroll applies AMOUNT"},
        {1, EN_K2, "RATE rerolls and mutates"},
        {1, EN_K3, "OCTAVE rerolls and mutates"},
        {3, EN_K3, "TRANSPOSE rerolls and mutates without cancelling"},
        {0, EN_K2, "zero AMOUNT leaves a clean reroll"}
    };
    for (i = 0; i < NELEM(edits); i++) {
        arp_seq_ui.row = edits[i].row;
        if (i == 4) {
            unsigned before = arp_seq_ui.seed;
            arp_seq_knob(2, -100);
            bad += check("zero Mutate restores ordered notes without rerolling",
                         !arp_seq_ui.amount && arp_seq_ui.seed == before &&
                         !memcmp(eu_from, b, sizeof b));
        }
        seed = (arp_seq_ui.seed + 0x9e3779b9u) | 1u;
        turn(edits[i].knob, 1);
        ok = arp_seq_generate(t, source, a, arp_seq_mode(), seed);
        memcpy(b, a, sizeof b);
        arp_seq_mutate(a, 64, arp_seq_ui.amount, &seed);
        bad += check(edits[i].label, ok && arp_seq_valid() && arp_seq_ui.seed == seed &&
                     !memcmp(a, eu_from, sizeof a) && !memcmp(source, t->step, sizeof source) &&
                     (!arp_seq_ui.amount || memcmp(a, b, sizeof a)));
    }
    arp_seq_ui.row = 1;
    while (t->p[P_AOCT] < 4) arp_seq_knob(2, 1);
    seed = arp_seq_ui.seed;
    arp_seq_knob(2, 1);
    bad += check("turning beyond the OCTAVE limit does not reroll", arp_seq_valid() && seed == arp_seq_ui.seed);
    arp_seq_knob(2,-1);
    song.playing = 1;
    memcpy(a,eu_from,sizeof a);
    arp_seq_knob(2,-1);
    arp_boundary(ARP_STEP);
    bad += check("octave waits for a beat", arp_live.pending==ARP_BEAT && !memcmp(a,eu_from,sizeof a));
    beat_n = 1;
    beat_pos = beat_samples()-1;
    events_block(CTL);
    bad += check("beat publishes the new octave", !arp_live.pending && memcmp(a,eu_from,sizeof a));
    arp_seq_ui.row=3;
    arp_seq_knob(2,1);
    bad += check("transpose waits for next step", arp_live.pending==ARP_STEP);
    arp_boundary(ARP_STEP);
    memcpy(a,eu_from,sizeof a);
    arp_seq_knob(3,100);
    arp_boundary(ARP_STEP);
    ok=0;
    for (i=0;i<64;i++) if (eu_from[i].n && step_ratchet(&eu_from[i])==2) ok++;
    bad += check("repeat creates writable ratchets",ok && !memcmp(source,t->step,sizeof source));
    arp_seq_ui.amount=100;
    arp_seq_knob(1,1);
    arp_seq_poll();
    memcpy(a,arp_live.evolved,sizeof a);
    arp_boundary(ARP_BAR);
    bad += check("EVOLVE publishes the prepared variation and resets the countdown",
                 arp_live.left==1 && !arp_live.ready && !memcmp(a,eu_from,sizeof a));
    arp_seq_knob(1,-1);
    key_down(17); frame(); fm1_ms+=610; frame(); key_up(17); frame();
    bad += check("long black key stores audible notes without adding a pitch",
                 (arp_live.occupied&1) && !arp_keys_count && !memcmp(a,arp_live.slot[0],sizeof a));
    arp_seq_ui.row=0;
    arp_seq_knob(3,1);
    arp_boundary(ARP_BEAT);
    bad += check("manual mutation waits for bar",arp_live.pending==ARP_BAR && !memcmp(a,eu_from,sizeof a));
    beat_n = 3;
    beat_pos = beat_samples()-1;
    events_block(CTL);
    memcpy(b,eu_from,sizeof b);
    key_down(17); frame(); key_up(17); frame();
    bad += check("tap queues a stored pattern for next bar", arp_live.pending==ARP_BAR &&
                 !memcmp(arp_live.next,a,sizeof a) && memcmp(a,b,sizeof a));
    arp_seq_close(1);
    bad += check("apply captures audible notes, discards queued recall", !arp_live.pending && !memcmp(t->step,b,sizeof b));
    song.playing = 0;
    t->p[P_SLEN] = 8;
    t->step[10] = (step_t){.time=ST_NOTE, .n=1, .note={71}};
    arp_seq_refresh();
    eu_from[10].note[0] = 33;
    arp_seq_close(1);
    bad += check("short snapshot capture preserves hidden steps",t->step[10].note[0]==71);
    t->p[P_AHOLD]=1;
    arp_seq_spice=arp_live.repeat=0;
    arp_seq_poll();
    key_down(7); key_down(9); frame();
    key_up(7); key_up(9); frame();
    arp_seq_knob(3,1);
    memcpy(a,eu_from,sizeof a);
    key_down(11); frame();
    int offset=(int)kb_map(t,11)-(int)kb_map(t,7);
    ok=0;
    for (i=0;i<8;i++) if (a[i].n) {
        if (eu_from[i].note[0]!=a[i].note[0]+offset) {ok=0;break;}
        ok++;
    }
    bad += check("a new single key shifts the held mutation intact",ok && arp_keys_count==1);
    key_up(11); frame();
    arp_seq_off();
    arp_seq_knob(1, -1);
    bad += check("RATE changes leave OFF mode off", !arp_preview.active && !arp_seq_mode());
    ui_power_on();
    go_page(GR_ARPSEQ);
    t=TSEL;
    t->p[P_SDIV]=0;
    t->p[P_ARATE]=11;
    t->p[P_AMODE]=AM_UP;
    t->p[P_APROB]=127;
    t->p[P_AGATE]=96;
    t->step[0]=(step_t){.time=ST_NOTE,.note={60},.n=1};
    arp_pat[0].len=1;
    arp_pat[0].st[0]=AS_STACC;
    arp_seq_refresh();
    unsigned period=beat_samples()/12;
    bad += check("32T clock is independent of original quarter-note DIV",arp_live.div==11 && div_samples(arp_live.div)==period && t->p[P_SDIV]==0);
    seq_fire(t,0,period,0);
    bad += check("STACC plays a quarter gate during preview",t->seq_n && t->seq_off==(period*96/128)/4+1);
    seq_release(t);
    arp_seq_close(1);
    uint8_t record[9];
    step_t decoded={0};
    bad += check("capture and project codec retain fast timing and short gate",
        t->p[P_SDIV]==11 && step_put9(record,t->step) && step_get9(&decoded,record) &&
        decoded.probability==STEP_STACC && step_chance(&decoded)==100);
    arp_pat[0].st[0]=AS_ON;
    t->p[P_SLEN]=64;
    arp_seq_spice=100;
    arp_seq_generate(t,t->step,a,AM_UP,125);
    ok=0;
    for (i=0;i<64;i++) ok += a[i].n && a[i].probability==STEP_STACC;
    bad += check("high SPICE adds short gates without a STACC step",ok>0);
    arp_seq_spice=0;
    t->p[P_APROB]=0;
    ok=1;
    for(unsigned m=1;m<=AM_CHORD+9;m++){
        ok &= arp_seq_generate(t,t->step,a,m,13);
        for (i=0;i<(unsigned)t->p[P_SLEN];i++) ok &= !a[i].n;
    }
    bad += check("zero chance silences every profile",ok);
    ui_power_on();
    go_page(GR_ARPSEQ);
    t=TSEL;
    t->p[P_ARATE]=2;
    t->p[P_AOCT]=1;
    t->p[P_APROB]=127;
    arp_seq_ui.row=0;
    arp_seq_ui.amount=0;
    arp_live.transpose[song.sel]=0;
    turn(EN_K1,1);
    song.g[G_ROUTE]=1;
    midi_event(0x90,0,65,100);
    frame();
    events_block(CTL);
    bad += check("routed MIDI plays the stopped preview",arp_seq_valid() &&
                 arp_live.started && eu_from[0].note[0]==65 && t->arp_note==66);
    arp_seq_ui.row=3;
    arp_seq_knob(2,2);
    bad += check("MIDI pitch follows the same transpose control",eu_from[0].note[0]==67);
    arp_seq_knob(2,-2);
    midi_event(0x80,0,65,0);
    frame();
    bad += check("MIDI release respects HOLD",arp_keys_count==1 && arp_live.audition);
    arp_seq_ui.row=2;
    turn(EN_K3,-1);
    events_block(CTL);
    frame();
    bad += check("disabling HOLD releases the MIDI preview",!arp_keys_count && !t->arp_note);
    turn(EN_K3,1);
    key_down(7); key_down(9); frame();
    key_up(7); key_up(9); frame();
    key_down(11); frame();
    key_up(11); frame();
    unsigned low = eu_from[0].note[0], high = eu_from[1].note[0];
    arp_seq_ui.row=1;
    turn(EN_K1,1);
    bad += check("SPICE preserves both tones of a transposed chord",
                 high>low && eu_from[0].note[0]==low && eu_from[1].note[0]==high);
    key_down(17); frame(); fm1_ms+=610; frame(); key_up(17); frame();
    unsigned stored_div = arp_live.div;
    turn(EN_K2,1);
    ok = arp_live.div!=stored_div;
    key_down(17); frame(); key_up(17); frame();
    ok &= t->p[P_ARATE]==stored_div && arp_live.div==stored_div;
    turn(EN_K1,1);
    bad += check("snapshot restores displayed RATE and subsequent edit timing",ok &&
                 t->p[P_ARATE]==stored_div && arp_live.div==stored_div);
    key_down(7); frame(); events_block(CTL);
    memcpy(a,eu_from,sizeof a);
    press(B_OCTUP); frame(); events_block(CTL);
    ok = !arp_preview.active && !t->arp_note && !memcmp(a,t->step,sizeof a);
    key_up(7); frame(); events_block(CTL);
    bad += check("OCT+ consumes held chord without reopening on release",
                 ok && !arp_preview.active && !t->arp_note && !arp_keys_count);
    key_down(9); frame(); events_block(CTL);
    bad += check("fresh key after OCT+ starts another preview",arp_seq_valid() && t->arp_note);
    key_up(9); frame();
    transport_req=1;
    events_block(CTL);
    midi_event(0x90,0,61,100);
    frame();
    ok = song.playing && arp_live.pending==ARP_STEP;
    t->seq_pos=div_samples(arp_live.div)-1;
    events_block(CTL);
    bad += check("MIDI while running replaces the phrase on the next step without doubling",
                 ok && !arp_live.pending && !t->arp_note && t->seq_n==1 && t->seq_notes[0]==61);
    midi_event(0x80,0,61,0);
    seq_stop();
    arp_seq_off();
    return bad ? 1 : 0;
}
