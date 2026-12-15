/* SPDX-License-Identifier: GPL-3.0-only */
/* Optional sampled stage timings. No buffers, heap, or production-build work. */
#ifndef UNDERTOW_PROFILE
#define UNDERTOW_PROFILE 0
#endif
#if UNDERTOW_PROFILE
#ifndef OPT_TICKS
#define OPT_TICKS() fm1_ticks()
#endif
static void runtime_profile_values(uint32_t values[17]);
static void runtime_profile_reset(void);
static struct {uint32_t blocks,samples,at,max[6];uint8_t active;} opt_profile;
static void opt_begin(void){opt_profile.active=!(opt_profile.blocks++&63u);if(opt_profile.active){opt_profile.samples++;opt_profile.at=OPT_TICKS();}}
static void opt_record(unsigned i,uint32_t dt){if(dt>opt_profile.max[i])opt_profile.max[i]=dt;}
static void opt_stage(unsigned i){if(opt_profile.active){uint32_t now=OPT_TICKS(),dt=now-opt_profile.at;if(dt>opt_profile.max[i])opt_profile.max[i]=dt;opt_profile.at=now;}}
#define OPT_BEGIN() opt_begin()
#define OPT_STAGE(i) opt_stage(i)
#else
#define OPT_BEGIN() ((void)0)
#define OPT_STAGE(i) ((void)0)
#endif
