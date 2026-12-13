/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void melody_fixture(unsigned len){
 gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();gn.running=1;gn.cue=GN_MAIN;gn.targets=1;gn.interval=1;
 trk[0].engine=trk[0].eng_req=ENGI_SYNTH;trk[0].p[P_SLEN]=len;
 for(unsigned j=0;j<NSTEP;j++)trk[0].step[j]=(step_t){.time=ST_REST};
 gn.value[GN_MELODY][0]=100;
}
int main(void){
 int bad=0,changed=1,bounded=1,immutable=1;
 for(unsigned len=1;len<=NSTEP;len++)for(unsigned distance=1;distance<=12;distance++){
  melody_fixture(len);gn.value[GN_MELODY][1]=distance;
  trk[0].step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
  if(len>1)trk[0].step[len-1]=(step_t){.time=ST_NOTE,.n=1,.note={60+distance},.vel=80};
  step_t source[NSTEP];memcpy(source,trk[0].step,sizeof source);
  for(unsigned pass=1;pass<=32;pass++){
   gn.pass[0]=pass;const step_t*s=gen_event(&trk[0],0);
   changed&=s->note[0]==(len>1?60+distance:60);bounded&=abs(s->note[0]-60)<=(int)distance;
  }
  immutable&=!memcmp(source,trk[0].step,sizeof source);
 }
 bad+=check("MELODY: every sparse pattern length and semitone limit finds a distant eligible note",changed&&bounded);
 bad+=check("MELODY: repeated full-pattern searches never edit source notes",immutable);
 melody_fixture(16);gn.value[GN_MELODY][1]=3;
 for(unsigned j=0;j<16;j++)trk[0].step[j]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
 trk[0].step[7].note[0]=72;int unchanged=1;
 for(unsigned pass=1;pass<=512;pass++){gn.pass[0]=pass;unchanged&=gen_event(&trk[0],0)->note[0]==60;}
 bad+=check("MELODY: identical and out-of-range candidates leave the source pitch intact",unchanged);
 trk[0].step[15].note[0]=62;gn.value[GN_MELODY][0]=50;int chance=1;unsigned count=0;
 for(unsigned pass=1;pass<=4096;pass++){
  gn.pass[0]=pass;int expected=((gen_random(0,0)>>8)%100u)<50;unsigned note=gen_event(&trk[0],0)->note[0];
  chance&=note==(expected?62:60);count+=note!=60;
 }
 bad+=check("MELODY: Chance gates real changes exactly when an eligible alternative exists",chance&&count>1800&&count<2300);
 gn.value[GN_MELODY][0]=0;gn.value[GN_MELODY][2]=1;
 bad+=check("MELODY: zero Chance bypasses both semitone substitution and octave shift",gen_event(&trk[0],0)->note[0]==60);
 gn.value[GN_MELODY][0]=100;gn.value[GN_MELODY][1]=0;
 bad+=check("MELODY: zero Semitones still permits the separate Chance-controlled octave shift",gen_event(&trk[0],0)->note[0]==72);
 gn.value[GN_MELODY][1]=3;
 bad+=check("MELODY: octave shift follows the bounded note substitution",gen_event(&trk[0],0)->note[0]==74);
 gn.value[GN_MELODY][2]=0;gn.targets=0;
 bad+=check("MELODY: untargeted tracks retain original pitches",gen_event(&trk[0],0)->note[0]==60);
 gn.targets=1;gn.locked=1;gn.lock_epoch[0]=2;trk[0].step[8].note[0]=61;unsigned note=gen_event(&trk[0],0)->note[0];int locked=1;
 for(unsigned pass=1;pass<=512;pass++){gn.pass[0]=pass;locked&=gen_event(&trk[0],0)->note[0]==note;}
 bad+=check("MELODY: LOCK repeats the same eligible alternative across passes",locked);
 melody_fixture(64);gn.value[GN_MELODY][1]=3;
 trk[0].step[0]=(step_t){.time=ST_NOTE,.n=3,.note={60,64,67},.vel=80};
 trk[0].step[63]=(step_t){.time=ST_NOTE,.n=3,.note={62,65,69},.vel=80};
 const step_t*s=gen_event(&trk[0],0);
 bad+=check("MELODY: all chord voices find suitable source voices without changing chord size",s->n==3&&s->note[0]==62&&s->note[1]==65&&s->note[2]==69);
 trk[0].engine=trk[0].eng_req=ENGI_DRUM;trk[0].step[0].hit=8;
 bad+=check("MELODY: drum patterns never receive pitch substitution",!memcmp(gen_event(&trk[0],0),&trk[0].step[0],sizeof(step_t)));
 gen_exit();printf("Generative Melody: %s\n",bad?"FAILED":"passed");return !!bad;
}
