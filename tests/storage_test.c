/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of firmware/src/storage.c against a simulated NOR flash:
 * erase -> 0xFF, program can only clear bits, page writes must not wrap. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static uint8_t nor[0x100000];
static int fail_after = -1;            /* torn-write injection: stop after N programs */
static int fail_bytes = -1;            /* power loss after any programmed byte */
static int read_fail_after = -1;
static int erase_error, write_protected;
static uint32_t io_calls, flash_writes;

static int st_read(uint32_t off, void *dst, uint32_t n) {
    io_calls++;
    if (read_fail_after == 0) return -8;
    if (read_fail_after > 0) read_fail_after--;
    memcpy(dst, nor + off, n);
    return 0;
}
static int st_erase(uint32_t off)
{
    io_calls++; flash_writes++;
    if (erase_error) return -8;
    if (!write_protected) memset(nor + off, 0xFF, 4096);
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    io_calls++; flash_writes++;
    if (fail_after == 0)
        return -9;
    if (fail_after > 0)
        fail_after--;
    if ((off & 0xFFu) + n > 256u) {
        printf("page wrap at %#x\n", off);
        exit(1);
    }
    for (i = 0; i < n; i++) {
        if (fail_bytes == 0) return -9;
        if (fail_bytes > 0) fail_bytes--;
        if (!write_protected) nor[off + i] &= s[i];
    }
    return 0;
}
#include "../firmware/hal/fm1_flash_map.h"
#include "../firmware/src/storage.c"

static int check(const char *what, int ok)
{
    printf("%-46s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

static void corrupt_roots(uint32_t obj, uint32_t offset)
{
    for (unsigned i = 0; i < ST_ROOT_COUNT; i++) {
        st_hdr_t h;
        if (st_root_head(i, &h) && h.type == obj)
            nor[st_root_addr(i) + offset] ^= 1u;
    }
}

int main(void)
{
    char a[600], b[600], got[600];
    int bad = 0, n;
    int freed = FL_FREE_HI - FL_FREE_LO == 112u * 1024u;
    for(uint32_t off=FL_FREE_LO;off<FL_FREE_HI;off+=4096u)freed &= FL_GUARD(off,4096u);
    bad += check("112 KiB pattern space is allocated to project-owned patterns",freed && FL_GUARD(0x97000,4096) && FL_GUARD(0xBC000,4096) && !FL_GUARD(0x92000,8192));
    memset(nor, 0xFF, sizeof nor);
    memset(a, 'A', sizeof a);
    memset(b, 'B', sizeof b);
    {
        int safe=1;static uint8_t snapshot[sizeof nor];
        for(uint32_t slot=4;slot<PROJECT_SLOTS;slot++) {
            uint32_t obj=proj_object(slot);
            st_save(obj,a,sizeof a);memcpy(snapshot,nor,sizeof nor);
            for(int cut=0;cut<4;cut++) {
                memcpy(nor,snapshot,sizeof nor);fail_after=cut;
                int rc=st_save(obj,b,sizeof b);fail_after=-1;
                int len=st_load(obj,got,sizeof got);
                safe &= len==sizeof got && !memcmp(got,rc?a:b,sizeof got);
            }
            for(int cut=0;cut<633;cut+=17) {
                memcpy(nor,snapshot,sizeof nor);fail_bytes=cut;
                int rc=st_save(obj,b,sizeof b);fail_bytes=-1;
                int len=st_load(obj,got,sizeof got);
                safe &= len==sizeof got && !memcmp(got,rc?a:b,sizeof got);
            }
        }
        bad += check("sixteen project roots survive torn programs and headers",safe);
        memset(nor,0xFF,sizeof nor);
    }
    bad += check("empty flash loads nothing", st_load(OBJ_PROJECT0, got, sizeof got) < 0);
    bad += check("save A", st_save(OBJ_PROJECT0, a, sizeof a) == 0);
    uint32_t before_writes = flash_writes;
    bad += check("identical save neither erases nor programs",
                 st_save(OBJ_PROJECT0, a, sizeof a) == 0 && flash_writes == before_writes);
    {
        int ok = 1;
        const int cuts[] = {0, 10, ST_ROOT_COUNT};
        for (unsigned i = 0; i < sizeof cuts / sizeof cuts[0]; i++) {
            before_writes = flash_writes;
            read_fail_after = cuts[i];
            ok &= st_save(OBJ_PROJECT0, b, sizeof b) != 0 && flash_writes == before_writes;
            read_fail_after = -1;
            ok &= st_load(OBJ_PROJECT0, got, sizeof got) == (int)sizeof a && !memcmp(got, a, sizeof a);
        }
        bad += check("journal read errors cannot replace a committed root", ok);
    }
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("load returns A", n == (int)sizeof a && !memcmp(got, a, sizeof a));
    bad += check("save B", st_save(OBJ_PROJECT0, b, sizeof b) == 0);
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("load returns B (newer seq)", n == (int)sizeof b && !memcmp(got, b, sizeof b));
    fail_after = 1;                                  /* payload page 1 written, the rest torn */
    st_save(OBJ_PROJECT0, a, sizeof a);
    fail_after = -1;
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("torn save keeps B", n == (int)sizeof b && !memcmp(got, b, sizeof b));
    fail_after = 3;                                  /* all payload pages, header torn */
    st_save(OBJ_PROJECT0, a, sizeof a);
    fail_after = -1;
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("header not written keeps B", n == (int)sizeof b && !memcmp(got, b, sizeof b));
    bad += check("save A again", st_save(OBJ_PROJECT0, a, sizeof a) == 0);
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("load returns A", n == (int)sizeof a && !memcmp(got, a, sizeof a));
    corrupt_roots(OBJ_PROJECT0, ST_PAYLOAD_OFF + 10);
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("both copies corrupt -> nothing", n < 0);
    bad += check("other objects untouched", st_load(OBJ_PROJECT0 + 1, got, sizeof got) < 0);
    bad += check("settings save/load",
                 st_save(OBJ_SETTINGS, "hello", 5) == 0 && st_load(OBJ_SETTINGS, got, 5) == 5 && !memcmp(got, "hello", 5));
    {
        int ok = 1;
        const unsigned objs[] = {OBJ_SETTINGS, OBJ_UPRESET0, OBJ_UPRESET0 + 1u, OBJ_UPFM6};
        for (unsigned i = 0; i < sizeof objs / sizeof objs[0]; i++) {
            unsigned obj = objs[i];
            ok &= st_save(obj, a, sizeof a) == 0 && st_save(obj, b, sizeof b) == 0 &&
                  st_save(obj, a, sizeof a) == 0;
            for (int cut = 0; cut < 3; cut++) {
                before_writes = flash_writes;
                read_fail_after = cut;
                ok &= st_save(obj, b, sizeof b) != 0 && flash_writes == before_writes;
                read_fail_after = -1;
                ok &= st_load(obj, got, sizeof got) == (int)sizeof a && !memcmp(got, a, sizeof a);
            }
        }
        bad += check("A/B read errors never overwrite committed settings or sounds", ok);
    }
    {
        st_hdr_t h;
        int ok = st_save(OBJ_UPRESET0, b, sizeof b) == 0;
        int newest = st_current(OBJ_UPRESET0, &h);
        ok &= newest >= 0;
        if (newest >= 0) nor[st_sector(OBJ_UPRESET0, (uint32_t)newest) + ST_PAYLOAD_OFF] ^= 1u;
        before_writes = flash_writes;
        read_fail_after = 3;
        ok &= st_save(OBJ_UPRESET0, b, sizeof b) != 0 && flash_writes == before_writes;
        read_fail_after = -1;
        ok &= st_load(OBJ_UPRESET0, got, sizeof got) == (int)sizeof a && !memcmp(got, a, sizeof a);
        ok &= st_save(OBJ_UPRESET0, b, sizeof b) == 0 &&
              st_load(OBJ_UPRESET0, got, sizeof got) == (int)sizeof b && !memcmp(got, b, sizeof b);
        bad += check("A/B fallback survives corruption and a failed older-copy read", ok);
    }
    bad += check("CRC-32 is zlib's (check value 0xCBF43926)", st_crc32("123456789", 9) == 0xCBF43926u);
    memset(nor, 0xFF, sizeof nor);
    st_save(OBJ_PROJECT0 + 2, a, sizeof a);
    st_save(OBJ_PROJECT0 + 2, b, sizeof b);              /* B is newer, in the other copy */
    {
        st_hdr_t h;
        int cur = st_current(OBJ_PROJECT0 + 2, &h);
        nor[st_root_addr((uint32_t)cur) + ST_PAYLOAD_OFF + 300] ^= 0x10;   /* rot in the newer copy */
    }
    n = st_load(OBJ_PROJECT0 + 2, got, sizeof got);
    bad += check("newer copy rotten -> the older one loads", n == (int)sizeof a && !memcmp(got, a, sizeof a));
    bad += check("save over the rotten copy", st_save(OBJ_PROJECT0 + 2, b, sizeof b) == 0);
    n = st_load(OBJ_PROJECT0 + 2, got, sizeof got);
    bad += check("... loads the new data", n == (int)sizeof b && !memcmp(got, b, sizeof b));
    corrupt_roots(OBJ_PROJECT0 + 2, 8);
    bad += check("both headers broken -> nothing", st_load(OBJ_PROJECT0 + 2, got, sizeof got) < 0);
    bad += check("data stays in the Undertow regions",
                 st_sector(OBJ_SETTINGS, 1) + 4096 <= 0xFF000 && st_root_addr(7) + 4096 <= 0x9F000 &&
                     st_sector(OBJ_UPRESET0, 0) >= 0xDC000 && st_sector(OBJ_UPRESET0 + 1, 1) + 4096 <= 0xE0000);
    /* the user presets' FM6 patches (1.0.3) in the two sectors of the retired FM6 bank: 0x9F000 (after the projects)
     * and 0xFE000 (after the settings); the two objects share them, told apart by the commit record's type */
    bad += check("FM6 user preset patches (and the retired bank) in the sectors 0x9F000 / 0xFE000",
                 OBJ_UPFM6 == 8u && OBJ_FM6BANK == OBJ_UPFM6 - 1 && st_sector(OBJ_UPFM6, 0) == 0x9F000u &&
                     st_root_addr(7) + 4096 == 0x9F000u && st_sector(OBJ_UPFM6, 1) == 0xFE000u &&
                     st_sector(OBJ_FM6BANK, 0) == 0x9F000u && st_sector(OBJ_FM6BANK, 1) == 0xFE000u &&
                     st_sector(OBJ_SETTINGS, 1) + 4096 == 0xFE000u);
    /* Autosave shares the journal without changing any other committed object. */
    {
        uint32_t o, c, ok = OBJ_AUTOSAVE == 9u && st_is_root(OBJ_AUTOSAVE) &&
                               st_sector(OBJ_AUTOSAVE, 0) == 0x100000u;
        static uint8_t snap[0x100000];
        for (c = 0; c < ST_ROOT_COUNT; c++)
            ok &= st_root_addr(c) + ST_SECTOR <= 0xE6000u || st_root_addr(c) >= 0xE8000u;
        memcpy(snap, nor, sizeof nor);
        ok &= st_save(OBJ_AUTOSAVE, a, sizeof a) == 0 && st_load(OBJ_AUTOSAVE, got, sizeof got) == (int)sizeof a &&
              !memcmp(got, a, sizeof a);
        for (o = 0; o < sizeof nor; o++) {
            int journal = 0;
            for (c = 0; c < ST_ROOT_COUNT; c++)
                journal |= o >= st_root_addr(c) && o < st_root_addr(c) + ST_SECTOR;
            if (!journal) ok &= snap[o] == nor[o];
        }
        bad += check("autosave writes only within the shared root journal", ok);
    }

    {
        static uint8_t copies[ST_ROOT_COUNT][ST_SECTOR];
        uint32_t cut;
        int ok = 1;
        memset(nor, 0xFF, sizeof nor);
        st_save(OBJ_PROJECT0, a, sizeof a);
        st_save(OBJ_PROJECT0, b, sizeof b);
        for (unsigned i = 0; i < ST_ROOT_COUNT; i++)
            memcpy(copies[i], nor + st_root_addr(i), ST_SECTOR);
        for (cut = 0; cut < sizeof a + sizeof(st_hdr_t); cut++) {
            for (unsigned i = 0; i < ST_ROOT_COUNT; i++)
                memcpy(nor + st_root_addr(i), copies[i], ST_SECTOR);
            fail_bytes = (int)cut;
            ok &= st_save(OBJ_PROJECT0, a, sizeof a) != 0;
            fail_bytes = -1;
            ok &= st_load(OBJ_PROJECT0, got, sizeof got) == (int)sizeof b && !memcmp(got, b, sizeof b);
        }
        bad += check("every payload/header byte cut keeps old data", ok);
        erase_error = 1;
        ok = st_save(OBJ_PROJECT0, a, sizeof a) != 0;
        erase_error = 0;
        bad += check("erase failure keeps old data", ok && st_load(OBJ_PROJECT0, got, sizeof got) == (int)sizeof b &&
                                                      !memcmp(got, b, sizeof b));
        write_protected = 1;
        ok = st_save(OBJ_PROJECT0, a, sizeof a) != 0;
        write_protected = 0;
        bad += check("write protection is a save error", ok && st_load(OBJ_PROJECT0, got, sizeof got) == (int)sizeof b &&
                                                            !memcmp(got, b, sizeof b));
    }
    {
        st_hdr_t h;
        uint32_t copy, seen = 0;
        for (copy = 0; copy < ST_ROOT_COUNT; copy++) {
            uint32_t off = st_root_addr(copy);
            if (!st_root_head(copy, &h) || h.type != OBJ_PROJECT0)
                continue;
            memcpy(&h, nor + off, sizeof h);
            h.seq = 0xFFFFFFFEu + seen++;
            h.hcrc = st_crc32(&h, sizeof h - 4u);
            memcpy(nor + off, &h, sizeof h);
        }
        bad += check("save sequence wraps", st_save(OBJ_PROJECT0, a, sizeof a) == 0);
        n = st_load(OBJ_PROJECT0, got, sizeof got);
        bad += check("wrapped sequence loads new data", n == (int)sizeof a && !memcmp(got, a, sizeof a));
        bad += check("save after sequence wrap", st_save(OBJ_PROJECT0, b, sizeof b) == 0 &&
                                                st_load(OBJ_PROJECT0, got, sizeof got) == (int)sizeof b &&
                                                !memcmp(got, b, sizeof b));
    }
    {
        static uint8_t snapshot[sizeof nor];
        uint8_t values[PROJECT_SLOTS + 1u], next;
        int ok = 1;
        memset(nor, 0xFF, sizeof nor);
        for (unsigned i = 0; i <= PROJECT_SLOTS; i++) {
            unsigned obj = i == PROJECT_SLOTS ? OBJ_AUTOSAVE : proj_object(i);
            values[i] = (uint8_t)(i + 1u);
            ok &= st_save(obj, &values[i], 1) == 0;
        }
        for (unsigned turn = 0; turn < 40u; turn++) {
            unsigned idx = turn % (PROJECT_SLOTS + 1u);
            unsigned obj = idx == PROJECT_SLOTS ? OBJ_AUTOSAVE : proj_object(idx);
            next = (uint8_t)(values[idx] + 30u);
            memcpy(snapshot, nor, sizeof nor);
            for (int cut = 0; cut <= 2; cut++) {
                memcpy(nor, snapshot, sizeof nor);
                fail_after = cut;
                int rc = st_save(obj, &next, 1);
                fail_after = -1;
                for (unsigned i = 0; i <= PROJECT_SLOTS; i++) {
                    uint8_t actual = 0, expected = i == idx && !rc ? next : values[i];
                    unsigned other = i == PROJECT_SLOTS ? OBJ_AUTOSAVE : proj_object(i);
                    ok &= st_load(other, &actual, 1) == 1 && actual == expected;
                }
            }
            values[idx] = next;
        }
        bad += check("journal interruptions preserve all 21 roots", ok);
    }
    {
        uint32_t calls;
        st_save(OBJ_PROJECT0, a, sizeof a);
        calls = io_calls;
        bad += check("invalid object load does no flash access", st_load(OBJ_COUNT, got, sizeof got) < 0 && io_calls == calls);
        bad += check("invalid object save does no flash access", st_save(OBJ_COUNT, a, sizeof a) < 0 && io_calls == calls);
        bad += check("wrapped object rejected", st_save(0xFFFFFFFFu, a, sizeof a) < 0 && io_calls == calls);
        memset(got, 'X', sizeof got);
        bad += check("small destination rejects whole object", st_load(OBJ_PROJECT0, got, sizeof got - 1u) < 0 && got[0] == 'X');
        bad += check("oversized save rejected", st_save(OBJ_PROJECT0, a, ST_PAYLOAD_MAX + 1u) < 0);
    }
    {
        const uint32_t objects[] = {OBJ_SETTINGS, OBJ_UPRESET0, OBJ_UPFM6, OBJ_AUTOSAVE};
        int ok = 1;
        for (unsigned i = 0; i < sizeof objects / sizeof objects[0]; i++) {
            ok &= st_save(objects[i], a, sizeof a) == 0;
            uint32_t writes = flash_writes;
            ok &= st_save(objects[i], a, sizeof a) == 0 && flash_writes == writes;
        }
        bad += check("unchanged settings, sounds, FM6 and autosave do not write", ok);
    }
    printf("%s\n", bad ? "STORAGE TEST FAILED" : "storage test passed");
    return bad != 0;
}
