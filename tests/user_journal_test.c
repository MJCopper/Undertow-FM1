/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../firmware/src/crc32.h"
static uint32_t st_crc32(const void *p, uint32_t n) { return ~crc32_update(0xffffffffu, p, n); }
static uint8_t nor[0x100000], saved[0x100000];
static int fail_program = -1, fail_erase = -1, fail_read = -1;
static unsigned programs, erases;
static int owned(uint32_t off, uint32_t n)
{
    const uint32_t sectors[] = {0xDC000u, 0xDD000u, 0xDE000u, 0xDF000u, 0x9F000u, 0xFE000u};
    for (unsigned i = 0; i < sizeof sectors / sizeof sectors[0]; i++)
        if (off >= sectors[i] && off - sectors[i] <= 4096u && n <= 4096u - (off - sectors[i]))
            return 1;
    return 0;
}
static int st_read(uint32_t off, void *dst, uint32_t n)
{
    if (fail_read == 0) return -1;
    if (fail_read > 0) fail_read--;
    assert(off + n <= sizeof nor && owned(off, n));
    memcpy(dst, nor + off, n);
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *p = src;
    assert(off + n <= sizeof nor && owned(off, n));
    programs++;
    for (unsigned i = 0; i < n; i++) {
        if (fail_program == 0) return -1;
        if (fail_program > 0) fail_program--;
        assert((nor[off + i] & p[i]) == p[i]);
        nor[off + i] &= p[i];
    }
    return 0;
}
static int st_erase(uint32_t off)
{
    assert(off + 4096u <= sizeof nor && owned(off, 4096));
    erases++;
    if (fail_erase >= 0) {
        memset(nor + off, 0xff, (unsigned)fail_erase);
        return -1;
    }
    memset(nor + off, 0xff, 4096);
    return 0;
}

#include "../firmware/src/user_journal.c"

static void record(uint8_t *p, unsigned id)
{
    for (unsigned i = 0; i < UJ_PAYLOAD; i++) p[i] = (uint8_t)(id * 17u + i * 31u);
}
static void check(unsigned slot, unsigned id)
{
    uint8_t expected[UJ_PAYLOAD], actual[UJ_PAYLOAD];
    record(expected, id);
    assert(uj_read(slot, actual, sizeof actual) == UJ_PAYLOAD);
    assert(!memcmp(expected, actual, sizeof actual));
}
int main(void)
{
    uint8_t data[UJ_PAYLOAD], actual[UJ_PAYLOAD];
    memset(nor, 0xff, sizeof nor);
    record(data, 0);
    assert(uj_put(0, data, sizeof data) < 0 && !programs && !erases);
    assert(!uj_boot());
    for (unsigned i = 0; i < UJ_SLOTS; i++) {
        record(data, i);
        assert(!uj_put(i, data, sizeof data));
    }
    unsigned before = programs;
    record(data, 7);
    assert(!uj_put(7, data, sizeof data) && programs == before);
    memcpy(saved, nor, sizeof nor);
    record(data, 99);
    for (int cut = 0; cut <= (int)(UJ_PAYLOAD + sizeof(uj_hdr_t)); cut++) {
        memcpy(nor, saved, sizeof nor);
        assert(!uj_boot());
        fail_program = cut;
        int rc = uj_put(7, data, sizeof data);
        fail_program = -1;
        if (rc) {
            unsigned writes = programs;
            assert(uj_fault && uj_put(8, data, sizeof data) < 0 && programs == writes);
        }
        assert(!uj_boot());
        int n = uj_read(7, actual, sizeof actual);
        assert(n == UJ_PAYLOAD);
        uint8_t old[UJ_PAYLOAD]; record(old, 7);
        assert(!memcmp(actual, old, sizeof old) || !memcmp(actual, data, sizeof data));
        if (!rc) assert(!memcmp(actual, data, sizeof data));
        for (unsigned k = 0; k < UJ_SLOTS; k++) if (k != 7) check(k, k);
    }
    memcpy(nor, saved, sizeof nor);
    assert(!uj_boot());
    for (unsigned i = 0; i < 8; i++) {
        record(data, 40 + i);
        assert(!uj_put(i, data, sizeof data));
    }
    memcpy(saved, nor, sizeof nor);
    record(data, 99);
    for (int cut = 0; cut <= 2100; cut++) {
        memcpy(nor, saved, sizeof nor);
        assert(!uj_boot());
        fail_program = cut;
        (void)uj_put(10, data, sizeof data);
        fail_program = -1;
        assert(!uj_boot());
        for (unsigned k = 0; k < UJ_SLOTS; k++) if (k != 10) check(k, k < 8 ? 40 + k : k);
        int n = uj_read(10, actual, sizeof actual);
        uint8_t old[UJ_PAYLOAD]; record(old, 10);
        assert(n == UJ_PAYLOAD && (!memcmp(actual, old, sizeof old) || !memcmp(actual, data, sizeof data)));
    }
    for (int cut = 0; cut < 4096; cut += 128) {
        memcpy(nor, saved, sizeof nor);
        assert(!uj_boot());
        fail_erase = cut;
        assert(uj_put(10, data, sizeof data) < 0);
        fail_erase = -1;
        assert(!uj_boot());
        for (unsigned k = 0; k < UJ_SLOTS; k++) check(k, k < 8 ? 40 + k : k);
    }
    fail_read = 0;
    assert(uj_boot() < 0 && uj_put(10, data, sizeof data) < 0);
    fail_read = -1;
    assert(!uj_boot());
    fail_read = 2;
    assert(uj_put(10, data, sizeof data) < 0 && uj_fault);
    fail_read = -1;
    assert(!uj_boot());
    check(10, 99);
    assert(!uj_put(10, data, sizeof data));
    assert(!uj_put(10, 0, 0));
    assert(!uj_boot() && uj_read(10, actual, sizeof actual) == 0);
    unsigned stress_erases = erases, stress_programs = programs;
    for (unsigned i = 0; i < 3000; i++) {
        unsigned slot = i % UJ_SLOTS;
        record(data, i + 100);
        assert(!uj_put(slot, data, sizeof data));
    }
    assert(!uj_boot());
    for (unsigned k = 0; k < UJ_SLOTS; k++) {
        unsigned last = k + ((2999u - k) / UJ_SLOTS) * UJ_SLOTS;
        check(k, last + 100);
    }
    assert(erases);
    printf("3000 edits: %u erases, %u program requests (including relocation)\n",
           erases - stress_erases, programs - stress_programs);
    uint32_t expected[UJ_SLOTS], rng = 0x12345678u;
    for (unsigned k = 0; k < UJ_SLOTS; k++)
        expected[k] = k + ((2999u - k) / UJ_SLOTS) * UJ_SLOTS + 100u;
    for (unsigned i = 0; i < 5000; i++) {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        unsigned slot = rng % UJ_SLOTS;
        expected[slot] = (rng & 0x100u) ? i + 4000u : UINT32_MAX;
        record(data, expected[slot]);
        assert(!uj_put(slot, data, expected[slot] == UINT32_MAX ? 0u : sizeof data));
        if (!(i % 173)) {
            assert(!uj_boot());
            for (unsigned k = 0; k < UJ_SLOTS; k++) {
                if (expected[k] == UINT32_MAX) assert(!uj_read(k, actual, sizeof actual));
                else check(k, expected[k]);
            }
        }
    }
    memset(nor, 0xff, sizeof nor);
    assert(!uj_boot());
    record(data, 1); assert(!uj_put(0, data, sizeof data));
    uj_hdr_t h;
    memcpy(&h, nor + uj_addr(uj_head[0]), sizeof h);
    h.seq = UINT32_MAX - 1u; h.hcrc = st_crc32(&h, sizeof h - 4u);
    memcpy(nor + uj_addr(uj_head[0]), &h, sizeof h);
    assert(!uj_boot());
    record(data, 2); assert(!uj_put(0, data, sizeof data));
    record(data, 3); assert(!uj_put(0, data, sizeof data));
    assert(!uj_boot()); check(0, 3);
    record(data, 4);
    assert(!uj_put(1, data, 192));
    assert(uj_read(1, actual, sizeof actual) == 192 && !memcmp(data, actual, 192));
    assert(!uj_put(1, data, sizeof data));
    assert(!uj_boot()); check(1, 4);
    unsigned newest = uj_head[1];
    nor[uj_addr(newest) + sizeof(uj_hdr_t)] ^= 1u;
    assert(!uj_boot());
    assert(uj_read(1, actual, sizeof actual) == 192 && !memcmp(data, actual, 192));
    puts("user journal tests passed");
    return 0;
}
