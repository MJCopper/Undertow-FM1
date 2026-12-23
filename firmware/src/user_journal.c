/* SPDX-License-Identifier: GPL-3.0-only */
/* FM-1 user-sound journal. Each committed record owns one sound slot and
 * includes its optional packed FM6 patch. The flash hooks are storage.c's. */
#define UJ_SECTORS 6u
#define UJ_UNITS 8u
#define UJ_UNIT 512u
#define UJ_SLOTS 32u
#define UJ_PAYLOAD 304u
#define UJ_MAGIC 0x314A5355u

typedef struct {
    uint32_t magic, seq, crc;
    uint16_t slot, len;
    uint32_t reserved[3], hcrc;
} uj_hdr_t;
_Static_assert(sizeof(uj_hdr_t) == 32u, "user journal header layout");

static const uint32_t UJ_ADDR[UJ_SECTORS] = {
    0xDC000u, 0xDD000u, 0xDE000u, 0xDF000u, 0x9F000u, 0xFE000u
};
static uint8_t uj_head[UJ_SLOTS], uj_free[UJ_SECTORS * UJ_UNITS], uj_fault = 1;
static uint32_t uj_seq[UJ_SLOTS];

static uint32_t uj_addr(unsigned unit)
{
    return UJ_ADDR[unit / UJ_UNITS] + (unit % UJ_UNITS) * UJ_UNIT;
}

static int uj_newer(uint32_t a, uint32_t b)
{
    return a != b && a - b < 0x80000000u;
}

/* A failed scan leaves the journal unavailable until a complete retry. */
static int uj_boot(void)
{
    uint8_t raw[UJ_UNIT];
    memset(uj_head, 0xff, sizeof uj_head);
    memset(uj_free, 0, sizeof uj_free);
    memset(uj_seq, 0, sizeof uj_seq);
    uj_fault = 1;
    for (unsigned u = 0; u < UJ_SECTORS * UJ_UNITS; u++) {
        uj_hdr_t h;
        if (st_read(uj_addr(u), raw, sizeof raw)) return -1;
        unsigned i;
        for (i = 0; i < sizeof raw && raw[i] == 0xffu; i++);
        if (i == sizeof raw) { uj_free[u] = 1; continue; }
        memcpy(&h, raw, sizeof h);
        if (h.magic != UJ_MAGIC || h.slot >= UJ_SLOTS || h.len > UJ_PAYLOAD ||
            h.hcrc != st_crc32(&h, sizeof h - 4u) ||
            h.crc != st_crc32(raw + sizeof h, h.len)) continue;
        if (uj_head[h.slot] == 0xffu || uj_newer(h.seq, uj_seq[h.slot])) {
            uj_head[h.slot] = (uint8_t)u;
            uj_seq[h.slot] = h.seq;
        }
    }
    uj_fault = 0;
    return 0;
}

/* Returns the stored length, including zero for a deletion, or -1 on error. */
static int uj_read(unsigned slot, void *out, unsigned max)
{
    uj_hdr_t h;
    uint8_t payload[UJ_PAYLOAD];
    if (uj_fault || slot >= UJ_SLOTS) return -1;
    if (uj_head[slot] == 0xffu) return 0;
    uint32_t at = uj_addr(uj_head[slot]);
    if (st_read(at, &h, sizeof h) || h.magic != UJ_MAGIC || h.slot != slot || h.seq != uj_seq[slot] ||
        h.len > sizeof payload || h.hcrc != st_crc32(&h, sizeof h - 4u) ||
        st_read(at + sizeof h, payload, h.len) || h.crc != st_crc32(payload, h.len)) {
        uj_fault = 1;
        return -1;
    }
    if (h.len > max) return -1;
    if (h.len) memcpy(out, payload, h.len);
    return h.len;
}

/* The payload precedes the commit header; an uncertain result blocks reuse. */
static int uj_write_at(unsigned unit, unsigned slot, const void *payload, unsigned len)
{
    uj_hdr_t h;
    uint8_t verify[UJ_PAYLOAD];
    uint32_t at = uj_addr(unit);
    h.magic = UJ_MAGIC;
    h.seq = uj_head[slot] == 0xffu ? 1u : uj_seq[slot] + 1u;
    h.crc = st_crc32(payload, len);
    h.slot = (uint16_t)slot; h.len = (uint16_t)len;
    memset(h.reserved, 0xff, sizeof h.reserved);
    h.hcrc = st_crc32(&h, sizeof h - 4u);
    uj_free[unit] = 0;
    if ((len && st_prog(at + sizeof h, payload, len)) ||
        st_prog(at, &h, sizeof h) || st_read(at + sizeof h, verify, len) ||
        st_crc32(verify, len) != h.crc) {
        uj_fault = 1;
        return -1;
    }
    uj_hdr_t check;
    if (st_read(at, &check, sizeof check) || memcmp(&h, &check, sizeof h)) {
        uj_fault = 1;
        return -1;
    }
    uj_head[slot] = (uint8_t)unit;
    uj_seq[slot] = h.seq;
    return 0;
}

static int uj_collect(void)
{
    unsigned best = UJ_SECTORS, fewest = UJ_UNITS + 1u;
    for (unsigned sector = 0; sector < UJ_SECTORS; sector++) {
        unsigned live = 0, outside = 0, obsolete = 0;
        for (unsigned u = 0; u < UJ_SECTORS * UJ_UNITS; u++) {
            unsigned current = 0;
            for (unsigned k = 0; k < UJ_SLOTS; k++) current |= uj_head[k] == u;
            if (u / UJ_UNITS == sector) { live += current; obsolete += !current && !uj_free[u]; }
            else outside += uj_free[u];
        }
        if (obsolete && live <= outside && live < fewest) { best = sector; fewest = live; }
    }
    if (best == UJ_SECTORS) return -1;
    for (unsigned k = 0; k < UJ_SLOTS; k++) {
        if (uj_head[k] == 0xffu || uj_head[k] / UJ_UNITS != best) continue;
        uint8_t payload[UJ_PAYLOAD];
        int n = uj_read(k, payload, sizeof payload);
        if (n < 0) return -1;
        unsigned u;
        for (u = 0; u < UJ_SECTORS * UJ_UNITS; u++)
            if (u / UJ_UNITS != best && uj_free[u]) break;
        if (u == UJ_SECTORS * UJ_UNITS || uj_write_at(u, k, payload, (unsigned)n)) return -1;
    }
    if (st_erase(UJ_ADDR[best])) { uj_fault = 1; return -1; }
    for (unsigned u = best * UJ_UNITS; u < (best + 1u) * UJ_UNITS; u++) uj_free[u] = 1;
    return 0;
}

static int uj_put(unsigned slot, const void *data, unsigned len)
{
    uint8_t payload[UJ_PAYLOAD], old[UJ_PAYLOAD];
    if (uj_fault || slot >= UJ_SLOTS || len > sizeof payload || (len && !data)) return -1;
    if (len) memcpy(payload, data, len);
    int n = uj_read(slot, old, sizeof old);
    if (n < 0) return -1;
    if ((unsigned)n == len && (!len || !memcmp(payload, old, len))) return 0;
    unsigned free = 0, unit;
    for (unit = 0; unit < UJ_SECTORS * UJ_UNITS; unit++) free += uj_free[unit];
    if (free <= UJ_UNITS && uj_collect()) return -1;
    for (unit = 0; unit < UJ_SECTORS * UJ_UNITS && !uj_free[unit]; unit++);
    return unit == UJ_SECTORS * UJ_UNITS ? -1 : uj_write_at(unit, slot, payload, len);
}
