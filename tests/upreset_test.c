/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Current preset parsing and persistent bank round trip. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define __attribute__(x)
#define UP_HOST 1
#include "../firmware/src/core.h"

static uint8_t nor[0x100000];
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    return 0;
}
#include "../firmware/src/storage.c"
static int eng_ok(uint32_t e) { return e < NENGINES && e != ENGI_DIGITAL; }
#include "../firmware/src/upreset.c"

static int check(const char *what, int ok)
{
    printf("%-46s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

static uint32_t put_frame(uint8_t *a, uint32_t slot, uint32_t eng, const char *name, int32_t base)
{
    uint32_t n = 0, i;
    a[n++] = (uint8_t)slot;
    a[n++] = (uint8_t)eng;
    for (i = 0; name[i]; i++)
        a[n++] = (uint8_t)name[i];
    a[n++] = 0;
    for (i = 0; i < P_COUNT; i++) {
        uint32_t u = (uint32_t)(base + (int32_t)(i % 100u) + 8192);   /* ((1.3) P_COUNT past 127: values in range) */
        a[n++] = u & 127u;
        a[n++] = (u >> 7) & 127u;
    }
    for (i = 0; i < 16u; i++) {
        a[n++] = (uint8_t)(i % 3u ? 40u + i : 0u);  /* rests on 0, 3, 6 .. */
        a[n++] = (uint8_t)(i == 3u ? 4u : i % 3u ? 1u : 2u);   /* step 3: tie; slide on a rest drops */
    }
    return n;
}

int main(void)
{
    uint8_t a[640]; up_rec_t r; uint32_t slot, n; int bad=0;
    memset(nor,255,sizeof nor);
    n=put_frame(a,5,2,"Bass One",-40);
    bad+=check("current UP_PUT parses",!up_parse(a,n,&r,&slot)&&slot==5&&up_valid(&r));
    for(uint32_t i=0;i<n;i++) bad+=up_parse(a,i,&r,&slot)!=1;
    bad+=check("truncated frames rejected",!bad);
    up_parse(a,n,&r,&slot);
    up_bank[0].magic=UP_BANK_MAGIC;up_bank[0].rsize=sizeof r;up_bank[0].nslot=UP_PER_BANK;up_bank[0].r[5]=r;
    bad+=check("current bank saves",!st_save(OBJ_UPRESET0,&up_bank[0],sizeof up_bank[0]));
    memset(&up_bank[0],0,sizeof up_bank[0]);
    int len=st_load(OBJ_UPRESET0,&up_bank[0],sizeof up_bank[0]);up_bank_check(0,len);
    bad+=check("current sound survives reload",up_used(5)&&!memcmp(up_rec(5),&r,sizeof r));
    up_rec(5)->ver=1;up_bank_check(0,len);
    bad+=check("incompatible preset discarded",!up_used(5)&&!up_rec(5)->used);
    return !!bad;
}
