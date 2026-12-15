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
 int bad=0,exact=1,immutable=1,both=1,held=1;
 for(unsigned amount=1;amount<=12;amount++){
  melody_fixture(16);gn.value[GN_MELODY][1]=amount;
  for(unsigned j=0;j<16;j++)trk[0].step[j]=(step_t){.time=ST_NOTE,.n=3,.note={60,64,67},.vel=80};
  step_t source=trk[0].step[0];int up=0,down=0,previous=0;
  for(unsigned section=0;section<512;section++){
   gn.bar=section*2;int delta=(int)gen_event(&trk[0],0)->note[0]-60;
   exact&=(delta==0||abs(delta)==(int)amount)&&abs(delta-previous)==(int)amount;previous=delta;
   up|=delta>0;down|=delta<0;
   for(unsigned bar=0;bar<2;bar++)for(unsigned j=0;j<16;j++){
    gn.bar=section*2+bar;gn.pass[0]++;const step_t*n=gen_event(&trk[0],j);
    held&=n->note[0]==60+delta&&n->note[1]==64+delta&&n->note[2]==67+delta&&n->n==3;
   }
   immutable&=!memcmp(&source,&trk[0].step[0],sizeof source);
  }
  both&=up&&down;
 }
 bad+=check("MELODY: each move is exactly the full amount between -amount, zero and +amount",exact&&both);
 bad+=check("MELODY: all notes and chords hold the position for two bars",held);
 bad+=check("MELODY: source patterns remain unchanged",immutable);
 int rate=1,stable=1,missholds=1,heldaway=0;
 for(unsigned track=0;track<NTRK;track++){
  melody_fixture(16);gn.targets=1u<<track;gn.value[GN_MELODY][1]=7;gn.value[GN_MELODY][0]=30;
  trk[track].engine=trk[track].eng_req=ENGI_SYNTH;trk[track].p[P_SLEN]=16;
  for(unsigned j=0;j<16;j++)trk[track].step[j]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
  unsigned moves=0,previous=60;
  for(unsigned section=0;section<8192;section++){
   gn.bar=section*2;unsigned note=gen_event(&trk[track],0)->note[0];
   int triggered=gen_melody_random(track)%100u<30;
   rate&=(note==53||note==60||note==67)&&((note!=previous)==triggered);
   if(triggered)rate&=abs((int)note-(int)previous)==7;
   else {missholds&=note==previous;heldaway|=note!=60;}
   moves+=note!=previous;previous=note;
   for(unsigned j=0;j<16;j++){gn.bar=section*2+(j&1u);gn.pass[track]++;stable&=gen_event(&trk[track],j)->note[0]==note;}
  }
  rate&=moves>2293&&moves<2622;
 }
 bad+=check("MELODY: 30 percent moves 28..32 percent of sections on each track",rate);
 bad+=check("MELODY: missed rolls hold the current offset including shifted positions",missholds&&heldaway);
 bad+=check("MELODY: no additional movement occurs inside a two-bar section",stable);
 melody_fixture(1);trk[0].step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
 gn.value[GN_MELODY][1]=7;gn.bar=6;gn.pass[0]=7;
 unsigned note=gen_event(&trk[0],0)->note[0];uint32_t other=gen_random(0,0);gen_key(GN_WHITE[10]);int locked=1;
 for(unsigned bar=7;bar<512;bar++){gn.bar=bar;gn.pass[0]=bar+1;locked&=gen_event(&trk[0],0)->note[0]==note&&gen_random(0,0)==other;}
 bad+=check("MELODY: LOCK holds the current position and other effect choices",locked);
 gn.locked=0;gn.value[GN_MELODY][0]=0;int frozen=1;
 for(unsigned bar=512;bar<1024;bar++){gn.bar=bar;frozen&=gen_event(&trk[0],0)->note[0]==note;}
 bad+=check("MELODY: zero Chance freezes current pitch instead of resetting it",frozen);
 gn.value[GN_MELODY][1]=0;gn.value[GN_MELODY][2]=0;
 bad+=check("MELODY: zero pitch amounts bypass the stored position",gen_event(&trk[0],0)->note[0]==60);
 gn.melody_pos[0]=1;gn.value[GN_MELODY][0]=100;gn.value[GN_MELODY][2]=1;
 bad+=check("MELODY: zero semitones still supports octave-only shifts",gen_event(&trk[0],0)->note[0]==72);
 gn.value[GN_MELODY][1]=7;
 bad+=check("MELODY: octave and exact step combine",gen_event(&trk[0],0)->note[0]==79);
 /* Keep semitones stationary while octave rolls vary within the same section. */
 gn.value[GN_MELODY][0]=30;trk[0].p[P_SLEN]=16;
 for(unsigned j=0;j<16;j++)trk[0].step[j]=(step_t){.time=ST_NOTE,.n=3,.note={60,64,67},.vel=80};
 gn.bar=0;gn.melody_section[0]=1;gn.melody_pos[0]=1;unsigned octaveCount=0;int perNote=1,octaveChoices=0;
 for(unsigned pass=1;pass<=1024;pass++){
  gn.pass[0]=pass;unsigned mask=0;
  for(unsigned j=0;j<16;j++){
   const step_t*n=gen_event(&trk[0],j);int shift=(int)n->note[0]-67;
   perNote&=(shift==0||shift==12)&&n->note[1]==71+shift&&n->note[2]==74+shift&&gn.melody_pos[0]==1;
   octaveCount+=shift!=0;if(shift)mask|=1u<<j;
  }
  octaveChoices|=mask!=0&&mask!=65535;
 }
 bad+=check("MELODY: octave Chance is per event within a fixed semitone section, preserving chords",perNote&&octaveChoices&&octaveCount>4587&&octaveCount<5243);
 gn.value[GN_MELODY][0]=0;
 bad+=check("MELODY: zero Chance bypasses octaves while retaining the semitone position",gen_event(&trk[0],0)->note[0]==67);
 gn.value[GN_MELODY][0]=30;gn.pass[0]=17;unsigned lockedNotes[16];
 for(unsigned j=0;j<16;j++)lockedNotes[j]=gen_event(&trk[0],j)->note[0];
 gen_key(GN_WHITE[10]);int octaveLock=1;
 for(unsigned pass=18;pass<50;pass++){gn.pass[0]=pass;gn.bar=pass;for(unsigned j=0;j<16;j++)octaveLock&=gen_event(&trk[0],j)->note[0]==lockedNotes[j];}
 bad+=check("MELODY: LOCK repeats per-note octave choices and holds semitones",octaveLock);
 gn.locked=0;
 gn.targets=0;bad+=check("MELODY: untargeted tracks retain original pitch",gen_event(&trk[0],0)->note[0]==60);
 gn.targets=1;trk[0].engine=trk[0].eng_req=ENGI_DRUM;trk[0].step[0].hit=8;
 bad+=check("MELODY: drums remain unchanged",!memcmp(gen_event(&trk[0],0),&trk[0].step[0],sizeof(step_t)));
 gen_clear_effects();bad+=check("MELODY: Clear recentres pitch state",gn.melody_pos[0]==0&&gn.melody_section[0]==0);
 gn.page=GN_MELODY;gen_knob(1,-100);bad+=check("MELODY: knob minimum is zero",gn.value[GN_MELODY][1]==0);
 gen_knob(1,100);bad+=check("MELODY: knob maximum is twelve",gn.value[GN_MELODY][1]==12);
 gen_exit();printf("Generative Melody: %s\n",bad?"FAILED":"passed");return !!bad;
}
