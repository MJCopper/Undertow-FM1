/* SPDX-License-Identifier: GPL-3.0-only */
/* Foreground changes to the running session. Input acceleration is applied by the caller. */
static __attribute__((noinline,minsize)) void gen_length(unsigned span){
 gn.span=(uint8_t)span;for(unsigned i=0;i<2;i++)if(gn.overlay[i].pending>span)gn.overlay[i].pending=(uint8_t)span;
}
static __attribute__((noinline,minsize)) void gen_adjust_setting(uint32_t col,int32_t steps) {
 if(gn.page<GN_FORM) {
  int hi=GN_MAX[gn.page][col],lo=gen_bipolar(gn.page,col)?-hi:0;
  gn.value[gn.page][col]=(int16_t)clamp(gn.value[gn.page][col]+steps,lo,hi);
 } else if(gn.page==GN_FORM) {
  if(col==0){uint32_t j=0;while(j<4&&GN_SPAN[j]<gn.span)j++;gen_length(GN_SPAN[clamp((int)j+steps,0,4)]);}
  if(col==1&&!gn.running)gn.meter=(uint8_t)clamp((int)gn.meter+steps,0,3);
  if(col==2){if(!gn.running)gn.follow=steps>0;}
  if(col==3)gn.interval=(uint8_t)clamp((int)gn.interval+steps,1,16);
 } else if(!gn.running) {
  if(col<2){uint8_t *v=&gn.lead[col];*v=(uint8_t)clamp((int)*v+steps,0,NTRK-1);}
  if(col==2)gn.drums=(uint8_t)clamp((int)gn.drums+steps,0,NTRK-1);
  if(col==3)gn.protect=steps>0;
 }
 gn.dirty=1;
}
