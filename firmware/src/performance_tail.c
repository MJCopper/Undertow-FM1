/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The tail runs with the transport clock alive but no sequencer/arp events.
 * Require two seconds of quiet (longer than any delay tap). A non-decaying
 * feedback patch fades over seconds 6..8, then clears DSP memory in 32 small
 * blocks while rendering is suspended. Never clear a whole delay in one ISR. */
static void gen_clear_slice(void *buf,uint32_t bytes,uint32_t part){
 uint32_t a=bytes*part/32u,b=bytes*(part+1u)/32u;memset((uint8_t*)buf+a,0,b-a);
}
static __attribute__((noinline)) void gen_tail_audio(int32_t*out,uint32_t n){
 if(gn.tail_clear){
  uint32_t part=gn.tail_clear-1u;
  memset(out,0,2u*n*sizeof *out);memset(dac_lo,0,2u*n);
  gen_clear_slice(dly_buf,sizeof dly_buf,part);gen_clear_slice(cho_buf,sizeof cho_buf,part);
  gen_clear_slice(rev_comb,sizeof rev_comb,part);gen_clear_slice(&rev_u,sizeof rev_u,part);
  gen_clear_slice(tflt_line,sizeof tflt_line,part);gen_clear_slice(&hl,sizeof hl,part);
  gen_clear_slice(tflt,sizeof tflt,part);gen_clear_slice(ins,sizeof ins,part);
  if(++gn.tail_clear>32u){
   /* Scalar stores preserve the compiler's independent FX field allocation. */
   fx.dly_w=fx.cho_w=fx.cho_ph=0;fx.dly_lp=fx.cho_y=0;
   for(unsigned j=0;j<4;j++){fx.comb_i[j]=0;fx.comb_lp[j]=0;fx.ph_s[j]=0;}fx.ap_i[0]=fx.ap_i[1]=0;
   fx.sp_w=0;fx.sp_lp=fx.sp_hp=fx.sp_he=fx.sp_size=0;fx.sp_ph=0;
   fx.dclr=0;fx.dly_lpr=fx.dpl=fx.dpr=fx.dmp=fx.dsp=0;
   fx.dmode=(uint8_t)song.g[G_DMODE];fx.rtype=(uint8_t)song.g[G_RTYPE];gn.finish=1;
  }return;
 }
 int quiet=1;uint32_t gain=gn.tail_samples>FS*6u?(uint32_t)clamp((int)((FS*8u-gn.tail_samples)*32768u/(FS*2u)),0,32768):32768u;
 for(uint32_t i=0;i<2*n;i++){
  int64_t v=(int64_t)out[i]*128+dac_lo[i];v=v*gain>>15;out[i]=(int32_t)(v>>7);dac_lo[i]=(uint8_t)(v&127);
  if(out[i]>8||out[i]<-8)quiet=0;
 }
 gn.tail_samples+=n;gn.tail_quiet=quiet?gn.tail_quiet+n:0;
 if(gn.tail_quiet>=FS*2u||gn.tail_samples>=FS*8u){gn.tail_clear=1;gn.dirty=1;}
}
