/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void melody_fixture(unsigned len){
 gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();gn.running=1;gn.cue=GN_MAIN;gn.targets=1;gn.interval=1;
 trk[0].engine=trk[0].eng_req=ENGI_SYNTH;trk[0].p[P_SLEN]=len;
 for(unsigned j=0;j<NSTEP;j++)trk[0].step[j]=(step_t){.time=ST_REST};
}
int main(void){
 int bad=0;
 melody_fixture(16);
 track_t*t=&trk[0];
 t->p[P_SCALE]=1;t->p[P_ROOT]=0;t->p[P_QUANT]=QN_OFF;t->p[P_SGATE]=96;
 t->step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=90};
 t->step[2]=(step_t){.time=ST_NOTE,.n=1,.note={65},.vel=90};
 step_t rest=t->step[1];
 gn.page=GN_MELODY;gen_knob(1,100);gen_knob(3,100);
 gn.value[GN_RHYTHM][0]=gn.value[GN_RHYTHM][2]=100;
 uint32_t period=div_samples(2);
 seq_fire(t,1,period,0);
 bad+=check("MELODY: Passing wins over Echo, Density and Repeat",t->seq_n==1&&t->seq_notes[0]==62&&!t->rat_left);
 bad+=check("MELODY: generated note uses a short gate and leaves the source rest unchanged",t->seq_off==period/4&&!memcmp(&t->step[1],&rest,sizeof rest));
 gen_knob(1,-100);seq_fire(t,1,period,0);
 bad+=check("MELODY: Echo uses the previous source pitch and wins over Density",t->seq_n==1&&t->seq_notes[0]==60&&gn.event[0].vel==48&&!t->rat_left);
 gen_knob(3,-100);seq_fire(t,1,period,0);
 bad+=check("MELODY: Density fills gaps when Passing and Echo are off",t->seq_n==1&&gn.event[0].vel==45&&t->rat_left);
 gn.value[GN_RHYTHM][0]=gn.value[GN_RHYTHM][2]=0;
 gen_knob(1,100);gen_knob(3,100);
 t->step[2].note[0]=61;seq_fire(t,1,period,0);
 bad+=check("MELODY: Echo takes the gap when there is no intermediate pitch",t->seq_n==1&&t->seq_notes[0]==60);
 t->step[2].note[0]=65;
 t->step[1].time=ST_TIE;seq_fire(t,1,period,0);
 bad+=check("MELODY: ornaments preserve authored ties",gn.event[0].time==ST_TIE);
 t->step[1]=rest;
 gn.value[GN_RHYTHM][0]=0;
 t->step[2].time=ST_REST;t->step[4]=(step_t){.time=ST_NOTE,.n=1,.note={65}};
 seq_fire(t,1,period,0);int lookahead=t->seq_n==1&&t->seq_notes[0]==62;
 t->step[3].time=ST_TIE;seq_fire(t,1,period,0);
 lookahead&=t->seq_n==1&&t->seq_notes[0]==60;
 t->step[3].time=ST_REST;t->step[4].time=ST_REST;t->step[5]=(step_t){.time=ST_NOTE,.n=1,.note={65}};
 seq_fire(t,1,period,0);lookahead&=t->seq_n==1&&t->seq_notes[0]==60;
 t->step[15]=(step_t){.time=ST_NOTE,.n=1,.note={60}};
 t->step[0]=rest;t->step[1]=rest;t->step[2]=(step_t){.time=ST_NOTE,.n=1,.note={65}};
 seq_fire(t,0,period,0); /* Downbeats are not ornamented. */
 lookahead&=gn.event[0].time==ST_REST;
 t->step[14]=t->step[15];t->step[15]=rest;t->step[0]=rest;t->step[1]=(step_t){.time=ST_NOTE,.n=1,.note={65}};
 seq_fire(t,15,period,0);lookahead&=t->seq_n==1&&t->seq_notes[0]==62;
 bad+=check("MELODY: Passing look-ahead crosses rests and wraps, but stops at ties and its limit",lookahead);
 t->step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=90};
 t->step[1]=rest;t->step[2]=(step_t){.time=ST_NOTE,.n=1,.note={65},.vel=90};
 t->step[5]=t->step[14]=t->step[15]=rest;
 gn.value[GN_RHYTHM][0]=-100;seq_fire(t,1,period,0);
 bad+=check("MELODY: negative Density can remove a generated ornament",gn.event[0].time==ST_REST);
 gn.value[GN_RHYTHM][0]=0;
 gn.value[GN_MELODY][0]=0;gn.value[GN_MELODY][1]=30;gn.value[GN_MELODY][3]=50;
 unsigned passing=0,echo=0;
 for(unsigned pass=1;pass<=10000;pass++){
  gn.pass[0]=pass;
  const step_t*s=gen_event(t,1);
  passing+=s->time==ST_NOTE&&s->note[0]==62;
  echo+=s->time==ST_NOTE&&s->note[0]==60;
 }
 bad+=check("MELODY: independent 30% Passing and 50% Echo have expected rates after priority",passing>2700&&passing<3300&&echo>3200&&echo<3800);
 gen_key(GN_WHITE[10]);step_t locked=*gen_event(t,1);gn.pass[0]+=10000;
 bad+=check("MELODY: LOCK keeps the ornament choice",!memcmp(gen_event(t,1),&locked,sizeof locked));
 gn.targets=0;
 bad+=check("MELODY: untargeted tracks preserve rests",gen_event(t,1)->time==ST_REST);
 gn.targets=1;t->engine=ENGI_DRUM;
 bad+=check("MELODY: drum kits preserve rests",gen_event(t,1)->time==ST_REST);
 t->engine=ENGI_SYNTH;gn.value[GN_MELODY][2]=100;
 t->step[0].n=2;t->step[0].note[1]=64;
 const step_t*s=gen_event(t,0);
 bad+=check("MELODY: octave Chance still transposes an authored chord together",s->note[0]==72&&s->note[1]==76);
 melody_fixture(16);t=&trk[0];
 t->p[P_SCALE]=1;t->p[P_ROOT]=0;t->p[P_QUANT]=QN_OFF;
 t->step[0]=(step_t){.time=ST_NOTE,.n=1,.note={64}};
 t->step[10]=(step_t){.time=ST_NOTE,.n=1,.note={62}};
 gn.page=GN_MELODY;gen_knob(0,100);gen_knob(2,100);
 seq_fire(t,10,period,0);
 bad+=check("MELODY: final D resolves to C before a full upward octave roll",t->seq_n==1&&t->seq_notes[0]==72&&t->step[10].note[0]==62);
 gen_knob(2,-200);seq_fire(t,10,period,0);
 bad+=check("MELODY: negative octave chance shifts down and leaves interior pitches to Octave",t->seq_notes[0]==48&&gen_event(t,0)->note[0]==52);
 gen_knob(2,100);
 t->step[10].note[0]=71;
 bad+=check("MELODY: B resolves upward to C toward the root",gen_event(t,10)->note[0]==72);
 t->step[11].time=ST_TIE;
 bad+=check("MELODY: Phrase End preserves a tied ending",gen_event(t,10)->note[0]==71);
 t->step[11].time=ST_REST;
 gn.value[GN_MELODY][0]=0;gn.value[GN_MELODY][2]=-30;gn.interval=1;
 unsigned lowered=0;
 for(unsigned pass=1;pass<=10000;pass++){gn.pass[0]=pass;lowered+=gen_event(t,10)->note[0]==59;}
 bad+=check("MELODY: negative 30 percent lowers roughly 30 percent of note events",lowered>2700&&lowered<3300);
 gen_exit();printf("Generative Melody: %s\n",bad?"FAILED":"passed");return !!bad;
}
