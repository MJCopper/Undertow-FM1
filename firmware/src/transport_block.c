/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Transport is cold and may include count-in setup. Keep its late compiler
 * blocks out of the ISR event loop and its static nesting budget. */
static __attribute__((noinline,minsize)) void transport_block(uint32_t clock_mode)
{
    if (transport_pending() == TRANSPORT_START) {
        if (clock_mode)
            midi_clock_transport(0xFAu, fm1_ms);
        else if (cin_left)
            ;                                       /* counting in already (the UI's PLAY stops it: seq_counting) */
        else if (cin_bars && song.rec && !song.playing && !gn.armed)
            cin_begin();                            /* recording from stop: the count-in first */
        else
            seq_go();                               /* ((2.5) from the top, or SONG's entry: seq_go) */
        transport_request(TRANSPORT_IDLE);
    } else if (transport_pending() == TRANSPORT_STOP) {
        seq_stop();
        transport_request(TRANSPORT_IDLE);
    } else if (transport_pending() == TRANSPORT_RESTART) {                 /* GLO + PLAY: from the top without stopping (INT clock) */
        if (!clock_mode) {
            seq_stop();
            seq_start();
        }
        transport_request(TRANSPORT_IDLE);
    }
}
