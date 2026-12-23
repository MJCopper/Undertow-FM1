/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Fade all of a part's sums from the same ramp position. Otherwise SPREAD
 * and lane PAN retain an unfaded side signal after the mono sum has faded. */
static __attribute__((noinline)) void gen_part_audio(track_t*t,int32_t*b,uint32_t n){
 uint32_t k=(uint32_t)(t-trk);int32_t from=gn.gain[k],dynamics=gn.dynamics_gain[k],drive=gn.drive_mix[k];
 gen_drive_reference(k,b,n);
 gn.break_fade[k]=(uint16_t)clamp((int)gn.break_fade[k]+(gn.running&&gn.overlay[1].active&&((gn.targets>>k)&1u)?2*(int)n:-2*(int)n),0,FS);
 gn.fade[k]=(uint16_t)clamp((int)gn.fade[k]+(((gn.muted>>k)&1u)?(int)n:-(int)n),0,FS);
 if(t->spread_on||t->lpan_on){
  gen_audio(k,SPREAD_BUF(t),n,1);gn.gain[k]=from;gn.dynamics_gain[k]=dynamics;gn.drive_mix[k]=(int16_t)drive;
  if(t->lpan_on){gen_audio(k,LPAN_BUF(t),n,2);gn.gain[k]=from;gn.dynamics_gain[k]=dynamics;gn.drive_mix[k]=(int16_t)drive;}
 }
 gen_audio(k,b,n,0);
}
