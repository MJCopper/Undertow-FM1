/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Firmware save flows against NOR flash: deferred settings, retries, and failed-save rollback. */
static unsigned autosave_hash_calls;
#define AS_HASH_TRACE() (++autosave_hash_calls)
#define main hostsim_main
#include "hostsim.c"
#undef main
#include "ui_input_stubs.h"

static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static uint32_t irq_start_race, irq_races;
static void fm1_irq_off(void)
{
    if (irq_start_race) {                         /* audio serviced PLAY immediately before main masks it */
        irq_start_race = 0;
        events_block(CTL);
        irq_races++;
    }
}
static void fm1_irq_on(void) {}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }   /* (MENU > SCREEN OFF: lcd.c) */
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
#define UNDERTOW_FLASH 1
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
static void panel_setup(void) {}

#if BOARD_SMK37                                 /* (-DBOARD_SMK37=1: the SMK-37 Pro's layout, storage.c, fm1_flash_map.h) */
#define T_AS 0xA9000u                           /* the autosave's pair */
#define T_FM6_A 0xAB000u                        /* the FM6 patches' pair (OBJ_FM6BANK / OBJ_UPFM6) */
#define T_FM6_B 0xAC000u
#define T_POOL(off) ((off) >= FL_BANK_LO && (off) < FL_BANK_HI)
#else
#define T_AS 0xE5000u
#define T_FM6_A 0x9F000u
#define T_FM6_B 0xFE000u
#define T_POOL(off) (((off) >= 0xE7000u && (off) < 0xE9000u) || ((off) >= 0xEA000u && (off) < 0xFC000u))
#endif
static uint8_t nor[0x100000], flash_ok = 1;
static int erase_error, fail_after = -1;
static uint32_t erases, as_erases, pool_erases;  /* (as_erases: the autosave's two sectors, 0xE5000 / 0xE6000; pool_erases:
                                                  * the pattern pool's twenty, bank.c bk_sector) */
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off)
{
    erases++;
    as_erases += off >= T_AS && off < T_AS + 0x2000u;
    pool_erases += T_POOL(off);
    if (erase_error) return -8;
    memset(nor + off, 0xFF, 4096);
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    if (fail_after == 0) return -9;
    if (fail_after > 0) fail_after--;
    for (i = 0; i < n; i++) nor[off + i] &= s[i];
    return 0;
}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static void fm1_wdt_feed(void) {}
static uint32_t fl_jedec_ram(void) { return 0; }
static void fl_plain_window_init(void) {}
#define FL_FAR(fn) (fn)
#include "../firmware/src/storage.c"
#include "../firmware/src/upreset.c"
#include "../firmware/src/project.c"
#include "../firmware/src/ui_project_actions.c"
#include "../firmware/src/bank.c"                 /* (Undertow phase 5: the patterns a project names; kept before saves) */

enum { ED_UI_STATE = 34, ED_UI_SET, ED_UI_PALETTES, ED_FAV_GET, ED_FAV_SET, ED_COLORS };   /* ((Undertow #27) 39) */
static uint8_t ed_rep[64];                        /* the reply's bytes (MENU_SET) */
static uint32_t ed_repn;
static void ed_b(uint32_t n) { if (ed_repn < sizeof ed_rep) ed_rep[ed_repn++] = (uint8_t)(n & 127u); }
static void ed_v(int32_t n) { ed_b((uint32_t)(n + 8192)); ed_b((uint32_t)(n + 8192) >> 7); }
static int32_t ed_rv(const uint8_t *a) { return (int32_t)(a[0] | (uint32_t)a[1] << 7) - 8192; }
static void ed_str(const char *s, uint32_t n) { (void)s; (void)n; }
static uint32_t ed_unpack7(const uint8_t *a, uint32_t na, uint8_t *out, uint32_t max)   /* (editor.c's, (Undertow #27) COLORS) */
{
    uint32_t n = 0;
    while (na && n < max) {
        uint32_t m = *a++, j, k;
        na--;
        k = na > 7u ? 7u : na;
        if (!k || n + k > max || (m >> k))
            return 0;
        for (j = 0; j < k; j++, na--)
            out[n++] = (uint8_t)(*a++ | ((m >> j) & 1u) << 7);
    }
    return na ? 0u : n;
}
static void ed_bk_pack(const uint8_t *p, uint32_t n)   /* (editor_backup.c's) */
{
    while (n) {
        uint32_t k = n > 7u ? 7u : n, mask = 0, i;
        for (i = 0; i < k; i++) mask |= (uint32_t)(p[i] >> 7) << i;
        ed_b(mask);
        for (i = 0; i < k; i++) ed_b(p[i]);
        p += k; n -= k;
    }
}
#include "../firmware/src/editor_preferences.c"
#include "../firmware/src/editor_menu.c"

static int check(const char *what, int ok)
{
    printf("persist: %-66s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

static void reset(void)
{
    memset(nor, 0xFF, sizeof nor);
    memset(&song, 0, sizeof song); sel_set(0);
    memset(trk, 0, sizeof trk);
    memset(proj_slot, 0, sizeof proj_slot);
    memset(up_bank, 0, sizeof up_bank);
    memset(&persist_saved, 0, sizeof persist_saved);
    memset(&settings, 0, sizeof settings);
    memset(&ui, 0, sizeof ui);
    memset(&favorites, 0, sizeof favorites);
    panel = PANEL_DEFAULT;
    host_tracks_init();
    fm1_ms = 0;
    transport_req = 0;
    persist_pending = 0;
    persist_retry_ms = 0;
    flash_ok = 1;
    erase_error = 0;
    fail_after = -1;
    up_gen = erases = 0;
    irq_start_race = irq_races = 0;
    up_boot();
    bank_boot();                                  /* (Undertow phase 5: the pattern pool, empty; the lists empty) */
    lists_clear();
    motion_lost = 0;
}

int main(void)
{
    int bad = 0, ok;
    reset();flash_ok=1;song.playing=1;as.poll=0;fm1_ms=AS_POLL_MS;
    unsigned hash_before=autosave_hash_calls;autosave_poll();
    bad+=check("playing skips project hashing and flash writes",autosave_hash_calls==hash_before&&!erases);
    song.playing=0;fm1_in.notes=fm1_in.buttons=0;
    for(unsigned k=0;k<NTRK;k++)memset(trk[k].v,0,sizeof trk[k].v);
    fm1_ms+=AS_POLL_MS;autosave_poll();
    bad+=check("quiet polling retains complete project hash coverage",autosave_hash_calls==hash_before+1);

    uint32_t before;
    sks_t p;
    project_store_t old, got;
    up_bank_t bank;
    up_rec_t r;
    reset();
    settings_init();
    {
        const uint8_t amber[] = {3, 1};
        song.playing = 1;
        bad += check("editor display change while playing is applied and reports deferred saving",
                      ed_ui_set(amber, sizeof amber) == 4 && favorites.filter == 1u && persist_pending == 1 && !erases);
        song.playing = 0;
        fm1_ms += SETTINGS_IDLE_MS;settings_poll();
        bad += check("STOP commits the deferred palette setting",
                      !persist_pending && erases == 1 && persist_saved.fav_filter == 1);
        before = erases;
        bad += check("repeating an unchanged editor preference succeeds without erasing",
                      ed_ui_set(amber, sizeof amber) == 0 && erases == before);
        erase_error = 1;
        const uint8_t mono[] = {3, 0};
        bad += check("editor reports failed saving while preserving the previous flash setting",
                      ed_ui_set(mono, sizeof mono) == 4 && favorites.filter == 0u && persist_pending == 1 &&
                      persist_saved.fav_filter == 1);
        fm1_ms += SETTINGS_IDLE_MS;settings_poll();
        bad += check("deferred failure preserves old flash and starts retry delay",persist_pending==2);
        erase_error = 0;
        fm1_ms += 1000;
        settings_poll();
        bad += check("failed editor preference retries through the existing persistence path",
                      !persist_pending && persist_saved.fav_filter == 0);
        const uint8_t bold[] = {1, 1};
        bad += check("the retired font weight is refused without a write", ed_ui_set(bold, sizeof bold) == 2);
    }
    {   /* (Undertow #27) THEME CUSTOM's set over COLORS: applied at once; while playing written at STOP, as UI_SET's; what a
         * power cycle reads (the settings object in flash, as persist_boot) is the set in use, in its look (the THEME
         * firmware before shows); REMOVE is written too */
        uint8_t a[2 + 26] = {1, UI_QUARK_INDEX}, raw[22];
        const uint8_t rm[1] = {2};
        uint16_t bg;
        uint32_t i, k;
        int n;
        for (i = 0; i < 22u; i++) raw[i] = (uint8_t)(37u * i + 11u);
        for (i = 0; i < 22u; i += 7u) {                 /* (pack7: a group's top bits, then its bytes) */
            uint8_t *g = a + 2u + i / 7u * 8u;
            for (k = 0; k < 7u && i + k < 22u; k++) { g[0] |= (uint8_t)(raw[i + k] >> 7 << k); g[1 + k] = raw[i + k] & 127u; }
        }
        bg = (uint16_t)(raw[0] | raw[1] << 8);
        song.playing = 1;
        before = erases;
        ok = ed_colors(a,sizeof a)==2 && !cpal_on() && erases==before;
        settings.palette=5; theme_apply();
        bad += check("retired custom themes cannot save and legacy themes normalize to Undertow",ok && settings.palette==0 && ux.undertow);

    }
#if BOARD_SMK37
    {   /* (SMK-37 Pro: no LEDS row, so the editor's id 4 is unknown there; the MENU_SET path below is the FM-1's) */
        const uint8_t leds_off[] = {4, 0, 64};
        reset();
        settings_init();
        ed_repn = 0; ed_menu_handle(ED_MENU_SET, leds_off, 3);
        bad += check("SMK-37: MENU_SET of LEDS: rc 1 (no such row), nothing changed, no erase",
                     ed_rep[0] == 1 && settings_leds != LEDS_OFF && !persist_pending && !erases);
    }
#else
    {   /* MENU_SET (editor_menu.c): the same settings record, the same deferral, retry and idempotence */
        const uint8_t leds_off[] = {4, 0, 64}, large_on[] = {2, 1, 64}, hold_06[] = {5, 3, 64}, eq_bass[] = {9, 2, 64};
        sks_t q;
        reset();
        settings_init();
        song.playing = 1;
        ed_repn = 0; ed_menu_handle(ED_MENU_SET, leds_off, 3);
        bad += check("legacy LED setting stays DIM HI", settings_leds == LEDS_DIM && ed_rv(ed_rep + 2) == 0);
        ed_repn = 0; ed_menu_handle(ED_MENU_SET, large_on, 3);
        bad += check("MENU_SET while playing: applied, rc 4 (queued until STOP), no erase",
                     ed_repn == 4 && ed_rep[0] == 4 && ed_rep[1] == 2 && (ui_prefs & PREF_LARGE) && persist_pending == 1 && !erases);
        song.playing = 0;
        fm1_ms += SETTINGS_IDLE_MS;settings_poll();
        bad += check("STOP commits the MENU setting",
                     !persist_pending && erases == 1 && st_load(OBJ_SETTINGS, &q, sizeof q) == (int)sizeof q &&
                     (q.s.prefs & PREF_LARGE));
        ed_repn = 0; ed_menu_handle(ED_MENU_SET, large_on, 3);
        ok = ed_rep[0] == 0 && (ui_prefs & PREF_LARGE);
        ed_repn = 0; ed_menu_handle(ED_MENU_SET, hold_06, 3);
        ok &= ed_rep[0] == 4 && settings_hold == 3u;
        ed_repn = 0; ed_menu_handle(ED_MENU_SET, eq_bass, 3);
        ok &= ed_rep[0] == 4;fm1_ms += SETTINGS_IDLE_MS;settings_poll();
        ok &= st_load(OBJ_SETTINGS, &q, sizeof q) == (int)sizeof q && q.lowcut == 2u &&
              hold_from_stored(q.bold) == 3u && (q.s.prefs & PREF_LARGE);
        bad += check("MENU_SET stopped: edits queued and batched into latest combined settings", ok);
        before = erases;
        ed_repn = 0; ed_menu_handle(ED_MENU_SET, hold_06, 3);
        bad += check("repeating an unchanged MENU_SET: rc 0, no erase", ed_rep[0] == 0 && erases == before);
        erase_error = 1;
        ed_repn = 0; ed_menu_handle(ED_MENU_SET, leds_off, 3);   /* unchanged: still rc 0 (no write) */
        ok = ed_rep[0] == 0;
        {
            const uint8_t large_off[] = {2, 0, 64};
            ed_repn = 0; ed_menu_handle(ED_MENU_SET, large_off, 3);
        }
        ok &= ed_rep[0] == 4 && !(ui_prefs & PREF_LARGE) && persist_pending == 1 && (persist_saved.s.prefs & PREF_LARGE);
        bad += check("MENU_SET queued with a failing flash: runtime applied, saved setting kept", ok);
        fm1_ms += SETTINGS_IDLE_MS;settings_poll();
        bad += check("deferred failure preserves old flash and starts retry delay",persist_pending==2);
        erase_error = 0;
        fm1_ms += 1000;
        settings_poll();
        bad += check("... and retried by the settings path", !persist_pending && !(persist_saved.s.prefs & PREF_LARGE));
        settings_hold = HOLD_DEF; settings_leds = LEDS_DIM;
    }
#endif
    reset();
    settings.palette = 3;
    settings.lowcut = 2;
    settings.zoom = 1;
    persist_saved.bold = 1;                       /* (an earlier firmware's font weight: kept as saved) */
    favorites.factory[8][0] = 1;
    favorites.user = 1u << 31;
    song.playing = 1;
    settings_save();
    bad += check("playing: settings queued, no erase, runtime kept", persist_pending && !erases &&
                  settings.palette == 3u && settings.lowcut == 2u && settings.zoom == 1u);
    song.playing = 0;
    transport_req = 1;
    settings_poll();
    bad += check("pending PLAY: settings still queued, no erase", persist_pending && !erases);
    transport_req = 0;
    settings.palette = 2;
    fm1_ms += SETTINGS_IDLE_MS;settings_poll();
    bad += check("STOP: latest settings saved and request cleared", !persist_pending && erases == 1u &&
                  st_load(OBJ_SETTINGS, &p, sizeof p) == (int)sizeof p && p.palette == palette_to_stored(2) &&
                  p.lowcut == 2u && p.zoom == 1u && p.bold == 1u &&
                  p.fav[8][0] == 1 && p.fav_user == (1u << 31) &&
                  !memcmp(&p.panel, &panel, sizeof panel));
    settings_save();
    bad += check("unchanged settings do not erase", !persist_pending && erases == 1u);
    settings.lowcut = 1;
    erase_error = 1;
    fm1_ms = 0xFFFFFF00u;
    settings_save();fm1_ms += SETTINGS_IDLE_MS;settings_poll();
    before = erases;
    settings_poll();
    fm1_ms += 999u;
    settings_poll();
    bad += check("failed settings retry waits through clock wrap", persist_pending && erases == before &&
                  persist_saved.lowcut == 2u && settings.lowcut == 1u);
    erase_error = 0;
    fm1_ms++;
    settings_poll();
    bad += check("settings retry succeeds after 1000 ms", !persist_pending && erases == before + 1u &&
                  st_load(OBJ_SETTINGS, &p, sizeof p) == (int)sizeof p && p.palette == palette_to_stored(1));

    reset();
    trk[0].step[0] = (step_t){{60}, 1, ST_NOTE, 0, 96, 0, 0};
    project_save(0);
    old = proj_slot[0];
    song.g[G_BPM] = 140;                              /* (the tracks as kept: the project's write alone fails) */
    fail_after = 1;
    project_save(0);
    fail_after = -1;
    bad += check("failed project save keeps RAM and old flash", !strcmp(ui.msg, "SAVE ERROR") &&
                  !memcmp(&proj_slot[0], &old, sizeof old) && st_load(OBJ_PROJECT0, &got, sizeof got) == (int)PROJ_SKF->size &&
                  !memcmp(&got, &old, PROJ_SKF->size));
    trk[0].step[0].note[0] = 72;
    project_save(0);
    {   /* (phase 5) SKF2: the steps its patterns', kept first */
        static step_t st0[NSTEP];
        static motion_store_t ms0;
        int16_t v0[5];
        bad += check("successful project save publishes new RAM (the tracks' patterns kept first)", !strcmp(ui.msg, "SAVED") &&
                      proj_import(&proj_scratch, &proj_slot[0], sizeof proj_slot[0]) && proj_scratch.g[G_BPM] == 140 &&
                      proj_ok(&proj_scratch) && proj_scratch.ent[0][0][0] == ent_pat(0, 0) + 1u &&
                      !pat_decode(&trk[0], ent_pat(0, 0), st0, v0, &ms0) && st0[0].note[0] == 72u);
    }
    before = erases;
    transport_req = 1;
    project_save(1);
    bad += check("pending PLAY: project save leaves slot and flash", !project_used(1) && erases == before &&
                  !strcmp(ui.msg, "STOP TO SAVE"));
    transport_req = 0;
    erase_error = 1;
    project_save(2);
    bad += check("failed first project save leaves slot empty", !project_used(2));
    erase_error = 0;
    {   /* (1.2.1, #6) SAVE > PROJECT's DELETE: an empty record in flash and the RAM copy cleared, so the slot reads
         * empty after a fetch from flash too (a warm reset keeps .noinit RAM); a failed write keeps the slot */
        project_save(3);
        ok = project_used(3);
        erase_error = 1;
        ok &= project_erase(3) == 2 && project_used(3) && !strcmp(ui.msg, "DELETE ERROR");
        erase_error = 0;
        ok &= project_erase(3) == 0 && !project_used(3) && !strcmp(ui.msg, "PROJECT DELETED");
        proj_fetch(3);
        ok &= !project_used(3) && st_load(OBJ_PROJECT0 + 3u, &got, sizeof got) == 0;
        bad += check("(#6) DELETE: the project slot empty in RAM and flash; a failed write keeps it", ok);
    }
    {   /* names: a project's through flash; a failed rename keeps the old one in RAM and flash */
        char n[16];
        project_store_t keep;
        step_t st0 = trk[0].step[0];
        project_save_as(0, "LOFI JAM");
        memset(proj_slot[0].raw, 0, 8);                       /* (the RAM copy lost: read it back from flash) */
        proj_fetch(0);
        bad += check("a project's name goes to flash and comes back", project_name(0, n) && !strcmp(n, "LOFI JAM") &&
                      !strcmp(proj_name, "LOFI JAM"));
        keep = proj_slot[0];
        fail_after = 1;
        bad += check("failed project rename: SAVE ERROR, the slot and flash as they were",
                      project_rename(0, "DUB") == 2 && !strcmp(ui.msg, "SAVE ERROR") && !memcmp(&proj_slot[0], &keep, sizeof keep) &&
                      st_load(OBJ_PROJECT0, &got, sizeof got) == (int)PROJ_SKF->size && !memcmp(&got, &keep, PROJ_SKF->size));
        fail_after = -1;
        before = erases;
        transport_req = 1;
        bad += check("pending PLAY: no rename, no erase", project_rename(0, "DUB") == 1 && erases == before &&
                      !strcmp(ui.msg, "STOP TO SAVE"));
        transport_req = 0;
        bad += check("project rename: flash has the new name, the music as it was (SKF2 still: its lists)",
                      project_rename(0, "DUB") == 0 &&
                      !strcmp(ui.msg, "RENAMED") && (memset(proj_slot[0].raw, 0, 8), proj_fetch(0), project_name(0, n)) &&
                      !strcmp(n, "DUB") && *(uint32_t *)proj_slot[0].raw == PROJ_SKF->magic &&
                      !memcmp(proj_scratch.ent, lists.ent, sizeof lists.ent) && proj_scratch.ent[0][lists.cur[0]][0] &&
                      st0.note[0] == trk[0].step[0].note[0]);
    }
    {   /* FUN7 itself refuses a step outside its fields: a damaged slot is empty, the tracks stay ((2.0) SKF4 a REPS) */
        step_t keep = trk[0].step[0];
        old = proj_slot[0];
        project_capture(&proj_scratch);
        proj_pack2(&proj_slot[0], &proj_scratch, PROJ_SKF);
        proj_slot[0].raw[PROJ_ENT4 + 1u] = 40;                    /* track 1 entry A: REPS 41 */
        bad += check("(2.0) damaged SKF4 slot (hash ok, REPS past 16) is refused", (memcpy(proj_slot[0].raw + PROJ_STORE5 - 4,
                      &(uint32_t){proj_hash(proj_slot[0].raw, PROJ_STORE5 - 4)}, 4), !project_used(0)));
        st_save(OBJ_PROJECT0, &proj_slot[0], sizeof proj_slot[0]);
        ui.msg[0] = 0;
        project_load(0);
        bad += check("loading it says EMPTY SLOT and keeps the steps", !strcmp(ui.msg, "EMPTY SLOT") &&
                      !memcmp(&trk[0].step[0], &keep, sizeof keep));
        proj_slot[0] = old;
        st_save(OBJ_PROJECT0, &proj_slot[0], sizeof proj_slot[0]);
    }
    transport_req = 0;
    memset(&r, 0, sizeof r);
    r.used = UP_USED; r.engine = ENGI_SYNTH;
    r.ver = UP_VER_SID;                       /* ((2.1) version 6, as SAVE and UP_PUT write: P_COUNT is past what a */
    r.np = (uint8_t)SID_COUNT;                /* record by count holds) */
    memcpy(r.name, "First", 6);
    fail_after = 0;
    bank = up_bank[1];
    ok = up_put(17, &r) == 2;
    fail_after = -1;
    bad += check("failed first preset save restores empty bank", ok && !memcmp(&up_bank[1], &bank, sizeof bank));
    bad += check("preset initial save", up_put(3, &r) == 0 && up_used(3));
    bank = up_bank[0];
    before = up_gen;
    r.sid[0] = 77;
    fail_after = 1;
    ok = up_put(3, &r) == 2;
    fail_after = -1;
    bad += check("failed preset save reloads the committed bank", ok && up_gen == before + 1 &&
                  !memcmp(&up_bank[0], &bank, sizeof bank));
    favorite_set(NENGINES, 3, 1);
    fail_after = 0;
    ok = up_put(3, 0) == 2;
    fail_after = -1;
    bad += check("failed preset erasure retains both the sound and its favorite", ok && up_used(3) &&
                  favorite_has(NENGINES, 3) && !memcmp(&up_bank[0], &bank, sizeof bank));
    memset(&up_bank[0], 0, sizeof up_bank[0]);
    up_boot();
    bad += check("failed preset save keeps old flash", !memcmp(&up_bank[0], &bank, sizeof bank));
    trk[0].user = 4;
    before = up_gen;
    fail_after = 0;
    ok = up_put(3, 0) == 2;
    fail_after = -1;
    bad += check("failed preset erase keeps record and loaded label", ok && trk[0].user == 4u && up_gen == before + 1 &&
                  !memcmp(&up_bank[0], &bank, sizeof bank));
    bad += check("successful preset erase clears loaded label", up_put(3, 0) == 0 && !up_used(3) && !trk[0].user);
    before = erases;
    transport_req = 1;
    bad += check("pending PLAY: preset save blocked", up_put(3, &r) == 2 && erases == before && !up_used(3));
    transport_req = 0;
    bad += check("preset invalid slot blocked before access", up_put(UP_SLOTS, &r) == 1 && erases == before);
    song.playing = 0; transport_req = 1; irq_start_race = 1;
    bad += check("PLAY consumed before the save snapshot still blocks a project write",
                  project_save(1) != 0 && irq_races == 1u && song.playing && !transport_req && erases == before);
    song.playing = 0; transport_req = 1; irq_start_race = 1;
    bad += check("PLAY consumed before the preset snapshot still blocks a bank write",
                  up_put(3, &r) == 2 && irq_races == 2u && song.playing && !transport_req && erases == before);
    song.playing = 0; transport_req = 1; irq_start_race = 1;
    settings.palette = 4;
    settings_save();fm1_ms += SETTINGS_IDLE_MS;settings_poll();
    bad += check("PLAY consumed before the settings snapshot defers the write",
                  irq_races == 3u && song.playing && !transport_req && persist_pending && erases == before);
    reset();settings_init();settings_save();fm1_ms+=SETTINGS_IDLE_MS;settings_poll();before=erases;
    ok=1;
    for(unsigned i=0;i<20;i++){fm1_ms+=50;settings.lowcut=(i+1)%3;settings_save();ok&=erases==before;}
    fm1_ms+=999;settings_poll();ok&=erases==before&&persist_pending;
    fm1_ms++;settings_poll();
    bad+=check("20 rapid settings edits produce exactly one durable write after the last edit",ok&&erases==before+1&&!persist_pending&&persist_saved.lowcut==settings.lowcut);
    before=erases;uint32_t original=settings.lowcut;
    settings.lowcut=(original+1)%3;settings_save();fm1_ms+=500;settings.lowcut=original;settings_save();
    fm1_ms+=1000;settings_poll();bad+=check("reverting a queued edit cancels the write entirely",erases==before&&!persist_pending);
    settings.lowcut=(original+1)%3;settings_save();fm1_ms+=SETTINGS_IDLE_MS;fm1_in.notes=1;settings_poll();
    ok=erases==before&&persist_pending;fm1_in.notes=0;trk[0].v[0].active=1;settings_poll();ok&=erases==before;
    trk[0].v[0].active=0;project_transfer_busy=1;settings_poll();ok&=erases==before;
    project_transfer_busy=0;fm1_in.buttons=1;settings_poll();ok&=erases==before;fm1_in.buttons=0;settings_poll();
    bad+=check("automatic settings writes wait for released keys, voice tails, transfers and buttons",ok&&erases==before+1&&!persist_pending);before=erases;
    CPU2_BYTE^=1u;settings_save();bad+=check("restart-critical CPU changes commit before showing RESTART",erases==before+1&&!persist_pending&&persist_saved.s.cpu==CPU2_BYTE);
    before=erases;CPU2_BYTE^=1u;erase_error=1;settings_save();
    ok=persist_pending==2&&erases==before+1;before=erases;settings_poll();ok&=erases==before;
    fm1_ms+=999;settings_poll();ok&=erases==before;erase_error=0;fm1_ms++;settings_poll();
    bad+=check("restart-critical failure still obeys the retry interval",ok&&erases==before+1&&!persist_pending);
#if UNDERTOW_CPU2 && CPU2_DEFAULT
    {
        sks_t saved;
        uint8_t fell;
        reset(); settings_init();
        CPU2_BYTE = 0x1Au; SETTINGS_REV_BYTE = 0;
        settings_save(); fm1_ms += SETTINGS_IDLE_MS; settings_poll();
        CPU2_BYTE = cpu_boot_byte(CPU2_BYTE, &SETTINGS_REV_BYTE, 0, &fell);
        settings_save(); fm1_ms += SETTINGS_IDLE_MS; settings_poll();
        ok = !fell && CPU2_BYTE == 0x1Bu && (persist_saved.s.set_rev & SETTINGS_TWO_CORE_DEFAULT);
        CPU2_BYTE &= (uint8_t)~1u;
        settings_save(); fm1_ms += SETTINGS_IDLE_MS; settings_poll();
        saved = persist_saved;
        CPU2_BYTE = SETTINGS_REV_BYTE = 0;
        ok &= settings_import(&saved, sizeof saved);
        CPU2_BYTE = cpu_boot_byte(CPU2_BYTE, &SETTINGS_REV_BYTE, 0, &fell);
        bad += check("one-time two-core migration persists, and a saved one-core fallback stays disabled",
                     ok && !fell && CPU2_BYTE == 0x1Au);
    }
#endif
#if !BOARD_SMK37
    {
        sks_t saved;
        uint8_t fell;
        for (unsigned old_fixed = 0; old_fixed < 2; old_fixed++) {
            reset(); settings_init();
            SETTINGS_REV_BYTE = 0xf1u | SETTINGS_TWO_CORE_DEFAULT;
            ui_prefs = PREF_LARGE | (old_fixed ? PREF_USB_FIXED : 0u);
            CPU2_BYTE = 0x1au;
            settings_save(); fm1_ms += SETTINGS_IDLE_MS; settings_poll();
            ok = usb_level_migrate();
            usb_level_apply();
            ok &= fx_usb_auto && !fx_usb_fixed && (ui_prefs == PREF_LARGE);
            ok &= SETTINGS_REV_BYTE == (0xf1u | SETTINGS_TWO_CORE_DEFAULT |
                                        SETTINGS_USB_AUTO_DEFAULT | SETTINGS_USB_AUTO);
            settings_save(); fm1_ms += SETTINGS_IDLE_MS; erase_error = 1; settings_poll();
            ok &= persist_pending == 2;
            erase_error = 0; fm1_ms += SETTINGS_IDLE_MS; settings_poll();
            saved = persist_saved;
            ok &= !persist_pending && saved.s.set_rev == SETTINGS_REV_BYTE;
            for (unsigned mode = 0; mode < 3; mode++) {
                menu_put(MI_USB, mode);
                settings_save(); fm1_ms += SETTINGS_IDLE_MS; settings_poll();
                saved = persist_saved;
                SETTINGS_REV_BYTE = ui_prefs = 0;
                ok &= settings_import(&saved, sizeof saved);
                ok &= !usb_level_migrate() && menu_get(MI_USB) == mode;
                ok &= (SETTINGS_REV_BYTE & 0xf1u) == 0xf1u && (ui_prefs & PREF_LARGE);
#if UNDERTOW_CPU2
                CPU2_BYTE = cpu_boot_byte(CPU2_BYTE, &SETTINGS_REV_BYTE, 1, &fell);
                ok &= !fell && !(CPU2_BYTE & 1u);
#else
                (void)fell;
#endif
            }
            bad += check("USB AUTO migration persists once, retries failures, preserves bits and all choices", ok);
        }
#if UNDERTOW_CPU2 && CPU2_DEFAULT
        reset(); settings_init();
        CPU2_BYTE = 0x18u; SETTINGS_REV_BYTE = 0x80u; ui_prefs = PREF_USB_FIXED;
        settings_save(); fm1_ms += SETTINGS_IDLE_MS; settings_poll();
        CPU2_BYTE = cpu_boot_byte(CPU2_BYTE, &SETTINGS_REV_BYTE, 1, &fell);
        if (fell) CPU2_BYTE &= (uint8_t)~1u;
        ok = fell && usb_level_migrate();
        settings_save(); fm1_ms += SETTINGS_IDLE_MS; settings_poll();
        saved = persist_saved;
        CPU2_BYTE = SETTINGS_REV_BYTE = ui_prefs = 0;
        ok &= settings_import(&saved, sizeof saved);
        CPU2_BYTE = cpu_boot_byte(CPU2_BYTE, &SETTINGS_REV_BYTE, 0, &fell);
        ok &= !fell && !(CPU2_BYTE & 1u) && !usb_level_migrate() && usb_level_mode() == 2;
        bad += check("simultaneous CPU crash fallback and USB migration persist independently", ok);
#endif
    }
#endif
    printf("%s\n", bad ? "PERSISTENCE TEST FAILED" : "persistence test passed");
    return bad != 0;
}
