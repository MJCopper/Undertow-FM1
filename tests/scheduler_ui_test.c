/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#define UNDERTOW_ADAPTIVE 1
#define UNDERTOW_PEAK_TRACE 1
#define UNDERTOW_DEVICE_CPU_TIMING 1
#define FM1_TICKS_PER_US 1u
#define UI_TEST_NO_MAIN 1
static uint32_t audio_elapsed_ticks, peak_detail[5], peak_mask;
static int peak_bias;
static uint32_t fm1_ticks(void);
#include "ui_test.c"

int main(void)
{
    ui_power_on();
    ui.menu = 3;
    ui.menu_scroll = 0;
    sched_reset();
    SCHED_BIAS = -320;
    peak_bias = -48;
    peak_mask = 21;
    sched_mask = 42;
    sched_state.changes = 15;
    sched_state.rollbacks = 3;
    sched_state.peak_wait = 3940;
    for (unsigned k=0;k<NPART;k++) {
        part_cost[k] = 3333;
        sched_track[k].scale = k&1 ? 512 : 128;
    }
    turn(EN_PRESET,1);
    assert(ui.menu_scroll == 1);
    ui.force = 1; draw_diagnostics();
    static uint16_t worst[240*240];
    memcpy(worst,host_screen,sizeof worst);
    turn(EN_PRESET,1);
    assert(ui.menu_scroll == 2);
    ui.force = 1; draw_diagnostics();
    assert(memcmp(worst,host_screen,sizeof worst));
    turn(EN_PRESET,1); assert(ui.menu_scroll == 3);
    sched_track[1].raw = 100;
    sched_measure(1, 150);
    ui.force = 1; draw_diagnostics();
    memcpy(worst,host_screen,sizeof worst);
    sched_measure(1, 330);
    ui.force = 1; draw_diagnostics();
    assert(memcmp(worst,host_screen,sizeof worst));
    turn(EN_PRESET,1); assert(ui.menu_scroll == 0);
    turn(EN_PRESET,-1); assert(ui.menu_scroll == 3);
    press(B_OCTUP);
    assert(!sched_state.changes && !sched_state.rollbacks && !sched_state.peak_wait);
    assert(!sched_track[1].peak_ticks && !sched_track[1].average_ticks);
    assert(SCHED_BIAS == -320 && sched_track[1].scale == 512);
    press(B_OCTDN); assert(ui.menu==1);
    puts("Scheduler navigation, signed bias, calibration and counter reset passed");
}
