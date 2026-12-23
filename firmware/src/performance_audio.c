/* SPDX-License-Identifier: GPL-3.0-only */
static __attribute__((noinline,minsize)) void gen_zero(int32_t*b,uint32_t n){memset(b,0,n*sizeof *b);}
static __attribute__((noinline,minsize)) void gen_dynamics_audio(unsigned k,int32_t*b,unsigned n){
 int32_t target=0,gain=gn.dynamics_gain[k];
 if(gn.running&&((gn.targets>>k)&1u)){
  int gate=gn.value[GN_DYNAMICS][1];
  if(gate< -30&&!trk[k].seq_n){
   int32_t closed=(-gate-30)*32768/70;
   target-=((target+32768)*closed)>>15;
  }
 }
 if(!gain&&!target)return;
 for(unsigned i=0;i<n;i++){
  gain+=clamp(target-gain,-512,512);
  b[i]=(int32_t)(((int64_t)b[i]*(32768+gain))>>15);
 }
 gn.dynamics_gain[k]=gain;
}
/* Share a slowly falling reference across the mono and side sums. The
 * saturator works relative to the track level, so quiet patches also clip. */
static __attribute__((noinline,minsize)) void gen_drive_reference(unsigned k,const int32_t *b,unsigned n){
 if(!gn.drive_mix[k]&&!(gn.running&&((gn.targets>>k)&1u)&&gn.value[GN_DYNAMICS][2]))return;
 uint32_t peak=256;
 for(unsigned i=0;i<n;i++){
  int32_t x=clamp(b[i],-131072,131072);
  uint32_t magnitude=(uint32_t)(x<0?-x:x);
  if(magnitude>peak)peak=magnitude;
 }
 uint32_t old=gn.drive_peak[k],fall=old-(old>>5);
 gn.drive_peak[k]=peak>fall?peak:fall;
}
/* The wet ceiling falls as the waveform flattens, compensating for its
 * rising RMS. Drive and wet mix both ramp from their previous block. */
static __attribute__((noinline,minsize)) void gen_drive_audio(unsigned k,int32_t *b,unsigned n,unsigned channel){
 int mix=gn.drive_mix[k];
 int target=gn.running&&((gn.targets>>k)&1u)?gn.value[GN_DYNAMICS][2]*256/100:0;
 if(!mix&&!target){
  gen_drive_tone[k][channel][0]=gen_drive_tone[k][channel][1]=0;
  return;
 }
 /* Store the filter history at quarter scale to fit the track buffer pool. */
 int16_t *tone=gen_drive_tone[k][channel];
 int32_t first=mix||!n?0:clamp(b[0],-131068,131068);
 int32_t low=mix?4*(int32_t)tone[0]:first, smooth=mix?4*(int32_t)tone[1]:first;
 int32_t peak=(int32_t)gn.drive_peak[k];
 if(!peak)peak=256;
 int32_t norm=8388608/peak;
 for(unsigned i=0;i<n;i++){
  mix+=clamp(target-mix,-2,2);
  if(!mix)break;
  int32_t x=b[i],input=(clamp(x,-2*peak,2*peak)*norm)>>8;
  /* The upper half adds a harder push and progressively more edge. */
  int32_t edge=mix>128?mix-128:0;
  int32_t push=256+(mix*mix>>5)+edge*16;
  int32_t shaped=softclip((input*push)>>8);
  int32_t wet=((shaped>>3)*peak)>>12;
  wet=wet*(252-(mix*42>>8))>>8;
  low+=(wet-low)/4;
  smooth+=(low-smooth)/3;
  int32_t coarse=smooth+((low-smooth)*edge>>8);
  b[i]=(int32_t)(((int64_t)x*(256-mix)+(int64_t)coarse*mix)>>8);
 }
 tone[0]=mix?(int16_t)(low/4):0;
 tone[1]=mix?(int16_t)(smooth/4):0;
 gn.drive_mix[k]=(int16_t)mix;
}
/* No per-sample cost at neutral unity. Each part owns its ramp, including core 1. */
static __attribute__((noinline)) void gen_audio(uint32_t k,int32_t *b,uint32_t n,unsigned channel) {
 gen_drive_audio(k,b,n,channel);
 gen_dynamics_audio(k,b,n);
 int32_t target=gen_gain(k)*32768/127,g=gn.gain[k];
 target=target*(FS-gn.fade[k])/FS;
 target=target*(FS-gn.break_fade[k])/FS;
 if(g==32768&&target==g)return;
 if(!g&&!target){gen_zero(b,n);return;}
 for(uint32_t i=0;i<n;i++) {int32_t d=target-g;g+=d>64?64:d< -64?-64:d;b[i]=(int32_t)(((int64_t)b[i]*g)>>15);}
 gn.gain[k]=g;
}
