/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void build_fixture(unsigned type){
 gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();gn.running=1;gn.cue=GN_MAIN;
 for(unsigned k=0;k<NTRK;k++){trk[k].p[P_FTYPE]=type;trk[k].p[P_FCUT]=80;trk[k].p[P_FRES]=20;}
}
int main(void){
 int bad=0,neutral=1,smooth=1,reaches=1,restored=1;
 for(unsigned type=0;type<=3;type++){
  build_fixture(type);gen_request(GN_BUILD);gen_bar();gn.step=gn.start*GN_METER[gn.meter];
  int16_t source[NTRK][P_COUNT];for(unsigned k=0;k<NTRK;k++)memcpy(source[k],trk[k].p,sizeof source[k]);
  gen_on();for(unsigned k=0;k<NTRK;k++)neutral&=!memcmp(source[k],trk[k].p,sizeof source[k]);gen_off();
  int last=type?80:127;
  for(unsigned at=0;at<FS/2;){
   unsigned n=FS/2-at<CTL?FS/2-at:CTL;gen_tick(n,FS);at+=n;gen_on();
   int cut=trk[0].p[P_FCUT];
   if((gn.cue_fade>>7)){smooth&=cut<=last&&last-cut<=1;last=cut;}
   smooth&=trk[0].p[P_FTYPE]==(type?type:((gn.cue_fade>>7)?1:0));gen_off();
   restored&=!memcmp(source[0],trk[0].p,sizeof source[0]);
  }
  gen_on();reaches&=gn.cue_fade==GN_FADE&&trk[0].p[P_FCUT]==17;gen_off();
  gen_tick(FS,FS);reaches&=gn.cue_fade==GN_FADE;
 }
 bad+=check("BUILD: first cue block leaves every source filter exactly unchanged",neutral);
 bad+=check("BUILD: active filters and bypassed filters enter smoothly over 0.5 seconds",smooth);
 bad+=check("BUILD: entry reaches the original opening position and remains bounded",reaches);
 bad+=check("BUILD: parameter overlays restore their source after every fade block",restored);
 build_fixture(3);gn.targets=1;gn.value[GN_DYNAMICS][3]=30;gn.step=16;gn.bar=1;gn.start=1;
 gen_on();int before=trk[0].p[P_FCUT];gen_off();gn.cue=GN_BUILD;gen_on();
 bad+=check("BUILD: entry preserves the existing manual Filter position at launch",trk[0].p[P_FCUT]==before&&trk[1].p[P_FCUT]==80);gen_off();
 gn.cue_fade=GN_FADE/2;gen_clear_effects();bad+=check("BUILD: Clear Effects does not restart the cue entry fade",gn.cue_fade==GN_FADE/2&&gn.cue==GN_BUILD);
 gen_request(GN_FILL);gen_request(GN_BREAK);gen_bar();
 bad+=check("BUILD: Fill and Break overlays do not restart its entry fade",gn.cue_fade==GN_FADE/2&&gn.overlay[0].active&&gn.overlay[1].active);
 gen_request(GN_BUILD);gen_bar();bad+=check("BUILD: re-queuing BUILD starts a fresh entry at the next bar",gn.cue_fade==0&&gn.cue==GN_BUILD);
 gn.cue_fade=GN_FADE;gen_request(GN_OUTRO);gen_bar();gen_on();bad+=check("BUILD: switching cues cannot retain the BUILD filter offset",gn.cue==GN_OUTRO&&trk[0].p[P_FCUT]==80);gen_off();
 gn.cue_fade=GN_FADE/2;gen_stopped();bad+=check("BUILD: STOP clears its entry phase",gn.cue_fade==0);
 build_fixture(3);gn.span=2;gen_request(GN_BUILD);gen_bar();unsigned start=gn.start;
 for(unsigned i=0;i<2*GN_METER[gn.meter];i++)gen_tick(FS/16,FS/16);
 bad+=check("BUILD: the entry fade does not delay the scheduled DROP",gn.cue==GN_DROP&&gn.bar==start+2);
 gen_exit();printf("Generative Build entry: %s\n",bad?"FAILED":"passed");return !!bad;
}
