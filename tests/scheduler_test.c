/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define UNDERTOW_ADAPTIVE 1
#define FS 44100u
#define HALF_FRAMES 1024u
#define FM1_TICKS_PER_US 24u
#define NPART 6u
#include "scheduler.h"

/* Inputs in microseconds, matching the diagnostics page. */
static void feed(unsigned windows, unsigned primary, unsigned worker, unsigned wait, unsigned total)
{
    while (windows--) {
        unsigned n = sched_state.phase ? 5 : 6;
        while (n--) sched_observe(primary*24,worker*24,wait*24,total*24);
        assert(!sched_state.count);
    }
}
int main(void)
{
    assert(SCHED_HALVES==11 && SCHED_BIAS==80);
    feed(20,10000,10100,120,17000);
    assert(!sched_state.changes);
    feed(1,6841,10760,3940,18034);
    assert(SCHED_BIAS==80);
    feed(1,6841,10760,3940,18034);
    assert(SCHED_BIAS==16 && sched_state.changes==1);
    assert(sched_state.avg_wait==3940*24 && sched_state.peak_wait==3940*24);
    feed(2,6841,10760,3940,18034);
    assert(SCHED_BIAS==-48);
    feed(1,8000,11000,3100,19500);
    assert(SCHED_BIAS==-48);
    feed(1,8000,11000,3100,19500);
    assert(SCHED_BIAS==16 && sched_state.rollbacks==1);
    feed(12,6841,10760,3940,18034);
    assert(SCHED_BIAS==16);
    sched_reset();
    feed(2,10800,10000,100,18000);assert(SCHED_BIAS==96);
    feed(12,10000,10800,800,18000);assert(SCHED_BIAS==96);
    feed(2,10000,10800,800,16000);assert(SCHED_BIAS==64);
    feed(80,10000,11100,1200,16000);assert(SCHED_BIAS==SCHED_MIN);
    feed(80,15000,10000,100,21000);assert(SCHED_BIAS==SCHED_MAX);
    sched_reset();
    for (unsigned i=0;i<50;i++){
        feed(1,13000,8000,100,17000);
        feed(1,8000,13000,5100,17000);
    }
    feed(10,14000,8000,400,17000);
    assert(!sched_state.changes);
    sched_observe(0,0,0,1000);
    feed(1,12000,8000,50,16500);
    assert(!sched_state.changes);
    sched_observe(100,700,200,500);
    sched_observe(20,5,1,UINT32_MAX);
    sched_observe(800,120,300,1000);
    assert(!sched_state.count);
    uint32_t start=UINT32_MAX-17u, end=start+330000u;
    for(unsigned i=0;i<11;i++)sched_observe(end-start,220000,1000,388000);
    assert(SCHED_BIAS==144);
    assert(sched_cost(0,1,200)==200 && sched_cost(1,2,200)==200);
    sched_measure(0, 1400);
    sched_measure(0, 3000);
    sched_measure(1, 1000);
    assert(sched_track[0].average_ticks == 1600 && sched_track[0].peak_ticks == 3000);
    sched_train();
    assert(sched_track[0].scale==272 && sched_track[1].scale==240);
    for (int i=0;i<80;i++) sched_train();
    assert(sched_track[0].scale>=380 && sched_track[1].scale<=132);
    unsigned scale=sched_track[0].scale;
    sched_track[0].ticks=UINT32_MAX;sched_train();
    assert(sched_track[0].scale==scale);
    assert(sched_cost(0,3,200)==200 && sched_track[1].scale<=132);
    assert(!sched_track[0].peak_ticks && !sched_track[0].average_ticks);
    sched_reset();
    assert(SCHED_BIAS==80 && !sched_state.rollbacks && sched_cost(1,2,200)==200);
    puts("Adaptive feedback, FM-1 trace, calibration, bounds, silence, rollback and timer wrap passed");
}
