/* SPDX-License-Identifier: GPL-3.0-only */
/* Undertow: indexed bars, six readable events per segment, two canvas bands, no framebuffer. */
static void practice_label(practice_note_t n, char *out)
{
    static const char *const flats[12] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
    str_cpy(out, n.pitch == PR_REST ? "REST" : (n.flags & PR_FLAT) ? flats[n.pitch % 12u] : N_NOTE[n.pitch % 12u], 8);
}
static int32_t practice_degree(practice_note_t n)
{
    static const uint8_t degree[12] = {0,0,1,1,2,3,3,4,4,5,5,6};
    uint32_t pc = n.pitch % 12u;
    return ((int32_t)n.pitch / 12 - 5) * 7 + degree[pc] + ((n.flags & PR_FLAT) && (pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10));
}
static void practice_staff(uint32_t bar, int32_t top, uint32_t target, uint32_t first)
{
    static const uint8_t sharp_order[7] = {3,0,4,1,5,2,6}, flat_order[7] = {6,2,5,1,4,0,3};
    static const int8_t key_y[7] = {0,9,-3,6,15,3,12}, flat_y[7] = {12,3,15,6,18,9,21};
    practice_bar_t b = practice_bar(practice.song, bar);
    uint32_t i, end = b.end < first + 6u ? b.end : first + 6u, keys = b.key < 0 ? (uint32_t)-b.key : (uint32_t)b.key;
    int8_t accidental[21] = {0};
    int32_t j;
    char text[16];
    for (j = 0; j < 5; j++) cv_rect(29, top + j * 6, 204, 1, T_DIM);
    cv_rect(29, top, 1, 25, T_MID); cv_rect(232, top, 1, 25, T_MID);
    cv_line(11, top + 30, 17, top - 8, T_MID); cv_line(17, top - 8, 21, top - 3, T_MID);
    cv_line(21, top - 3, 7, top + 16, T_MID); cv_line(7, top + 16, 10, top + 23, T_MID);
    cv_line(10, top + 23, 22, top + 20, T_MID); cv_line(22, top + 20, 20, top + 12, T_MID);
    cv_line(20, top + 12, 13, top + 12, T_MID); cv_line(13, top + 12, 12, top + 18, T_MID);
    for (i = 0; i < keys; i++) {
        for (j = 0; j < 3; j++) accidental[j * 7 + (b.key < 0 ? flat_order[i] : sharp_order[i])] = b.key < 0 ? -1 : 1;
        cv_text(31 + (int32_t)i * 5, top + (b.key < 0 ? flat_y[i] : key_y[i]) - 6, &AF_S, b.key < 0 ? "b" : "#", T_MID);
    }
    /* Reconstruct accidental state when a dense bar continues on a later segment. */
    for (i = b.first; i < first; i++) {
        practice_note_t n = practice_note(practice.song, i);
        if (n.pitch != PR_REST) {
            uint32_t pc = n.pitch % 12u;
            int32_t d = practice_degree(n), black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            accidental[d + 7] = black ? ((n.flags & PR_FLAT) ? -1 : 1) : 0;
        }
    }
    fmt_int(text, bar + 1u);
    if (first > b.first || end < b.end) {
        uint32_t z = str_len(text); text[z++] = '.'; fmt_int(text + z, (first - b.first) / 6u + 1u);
    }
    cv_text(6, top + 42, &AF_S, text, T_MID);
    for (i = first; i < end; i++) {
        practice_note_t n = practice_note(practice.song, i);
        uint32_t base = pr_base(n.ticks, n.flags), scaled = (n.flags & PR_TRIPLET) ? n.ticks * 3u / 2u : n.ticks;
        int32_t x = 48 + (int32_t)keys * 5 + (int32_t)(i - first) * (180 - (int32_t)keys * 5) / (int32_t)(end - first);
        int32_t d = n.pitch == PR_REST ? 6 : practice_degree(n), y = top + 30 - d * 3;
        uint16_t col = i == target ? T_ACCENT : T_TEXT;
        if (n.pitch == PR_REST) {
            if (base >= 192u) cv_rect(x - 4, top + (base == 384u ? 6 : 9), 9, 3, col);
            else if (base >= 96u) {
                cv_line(x - 2, top + 5, x + 3, top + 11, col); cv_line(x + 3, top + 11, x - 2, top + 17, col);
                cv_line(x - 2, top + 17, x + 3, top + 22, col);
            } else {
                uint32_t value, flag;
                cv_line(x + 3, top + 5, x - 2, top + 25, col);
                for (value = 48u, flag = 0; base <= value && value >= 6u; value >>= 1, flag++) {
                    int32_t fy = top + 7 + (int32_t)flag * 4;
                    cv_rect(x - 5, fy, 3, 3, col); cv_line(x - 4, fy + 2, x + 2, fy, col);
                }
            }
            if (n.flags & PR_TRIPLET) cv_text(x + 8, top - 4, &AF_S, "3", col);
        } else {
            uint32_t pc = n.pitch % 12u, black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            int32_t alter = black ? ((n.flags & PR_FLAT) ? -1 : 1) : 0, down = d >= 6;
            int32_t stemx = x + (down ? -5 : 4), stemend = y + (down ? 20 : -20);
            if (accidental[d + 7] != alter && !(n.flags & PR_TIE_IN)) {
                if (alter) cv_text(x - 14, y - 8, &AF_S, alter < 0 ? "b" : "#", col);
                else {
                    cv_rect(x - 12, y - 6, 1, 10, col); cv_rect(x - 8, y - 3, 1, 10, col);
                    cv_line(x - 12, y - 1, x - 8, y - 3, col); cv_line(x - 12, y + 4, x - 8, y + 2, col);
                }
                accidental[d + 7] = (int8_t)alter;
            }
            for (j = 0; j >= d; j -= 2) cv_rect(x - 7, top + 30 - j * 3, 15, 1, T_MID);
            for (j = 12; j <= d; j += 2) cv_rect(x - 7, top + 30 - j * 3, 15, 1, T_MID);
            cv_rrect(x - 5, y - 3, 10, 6, 2, col, T_BG);
            if (base >= 192u) cv_rect(x - 2, y - 1, 4, 2, T_BG);
            if (base < 384u) {
                uint32_t flag, value;
                cv_rect(stemx, down ? y : stemend, 1, 20, col);
                for (flag = 0, value = 48u; base <= value && value >= 6u; flag++, value >>= 1) {
                    int32_t fy = stemend + (down ? -4 : 4) * (int32_t)flag;
                    cv_line(stemx, fy, stemx + 5, fy + (down ? -5 : 5), col);
                    cv_line(stemx + 5, fy + (down ? -5 : 5), stemx + 5, fy + (down ? -9 : 9), col);
                }
            }
            if (n.flags & PR_TIE_OUT) {
                int32_t nextx = i + 1u < end ? 48 + (int32_t)keys * 5 + (int32_t)(i + 1u - first) * (180 - (int32_t)keys * 5) / (int32_t)(end - first) : 232;
                cv_line(x + 3, y + 6, (x + nextx) / 2, y + 10, col); cv_line((x + nextx) / 2, y + 10, nextx - 3, y + 6, col);
            }
            if ((n.flags & PR_TIE_IN) && i == first) {
                int32_t left = 32 + (int32_t)keys * 5;
                cv_line(left, y + 6, (left + x) / 2, y + 10, col); cv_line((left + x) / 2, y + 10, x - 3, y + 6, col);
            }
            if (n.flags & PR_TRIPLET) cv_text(x + 7, y - 16, &AF_S, "3", col);
        }
        if (scaled != base) cv_rect(x + 8, y - 3, 2, 2, col);
        practice_label(n, text);
        cv_text_in(x - 13, top + 46, 26, &AF_S, text, col, T_BG);
        if (i == target) cv_rect(x - 7, top + 60, 15, 2, col);
    }
}
static void practice_option_line(int32_t y, const char *label, uint32_t value)
{
    char b[16]; cv_text(6, y, &AF_S, label, T_MID); fmt_int(b, value); cv_text_r(233, y, &AF_M, b, T_TEXT, T_BG);
}
static void practice_draw(void)
{
    uint32_t target, at, bar, total, first;
    practice_bar_t b;
    char text[48], n[12], sound[16];
    if (!ui.force && !practice.dirty) return;
    fm1_irq_off(); at = practice.next; practice.dirty = 0; fm1_irq_on();
    target = practice_target(); total = practice_bars(practice.song);
    bar = target == KB_SILENT ? practice.last_bar : practice_bar_at(at); b = practice_bar(practice.song, bar);
    first = b.first + (at >= b.first && at < b.end ? (at - b.first) / 6u * 6u : 0u);
    sound_name(&trk[practice.track], sound);
    cv_begin(240, 128, T_BG); cv_text(6, 0, &AF_S, "PRACTICE", T_TEXT);
    fmt_int(text, practice.pick ? practice.choice + 1u : bar + 1u); str_cpy(text + str_len(text), " / ", sizeof text - str_len(text));
    fmt_int(text + str_len(text), practice.pick ? practice_song_count() : total); cv_text_r(233, 0, &AF_S, text, T_MID, T_BG);
    if (practice.options) {
        cv_text(6, 23, &AF_M, practice.option_page ? "READING 2 / 2" : "RANGE 1 / 2", T_TEXT);
        if (practice.option_page) {
            cv_text(6, 57, &AF_S, "K1  KEY GUIDE", T_MID);
            cv_text_r(233, 55, &AF_M, practice.edit_guide_off ? "OFF" : "ON", T_TEXT, T_BG);
        } else {
            practice_option_line(57, "K1  FIRST BAR", practice.edit_first + 1u);
            practice_option_line(92, "K2  LAST BAR", practice.edit_last + 1u);
        }
    } else if (practice.pick) {
        cv_text(6, 23, &AF_M, "SELECT A SONG", T_TEXT); cv_free_text(6, 49, &AF_S, sound, T_MID, T_BG, 228);
    } else {
        fmt_int(n, b.numerator); str_cpy(n + str_len(n), "/", sizeof n - str_len(n)); fmt_int(n + str_len(n), b.denominator);
        cv_text_in(93, 0, 60, &AF_S, n, T_MID, T_BG);
        cv_free_text(6, 20, &AF_S, practice_name(practice.song), T_TEXT, T_BG, 228);
        str_cpy(text, "PRESETS: ", sizeof text); str_cpy(text + str_len(text), sound, sizeof text - str_len(text));
        cv_free_text(6, 38, &AF_S, text, T_MID, T_BG, 228); practice_staff(bar, 65, at, first);
    }
    cv_blit(0, 0); cv_begin(240, 112, T_BG);
    if (practice.options) {
        if (!practice.option_page) {
            cv_text(6, 5, &AF_S, "K3  LOOP", T_MID); cv_text_r(233, 3, &AF_M, practice.edit_loop ? "ON" : "OFF", T_TEXT, T_BG);
            cv_text(6, 35, &AF_S, "K4  SECTION START", T_MID);
        }
        cv_text(6, 54, &AF_S, practice.option_page ? "EDIT BACK   SELECT OPTIONS" : "EDIT NEXT   SELECT OPTIONS", T_MID);
        cv_text_in(0, 72, 240, &AF_S, "OCT- CANCEL  OCT+ APPLY", T_TEXT, T_BG);
        cv_text_in(0, 94, 240, &AF_S, "HOME EXIT", T_MID, T_BG);
    } else if (practice.pick) {
        cv_text(6, 73, &AF_S, "SELECT SONG   HOME EXIT", T_MID); cv_text(6, 93, &AF_S, "OCT- BACK   OCT+ START", T_TEXT);
    } else {
        if (first + 6u < b.end) practice_staff(bar, 8, at, first + 6u);
        else if (bar + 1u < total) { practice_bar_t next = practice_bar(practice.song, bar + 1u); practice_staff(bar + 1u, 8, at, next.first); }
        if (target == KB_SILENT) {
            cv_text_in(0, 69, 240, &AF_M, "SONG COMPLETE", T_TEXT, T_BG);
            cv_text_in(0, 94, 240, &AF_S, "OCT+ RESTART  HOME EXIT", T_MID, T_BG);
        } else {
            practice_note_t note = practice_note(practice.song, at);
            practice_label(note, n); fmt_int(n + str_len(n), target / 12u - 1u);
            cv_text(6, 73, &AF_S, practice.loop ? "LOOP" : "NEXT", T_MID);
            cv_text_in(0, 62, 240, &AF_V, n, T_TEXT, T_BG);
            cv_text_in(0, 94, 240, &AF_S, "SELECT SONG  EDIT OPTIONS  HOME EXIT", T_MID, T_BG);
        }
    }
    cv_blit(0, 128);
    if (practice.pick) {
        uint32_t i, first_row = practice_pick_first(); cv_begin(240, 128, T_BG);
        for (i = first_row; i < first_row + 4u; i++) {
            int32_t y = (int32_t)(i - first_row) * 29; int on = practice.choice == i;
            if (on) cv_rect(4, y, 232, 27, T_ACCENT);
            cv_free_text(10, y + 3, &AF_S, practice_name(practice_song_order[i]), on ? T_INK : T_TEXT, on ? T_ACCENT : T_BG, 220);
        }
        cv_blit(0, 68);
    }
    ui.force = 0;
}
