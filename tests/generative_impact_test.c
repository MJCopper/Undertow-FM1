/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void fresh_impact(void){gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();for(unsigned k=0;k<NTRK;k++)gn.gain[k]=32768;}
static int break_ramp(unsigned samples,int down){
 int ok=1;int32_t b[CTL];track_t*t=&trk[0];t->spread_on=t->lpan_on=1;
 for(unsigned at=0;at<samples;){unsigned n=samples-at<CTL?samples-at:CTL;int32_t old=gn.gain[0];
  for(unsigned i=0;i<n;i++)b[i]=SPREAD_BUF(t)[i]=LPAN_BUF(t)[i]=10000;
  gen_part_audio(t,b,n);at+=n;
  ok&=down?gn.gain[0]<=old:gn.gain[0]>=old;
  ok&=!memcmp(b,SPREAD_BUF(t),n*sizeof *b)&&!memcmp(b,LPAN_BUF(t),n*sizeof *b);
  for(unsigned i=0;i<n;i++)ok&=b[i]>=0&&b[i]<=10000;
 }
 return ok;
}
static unsigned drum_age(track_t*t,unsigned lane){unsigned age=0;for(unsigned v=0;v<NVOICE;v++)if(t->v[v].active&&drum_lane(t->v[v].note)==lane&&t->v[v].age>age)age=t->v[v].age;return age;}
int main(void){
 int bad=0;fresh_impact();gn.overlay[1].active=1;
 bad+=check("BREAK: first quarter-second fades halfway without overshoot or side leakage",break_ramp(FS/4,1)&&gn.break_fade[0]==FS/2&&abs(gn.gain[0]-16384)<=4);
 bad+=check("BREAK: selected tracks reach silence at half a second",break_ramp(FS/2-FS/4,1)&&gn.break_fade[0]==FS&&gn.gain[0]==0);
 int32_t untouched[CTL];for(unsigned i=0;i<CTL;i++)untouched[i]=12345;gen_part_audio(&trk[5],untouched,CTL);int same=1;for(unsigned i=0;i<CTL;i++)same&=untouched[i]==12345;
 bad+=check("BREAK: untargeted drums retain exact unity",same&&!gn.break_fade[5]);
 gn.overlay[1].active=0;bad+=check("BREAK: leaving the cue restores all side signals in half a second",break_ramp(FS/2,0)&&!gn.break_fade[0]&&gn.gain[0]==32768);
 gn.overlay[1].active=1;break_ramp(FS/4,1);gn.overlay[1].active=0;bad+=check("BREAK: interrupted fades reverse from their current position",break_ramp(FS/4,0)&&!gn.break_fade[0]&&gn.gain[0]==32768);
 gn.overlay[1].active=1;gn.muted=1;break_ramp(FS,1);gn.overlay[1].active=0;break_ramp(FS/2,0);
 bad+=check("BREAK: exiting a break never releases an independently latched mute",!gn.break_fade[0]&&gn.fade[0]==FS&&gn.gain[0]==0);
 gn.muted=0;break_ramp(FS,0);
 gn.overlay[1].active=1;break_ramp(FS/2,1);gen_stopped();bad+=check("BREAK: STOP clears the remaining transient Break phase",!gn.break_fade[0]&&!gn.fade[0]);
 fresh_impact();gn.cue=GN_DROP;gn.active_span=1;gn.step=gn.start=0;int16_t original[NTRK][P_COUNT];for(unsigned k=0;k<NTRK;k++){trk[k].p[P_FCUT]=127;trk[k].p[P_FTYPE]=0;memcpy(original[k],trk[k].p,sizeof original[k]);}
 gn.targets=3;gn.value[GN_DYNAMICS][3]=100;gen_on();int landing=1;
 for(unsigned k=0;k<NTRK;k++)landing&=trk[k].p[P_FCUT]==127&&trk[k].p[P_FTYPE]==(k<2?1:0)&&trk[k].p[P_FRES]==original[k][P_FRES]&&trk[k].p[P_REV]==clamp(original[k][P_REV]+(k<2?48:0),0,127);
 gen_off();for(unsigned k=0;k<NTRK;k++)landing&=!memcmp(original[k],trk[k].p,sizeof original[k]);
 bad+=check("DROP: source tone stays open with a targeted reverb bloom and exact source restoration",landing);

 for(unsigned encoded=0;encoded<2;encoded++){
  fresh_impact();host_preset(&trk[5],ENGI_DRUM,0);track_t*t=&trk[5];t->engine=t->eng_req;t->p[P_SLEN]=16;
  for(unsigned i=0;i<16;i++)t->step[i]=(step_t){.time=ST_REST};
  t->step[12]=(step_t){.time=ST_NOTE,.hit=encoded?0:1,.n=encoded?1:0,.note={35},.vel=80};step_t source=t->step[12];
  gn.cue=GN_MAIN;gn.overlay[0].active=1;seq_fire(t,12,div_samples(2),0);unsigned kick=drum_age(t,0),snare=drum_age(t,1);t->rat_pos=UINT32_MAX;if(t->rat_left)seq_ratchet(t,div_samples(2));
  bad+=check(encoded?"FILL: note-encoded kick and accented snare fire once per fill step":"FILL: hit-mask kick and accented snare fire once per fill step",kick&&snare&&drum_age(t,0)==kick&&drum_age(t,1)==snare&&!t->rat_left&&step_ratchet(&gn.event[5])==1&&!memcmp(&source,&t->step[12],sizeof source));
 }
 gen_exit();printf("Generative cue impact: %s\n",bad?"FAILED":"passed");return !!bad;
}
