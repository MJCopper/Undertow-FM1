/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Copyright (C) 2026 Adrien Tibi (Recursive Field Instruments)
 * Ported from Melodee; source revisions and MPL permission: see NOTICE. */
#pragma once
#include <stdint.h>

typedef struct {
    uint8_t cfg, iface, alt;
    uint8_t in_ep, in_type, in_interval;
} uh_midi_t;

static int uh_parse_midi(const uint8_t *d, uint32_t len, uh_midi_t *m)
{
    unsigned at = 0;
    int midi = 0;
    if (len < 9 || d[1] != 2 || d[0] < 9 || !d[5]) return 0;
    m->cfg = d[5];
    while (at + 2u <= len) {
        const uint8_t *desc = d + at;
        unsigned n = desc[0];
        if (n < 2 || n > len - at) break;
        if (desc[1] == 4) {
            midi = n >= 9 && desc[5] == 1 && desc[6] == 3 && desc[7] == 0;
            if (midi) {
                m->iface = desc[2];
                m->alt = desc[3];
            }
        } else if (midi && desc[1] == 5 && n >= 7 && (desc[2] & 0xF0) == 0x80 && (desc[2] & 15)) {
            unsigned type = desc[3] & 3, size = desc[4] | desc[5] << 8;
            /* Some devices report their high-speed bulk maximum at full speed. */
            if ((type == 2 && size >= 8 && size <= 512 && !(size & (size - 1))) ||
                (type == 3 && size >= 4 && size <= 64 && desc[6])) {
                m->in_ep = desc[2] & 15;
                m->in_type = type;
                m->in_interval = type == 3 ? desc[6] : 0;
                return 1;
            }
        }
        at += n;
    }
    return 0;
}

/* A USB-MIDI event packet: cable / CIN, then the MIDI bytes. Channel messages (CIN 8..E whose status matches)
 * and the one-byte clock, start, continue and stop are passed on; SysEx and everything else is not: a
 * controller has no business with the SysEx commands (update, editor) that usb.c's own parser answers. The
 * cable number is dropped. Returns the packet to enqueue, or 0. */
static uint32_t uh_midi_ok(uint32_t pkt)
{
    uint32_t cin = pkt & 15u, st = (pkt >> 8) & 0xFFu;
    pkt &= ~0xF0u;
    if (cin == 3u && st == 0xF2u && !(pkt & 0x80800000u)) return pkt;
    if (cin == 0xFu)
        return st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu ? pkt : 0u;
    if (cin >= 8u && cin <= 0xEu && (st >> 4) == cin && !((pkt >> 16) & 0x80u) &&
        ((cin == 0xCu || cin == 0xDu) || !(pkt & 0x80000000u)))
        return pkt;
    return 0u;
}
