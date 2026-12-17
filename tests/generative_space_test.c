/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void space_fixture(void){
 gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();gn.running=1;gn.cue=GN_MAIN;gn.targets=1;
 for(unsigned k=0;k<NTRK;k++){trk[k].p[P_DLY]=trk[k].p[P_REV]=trk[k].p[P_PAN]=0;}
 song.g[G_DFDBK]=60;
}
/* Exercise the real delay line: feedback extends an existing echo, creates no input. */
static uint64_t delay_tail(unsigned amount,int impulse){
 memset(dly_buf,0,sizeof dly_buf);fx.dly_w=0;fx.dly_lp=0;gn.value[GN_SPACE][1]=amount;
 unsigned dl=delay_samples();uint64_t energy=0;int32_t in[CTL],wet[CTL];
 for(unsigned at=0;at<dl*8u;at+=CTL){
  memset(in,0,sizeof in);memset(wet,0,sizeof wet);if(!at&&impulse)in[0]=12000;
  gen_on();dly_mono(in,wet,CTL,song.g[G_DFDBK]*230,32000,32766);gen_off();
  if(at>=dl*2u)for(unsigned j=0;j<CTL;j++)energy+=(uint32_t)abs(wet[j]);
 }
 return energy;
}
int main(void){
 int bad=0;space_fixture();int sends=1,untargeted=1,restored=1,last=-1,low=0,half=0,full=0;
 for(unsigned amount=0;amount<=100;amount++){
  gn.value[GN_SPACE][0]=gn.value[GN_SPACE][2]=amount;gen_on();
  int send=trk[0].p[P_DLY];
  sends&=send>=last&&send<=127&&trk[0].p[P_REV]==send;last=send;
  if(amount==5)low=send;if(amount==50)half=send;if(amount==100)full=send;
  untargeted&=!trk[1].p[P_DLY]&&!trk[1].p[P_REV];gen_off();
  restored&=!trk[0].p[P_DLY]&&!trk[0].p[P_REV];
 }
 bad+=check("SPACE: Throw/Reverb retain low control and reach maximum sends",sends&&low==5&&half==56&&full==127);
 bad+=check("SPACE: sends affect only targets and restore exact source parameters",untargeted&&restored);
 trk[0].p[P_DLY]=90;trk[0].p[P_REV]=110;gen_on();
 bad+=check("SPACE: stronger sends clamp to legal maxima",trk[0].p[P_DLY]==127&&trk[0].p[P_REV]==127);gen_off();
 bad+=check("SPACE: source sends survive clamping",trk[0].p[P_DLY]==90&&trk[0].p[P_REV]==110);
 int bounded=1,lo=64,hi=-64;gn.value[GN_SPACE][3]=100;
 for(unsigned j=0;j<4096;j++){
  trk[0].seq_idx=j*4;gen_on();int pan=trk[0].p[P_PAN];if(pan<lo)lo=pan;if(pan>hi)hi=pan;
  bounded&=pan>=-64&&pan<=64&&!trk[1].p[P_PAN];gen_off();bounded&=!trk[0].p[P_PAN];
 }
 bad+=check("SPACE: Stereo reaches both full-pan extremes without changing source or other tracks",bounded&&lo==-64&&hi==64);
 int feedback=1;for(unsigned base=0;base<=120;base++)for(unsigned amount=0;amount<=100;amount++){
  song.g[G_DFDBK]=base;gn.value[GN_SPACE][1]=amount;gen_on();
  feedback&=song.g[G_DFDBK]>=(int)base&&song.g[G_DFDBK]<=120;
  if(amount==100)feedback&=song.g[G_DFDBK]==(base+60>120?120:base+60);
  gen_off();feedback&=song.g[G_DFDBK]==(int)base;
 }
 bad+=check("SPACE: BUS FB adds up to 60, never reduces a saved high setting, and restores it",feedback);
 song.g[G_DFDBK]=60;uint64_t normal=delay_tail(0,1),longer=delay_tail(100,1);
 bad+=check("SPACE: real delay repeats have substantially more tail energy at full BUS FB",normal>0&&longer>normal*3);
 bad+=check("SPACE: BUS FB alone produces silence without input or an existing tail",delay_tail(100,0)==0);
 gen_exit();printf("Generative Space: %s\n",bad?"FAILED":"passed");return !!bad;
}
