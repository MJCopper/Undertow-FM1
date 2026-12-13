/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void fresh_accel(void){gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();ui_prefs&=~PREF_ACCEL;fm1_ms=1000;memset(ui.enc_t,0,sizeof ui.enc_t);}
static int move_at(unsigned col,int delta,unsigned ms){fm1_ms+=ms;int before=gn.value[gn.page][col];gen_knob(col,delta);return gn.value[gn.page][col]-before;}
int main(void){
 int bad=0,slow=1,fast=1,narrow=1;
 unsigned white=0;for(unsigned j=0;j<16;j++)white|=1u<<GN_WHITE[j];bad+=check("GEN ACCEL: compact LED mask retains the exact white-key map",white==0x5ad5ad5u);
 int ordinary=1;for(unsigned enabled=0;enabled<2;enabled++){fresh_accel();ui_prefs=enabled?PREF_ACCEL:0;int sum=0;for(unsigned j=0;j<8;j++){fm1_ms+=10;sum+=accel(EN_K1,1,127);}ordinary&=sum==(enabled?32:8);}
 bad+=check("GEN ACCEL: ordinary device acceleration retains its preference and original x5 speed",ordinary);
 for(unsigned page=0;page<4;page++)for(unsigned col=0;col<4;col++){
  fresh_accel();gn.page=page;
  if(GN_MAX[page][col]==100){
   for(unsigned j=0;j<6;j++)slow&=move_at(col,1,140)==1;
   fresh_accel();gn.page=page;
   fast&=move_at(col,1,500)==1&&move_at(col,1,15)==1&&move_at(col,1,15)==5&&move_at(col,1,6)==5;
   fast&=move_at(col,-1,10)==-1&&move_at(col,-1,10)==-1&&move_at(col,-1,10)==-5;
   fast&=move_at(col,1,100)==1;
  }else{
   for(unsigned j=0;j<GN_MAX[page][col]&&j<3;j++)narrow&=move_at(col,1,10)==1;
  }
 }
 fresh_accel();int comfortable=move_at(0,1,500)==1&&move_at(0,1,60)==1&&move_at(0,1,60)==5&&move_at(0,1,75)==5&&move_at(0,1,100)==1;
 bad+=check("GEN ACCEL: comfortable 60-75 ms turns accelerate, deliberate 100 ms turns remain precise",comfortable);
 bad+=check("GEN ACCEL: every 100-range control keeps slow turns at one",slow);
 bad+=check("GEN ACCEL: fast turns use exactly five; reversal/pause reset; enabled by default",fast);
 bad+=check("GEN ACCEL: rotate/timing/pitch/octave/gate ranges remain unaccelerated",narrow);
 fresh_accel();gn.page=GN_RHYTHM;move_at(0,1,100);move_at(0,1,10);gn.value[0][0]=99;
 bad+=check("GEN ACCEL: accelerated positive values stop at 100",move_at(0,1,10)==1&&gn.value[0][0]==100);
 move_at(0,-1,100);move_at(0,-1,10);gn.value[0][0]=-99;
 bad+=check("GEN ACCEL: signed values stop at -100",move_at(0,-1,10)==-1&&gn.value[0][0]==-100);
 fresh_accel();move_at(0,1,100);move_at(0,1,10);
 bad+=check("GEN ACCEL: batched fast detents scale individually",move_at(0,2,20)==10);
 fresh_accel();fm1_ms=0xfffff0;move_at(0,1,0);move_at(0,1,10);
 bad+=check("GEN ACCEL: timing remains valid across 24-bit timer wrap",move_at(0,1,10)==5);
 fresh_accel();gn.page=GN_FORM;gen_knob(0,1);gen_knob(0,1);
 bad+=check("GEN ACCEL: cue length retains its normal discrete steps",gn.span==16);
 printf("Generative knob acceleration: %s\n",bad?"FAILED":"passed");return !!bad;
}
