/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void drop_fixture(void){
 gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();gn.running=1;gn.cue=GN_DROP;gn.active_span=1;
 for(unsigned k=0;k<NTRK;k++){
  trk[k].p[P_SLEN]=16;trk[k].p[P_SDIV]=2;trk[k].p[P_SGATE]=48;trk[k].p[P_FCUT]=80;trk[k].p[P_FTYPE]=0;trk[k].p[P_FRES]=20;trk[k].p[P_REV]=8;
  for(unsigned j=0;j<16;j++)trk[k].step[j]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
 }
 gn.targets=3;trk[5].engine=trk[5].eng_req=ENGI_DRUM;trk[5].step[0].n=0;trk[5].step[0].hit=8;
}
int main(void){
 int bad=0;drop_fixture();gn.value[GN_DYNAMICS][3]=100;gn.value[GN_SPACE][2]=25;
 int16_t source[NTRK][P_COUNT];for(unsigned k=0;k<NTRK;k++)memcpy(source[k],trk[k].p,sizeof source[k]);
 gn.step=16;gn.start=1;gn.bar=1;gen_on();int tone=1;
 for(unsigned k=0;k<NTRK;k++)tone&=trk[k].p[P_FCUT]==(k<2?127:80)&&trk[k].p[P_FTYPE]==(k<2?1:0)&&trk[k].p[P_FRES]==20;
 bad+=check("DROP: the landing retains source tone even at full performance Filter depth",tone);
 bad+=check("DROP: targeted melodies gain a reverb bloom without changing drums or other sends",trk[0].p[P_REV]==82&&trk[1].p[P_REV]==82&&trk[2].p[P_REV]==8&&trk[5].p[P_REV]==8);gen_off();
 int restore=1;for(unsigned k=0;k<NTRK;k++)restore&=!memcmp(source[k],trk[k].p,sizeof source[k]);
 bad+=check("DROP: all source parameters restore after the render block",restore);
 int bloom=1;for(unsigned step=0;step<16;step++){gn.step=16+step;gen_on();bloom&=trk[0].p[P_REV]==82;gen_off();}
 unsigned clockPeriod=div_samples(2);gn.step=31;gn.samples=clockPeriod-CTL;
 trk[0].seq_n=1;trk[0].seq_notes[0]=60;trk[0].seq_off=clockPeriod;unsigned off=trk[0].seq_off;
 gen_clock(CTL);gen_on();
 bad+=check("DROP: MAIN starts with the same tone, hold and reverb without releasing held notes",bloom&&gn.cue==GN_MAIN&&trk[0].p[P_FCUT]==127&&trk[0].p[P_FTYPE]==1&&trk[0].p[P_REV]==82&&gen_gate(&trk[0],48)==112&&trk[0].seq_n==1&&trk[0].seq_off==off);gen_off();
 int last=82,gateLast=112,release=1;for(unsigned at=0;at<FS/2;){
  unsigned n=FS/2-at<CTL?FS/2-at:CTL;gen_clock(n);at+=n;gen_on();
  int gate=gen_gate(&trk[0],48);release&=trk[0].p[P_REV]<=last&&trk[0].p[P_REV]>=34&&gate<=gateLast&&gate>=48;last=trk[0].p[P_REV];gateLast=gate;gen_off();
 }
 gen_on();bad+=check("DROP: reverb input and note holds release over 0.5 seconds into MAIN",release&&gn.cue_fade==0&&trk[0].p[P_REV]==34&&gen_gate(&trk[0],48)==48&&gn.value[GN_SPACE][2]==25);gen_off();
 gn.step=48;gn.samples=0;gen_on();bad+=check("DROP: the retained performance Filter resumes after its soft handoff",trk[0].p[P_FCUT]==24&&trk[0].p[P_FTYPE]==1&&gn.value[GN_DYNAMICS][3]==100);gen_off();
 drop_fixture();for(unsigned j=0;j<NSTEP;j++)trk[5].step[j]=(step_t){.time=ST_REST};
 step_t drumSource[NSTEP];memcpy(drumSource,trk[5].step,sizeof drumSource);const step_t*fill=gen_event(&trk[5],12);
 bad+=check("DROP: its automatic Fill adds the normal phrase on untargeted drums without editing source",gen_fill_active()&&fill->time==ST_NOTE&&(fill->hit&2u)&&step_ratchet(fill)==1&&!memcmp(drumSource,trk[5].step,sizeof drumSource)&&!gn.overlay[0].active);
 gn.cue=GN_MAIN;gn.cue_fade=GN_FADE;bad+=check("DROP: its automatic Fill ends at MAIN while the sonic release continues",!gen_fill_active()&&gen_event(&trk[5],12)->time==ST_REST&&gen_drop_level()==256);
 gn.overlay[0].active=1;gn.overlay[0].start=gn.bar;gn.overlay[0].end=gn.bar+3;
 bad+=check("DROP: an independent manual Fill continues into MAIN",gen_fill_active()&&gen_event(&trk[5],12)->time==ST_NOTE&&gn.overlay[0].end==gn.bar+3);

 drop_fixture();unsigned period=div_samples(2);seq_fire(&trk[0],0,period,0);
 bad+=check("DROP: melodic notes keep their pitch with an accent and longer gate",trk[0].seq_n&&trk[0].seq_notes[0]==60&&trk[0].seq_off==period*112u/128u&&gn.event[0].vel>80&&gen_gate(&trk[0],trk[0].p[P_SGATE])==112&&trk[0].p[P_SGATE]==48);
 trk[0].p[P_SGATE]=127;seq_fire(&trk[0],1,period,0);bad+=check("DROP: an authored longer gate is never shortened",trk[0].seq_off==period*127u/128u&&trk[0].p[P_SGATE]==127);
 gn.targets=63;seq_fire(&trk[5],0,period,0);bad+=check("DROP: drum gate ratios stay authored while its Fill can add repeats",gen_gate(&trk[5],48)==48&&trk[5].seq_off==period/step_ratchet(&gn.event[5])*48u/128u&&trk[5].p[P_SGATE]==48);
 trk[0].p[P_SGATE]=48;step_set_ratchet(&trk[0].step[2],2);seq_fire(&trk[0],2,period,0);unsigned firstGate=trk[0].seq_off;trk[0].rat_pos=period/2;seq_ratchet(&trk[0],period);
 bad+=check("DROP: repeated melodic hits use the same longer gate ratio",firstGate==period/2*112u/128u&&trk[0].seq_off==firstGate&&trk[0].p[P_SGATE]==48);
 drop_fixture();gn.cue=GN_MAIN;gn.value[GN_DYNAMICS][1]=-100;step_set_ratchet(&trk[0].step[2],2);
 seq_fire(&trk[0],2,period,0);unsigned shortGate=trk[0].seq_off;trk[0].rat_pos=period/2;seq_ratchet(&trk[0],period);
 bad+=check("GATE: first/repeated hits share the same calculation without source edits",shortGate==period/2/128u&&trk[0].seq_off==shortGate&&gen_gate(&trk[0],trk[0].p[P_SGATE])==1&&trk[0].p[P_SGATE]==48);
 drop_fixture();gn.cue=GN_BUILD;gn.span=gn.active_span=2;gn.step=31;gn.bar=1;gn.start=0;gn.samples=period-CTL;gn.cue_fade=GN_FADE;gn.value[GN_DYNAMICS][3]=100;
 song.playing=1;trk[0].seq_idx=15;trk[0].seq_pos=period-CTL;gen_clock(CTL);seq_tick(&trk[0],CTL);gen_on();
 bad+=check("DROP: the automatic BUILD handoff lands on an open accented sustained downbeat",gn.cue==GN_DROP&&gn.bar==2&&trk[0].seq_n&&trk[0].seq_notes[0]==60&&trk[0].p[P_FTYPE]==1&&trk[0].p[P_FCUT]==127&&trk[0].p[P_REV]==56&&gen_gate(&trk[0],trk[0].p[P_SGATE])==112&&gn.event[0].vel>80);gen_off();
 for(unsigned i=0;i<16;i++)gen_clock(period);
 bad+=check("DROP: the automatic landing completes its one bar and returns MAIN",gn.cue==GN_MAIN&&gn.bar==3);
 gen_exit();printf("Generative Drop landing: %s\n",bad?"FAILED":"passed");return !!bad;
}
