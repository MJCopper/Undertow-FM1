/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* ------------------------------------------------------------ pages --- */
enum { FAM_HOME, FAM_ENV, FAM_LFO, FAM_FX, FAM_SCL, FAM_EDIT, FAM_GLO, FAM_SAVE, FAM_ARP, FAM_SEQ, FAM_TRK,
       FAM_COUNT };
enum { SC_TRACK, SC_GLOBAL, SC_ENGINE, SC_STEP, SC_TRK };   /* SC_TRK: the TRACKS page (ui_input.c tracks_edit) */
enum { GR_NONE, GR_ADSR, GR_LFO, GR_STEPS, GR_ARP, GR_SCALE, GR_FX, GR_ROLL, GR_BROWSE, GR_SLOTS, GR_USER, GR_TRK,
       GR_SLCR, GR_MOD,
       GR_FEEL,                    /* (Undertow 2.0, D) SEQ > FEEL: CHANCE RATCHET NUDGE TYPE of the selection (ui.c nsel), on
                                    * the tiles (a DRUM track: the grid); CHANCE's and PLAY's before */
       GR_CHORD, GR_SLICES,
       GR_EVENTS,                  /* SEQ > AUTOMATION ((Undertow U3, R5) the list, AUTO LIST's, and its own row: ui_events.c;
                                    * SAVE > TOOLS (R3) and the AUTOMATION page of before are gone) */
       GR_BANK,                    /* (Undertow) SAVE > PATTERNS: the bank's 16 slots of the track (bank.c) */
       GR_DUCK,                    /* (Undertow) FX > DUCK: the track's level over a bar of its source's hits */
       GR_SONG,                    /* (Undertow phase 5) SEQ > SONG: the tracks' lists (bank.c), ENTRY PATTERN REPS SONG */
       GR_DXSND,                   /* (Undertow phase 7, 8) EDIT > SOUND: a sound of the DRUM-X kit, the sheet (ui_dx.c) */
       GR_LANES,                   /* (Undertow U3, R6) EDIT > LANES (DRUM): the eight lane levels, KNOB 1 the lane (ui.lane) */
       GR_DELAY, GR_REVERB, GR_CHORUS, GR_GLOBAL, GR_VOICE, GR_VOICE2,   /* ((2.0) ENV DEST LFO DEST: MOD) */
       GR_ARP2,                    /* (Undertow U5, V1) the pages' own graphs, the scope's before (ui_pgraph.c); ARP 2: ARP's */
       GR_FMOP, GR_FMALL,          /* (FM6 LAB) EDIT > OPERATOR and ALL OPS: FM6's patch, two sheets (ui_fm6.c) */
       GR_DRIVE,                   /* (Undertow phase 9) FX > DRIVE: the TYPE's transfer at the drive (ui_pgraph.c) */
       GR_INS,                     /* (Undertow 1.3) FX > INSERT: its TYPE's transfer or sweep (ui_pgraph.c graph_insert) */
       GR_SMIX,                    /* (Undertow, #21) EDIT > SAMPLES: a user sample's LEVEL, REVERB, DELAY (ui.c smx_zone) */
       GR_LMIX,                    /* (2.0, #36, the user's pick 1A) EDIT > LANE MIX: a kit's lane levels and pans */
       GR_FOLLOW,                  /* (2.1) SCL > FOLLOW: the chord it follows, as CHORD's (ui_graph.c graph_follow) */
       GR_ARPSTEP,                 /* (custom) ARP > ARP STEP: the arp's step pattern, a sheet (ui_arp.c) */
       GR_FXDLY, GR_FXREV,         /* (2.5) FX > DELAY, REVERB: the track's send beside the bus's own (page_desc) */
       GR_TFLT,
       GR_MB, GR_ARPSEQ };          /* (custom) GLO > MULTI, MB LOW MID HIGH: the bands, live (ui_pgraph.c graph_mb) */

typedef struct {
    const char *title;
    uint8_t fam, scope, graph;
    uint8_t id[4];               /* param ids; 0xFF = empty slot */
    uint8_t editor;   /* Adjacent rows with the same nonzero identity share a display. */
} page_t;
enum { ED_NONE, ED_ENV, ED_LFO, ED_FILTER, ED_INSERT, ED_DELAY, ED_SEND_DLY,
       ED_SEND_REV, ED_HARMONY, ED_VOICE, ED_MB, ED_PATTERN, ED_SYNTH, ED_COUNT };
#define DELAY_ROWS(f,e) {"DELAY", f, SC_GLOBAL, GR_DELAY, {G_DTIME,G_DFDBK,G_DCOLOR,G_DMIX}, e}, \
                        {"DELAY", f, SC_GLOBAL, GR_DELAY, {G_DMODE,255,255,255}, e}
#define REVERB_ROW(f,e) {"REVERB", f, SC_GLOBAL, GR_REVERB, {G_RTYPE,G_RSIZE,G_RDAMP,255}, e}

/* (Undertow U3, the UX review's structure) the order a family's button and SELECT step its pages in. FX holds the track's
 * effects; the buses everyone shares are GLO's, after MIXER (N4); SEQ goes by task, SONG last (N2); SYSTEM (R2: ROUT and
 * CPU in the MENU, CLK and TUNE too, R8: the unit's settings), SAVE > TOOLS (R3), AUTOMATION's own page (R5: the list's
 * top row) and LANES 2 (R6: one LANES page) are gone */
static const page_t PAGES[] = {
    {"ENV", FAM_ENV, SC_TRACK, GR_ADSR, {P_ATK, P_DEC, P_SUS, P_REL}, ED_ENV},
    {"ENV MOD", FAM_ENV, SC_TRACK, GR_ADSR, {P_EG2_ATK, P_EG2_DEC, P_EG2_SUS, P_EG2_REL}, ED_ENV},   /* (Undertow phase 9) MOD's ENV2 */
    {"LFO", FAM_LFO, SC_TRACK, GR_LFO, {P_LRATE, P_LWAVE, P_LPHASE, P_LFADE}, ED_LFO},
    {"LFO", FAM_LFO, SC_TRACK, GR_LFO, {P_LSYNC, P_LTRIG, P_LPOL, P_ESYNC}, ED_LFO},   /* (1.3, #16) SYNC TRIG POLARITY; (2.0)
                                                                               * ENV SYNC, ENV DEST's of before */
    {"MOD", FAM_LFO, SC_TRACK, GR_MOD, {0xFF, P_M1SRC, P_M1DST, P_M1AMT}},   /* KNOB 1: the route (mod_ui_route; (2.0,
                                                                         * D 1A) LFO DEST and ENV DEST are its first 7) */
    {"FX", FAM_FX, SC_TRACK, GR_FX, {P_DIST, P_CHOR, P_DLY, P_REV}},
    {"DELAY", FAM_FX, SC_TRACK, GR_FXDLY, {P_DLY,255,255,255}, ED_SEND_DLY},
    DELAY_ROWS(FAM_FX, ED_SEND_DLY),
    {"REVERB", FAM_FX, SC_TRACK, GR_FXREV, {P_REV,255,255,255}, ED_SEND_REV},
    REVERB_ROW(FAM_FX, ED_SEND_REV),
    {"DRIVE", FAM_FX, SC_TRACK, GR_DRIVE, {P_DIST, P_DTYPE, P_DTONE, P_DCHR}},   /* (Undertow phase 9) DIST's TYPE, TONE */
    {"FILTER", FAM_FX, SC_TRACK, GR_TFLT, {P_FTYPE, P_FCUT, P_FRES, P_FCHR}, ED_FILTER},   /* (custom) the track FILTER (flt.c) */
    {"FILTER", FAM_FX, SC_TRACK, GR_TFLT, {P_FDRV, P_FBLND, P_ED_FLT, P_LD_FLT}, ED_FILTER},
    {"INSERT", FAM_FX, SC_TRACK, GR_INS, {P_ITYPE, P_IA, P_IB, P_IC}, ED_INSERT},
    {"INSERT", FAM_FX, SC_TRACK, GR_INS, {P_IMIX,255,255,255}, ED_INSERT},
    {"SLICER", FAM_FX, SC_TRACK, GR_SLCR, {P_SLCR, P_SLPAT, P_SLRATE, P_SLDEPTH}},
    {"DUCK", FAM_FX, SC_TRACK, GR_DUCK, {P_DKSRC, P_DKAMT, P_DKREL, 0xFF}},   /* (Undertow) ducking (duck.c) */
    {"SCALE", FAM_SCL, SC_TRACK, GR_SCALE, {P_ROOT, P_SCALE, P_QUANT, P_TRANS}, ED_HARMONY},   /* ((#8) was SCL) */
    {"CHORD", FAM_SCL, SC_TRACK, GR_CHORD, {P_CHRD, P_VOIC, P_STRUM, P_SDIR}, ED_HARMONY},   /* SEL again: the chord keys (chord.c);
                                                                          * (2.5) STRUM, its DIR (voice.c) */
    {"FOLLOW", FAM_SCL, SC_TRACK, GR_FOLLOW, {P_FOLLOW, P_FMODE, P_FNOTE, 0xFF}, ED_HARMONY},   /* (2.1) again: the chord follow */
    {"EDIT 1", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E0, P_E1, P_E2, P_E3}, ED_SYNTH},
    {"EDIT 2", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E4, P_E5, P_E6, P_E7}, ED_SYNTH},
    {"OPERATOR", FAM_EDIT, SC_TRACK, GR_FMOP, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (FM6 LAB) FM6 only: an operator's values */
    {"ALL OPS", FAM_EDIT, SC_TRACK, GR_FMALL, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (FM6 LAB) FM6 only: the voice's (ui_fm6.c) */
    {"SYNTH 3", FAM_EDIT, SC_TRACK, GR_NONE, {P_SYSUB, P_SYSUBO, P_SYXMOD, P_SYDRFT}, ED_SYNTH},   /* (custom) SYNTH only: SUB,
                                                                         * X-MOD (OberVave's), DRIFT (its VINTAGE) */
    {"ACID", FAM_EDIT, SC_TRACK, GR_NONE, {P_SYACC, P_SYADEC, P_SYMUF, P_GLIDE}, ED_SYNTH},
    {"MODAL", FAM_EDIT, SC_TRACK, GR_NONE, {P_SYMBRT, P_SYMPOS, 0xFF, 0xFF}, ED_SYNTH},   /* (custom) SYNTH only: MODAL's BRIGHT,
                                                                         * POSITION (after Rings') */
    {"POLY MOD", FAM_EDIT, SC_TRACK, GR_NONE, {P_SYPME, P_SYPMB, P_SYPMD, P_SYBLOW}, ED_SYNTH},   /* (custom) SYNTH only: the
                                                                         * Prophet-5's POLY MOD, OSC B's LOW */
    {"FILTER B", FAM_EDIT, SC_TRACK, GR_NONE, {P_SYF2, P_SYF2O, P_SYBST, P_SYPNCH}, ED_SYNTH},   /* (custom) SYNTH only: the
                                                                         * Virus's second filter, saturation, punch */
    {"LANES", FAM_EDIT, SC_TRACK, GR_LANES, {0xFF, 0xFF, 0xFF, 0xFF}},   /* DRUM only: LANE, its LEVEL TUNE DECAY
                                                                         * (page_desc) */
    {"SOUND", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},     /* (Undertow phase 7, 8) DRUM-X only: a sound of the
                                                                         * project's kit on one sheet (ui_dx.c) */
    {"LANE MIX", FAM_EDIT, SC_TRACK, GR_LMIX, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (2.0, #36) DRUM and DRUM-X: LANE, its LEVEL
                                                                         * and PAN (page_desc) */
    {"OP1 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM1_ATK, P_FM1_DEC, P_FM1_SUS, P_FM1_REL}},
    {"OP2 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM2_ATK, P_FM2_DEC, P_FM2_SUS, P_FM2_REL}},
    {"OP3 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM3_ATK, P_FM3_DEC, P_FM3_SUS, P_FM3_REL}},
    {"OP4 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM4_ATK, P_FM4_DEC, P_FM4_SUS, P_FM4_REL}},
    {"OP LEVEL", FAM_EDIT, SC_TRACK, GR_NONE, {P_FM1_LEVEL, P_FM2_LEVEL, P_FM3_LEVEL, P_FM4_LEVEL}},
    {"VOICE", FAM_EDIT, SC_TRACK, GR_VOICE, {P_VOICE, P_GLIDE, P_GLMODE, P_PRIO}, ED_VOICE},
    {"VOICE", FAM_EDIT, SC_TRACK, GR_VOICE2, {P_ALLOC, P_DETUNE, P_SPRD, P_USTK}, ED_VOICE},   /* ((U3, R4) PAN MUTE: MIXER's;
                                                                                     * (1.3) SPREAD) */
    {"MIXER", FAM_TRK, SC_TRK, GR_TRK, {0, 1, 2, 3}},   /* GLO button; LEVEL PAN REV MUTE */
    DELAY_ROWS(FAM_GLO, ED_DELAY),
    REVERB_ROW(FAM_GLO, ED_NONE),
    {"CHORUS", FAM_GLO, SC_GLOBAL, GR_CHORUS, {G_CRATE, G_CDEPTH, G_CMODE, G_CFDBK}},   /* ((phase 9) MODE, FEEDBACK) */
    {"GLOBAL", FAM_GLO, SC_GLOBAL, GR_GLOBAL, {G_BPM, G_SWING, 0xFF, 0xFF}},   /* ((U3, R8) CLK TUNE: the MENU's) */
    {"MULTI", FAM_GLO, SC_GLOBAL, GR_MB, {G_MBMIX, G_MBXLO, G_MBXHI, G_MBUP}, ED_MB},   /* (custom) the master's 3 bands: fx.c;
                                                                                  * after GLOBAL, its place kept) */
    {"MB LOW", FAM_GLO, SC_GLOBAL, GR_MB, {G_MBAMT0, G_MBATK0, G_MBREL0, G_MBGAIN0}, ED_MB},
    {"MB MID", FAM_GLO, SC_GLOBAL, GR_MB, {G_MBAMT1, G_MBATK1, G_MBREL1, G_MBGAIN1}, ED_MB},
    {"MB HIGH", FAM_GLO, SC_GLOBAL, GR_MB, {G_MBAMT2, G_MBATK2, G_MBREL2, G_MBGAIN2}, ED_MB},
    {"PROJECT", FAM_SAVE, SC_GLOBAL, GR_SLOTS, {G_SLOT, 0xFF, G_LOAD, G_SAVE}},
    {"USER SOUNDS", FAM_SAVE, SC_GLOBAL, GR_USER, {0xFF, 0xFF, 0xFF, 0xFF}},       /* user presets: SLOT LOAD ERASE SAVE */
    {"PATTERNS", FAM_SAVE, SC_GLOBAL, GR_BANK, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (Undertow phase 5) the pool: PATTERN LEN USED CLEAR */
    {"ARP", FAM_ARP, SC_TRACK, GR_ARPSEQ, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"NOTES", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},   /* (Undertow 2.0, D: STEP ROLL CHANCE PLAY as two pages) the roll:
                                                         * PITCH START LENGTH VELOCITY of the selection (a DRUM track:
                                                         * the grid, LANE HIT ACC VELOCITY); PRESETS the step */
    {"FEEL", FAM_SEQ, SC_STEP, GR_FEEL, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"PATTERN", FAM_SEQ, SC_TRACK, GR_STEPS, {P_SLEN, P_SDIV, P_SSWING, P_SGATE}, ED_PATTERN},
    {"PATTERN", FAM_SEQ, SC_TRACK, GR_STEPS, {P_DIR,P_RTVEL,255,255}, ED_PATTERN},
    {"AUTOMATION", FAM_SEQ, SC_TRACK, GR_EVENTS, {0xFF, 0xFF, 0xFF, 0xFF}},   /* 1.1.5's AUTO LIST: the locks and events */
    {"SONG", FAM_SEQ, SC_TRACK, GR_SONG, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (Undertow phase 5) the lists (ui_input.c song_knob) */
};
#define NPAGES (sizeof(PAGES) / sizeof(PAGES[0]))
/* (2.0, D 1A) the MOD page: the route KNOB 1 picks (0..10): the seven fixed routings (LFO DEST's and ENV DEST's of
 * before: the LFO to PITCH CUT SHAPE AMP, the ENV to PITCH CUT SHAPE), whose AMOUNT alone turns, then the matrix's
 * four slots (MOD_SLOT0 on), their SOURCE DEST AMOUNT */
#define MOD_ROUTES 11u
#define MOD_SLOT0 7u
static const uint8_t MOD_FIXED[MOD_SLOT0] = {P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP, P_ED_PIT, P_ED_FLT, P_ED_SHP};
static uint8_t mod_ui_route;
static uint32_t page_lane(void);   /* (Undertow U3, R6) EDIT > LANES, (2.0) LANE MIX: the lane KNOB 1 picked (ui.c) */


static const param_desc_t *page_desc(const page_t *pg, uint32_t slot, int16_t **valp)
{
    uint32_t id = pg->graph == GR_LMIX ? (slot == 1u ? P_LN0 + page_lane() : slot == 2u ? P_LPAN0 + page_lane() :
                                          slot == 3u && TSEL->eng_req % NENGINES == ENGI_DRUM ? P_LMDL0 + page_lane() : 0xFFu) :
                  pg->graph != GR_LANES ? pg->id[slot] : slot == 1u ? P_LN0 + page_lane() :   /* (LANES: its LEVEL, */
                  slot == 2u ? P_LTUNE0 + page_lane() : slot == 3u ? P_LDECAY0 + page_lane() : 0xFFu;   /* (phase 9)
                                                       * TUNE, DECAY; (2.0) LANE MIX: LEVEL, PAN) */
    if (id == 0xFFu || (pg->editor == ED_FILTER && pg->id[0] == P_FDRV && slot >= 2 && !drum_engine(TSEL->eng_req))) {
        *valp = 0;
        return 0;
    }
    if (pg->graph == GR_FXDLY || pg->graph == GR_FXREV) {
        static const param_desc_t SEND = PD("SEND", F_PCT, 0, 127, 0);
        *valp = &TSEL->p[id];
        return &SEND;
    }
    if (pg->scope == SC_STEP || pg->scope == SC_TRK) {
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_GLOBAL) {
        *valp = &song.g[id];
        return &GP[id];
    }
    if (pg->graph == GR_MOD) {                        /* the route shown: a fixed one's AMOUNT, a slot's SRC DST AMT */
        if (mod_ui_route < MOD_SLOT0 && slot != 3u) {
            *valp = 0;
            return 0;
        }
        id = mod_ui_route < MOD_SLOT0 ? MOD_FIXED[mod_ui_route] : id + 3u * (mod_ui_route - MOD_SLOT0);
    }
    *valp = &TSEL->p[id];
    return track_desc(TSEL, id);
}
