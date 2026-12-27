/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* UNDERTOW: one compilation unit (the HAL is header-only). Each file uses what the files above it
 * define, so the order matters. */

#include "fm1_cc.h"              /* BOARD_SMK37, SMK_MODEL: the board this build is for */

/* ---------------------------------------------------- build options --- */
/* build.py: UNDERTOW_<NAME>=0 / 1 in the environment overrides these. Elsewhere: UNDERTOW_SLICE, 0
 * (core.h: the optional SLICE engine), UNDERTOW_ICONS (icons.c, the parameter icons; on by default),
 * UNDERTOW_OTA_RAMONLY (ota.c). */
#ifndef UNDERTOW_FLASH
#define UNDERTOW_FLASH 1          /* flash driver + storage.c: settings, projects, user presets */
#endif
#ifndef UNDERTOW_OTA
#define UNDERTOW_OTA 1            /* M-UPGRADE update entry and the editor SysEx; needs UNDERTOW_FLASH */
#endif
#ifndef UNDERTOW_OTA_DRYRUN
#define UNDERTOW_OTA_DRYRUN 0     /* 1 = stage, ask "success", then undo: no record, no reset */
#endif
#ifndef UNDERTOW_CDC
#define UNDERTOW_CDC 1            /* USB CDC-ACM serial console */
#endif
#ifndef UNDERTOW_UAC
#define UNDERTOW_UAC 1            /* USB audio input: the master output, 16-bit stereo 44.1 kHz (usb.c) */
#endif
#ifndef UNDERTOW_UAC_TONE
#define UNDERTOW_UAC_TONE 0       /* bench: the USB input sends test triangles instead of the music */
#endif
#ifndef UNDERTOW_UART
#if BOARD_SMK37
#define UNDERTOW_UART 0           /* SMK-37 Pro: the TRS jack is MIDI OUT (UART1 TX, PC7), no MIDI IN; PH8 is a key-matrix
                                  * row there and must never become UART RX */
#else
#define UNDERTOW_UART 1           /* TRS MIDI IN on UART1 / PH8 */
#endif
#endif
#if BOARD_SMK37 && UNDERTOW_UART
#error "BOARD_SMK37: midi_uart.c is the FM-1 MIDI IN driver (RX on PH8, a key-matrix row on the SMK)"
#endif
#ifndef UNDERTOW_ID
#if BOARD_SMK37
#define UNDERTOW_ID SMK_MODEL "_700"   /* package identity (build.py: the .fwsc marker string) */
#else
#define UNDERTOW_ID "FM-1_74200"    /* package identity (build.py: the .fwsc marker string) */
#endif
#endif
#ifndef UNDERTOW_VERSION
#define UNDERTOW_VERSION "v1.5"       /* Undertow's; shown in the menu, the console and the editor; build.py --release X.Y */
#endif
#if UNDERTOW_OTA && !UNDERTOW_FLASH
#error "UNDERTOW_OTA needs UNDERTOW_FLASH"
#endif
#ifndef UNDERTOW_CAST
#define UNDERTOW_CAST UNDERTOW_OTA     /* (Undertow Studio) the cast (cast.c); the SMK-37's own controls too (X V D A) */
#endif
#ifndef UNDERTOW_CPU2
#define UNDERTOW_CPU2 1           /* (Undertow 1.3, as Undertow 1.6.1) 1: the second core is built in and renders some tracks when
                                  * MENU > SYSTEM > CPU is 2 CORES (default on FM-1; hal/fm1_cpu1.h, fx.c
                                  * mix_block). 0 (UNDERTOW_CPU2=0 build.py): none of it (no core 1 stack, waiting loop or
                                  * buffers). (The same default: core.h) */
#endif
#ifndef UNDERTOW_ADAPTIVE
#define UNDERTOW_ADAPTIVE (UNDERTOW_CPU2 && !BOARD_SMK37)
#endif
#ifndef UNDERTOW_PEAK_TRACE
#define UNDERTOW_PEAK_TRACE (UNDERTOW_CPU2 && !BOARD_SMK37)
#endif
#define FM1_CPU1_USED UNDERTOW_CPU2   /* hal/fm1_sys.h: the second core is built in; every reset holds it first (its
                                      * waiting loop is in RAM the ROM and the SPL use at boot) */
/* (Undertow) audio code run from RAM (.ram_hot, app.ld), out of the XIP cache: the FX layer's (perform.c). From XIP it
 * shared the cache with the engines: on the unit, REPEAT 1/32 held cost +6 % CPU alone but +15 % under six busy
 * tracks (late halves, voices shed); 2 % by instruction count (the emulator). (2.5) And a track's block, on either core
 * (fx.c mix_part, c1_parts: the voices' loop with what it calls each block, the matrix, SPREAD, DUCK, DRIVE, ENV 2, ENV
 * SYNC, a kit's lane pans; 16 voices made the slowest block 86 % of a half): the engines' renders, the INSERT, the
 * SLICER's steps stay in XIP (AUDIO_FAR or a pointer). Never runs with the flash busy (the
 * audio ISR is off then), so it may call XIP code. Only here, the unit's build: core.h leaves it empty elsewhere.
 * RAM and XIP are over 4 MB apart, beyond a direct call's reach (fm1_flash.h FL_FAR): a call between them goes
 * through a pointer the compiler cannot fold back, AUDIO_FAR (the linker refuses a direct one). flatten: this clang
 * inlines nothing into a function of another section by itself, and the helpers (dsp.c clamp, perform.c pf_mix ..)
 * left as calls would be calls to XIP; flatten inlines them there only, the rest of the image as it was */
#define AUDIO_RAM __attribute__((section(".ram_hot"), flatten))
static inline __attribute__((always_inline)) void *audio_far(void *p) { void *volatile q = p; return q; }
#define AUDIO_FAR(fn) ((__typeof__(&fn))audio_far((void *)&fn))

/* ------------------------------------------------------------- HAL --- */
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#if UNDERTOW_CPU2
#include "fm1_cpu1.h"
#define UNDERTOW_DEVICE_CPU_TIMING 1
#define C1_ON() fm1_c1_on                    /* fx.c mix_block: a second core is answering */
#define C1_RUN(fn, arg) fm1_cpu1_run(fn, arg)
#define C1_WAIT() fm1_cpu1_wait()
#endif
#if BOARD_SMK37
#include "smk_input.h"           /* SMK-37 Pro: keys, buttons, knobs, button LEDs, pads, faders, wheels, battery */
#include "smk_compat.h"          /* (the FM-1's LED glow and power-on sweep: none on the SMK) */
#include "smk_uart_tx.h"         /* the TRS jack: MIDI OUT (UART1 TX, PC7) */
#else
#define FM1_LED_FLASH_REFRESH 1
#include "fm1_input.h"
#endif
#include "fm1_timer.h"
#include "fm1_audio.h"
#if !BOARD_SMK37
#include "fm1_adc.h"             /* (the SMK's battery and MASTER: smk_input.h) */
#endif
#include "fm1_lcd_hw.h"
#include "fm1_clk.h"             /* (Undertow) read-only core clock reporting */
#define CLK_MHZ() fm1_clk_mhz()  /* the core clock now (ui.c: 360 elsewhere) */
#include "undertow_tables.h"      /* generated by build.py (tools/gen_tables.py) */

/* ----------------------------------------------------- base, display --- */
#include "libc.c"
#define LCD_MIRROR 1             /* (custom) lcd.c hands what it paints to mirror.c */
#include "lcd.c"
#if UNDERTOW_CAST                 /* (Undertow Studio) gfx.c cv_begin: a piece of the frame begins (cast.c cast_piece) */
static void cast_piece(void);
#define GFX_HOOKS 0
#define GFX_HOOK_TEXT(x0, y0, x1, y1, s, flags) ((void)0)
#define GFX_HOOK_BLIT(x, y, r0) ((void)0)
#define GFX_HOOK_BEGIN() cast_piece()
#define GFX_HOOK_PIXELS(n) ((void)0)
#endif
#include "gfx.c"

/* ----------------------------------------------------------- sound --- */
#ifndef UNDERTOW_USB_HOST
#define UNDERTOW_USB_HOST 0
#endif
#include "core.h"
#include "engines.c"             /* dsp.c, the eng_*.c files, the factory patterns */
#include "params.c"
#include "ui_pages.c"
#include "mod.c"               /* the modulation matrix, used by voice.c and fx.c */
#include "voice.c"
#include "slicer.c"              /* per-track SLICER insert, used by fx.c */
#include "fx.c"

/* ------------------------------------------------- MIDI, sequencer --- */
#include "usb.c"
#include "mirror.c"              /* (custom) the screen over USB, when an app asks (lcd.c, main.c) */
#if UNDERTOW_UART
#include "midi_uart.c"
#endif
#include "seq.c"
#include "audio.c"

/* -------------------------------------------------------------- UI --- */
#include "panel.c"
#include "ui.c"
#include "menu_items.c"          /* MENU's rows and settings (ui_menu.c, editor_menu.c) */
#include "icons.c"               /* parameter icons (UNDERTOW_ICONS), used by ui_draw.c */
#include "ui_graph.c"
#include "ui_draw.c"
#include "ui_menu.c"
#include "ui_input.c"
#include "ui_layer.c"              /* the quick layers (FX GLO SCL EDIT REC held; SEQ TOOLS: ui_tools.c) */

/* --------------------------------------------- storage, update, editor --- */
#if UNDERTOW_FLASH
#include "fm1_flash.h"
#include "storage_hw.c"
#include "storage.c"
#endif
#include "upreset.c"             /* user presets (RAM mirror; flash with UNDERTOW_FLASH) */
#include "project.c"
#include "ui_project_actions.c"
#include "bank.c"                /* Undertow: the pattern bank (SAVE > PATTERNS) */
#if UNDERTOW_OTA
#define OTA_DEC_BUFFER graph_scratch.ota
#include "ota.c"
#undef ota_dec
#undef OTA_DEC_BUFFER
#include "ota_hw.c"
#include "editor.c"              /* web editor SysEx (needs the OTA SysEx plumbing) */
#endif
#if UNDERTOW_CDC
#include "console.c"
#endif
#if BOARD_SMK37
#include "smk_ui.c"              /* the SMK-37's own controls: pads, faders, wheels, pedal, < >, KEY VELOCITY */
#endif
#include "master.c"              /* the MASTER pot (#137: read before the audio starts) */
#if UNDERTOW_CAST
#include "cast.c"                /* (Undertow Studio) the cast: a copy of Undertow in the browser follows this unit */
#endif
#include "main.c"
