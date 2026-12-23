/* SPDX-License-Identifier: GPL-3.0-only */
/* Exhaustive coefficient and swept-filter PCM regression. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "undertow_tables.h"
#include "core.h"
#include "dsp.c"
#include "flt.c"

static uint64_t hash_word(uint64_t hash, uint32_t value)
{
    for (unsigned i = 0; i < 4; i++) {
        hash ^= (value >> (8u * i)) & 255u;
        hash *= 1099511628211ull;
    }
    return hash;
}

int main(void)
{
    static const uint32_t types[] = {FT_LPMG, FT_LD, FT_OB24, FT_SK};
    uint64_t coeff = 1469598103934665603ull, pcm = coeff;
    uint32_t rng = 0x6738275au;
    for (int32_t i = 0; i <= 1024; i++) {
#ifdef FLT_TEST_OLD
        uint32_t pole = FLT_POLE[i];
#else
        uint32_t pole = fl_pole(fl_g(i));
#endif
        coeff = hash_word(coeff, pole);
    }
    for (unsigned t = 0; t < sizeof types / sizeof types[0]; t++)
        for (unsigned mode = 0; mode < 3; mode++) {
            flt_t f = {0};
            f.type = (uint8_t)types[t];
            f.bl = (uint8_t)(mode * 63);
            for (int32_t ci = 0; ci <= 1024; ci++) {
                int32_t b[32];
                for (unsigned j = 0; j < 32; j++) {
                    rng = rng * 1664525u + 1013904223u;
                    b[j] = (int32_t)(rng >> 16) - 32768;
                }
                f.ci = ci;
                flt_run(&f, 0, b, 32, types[t], 0, (int32_t)(mode * 63),
                        (int32_t)((ci + mode * 31) % 128), (int32_t)(mode * 63), ci);
                for (unsigned j = 0; j < 32; j++)
                    pcm = hash_word(pcm, (uint32_t)b[j]);
                for (unsigned j = 0; j < 8; j++)
                    pcm = hash_word(pcm, (uint32_t)f.s[j]);
                pcm = hash_word(pcm, (uint32_t)f.y);
            }
        }
    printf("filter pole coefficients %016llx, swept PCM/state %016llx\n",
           (unsigned long long)coeff, (unsigned long long)pcm);
#ifndef FLT_TEST_OLD
    assert(coeff == 0x52b5e599e68ce5b2ull && pcm == 0xf3fe874525401265ull);
#endif
    return 0;
}
