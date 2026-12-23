/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* I2S output (ALNK0 -> external codec) and the
 * audio ISR: per half buffer, blocks of CTL samples: mix_block (fx.c: events ->
 * each synth part -> dist -> level / pan -> sends -> buses -> master) -> USB audio (uac_tap) -> the metronome's
 * click (click.c, the DAC only) -> 24-bit stereo. */
/* registers: hal/fm1_audio.h */
#define AUDIO_DIAGNOSTICS 1
#define HALF_WORDS (HALF_FRAMES * 2u)
#define CPU_AVG (4096u / HALF_FRAMES)   /* halves the load meter averages: ~93 ms */
#define OUT_SHIFT 7               /* Q15 -> 24-bit, -6 dBFS ceiling (M0f ran clean at -18 dBFS) */

_Static_assert(HALF_FRAMES % CTL == 0u, "DMA halves contain whole control blocks");
static int32_t abuf[2u * HALF_WORDS] __attribute__((aligned(4), section(".pool")));

/* diagnostics, kept across resets and UBOOT entry: read with `fm1t memr` */
#define DBG_MAGIC 0x44424731u                       /* "DBG1" */
struct undertow_dbg {
    uint32_t magic, halves, max_us, nested, in_audio, late, timer_irqs, ui_frames;
    uint32_t last_us, cpu_q8, boots;
    uint32_t stage, page, home;           /* where the main loop is (breadcrumbs) */
    uint32_t prev_stage, prev_page, prev_home, prev_rst, prev_frames;   /* as found at boot */
} undertow_dbg __attribute__((section(".noinit")));
/* Rolling core peaks in 100 ms buckets. One packed observation per bucket. */
#define CORE_PEAK_BUCKET_MS 100u
#define CORE_PEAK_COUNT 100u
static volatile uint16_t core_peak_ring[CORE_PEAK_COUNT] __attribute__((section(".pool")));
static uint32_t core_peak_bucket;

static void core_peak_reset(void)
{
    memset((void *)core_peak_ring, 0, sizeof core_peak_ring);
    core_peak_bucket = fm1_ms / CORE_PEAK_BUCKET_MS;
}

static __attribute__((noinline,minsize)) void core_peak_record(uint32_t primary, uint32_t worker)
{
    const uint32_t ticks_per_percent = (HALF_FRAMES * 1000000u / FS) * FM1_TICKS_PER_US / 100u;
    uint32_t bucket = fm1_ms / CORE_PEAK_BUCKET_MS;
    if (bucket - core_peak_bucket >= CORE_PEAK_COUNT)
        core_peak_reset();
    while (core_peak_bucket < bucket)
        core_peak_ring[++core_peak_bucket % CORE_PEAK_COUNT] = 0;
    unsigned slot = bucket % CORE_PEAK_COUNT;
    unsigned old = core_peak_ring[slot];
    primary = (uint32_t)clamp(primary / ticks_per_percent, old & 255u, 255);
    worker = (uint32_t)clamp(worker / ticks_per_percent, old >> 8, 255);
    core_peak_ring[slot] = (uint16_t)((worker << 8) | primary);
}

static void core_peaks(uint32_t now, uint32_t latest, unsigned peak[2])
{
    uint32_t age = now / CORE_PEAK_BUCKET_MS - latest;
    peak[0] = peak[1] = 0;
    if (age >= CORE_PEAK_COUNT)
        return;
    unsigned cursor = latest % CORE_PEAK_COUNT;
    for (unsigned i = age; i < CORE_PEAK_COUNT; i++) {
        unsigned record = core_peak_ring[cursor];
        for (unsigned core = 0; core < 2; core++) {
            unsigned load = (record >> (8 * core)) & 255u;
            if (load > peak[core]) peak[core] = load;
        }
        cursor = cursor ? cursor - 1 : CORE_PEAK_COUNT - 1;
    }
}
#if UNDERTOW_PEAK_TRACE
static uint32_t peak_detail[5], peak_mask;
static int peak_bias;
#endif
static volatile uint32_t audio_halves, audio_max_us, audio_elapsed_ticks;
static volatile uint32_t t5_nested_ticks;              /* TIMER4 ticks TIMER5 spent nested in this ISR (main.c) */
static uint32_t audio_cpu_rem;                         /* keep the fractional IIR step: no low-load bias */
#define SCOPE_N 512u
static int16_t scope_buf[SCOPE_N];
static uint32_t scope_w;

static struct {
    uint16_t local_gain, usb_gain;
    uint8_t target_usb, silent_halves;
} audio_route = {256, 256, 0, 0};

static __attribute__((noinline)) void audio_route_begin(void)
{
#if UNDERTOW_UAC
    uint32_t automatic = fx_usb_auto != 0u;
    uint32_t target = automatic && uac_route_active();
    audio_route.target_usb = (uint8_t)target;
    if (!automatic) {
        audio_route.usb_gain = 256;
        audio_route.silent_halves = 0;
    } else if (!target) {
        audio_route.usb_gain = 0;
        audio_route.silent_halves = 0;
    } else if (audio_route.local_gain) {
        audio_route.usb_gain = 0;
        audio_route.silent_halves = 0;
    } else if (audio_route.silent_halves < 2u) {
        audio_route.silent_halves++;
        if (audio_route.silent_halves == 2u)
            audio_route.usb_gain = 1u;
    }
#else
    audio_route.target_usb = 0;
    audio_route.usb_gain = 256;
#endif
}

static __attribute__((noinline)) void audio_route_local(int32_t *out, uint32_t n)
{
    uint32_t gain = audio_route.local_gain;
    uint32_t target = audio_route.target_usb ? 0u : 256u;
    if (gain == 0u && target == 0u) {
        memset(out, 0, 2u * n * sizeof *out);
        return;
    }
    if (gain == 256u && target == 256u)
        return;
    for (uint32_t i = 0; i < n; i++) {
        out[2u * i] = (out[2u * i] * (int32_t)gain) >> 8;
        out[2u * i + 1u] = (out[2u * i + 1u] * (int32_t)gain) >> 8;
        if (gain < target) gain++;
        else if (gain > target) gain--;
    }
    audio_route.local_gain = (uint16_t)gain;
}

static void audio_block(int32_t *out, uint32_t n)       /* mix (fx.c), then Q15 -> 24 bit */
{
    uint32_t i;
    mix_block(out, n);
#if UNDERTOW_PEAK_TRACE
    if (peak_shared_at) peak_shared_ticks += fm1_ticks() - peak_shared_at;
#endif
#if UNDERTOW_UAC
    uac_tap(out, dac_lo, n, audio_route.usb_gain);      /* USB fades in after the local DMA has gone quiet */
    if (audio_route.usb_gain && audio_route.usb_gain < 256u) {
        uint32_t gain = audio_route.usb_gain + n;
        audio_route.usb_gain = (uint16_t)(gain < 256u ? gain : 256u);
    }
#endif
    if (fx_usb_fixed)                                   /* USB LEVEL FIXED: USB took the full level, the DAC */
        usb_fixed_dac(out, n);                          /* (speaker, headphones) gets MASTER's (fx.c) */
    for (i = 1; i < n; i += 2u)                         /* the HOME scope: the music, before the click */
        scope_buf[scope_w++ & (SCOPE_N - 1u)] = (int16_t)out[2u * i];
    click_render(out, n);                               /* the metronome (click.c): the DAC only, not USB */
    for (i = 0; i < n; i++) {                           /* ((2.5, #110) and MASTER's 7 bits below Q15: fx.c dac_lo) */
        out[2u * i] = out[2u * i] * (1 << OUT_SHIFT) + dac_lo[2u * i];
        out[2u * i + 1u] = out[2u * i + 1u] * (1 << OUT_SHIFT) + dac_lo[2u * i + 1u];
    }
    sy_render(out, n);                                  /* MENU > AUDIO > SYNC OUT: mono + sync pulses, the DAC only (sync_out.c) */
    if (audio_route.local_gain != 256u || audio_route.target_usb)
        audio_route_local(out, n);
}

/* Overload: two halves in a row above 90 % (the render plus TIMER5 nested in it), fade one voice over the
 * next block, and one more each half while it lasts. Keep each part's
 * lowest POLY note and MONO / LEGATO / UNISON lead, as the shared budget does. */
static volatile uint8_t shed_req;
static uint8_t shed_over;                              /* bit k: the half k halves ago was over 90 % */
#define SHED_TICKS ((HALF_FRAMES * 1000000u / FS) * 90u / 100u * FM1_TICKS_PER_US)   /* 90 % of a half */
static uint32_t shed_count;

/* end of a half: all = its ticks, TIMER5 nested in it included -> the render alone in us. The deadline sees
 * both; shed after 2 overloaded halves in a row (out of line: keeps the ISR's render loops as they were) */
static __attribute__((noinline)) uint32_t shed_check(uint32_t all)
{
    shed_over = (uint8_t)(shed_over << 1 | (all > SHED_TICKS));
    if ((shed_over & 3u) == 3u)
        shed_req = 1;
    return (all - t5_nested_ticks) / FM1_TICKS_PER_US;
}

/* (custom) UNISON's room (voice.c uni_tight, read when a note starts its voices): UNI_NV_LO from two halves in a row
 * over UNI_HI, back to UNI_NV once the load stayed under UNI_LO for a second. Before the shedding's 90 %: an ARP of
 * 16-voice notes restarts them every note, faster than the shedding fades them (one a half), and the halves ran late */
#define UNI_HI 192u                                     /* 75 % (Q8 of a half) */
#define UNI_LO 115u                                     /* 45 % */
static uint8_t uni_over;
static uint16_t uni_calm;
static __attribute__((noinline)) void uni_load(uint32_t us)
{
    uint32_t q = us * 256u / (HALF_FRAMES * 1000000u / FS);
    uni_over = (uint8_t)(uni_over << 1 | (q > UNI_HI));
    if ((uni_over & 3u) == 3u) {
        uni_tight = 1;
        uni_calm = 0;
    } else if (q >= UNI_LO)
        uni_calm = 0;
    else if (uni_tight && ++uni_calm >= FS / HALF_FRAMES)
        uni_tight = 0;
}

static void shed_voice(void)
{
    uint32_t p, i;
    voice_t *best = 0;
    CAST(cast_ev('s'));                                 /* (Undertow Studio: the copy can't know the unit's load) */
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk[p].v[i];
            if (v->active && !v->gate && v->stage != 4u && (!best || v->env < best->env))
                best = v;
        }
    if (best) {
        voice_kill(best);
        shed_count++;
        return;
    }
    for (p = 0; p < NPART; p++) {
        const track_t *t = &trk[p];
        uint32_t mode = trk_vmode(t), low = mode == V_POLY ? lowest_held(t) : 0u;
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk[p].v[i];
            if (v->active && v->gate && v->stage != 4u &&
                ((mode == V_POLY && i != low) || (mode != V_POLY && i > 0u))) {
                if (!best || v->age < best->age)
                    best = v;
            }
        }
    }
    if (best) {
        voice_kill(best);
        shed_count++;
    }
}

void fm1_alnk0_irq(void)                       /* via isr_alnk0 (hal/fm1_isr.S) */
{
    uint8_t p;
    uint32_t t0;
    undertow_dbg.in_audio = 1;                   /* first: TIMER5 nests from here on (main.c) */
    p = fm1_audio_pending();
    t0 = fm1_ticks();
    t5_nested_ticks = 0;
    fm1_audio_ack_aux(p);
    if (p & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half(), b, us;
        int32_t *o = &abuf[half * HALF_WORDS];
        if (shed_req) {
            shed_req = 0;
            shed_voice();
        }
#if UNDERTOW_UAC
        uac_render_start();
#endif
        audio_route_begin();
#if defined(UNDERTOW_DEVICE_CPU_TIMING)
        worker_ticks = worker_wait_ticks = 0;
        sched_parallel = sched_mask = sched_longest = 0;
#if UNDERTOW_ADAPTIVE
        /* Measure the last complete control block on both cores. */
        sched_sample_block = dblock + HALF_FRAMES/CTL;
#endif
#if UNDERTOW_PEAK_TRACE
        peak_track_ticks = peak_shared_ticks = 0;
#endif
#endif
        for (b = 0; b < HALF_FRAMES; b += CTL) {
            mo.tick = t0 + (HALF_FRAMES + b) * DAC_TICKS;   /* when this block plays ((2.2) MIDI OUT, usb.c; seq.c kb_lat) */
            audio_block(o + 2u * b, CTL);
        }
        fm1_audio_ack_half();
        audio_halves++;
#if UNDERTOW_ADAPTIVE && defined(UNDERTOW_DEVICE_CPU_TIMING)
        if (worker_ticks && C1_ON() && dblock == sched_sample_block) sched_train();
#endif
        uint32_t elapsed = fm1_ticks() - t0;
#if defined(UNDERTOW_DEVICE_CPU_TIMING)
        core_peak_record(elapsed > worker_wait_ticks ? elapsed - worker_wait_ticks : 0, worker_ticks);
#else
        core_peak_record(elapsed, 0);
#endif
        if (elapsed > audio_elapsed_ticks) {
            audio_elapsed_ticks = elapsed;
#if UNDERTOW_PEAK_TRACE
            peak_detail[0] = peak_track_ticks;
            peak_detail[1] = worker_ticks;
            peak_detail[2] = worker_wait_ticks;
            peak_detail[3] = peak_shared_ticks;
            peak_detail[4] = t5_nested_ticks;
#if defined(UNDERTOW_DEVICE_CPU_TIMING)
            peak_bias = SCHED_BIAS;
            peak_mask = sched_mask;
#endif
#endif
        }
#if UNDERTOW_PROFILE
        opt_record(5, elapsed);
#endif
#if UNDERTOW_ADAPTIVE && defined(UNDERTOW_DEVICE_CPU_TIMING)
        /* A failed handoff holds the worker offline until restart. */
        sched_observe(C1_ON() ? sched_parallel : 0, worker_ticks, worker_wait_ticks, elapsed);
#endif
        us = shed_check(elapsed);
        uni_load(us);                                   /* ((custom) UNISON's room) */
        if (us > audio_max_us)
            audio_max_us = us;
        {
            uint32_t load = song.cpu_q8 * (CPU_AVG - 1u) + (us * 256u) / (HALF_FRAMES * 1000000u / FS) + audio_cpu_rem;
            song.cpu_q8 = load / CPU_AVG;
            audio_cpu_rem = load % CPU_AVG;
        }
        if (fm1_audio_free_half() != half)
            undertow_dbg.late++;                         /* the DMA moved on while we rendered */
        undertow_dbg.halves++;
        undertow_dbg.last_us = us;
        if (us > undertow_dbg.max_us)
            undertow_dbg.max_us = us;
        undertow_dbg.cpu_q8 = song.cpu_q8;
    }
    undertow_dbg.in_audio = 0;
}
extern void isr_alnk0(void);

static void audio_init(void)                   /* codec and ALNK0 bring-up (fm1_audio.h) */
{
    uint32_t i;
    audio_route.local_gain = audio_route.usb_gain = 256u;
    audio_route.target_usb = audio_route.silent_halves = 0;
    for (i = 0; i < 2u * HALF_WORDS; i++)
        abuf[i] = 0;
    fm1_audio_init(abuf, HALF_WORDS, isr_alnk0, 3);
}

#if UNDERTOW_PROFILE
static void runtime_profile_values(uint32_t v[17]){
 fm1_irq_off();
 v[0]=opt_profile.samples;for(unsigned i=0;i<3;i++)v[i+1]=opt_profile.max[i]/24u;
 v[4]=undertow_dbg.max_us;v[5]=undertow_dbg.late;v[6]=shed_count;
 v[7]=C1_ON();
#if UNDERTOW_CPU2
 v[8]=fm1_c1_wait_max/24u;
#else
 v[8]=0;
#endif
 v[9]=fm1_ms;v[10]=opt_profile.max[3]/24u;v[11]=opt_profile.max[4]/24u;
 v[12]=opt_profile.max[5]/24u;
#if UNDERTOW_UAC
 v[13]=uac.underruns;v[14]=uac.overruns;v[15]=uac.missed;v[16]=uac.stalls;
#else
 for(unsigned i=13;i<17;i++)v[i]=0;
#endif
 fm1_irq_on();
}
static void runtime_profile_reset(void){
 fm1_irq_off();memset(&opt_profile,0,sizeof opt_profile);
 memset(opt_tracks,0,sizeof opt_tracks);
 undertow_dbg.max_us=undertow_dbg.late=0;audio_max_us=0;shed_count=0;
#if UNDERTOW_UAC
 uac.underruns=uac.overruns=uac.missed=uac.stalls=0;
#endif
#if UNDERTOW_CPU2
 fm1_c1_wait_max=0;
#endif
 fm1_irq_on();
}
#endif
