/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Copyright (C) 2026 Adrien Tibi (Recursive Field Instruments)
 * Ported from Melodee; source revisions and MPL permission: see LICENSING.md. */
/* Boot-selected USB MIDI input on EP1, directly or through one hub.
 * The main loop owns the SIE during enumeration and hub control transfers.
 * TIMER5 owns EP1 while the controller is connected. */
#include "usb_host_desc.h"

enum { S_DEVCTL = 15, S_RXTYPE = 26, S_RXINTERVAL = 27 };
enum { UH_MSG_ON = 1, UH_MSG_MIDI = 3, UH_MSG_NOMIDI, UH_MSG_LOW, UH_MSG_LOST };
#define UH_MAX_ERRORS 16u
#define UH_ROOT_TRIES 5u

static uint8_t uh_cfg[512];
static struct {
    uint8_t on;                      /* assigned once, before probing */
    volatile uint8_t run, fault;
    uint8_t seen, tried, answered, dev;
    uint8_t hub_addr, hub_mps, hub_ports, hub_poll_port, hub_active_port;
    uint8_t line_idle, errors, msg;
    volatile uint8_t hub_check, hub_held;
    uint32_t t_ms, retry_ms, hub_poll_ms;
    volatile uint32_t pkts, events;
} uh;

static uint32_t usb_host_active(void) { return uh.on; }
static uint32_t usb_host_connected(void) { return uh.run; }

/* ------------------------------------------------ main loop: control --- */
static void uh_wait(uint32_t ms)                        /* main loop only */
{
    uint32_t t = fm1_ms;
    while (fm1_ms - t < ms)
        fm1_wdt_feed();
}

/* Wait for the expected host EP0 state, or return -1 on error. */
static int uh_csr0(int receive)
{
    uint32_t t = fm1_ms, v;
    for (;;) {
        v = sie_rd(S_CSR0);
        if (v & 0x14u) {                              /* Stall or transfer error. */
            sie_wr(S_CSR0, 0);
            return -1;
        }
        if (receive ? v & 1u : !(v & 2u))
            return 0;
        if (fm1_ms - t > 500u)
            return -1;
        fm1_wdt_feed();
    }
}

/* One control transfer to `addr`: SETUP, the IN data stage if any, the status stage. Bytes read, or < 0.
 * Only requests without an OUT data stage (every one used here). */
static int uh_ctl(uint8_t addr, uint16_t request, uint16_t val, uint16_t idx, uint16_t len, uint8_t *out,
                  uint8_t mps)
{
    uint32_t got = 0, n, i;
    int r;
    sie_wr(S_FADDR, addr);
    sie_wr(S_INDEX, 0);
    ep0buf[0] = (uint8_t)request;
    ep0buf[1] = (uint8_t)(request >> 8);
    ep0buf[2] = (uint8_t)val;
    ep0buf[3] = (uint8_t)(val >> 8);
    ep0buf[4] = (uint8_t)idx;
    ep0buf[5] = (uint8_t)(idx >> 8);
    ep0buf[6] = (uint8_t)len;
    ep0buf[7] = (uint8_t)(len >> 8);
    fm1_usb_ep0_send(ep0buf, 8);
    sie_wr(S_CSR0, 0x0Au);                              /* SetupPkt | TxPktRdy */
    r = uh_csr0(0);
    if (r < 0)
        return r;
    if (len) {
        while (got < len) {
            sie_wr(S_CSR0, 0x20u);                      /* ReqPkt */
            r = uh_csr0(1);
            if (r < 0)
                return r;
            n = sie_rd(S_COUNT0);
            if (n > 64u)
                n = 64u;
            if (n > len - got) n = len - got;
            fm1_usb_rx_sync();
            for (i = 0; i < n; i++) out[got + i] = ep0buf[i];
            sie_wr(S_CSR0, 0);                          /* RxPktRdy done */
            got += n;
            if (n < mps)
                break;
        }
        sie_wr(S_CSR0, 0x42u);                          /* status: StatusPkt | TxPktRdy (zero-length OUT) */
        r = uh_csr0(0);
    } else {
        sie_wr(S_CSR0, 0x60u);                          /* status: StatusPkt | ReqPkt (zero-length IN) */
        r = uh_csr0(1);
        if (r >= 0)
            sie_wr(S_CSR0, 0);
    }
    return r < 0 ? r : (int)got;
}

static void uh_bus_reset(void)
{
    sie_wr(S_POWER, 0x08u);
    uh_wait(50);
    sie_wr(S_POWER, 0);
}

/* ---------------------------------------------------- enumeration --- */
static int uh_hub_probe(uint8_t addr, uint8_t mps, uint8_t cfgval, uh_midi_t *m);

/* Assign an address and configure the first usable MIDI IN interface.
 * Port zero refers to the root connection. A root hub probes its ports. */
#define UH_ADDR_TRIES 3u                                /* SET_ADDRESS tried again after a reset, at most */
static int uh_probe(uint8_t port, uh_midi_t *m)
{
    uint8_t d8[8], mps, cls, addr = port ? (uint8_t)(1u + port) : 1u;
    uint32_t total, t;
    int r;
    r = uh_ctl(0, 0x0680, 0x0100, 0, 8, d8, 8);        /* GET_DESCRIPTOR(device), first 8 bytes */
    if (r < 8)
        return 0;
    uh.answered = 1;                                    /* (the root's device, or a hub port's: uh_connect, uh_hub_port_probe) */
    mps = d8[7] == 16u || d8[7] == 32u || d8[7] == 64u ? d8[7] : 8u;
    cls = d8[4];
    /* SET_ADDRESS, again after a bus reset if it goes unanswered (a root device; a hub's device: after a wait), as
     * Windows and Linux reset before it: an OXI ONE answers the first descriptor, then not SET_ADDRESS until reset */
    for (t = 0; (r = uh_ctl(0, 0x0500, addr, 0, 0, 0, mps)) < 0; t++) {
        if (t == UH_ADDR_TRIES)
            return 0;
        if (!port) uh_bus_reset();
        uh_wait(40u << t);                              /* (the OXI: 40 ms after its reset) */
    }
    uh_wait(10);                                        /* the device settles to its new address */
    r = uh_ctl(addr, 0x0680, 0x0200, 0, 9, uh_cfg, mps);
    if (r < 9)
        return 0;
    if (cls == 9u)
        return !port && uh_hub_probe(addr, mps, uh_cfg[5], m);
    total = (uint32_t)(uh_cfg[2] | uh_cfg[3] << 8);
    if (total > sizeof uh_cfg)
        total = sizeof uh_cfg;
    if (total > 9u) {
        r = uh_ctl(addr, 0x0680, 0x0200, 0, (uint16_t)total, uh_cfg, mps);
        if (r < 9)
            return 0;
        total = (uint32_t)r;
    }
    if (!uh_parse_midi(uh_cfg, total, m))
        return 0;
    if (uh_ctl(addr, 0x0900, m->cfg, 0, 0, 0, mps) < 0)   /* SET_CONFIGURATION */
        return 0;
    if (m->alt && uh_ctl(addr, 0x0B01, m->alt, m->iface, 0, 0, mps) < 0)   /* SET_INTERFACE */
        return 0;
    uh.dev = addr;
    return 1;
}

/* Probe only this downstream port; keep the hub and the other devices configured. Each port reuses its
 * address on reconnect, so repeated hot-plugs cannot exhaust the USB address space. */
/* A hub port's device: reset the port, let it recover, enumerate. One that answers nothing is reset again with a longer
 * recovery (20, 100, 200, 400 ms), as on the root port (uh_connect): the Digitone II behind a hub stayed unseen after one
 * 20 ms recovery (2026-12-04); one that answered and failed is not reset again. */
#define UH_PORT_TRIES 4u
static __attribute__((noinline)) int uh_port_feature(uint8_t p, uint8_t request, uint8_t feature)
{
    return uh_ctl(uh.hub_addr, 0x23u | (request << 8), feature, p, 0, 0, uh.hub_mps);
}

static __attribute__((noinline)) int uh_port_read(uint8_t p, uint8_t *status)
{
    return uh_ctl(uh.hub_addr, 0x00A3, 0, p, 4, status, uh.hub_mps) == 4;
}

static int uh_hub_port_reset(uint8_t p)
{
    uint8_t b[4];
    uint32_t t;
    if (uh_port_feature(p, 3, 4) < 0)    /* SET_FEATURE(PORT_RESET) */
        return 0;
    t = fm1_ms;
    for (;;) {
        if (uh_port_read(p, b) && (b[2] & 0x10u))   /* C_PORT_RESET */
            break;
        if (fm1_ms - t > 500u)
            return 0;
        uh_wait(10);
    }
    return uh_port_feature(p, 1, 20) >= 0 && (b[0] & 0x02u);  /* Clear C_PORT_RESET and use the completed status. */
}
static int uh_hub_port_probe(uint8_t p, uint32_t st, uh_midi_t *m)
{
    uint32_t t;
    uint8_t root = uh.answered;                         /* (the hub's own answer, uh_connect's: kept) */
    int ok = 0;
    if (!(st & 0x0001u) || (st & 0x0200u))              /* nothing there, or low speed */
        return 0;
    for (t = 0; t < UH_PORT_TRIES && !ok; t++) {
        if (!uh_hub_port_reset(p))
            break;
        uh_wait(t ? 50u << t : 20u);                    /* reset recovery */
        uh.answered = 0;
        ok = uh_probe(p, m);
        if (uh.answered)
            break;
    }
    uh.answered = root;
    if (ok) uh.hub_active_port = p;
    return ok;
}

/* Read and acknowledge connection changes, including disconnects and unsupported devices. An unresponsive
 * hub is left alone until root unplug/replug, rather than repeating a blocking control timeout forever. */
static int uh_hub_status(uint8_t p, uint8_t *b)
{
    if (!uh_port_read(p, b) ||
        ((b[2] & 1u) && uh_port_feature(p, 1, 16) < 0)) {
        uh.hub_addr = 0;
        return 0;
    }
    return 1;
}

/* Configure and power the root hub once. After the initial scan, idle polling uses connection-change bits. */
static int uh_hub_probe(uint8_t addr, uint8_t mps, uint8_t cfgval, uh_midi_t *m)
{
    uint8_t b[16], ports, p;                            /* (the hub descriptor is 9 bytes with <= 7 ports) */
    uint32_t good;
    if (uh_ctl(addr, 0x0900, cfgval, 0, 0, 0, mps) < 0)
        return 0;
    if (uh_ctl(addr, 0x06A0, 0x2900, 0, 9, b, mps) < 7)   /* hub descriptor */
        return 0;
    ports = b[2] > 7u ? 7u : b[2];
    good = (uint32_t)b[5] * 2u;                         /* bPwrOn2PwrGood, in 2 ms */
    uh.hub_addr = addr;
    uh.hub_mps = mps;
    for (p = 1; p <= ports; p++)
        uh_port_feature(p, 3, 8);                      /* SET_FEATURE(PORT_POWER) */
    uh_wait((good < 100u ? 100u : good) + 100u);
    uh.hub_ports = ports;
    uh.hub_poll_port = 1;
    uh.hub_poll_ms = fm1_ms;
    for (p = 1; p <= ports; p++) {
        if (!uh_hub_status(p, b)) break;
        if (uh_hub_port_probe(p, b[0] | b[1] << 8, m)) return 1;
    }
    return 0;
}

static void uh_start_ep(const uh_midi_t *m)
{
    sie_wr(S_FADDR, uh.dev);
    sie_wr(S_INDEX, 1);
    fm1_usb_ep_rxbuf(1, ep1rx);
    sie_wr(S_RXMAXP, 0xFF);
    sie_wr(S_RXCSR1, 0x90);                         /* Clear data toggle and flush. */
    sie_wr(S_RXCSR2, 0);
    sie_wr(S_RXTYPE, m->in_type << 4 | m->in_ep);
    sie_wr(S_RXINTERVAL, m->in_interval);
    sie_wr(S_RXCSR1, 0x20);
    fm1_usb_ep_enable(2);
    uh.line_idle = uh.errors = uh.fault = 0;
    undertow_host_links++;
    uh.msg = UH_MSG_MIDI;
    RING_PUBLISH();
    uh.run = 1;
}

/* the controller's port as a host with nothing attached yet */
static void uh_host_up(void)
{
    usb.timeouts = 0;
    fm1_usb_reset();
    uh_wait(25);
    fm1_usb_host_attach(ep0buf);
    uh_wait(25);
    sie_wr(S_INTRUSBE, 0);
    sie_wr(S_INTRTX1E, 0);
    sie_wr(S_INTRTX2E, 0);
    sie_wr(S_INTRRX1E, 0);
    sie_wr(S_INTRRX2E, 0);
    fm1_usb_ep_enable(0x1Fu);
    sie_wr(S_FADDR, 0);
    sie_wr(S_DEVCTL, 0x03u);                            /* session + host request */
    uh.seen = 0;
    uh.line_idle = 0;
    uh.hub_addr = 0;
    uh.hub_check = uh.hub_held = 0;
    uh.hub_active_port = 0;
}

/* Check whether SOFs are advancing over 3 ms. On the FM-1 none went out after a session's first root reset, and a device
 * with no SOF for 3 ms suspends: it answers its first request, then not the next (an OXI ONE's SET_ADDRESS). From
 * flutter's tests (substatica/flutter-fm1, MPL-2.0 changes to this file). */
static int uh_frames(void)
{
    uint32_t frame = sie_rd(S_FRAME1);
    uh_wait(3);
    return frame != sie_rd(S_FRAME1);
}

/* a device is on the line: reset the bus and find the MIDI endpoint */
static void uh_connect(void)
{
    uh_midi_t m;
    uint32_t t;
    int ok = 0;
    if (sie_rd(S_DEVCTL) & 0x20u) {                     /* low speed (FSDev is bit 6, LSDev bit 5) */
        if (!uh.tried)
            uh.msg = UH_MSG_LOW;                        /* said once per attach, as NO MIDI is */
        uh.tried = 1;
        return;
    }
    /* A root reset of 50 ms (USB 2.0 TDRSTR), then the device's recovery. A device that does not answer its first request
     * at all is reset again with a longer recovery (100, 200, 400, 800, 1600 ms): an Elektron Digitone II answers nothing
     * after 30 ms of reset and 30 ms of recovery. One that answered and failed later is not reset again. (Melodee's
     * 6e615760 does the same for hubs slow to start.) */
    for (t = 0; t < UH_ROOT_TRIES; t++) {
        uh_bus_reset();
        uh_wait(100u << t);
        uh.answered = 0;
        if (!uh_frames() && t + 1u < UH_ROOT_TRIES)
            continue;                                   /* no frames going out: the device asleep, reset again */
        if ((ok = uh_probe(0, &m)) || uh.answered)
            break;
    }
    if (ok) {
        uh_start_ep(&m);
        uh.tried = 0;
    } else {
        if (!uh.tried)
            uh.msg = UH_MSG_NOMIDI;                     /* said once per attach */
        uh.tried = 1;
    }
}

static void usb_host_boot(void)
{
    uh_host_up();
    uh.msg = UH_MSG_ON;
    uh.retry_ms = fm1_ms;
    RING_PUBLISH();
    uh.on = 1;
}

static void usb_host_task(uint32_t now)
{
    if (uh.fault) {                                     /* stall, or the controller stopped answering (TIMER5 cleared run) */
        undertow_host_lost = 1;
        uh.fault = 0;
        uh_host_up();
        uh.retry_ms = now + 500u;
        uh.msg = UH_MSG_LOST;
        return;
    }
    if (uh.run) {
        /* The root hub's pull-up stays present after its controller is
         * unplugged. Check the active downstream port between IN requests. */
        if (uh.hub_addr && !uh.hub_check && now - uh.hub_poll_ms >= 100u) {
            uh.hub_poll_ms = now;
            RING_PUBLISH();
            uh.hub_check = 1;
        }
        if (uh.hub_held) {
            uint8_t b[4];
            if (!uh_hub_status(uh.hub_active_port, b) || (b[0] & 3u) != 3u || (b[2] & 1u)) {
                uh.run = 0;
                uh.fault = 1;
            } else {
                sie_wr(S_FADDR, uh.dev);
            }
            uh.hub_poll_ms = now;
            uh.hub_check = 0;
            RING_PUBLISH();
            uh.hub_held = 0;
        }
        return;
    }
    if ((int32_t)(now - uh.t_ms) < 20 || (int32_t)(now - uh.retry_ms) < 0)
        return;
    uh.t_ms = now;
    if (!fm1_usb_line()) {
        uh.seen = 0;
        if (uh.line_idle < 5u) uh.line_idle++;
        if (uh.line_idle >= 5u) {                       /* debounce root disconnect while idle too */
            uh.tried = 0;
            uh.hub_addr = 0;
        }
        return;
    }
    uh.line_idle = 0;
    if (uh.tried) {
        if (uh.hub_addr && uh.hub_ports && (uint32_t)(now - uh.hub_poll_ms) >= 100u) {
            uint8_t b[4], p = uh.hub_poll_port;
            uh_midi_t m;
            uh.hub_poll_ms = now;
            uh.hub_poll_port = p == uh.hub_ports ? 1u : (uint8_t)(p + 1u);
            if (uh_hub_status(p, b) && (b[2] & 1u) && (b[0] & 1u) && !(b[1] & 2u)) {
                uh_wait(100);                          /* newly attached device settles before port reset */
                if (uh_hub_status(p, b) && uh_hub_port_probe(p, b[0] | b[1] << 8, &m)) {
                    uh_start_ep(&m);
                    uh.tried = 0;
                }
            }
        }
        return;                                        /* direct failures wait for root unplug/replug */
    }
    if (uh.seen < 5u) {                                 /* 100 ms of a steady line before the bus reset */
        uh.seen++;
        return;
    }
    uh.seen = 0;
    uh_connect();
}

static void uh_fail(void)
{
    uh.run = 0;
    uh.fault = 1;
}

/* Leave a complete packet in the endpoint until the MIDI ring has room. */
static int uh_rx_take(void)
{
    if (MQ - (mi_w - mi_r) < EP1_ROOM) {
        undertow_host_backpressure++;
        return 0;
    }
    uint32_t n = sie_rd(S_RXCOUNT1) | (sie_rd(S_RXCOUNT2) << 8);
    if (n > 64u) n = 64u;
    fm1_usb_rx_sync();
    for (unsigned k = 0; k + 3u < n; k += 4u) {
        uint32_t packet;
        __builtin_memcpy(&packet, ep1rx + k, sizeof packet);
        uint32_t p = uh_midi_ok(packet);
        if (p && midi_enqueue(p, MIDI_SOURCE_HOST)) uh.events++;
    }
    uh.pkts++;
    uh.errors = 0;
    sie_wr(S_RXCSR1, 0x10);
    return 1;
}

static void uh_poll(void)
{
    if (!fm1_usb_line()) {
        if (++uh.line_idle >= 16u) uh_fail();
        return;
    }
    uh.line_idle = 0;
    if (uh.hub_held) return;
    sie_wr(S_INDEX, 1);
    uint32_t csr = sie_rd(S_RXCSR1);
    if (uh.hub_check) {
        if (csr & 1u) {
            if (!uh_rx_take()) return;
        } else if (csr & 0x20u) {
            if (fm1_ms - uh.hub_poll_ms < 8u) return;
            sie_wr(S_RXCSR1, 0);
        }
        RING_PUBLISH();
        uh.hub_held = 1;
    } else if (csr & 0x40u || ((csr & 0x0Cu) && ++uh.errors >= UH_MAX_ERRORS)) {
        uh_fail();
    } else if ((csr & 0x0Cu) || ((csr & 1u) ? uh_rx_take() : !(csr & 0x20u))) {
        sie_wr(S_RXCSR1, 0x20);
    }
}
