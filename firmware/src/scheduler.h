/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#ifndef C1_PRIMARY_BIAS
#define C1_PRIMARY_BIAS 80
#endif
#ifndef UNDERTOW_ADAPTIVE
#define UNDERTOW_ADAPTIVE 0
#endif
#define SCHED_MIN (-320)
#define SCHED_MAX 640
#define SCHED_DEADLINE ((HALF_FRAMES * 1000000u / FS) * FM1_TICKS_PER_US)
_Static_assert((int)C1_PRIMARY_BIAS >= SCHED_MIN && (int)C1_PRIMARY_BIAS <= SCHED_MAX,
               "scheduler bias outside calibrated range");
#if UNDERTOW_ADAPTIVE
/* Alternating six and five halves gives 127.7 ms per observation window and
 * at least 255 ms between decisions at 44.1 kHz. */
#define SCHED_HALVES ((FS + HALF_FRAMES*2u)/(HALF_FRAMES*4u))
static struct {
    int bias, previous, direction;
    unsigned changes, rollbacks, count, primary, worker, total, wait;
    unsigned baseline, cooldown, phase, avg_wait, peak_wait;
} sched_state = {.bias = C1_PRIMARY_BIAS};
#define SCHED_BIAS sched_state.bias

/* Each rendering core owns only its assigned tracks during a block. The
 * primary updates the multipliers after the worker completion barrier. */
static struct {
    uint32_t identity, ticks, peak_ticks, average_ticks;
    uint16_t raw, scale;
} sched_track[NPART];

static void sched_reset(void)
{
    memset(&sched_state, 0, sizeof sched_state);
    memset(sched_track, 0, sizeof sched_track);
    SCHED_BIAS = C1_PRIMARY_BIAS;
}

/* Q8.8. The model remains the fallback for a new sound. */
static unsigned sched_cost(unsigned k, unsigned identity, unsigned raw)
{
    if (!sched_track[k].scale || sched_track[k].identity != identity) {
        sched_track[k].peak_ticks = sched_track[k].average_ticks = 0;
        sched_track[k].identity = identity;
        sched_track[k].scale = 256;
    }
    sched_track[k].raw = raw;
    return (raw * sched_track[k].scale + 128u) >> 8;
}

/* Called by the track owner once per sampled control block. No extra clock reads. */
static inline void sched_measure(unsigned k, uint32_t ticks)
{
    sched_track[k].ticks = ticks;
    if (!sched_track[k].raw || ticks > SCHED_DEADLINE) return;
    if (ticks > sched_track[k].peak_ticks) sched_track[k].peak_ticks = ticks;
    unsigned avg = sched_track[k].average_ticks;
    sched_track[k].average_ticks = avg ? (7u * avg + ticks + 4u) >> 3 : ticks;
}

static __attribute__((noinline,minsize)) void sched_train(void)
{
    unsigned cost = 0, time = 0, active = 0;
    for (unsigned k=0;k<NPART;k++) {
        if (!sched_track[k].raw) continue;
        unsigned t = sched_track[k].ticks;
        if (!t || t > SCHED_DEADLINE) return;
        cost += sched_track[k].raw;
        time += t;
        active++;
    }
    if (active < 2) return;
    /* Compare each track's share of elapsed work with its share of model
     * cost. One noisy sample cannot move a scale by more than 1/8 of the gap. */
    for (unsigned k=0;k<NPART;k++) {
        unsigned raw = sched_track[k].raw;
        if (!raw) continue;
        unsigned share = (sched_track[k].ticks * 4096u) / time;
        unsigned target = (share * cost / raw + 8u) >> 4;
        target = target < 128 ? 128 : target > 512 ? 512 : target;
        sched_track[k].scale = (7u*sched_track[k].scale + target + 4u) >> 3;
    }
}

/* Compare only concurrently rendered tracks. Shared FX and USB contribute
 * to the total deadline and rollback, never to the parallel timing gap. */
static __attribute__((noinline,minsize)) void sched_observe(unsigned primary, unsigned worker,
                                                           unsigned wait, unsigned elapsed)
{
    if (!worker || !primary || elapsed > 2u*SCHED_DEADLINE || worker > elapsed ||
        wait > elapsed || primary > elapsed-wait) {
        sched_state.count = sched_state.phase = 0;
        sched_state.direction = 0;
        sched_state.baseline = 0;
        return;
    }
    if (wait > sched_state.peak_wait) sched_state.peak_wait = wait;
    if (!sched_state.count)
        sched_state.primary = sched_state.worker = sched_state.total = sched_state.wait = 0;
    sched_state.primary += primary;
    sched_state.worker += worker;
    sched_state.total += elapsed;
    sched_state.wait += wait;
    unsigned samples = (SCHED_HALVES + 1u - sched_state.phase)/2u;
    if (++sched_state.count < samples) return;
    sched_state.phase ^= 1;
    sched_state.count = 0;
    unsigned total = sched_state.total / samples;
    unsigned delay = sched_state.wait / samples;
    sched_state.avg_wait = delay;
    if (sched_state.cooldown) { sched_state.cooldown--; return; }
    int gap = (int)sched_state.primary - (int)sched_state.worker;
    int tolerance = (int)(sched_state.primary + sched_state.worker) / 40;
    int dir = gap > tolerance ? 1 : gap < -tolerance ? -1 : 0;
    int magnitude = gap < 0 ? -gap : gap;
    int step = magnitude > 4*tolerance ? 64 : magnitude > 2*tolerance ? 32 : 16;
    if (delay >= 750u*FM1_TICKS_PER_US) {
        dir = -1;
        step = delay >= 1500u*FM1_TICKS_PER_US ? 64 : 32;
    } else if (delay >= 250u*FM1_TICKS_PER_US && dir > 0) dir = 0;
    if (total >= SCHED_DEADLINE*9u/10u && step < 32) step = 32;

    /* Require two consecutive windows even for a rollback. Suppress a
     * reversal between equally fast assignments unless waiting is severe. */
    unsigned base = sched_state.baseline;
    if (base && total > base + base/20) dir = 2;
    else if (base && dir && delay < 1500u*FM1_TICKS_PER_US &&
             total >= base - base/20 && (dir>0) == (SCHED_BIAS < sched_state.previous)) {
        sched_state.direction = 0;
        return;
    }
    if (!dir || dir != sched_state.direction) {
        sched_state.direction = dir;
        if (dir != 2) sched_state.baseline = 0;
        return;
    }
    int next;
    if (dir==2) {
        next = sched_state.previous;
        sched_state.cooldown = 12;
        sched_state.rollbacks++;
    } else {
        next = SCHED_BIAS + dir*step;
        next = next < SCHED_MIN ? SCHED_MIN : next > SCHED_MAX ? SCHED_MAX : next;
        if (next == SCHED_BIAS) return;
    }
    sched_state.baseline = dir==2 ? 0 : total;
    sched_state.previous = SCHED_BIAS;
    SCHED_BIAS = next;
    sched_state.changes++;
    sched_state.direction = 0;
}
#else
#define SCHED_BIAS ((int)C1_PRIMARY_BIAS)
#endif
