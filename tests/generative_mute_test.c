/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void fresh_mute(void){gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();for(unsigned k=0;k<NTRK;k++)gn.gain[k]=32768;}
static void scan_at(uint32_t mask,uint32_t ticks){fm1_in.notes=mask;gen_input(0,0,ticks);}
static void scan_ms(uint32_t mask,uint32_t ms){scan_at(mask,ms*1000u*FM1_TICKS_PER_US);}
static int mute_ramp(unsigned samples,int direction){
 int ok=1;int32_t mono[CTL];track_t*t=&trk[0];t->lpan_on=1;
 for(unsigned at=0;at<samples;){unsigned n=samples-at<CTL?samples-at:CTL;int32_t before=gn.gain[0];
  for(unsigned i=0;i<n;i++)mono[i]=SPREAD_BUF(t)[i]=LPAN_BUF(t)[i]=100000;
  unsigned old=gn.fade[0];gen_part_audio(t,mono,n);at+=n;
  ok&=gn.fade[0]==(direction>0?old+n:old-n);
  ok&=direction>0?gn.gain[0]<=before:gn.gain[0]>=before;
  ok&=!memcmp(mono,SPREAD_BUF(t),n*sizeof *mono)&&!memcmp(mono,LPAN_BUF(t),n*sizeof *mono);
  ok&=gn.fade[1]==0&&gn.gain[1]==32768;
 }return ok;
}
int main(void){
 int bad=0;const unsigned T0=1u<<GN_BLACK[0],T1=1u<<GN_BLACK[1];fresh_mute();
 unsigned targets=gn.targets;scan_ms(T0,100);scan_ms(T0,699);
 bad+=check("MUTE: pressing or briefly holding a track does not select or mute it",gn.targets==targets&&!gn.muted);
 scan_ms(T0,700);scan_ms(T0,1700);scan_ms(0,1800);
 bad+=check("MUTE: a 600 ms hold latches once and release keeps the mute",gn.muted==1&&gn.targets==targets);
 uint32_t br=0;unsigned lit=gen_leds(&br);
 bad+=check("MUTE: the muted track key is unlit",!(br&T0)&&!(lit&T0));
 scan_ms(T0,1900);scan_ms(T0,2500);scan_ms(0,2600);
 bad+=check("MUTE: a second hold unlatches without changing targets",!gn.muted&&gn.targets==targets);
 scan_ms(T0,2700);scan_ms(0,2800);
 bad+=check("MUTE: a short tap still toggles a variation target",gn.targets==(targets^1)&&!gn.muted);
 fresh_mute();scan_ms(T0,100);scan_ms(0,800);bad+=check("MUTE: release after the hold deadline still latches once",gn.muted==1&&gn.targets==3);
 fresh_mute();unsigned all=0;for(unsigned k=0;k<NTRK;k++)all|=1u<<GN_BLACK[k];
 scan_ms(all,100);scan_ms(all,700);scan_ms(0,800);
 bad+=check("MUTE: six simultaneous holds latch independently",gn.muted==63&&gn.targets==3);
 fresh_mute();scan_ms(T0,100);scan_ms(T0|T1,400);scan_ms(T0|T1,700);
 bad+=check("MUTE: staggered holds retain separate deadlines",gn.muted==1);
 scan_ms(T0|T1,1000);scan_ms(0,1100);bad+=check("MUTE: the later hold latches its own track",gn.muted==3);
 fresh_mute();uint32_t start=UINT32_MAX-1000;scan_at(T0,start);scan_at(T0,start+600u*1000u*FM1_TICKS_PER_US);scan_at(0,start+601u*1000u*FM1_TICKS_PER_US);
 bad+=check("MUTE: hold recognition survives timer wrap",gn.muted==1&&gn.targets==3);
 fresh_mute();scan_ms(T0,100);ui.menu=1;scan_ms(0,200);ui.menu=0;scan_ms(0,300);
 bad+=check("MUTE: opening a menu cancels a pending tap",gn.targets==3&&!gn.muted);
 fresh_mute();gn_ui.held_keys=T0;scan_ms(T0,100);scan_ms(T0,1000);scan_ms(0,1100);
 bad+=check("MUTE: a key held before mode entry is ignored until released",!gn.muted&&gn.targets==3);
 fresh_mute();scan_ms(T0,100);gen_key(GN_WHITE[11]);scan_ms(T0,1000);scan_ms(0,1100);
 bad+=check("MUTE: CLEAR preserves an unfinished mute hold",gn.muted==1&&gn.targets==3);
 fresh_mute();project_t before,after;project_capture(&before);uint32_t rngBefore=rng_state;gn.muted=1;
 int down=mute_ramp(FS/2,1);bad+=check("MUTE: half a second reaches half volume with matching stereo sides",down&&gn.gain[0]>=16320&&gn.gain[0]<=16448);
 down&=mute_ramp(FS-FS/2,1);bad+=check("MUTE: one second reaches silence without touching other tracks",down&&gn.fade[0]==FS&&gn.gain[0]==0);
 int32_t silent[CTL];for(unsigned i=0;i<CTL;i++)silent[i]=100000;gen_part_audio(&trk[0],silent,CTL);
 int quiet=1;for(unsigned i=0;i<CTL;i++)quiet&=!silent[i];bad+=check("MUTE: the latched state stays silent after its fade",quiet&&gn.fade[0]==FS);
 gn.muted=0;int up=mute_ramp(FS/2,-1);bad+=check("MUTE: unmuting takes half a second to reach half volume",up&&gn.gain[0]>=16320&&gn.gain[0]<=16448);
 up&=mute_ramp(FS-FS/2,-1);bad+=check("MUTE: one second restores full gain and stereo parity",up&&!gn.fade[0]&&gn.gain[0]==32768);
 gn.muted=1;int reverse=mute_ramp(FS/4,1);gn.muted=0;reverse&=mute_ramp(FS/4,-1);
 bad+=check("MUTE: reversing a partial fade returns smoothly from its current level",reverse&&!gn.fade[0]&&gn.gain[0]==32768);
 project_capture(&after);bad+=check("MUTE: fades preserve saved project parameters, source steps and RNG",!memcmp(&before,&after,sizeof before)&&rng_state==rngBefore);
 gn.muted=1;mute_ramp(FS,1);gen_restore();bad+=check("MUTE: RESTORE clears the latch and allows a smooth fade back",!gn.muted&&gn.fade[0]==FS);up=mute_ramp(FS,-1);
 bad+=check("MUTE: restored tracks regain full volume in one second",up&&gn.gain[0]==32768);
 gn.muted=1;mute_ramp(FS,1);gen_stopped();bad+=check("MUTE: STOP preserves the latch and mute fade",gn.muted==1&&gn.fade[0]==FS);gen_exit();gen_enter();bad+=check("MUTE: mode exit and re-entry start a fresh performance session",!gn.muted&&!gn.fade[0]);
 gen_exit();printf("Generative track mutes: %s\n",bad?"FAILED":"passed");return !!bad;
}
