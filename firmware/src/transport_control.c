/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Main loop only, with interrupts enabled. PLAY may be consumed between reads;
 * take one coherent snapshot before a flash operation. */
static int transport_busy(void)
{
    int busy;
    fm1_irq_off();
    busy = song.playing || transport_pending() == TRANSPORT_START || seq_counting();   /* (a count-in: as playing) */
    fm1_irq_on();
    return busy;
}
/* (Undertow) the transport stopped from the main loop there and then, as the audio ISR stops it (a count-in too) */
static void transport_stop_now(void)
{
    transport_request(TRANSPORT_STOP);
    fm1_irq_off();
    seq_stop();
    transport_request(TRANSPORT_IDLE);
    sl_on = 0;                                    /* ((2.5) no SONG entry's start left waiting: seq.c seq_go) */
    fm1_irq_on();
}
