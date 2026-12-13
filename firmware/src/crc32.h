/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef UNDERTOW_CRC32_H
#define UNDERTOW_CRC32_H
#include <stdint.h>
/* Uncomplemented running CRC: callers can stream spans without a RAM copy. */
static uint32_t crc32_update(uint32_t c, const void *p, uint32_t n)
{
    static const uint32_t table[16] = {
        0x00000000u,0x1DB71064u,0x3B6E20C8u,0x26D930ACu,
        0x76DC4190u,0x6B6B51F4u,0x4DB26158u,0x5005713Cu,
        0xEDB88320u,0xF00F9344u,0xD6D6A3E8u,0xCB61B38Cu,
        0x9B64C2B0u,0x86D3D2D4u,0xA00AE278u,0xBDBDF21Cu
    };
    const uint8_t *b = p;
    while (n--) {
        c ^= *b++;
        c = (c >> 4) ^ table[c & 15u];
        c = (c >> 4) ^ table[c & 15u];
    }
    return c;
}
#endif
