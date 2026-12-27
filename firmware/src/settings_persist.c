/* SPDX-License-Identifier: GPL-3.0-only */
/* Current settings only. Incompatible records are ignored; no migration or save-on-boot. */
typedef struct {                               /* Undertow's settings: favorites.factory[15][0..31] in RAM, in its order */
    uint8_t restore_slot, restore_clean[4];    /* RESTORE LAST: the slot + 1 (0 none), the music's value then (project.c) */
    uint8_t cpu;                               /* bit 0 CPU 2 CORES, 1 STEP PREVIEW, 2 retired, 3..7 remote channel */
    uint8_t mch[6];                            /* T1..T6 CHANNEL (ui.c ui_mch) */
    uint8_t smk_kv, smk_master;                /* (SMK-37) KEY VELOCITY, MASTER's level / 4 + 1 (ui.c SMK_*_BYTE) */
    uint8_t cpal, playhead, ret, midi;         /* THEME CUSTOM's flags (CPAL_BYTE), PLAYHEAD LINE, RETURN (RET_BYTE),
                                                * (2.2) MENU > MIDI's switches (ui.c MIDI_BYTE) */
    uint8_t unit_g[3];                         /* the unit's CLOCK, MIDI IN, TUNE (ui.c ui_unit_g) */
    uint8_t ptag, hints_off, set_rev, rsv24;   /* PRESETS' LIST type, HINTS OFF, the one-time changes; (24: RAM's mark) */
    uint8_t perf_keys, launch, scr, rec;       /* PERFORM KEYS, LAUNCH, SCREEN OFF, CLICK .. FEEL (ui_rec_prefs) */
    uint8_t style, prefs, layers;              /* (STYLE, retired: as saved), MENU's flags (ui_prefs), the layers seen */
} sks_undertow_t;
typedef struct {
    uint32_t magic, palette, lowcut, zoom, bold;
    panel_t panel;
    uint8_t fav[15][32];                       /* each engine's starred presets */
    uint32_t fav_user, fav_filter;
    sks_undertow_t s;
    uint8_t cpal_cols[22];                     /* THEME CUSTOM's colours (ui.c CPAL_COLS: favorites.factory[14][8..29]) */
    uint8_t ml[30];                            /* MIDI LEARN's map (midi_learn.c ml_tab: favorites.factory[1][2..31]) */
    uint8_t room[32];
} sks_t;
#define SKS_MAGIC 0x534B5331u                  /* "SKS1" */
_Static_assert(sizeof(sks_undertow_t) == 32u && ENGI_DIGITAL == 1u, "SKS1: favorites.factory[15], MIDI LEARN in row 1");

static void sks_pack(sks_t *s, const uint8_t (*ff)[32], uint32_t user, uint32_t filter)
{
    memcpy(s->fav, ff, sizeof s->fav);
    memset(&s->fav[ENGI_DIGITAL][2], 0, sizeof s->ml);
    memset(&s->fav[14][8], 0, sizeof s->cpal_cols);
    s->fav_user = user;
    s->fav_filter = filter;
    memcpy(&s->s, ff[15], sizeof s->s);
    s->s.cpu &= (uint8_t)~4u;
    s->s.rsv24 = 0;
    memcpy(s->cpal_cols, &ff[14][8], sizeof s->cpal_cols);
    memcpy(s->ml, &ff[ENGI_DIGITAL][2], sizeof s->ml);
}
/* Load exactly the current named settings record. */
static int settings_import(void *b, int n)
{
    sks_t *s = (sks_t *)b;
    if (n != (int)sizeof *s || s->magic != SKS_MAGIC) return 0;
#if UNDERTOW_USB_HOST
    undertow_host_setting = s->room[0] == 0x48u;
#endif
    settings.magic = SETTINGS_MAGIC;
    settings.palette = palette_from_stored(s->palette);
    settings.lowcut = s->lowcut <= 2u ? s->lowcut : 0;
    settings.zoom = s->zoom;
    settings_hold = (uint8_t)hold_from_stored(s->bold);
#if BOARD_SMK37
    settings_leds = (uint8_t)leds_from_stored(s->zoom);
#else
    settings_leds = LEDS_DIM;
#endif
    if (panel_valid(&s->panel)) panel = s->panel;
    memcpy(favorites.factory, s->fav, sizeof s->fav);
    memcpy(favorites.factory[15], &s->s, sizeof s->s);
#if BOARD_SMK37
    if (favorites.factory[15][12] >= SMK_KV_N) favorites.factory[15][12] = SMK_KV_DYN;
#endif
    if (favorites.factory[15][21] >= 8u) favorites.factory[15][21] = 0; /* invalid current LIST type */
    memcpy(&favorites.factory[14][8], s->cpal_cols, sizeof s->cpal_cols);
    memcpy(&favorites.factory[ENGI_DIGITAL][2], s->ml, sizeof s->ml);
    favorites.user = s->fav_user; favorites.filter = s->fav_filter == 1u;
    favorites.factory[15][14] = 0;
    return 1;
}

/* Start with the last imported/saved object, including fields owned by a
 * feature absent from this build. No save-on-boot or extra flash writes. */
static void settings_export(sks_t *s)
{
    s->magic = SKS_MAGIC;
#if UNDERTOW_USB_HOST
    s->room[0] = undertow_host_setting ? 0x48u : 0u;
#endif
    settings.palette = UI_UNDERTOW_INDEX;
    s->palette = palette_to_stored(UI_UNDERTOW_INDEX);
    s->lowcut = settings.lowcut;
#if BOARD_SMK37
    s->zoom = settings.zoom = leds_to_stored(settings.zoom, settings_leds);
#else
    s->zoom = settings.zoom;
#endif
    s->panel = panel;
    s->bold = hold_to_stored(s->bold, settings_hold);
    sks_pack(s, (const uint8_t (*)[32])favorites.factory, favorites.user, favorites.filter);
}
