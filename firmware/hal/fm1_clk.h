/* SPDX-License-Identifier: GPL-3.0-only */
/* Report the clock left by the boot stage without modifying the PLL. */
#pragma once
#include <stdint.h>
#include "fm1_clk_regs.h"

static uint32_t fm1_clk_mhz(void)
{
    uint32_t regs[8];
    fm1_clk_regs(regs);
    uint32_t ref = ((regs[3] & 0x0C000000u) == 0x08000000u ? 40000u : 24000u) /
                   (((regs[4] >> 2) & 31u) + 2u);           /* kHz */
    if ((regs[2] & 15u) != 6u || !(regs[1] & 0x100u))
        return 0;
    return (ref * ((regs[5] & 0xFFFu) + 2u) * 2u / 3u + 500u) / 1000u;
}

/* The flash controller's clock divider: SFC = HSB / (n + 1). */
static uint32_t fm1_sfc_baud(void)
{
    uint32_t regs[8];
    fm1_clk_regs(regs);
    return regs[6];
}
