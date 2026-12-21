/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void fresh_cues(unsigned span){gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();gn.span=(uint8_t)span;for(unsigned k=0;k<NTRK;k++)trk[k].p[P_MUTE]=0;}
static void cue_bars(unsigned bars){for(unsigned j=0;j<bars*GN_METER[gn.meter];j++)gen_tick(100,100);}
static uint32_t key_mask(const uint8_t*levels){uint32_t bits=0;for(unsigned k=0;k<27;k++){unsigned p=led_pos[LED_KEY0+k];if(p!=255&&((levels[p>>3]>>(p&7))&1u))bits|=1u<<k;}return bits;}
static void actual_led_map(void){
 static const int8_t map[6][FM1_NCOL]={
 {-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},{5,11,4,10,3,9,2,8,-1,-1,-1},
 {34,35,36,37,38,40,39,13,7,6,12},{23,24,25,26,27,28,29,30,31,32,33},
 {0,1,15,14,17,16,19,18,20,21,22},{-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1}};
 ui_leds();for(unsigned id=0;id<41;id++){led_pos[id]=255;for(unsigned c=0;c<FM1_NCOL;c++)for(unsigned r=1;r<5;r++)if(map[r][c]==(int)id)led_pos[id]=(uint8_t)(c*8+r);}
}
int main(void){
 int bad=0,queued=1,active=1;unsigned kinds[]={GN_FILL,GN_BREAK};
 fresh_cues(8);gn.value[GN_RHYTHM][0]=42;gn.page=GN_RHYTHM;
 tap_key(GN_WHITE[11]);int swapped=gn.page==GN_FORM&&gn.value[GN_RHYTHM][0]==42;
 tap_key(GN_WHITE[11]);swapped&=gn.page==GN_ROLES&&gn.value[GN_RHYTHM][0]==42;
 tap_key(GN_WHITE[15]);swapped&=gn.page==GN_ROLES&&!gn.value[GN_RHYTHM][0];
 bad+=check("KEYS: C5 selects Form/Roles and G5 clears effects",swapped);
 fresh_cues(8);host_preset(&trk[0],ENGI_SYNTH,0);trk[0].engine=trk[0].eng_req;trk[0].step[0]=(step_t){.time=ST_NOTE,.n=3,.note={60,64,67},.vel=80};
 step_t dropSource=trk[0].step[0];gen_request(GN_DROP);cue_bars(1);const step_t*dropEvent=gen_event(&trk[0],0);
 bad+=check("DROP: targeted chords land at their original pitch with an accent",gn.cue==GN_DROP&&dropEvent->note[0]==60&&dropEvent->note[1]==64&&dropEvent->note[2]==67&&dropEvent->vel>80);
 gn.step+=GN_METER[gn.meter]/2;dropEvent=gen_event(&trk[0],0);bad+=check("DROP: source pitch stays consistent through the second half bar",dropEvent->note[0]==60&&dropEvent->note[1]==64&&dropEvent->note[2]==67);
 gn.targets=0;gn.step=0;bad+=check("DROP: untargeted tracks retain their source events",!memcmp(gen_event(&trk[0],0),&dropSource,sizeof dropSource));
 gn.targets=1;gen_restore();bad+=check("DROP: clear restores source pitch and velocity without editing the pattern",!memcmp(gen_event(&trk[0],0),&dropSource,sizeof dropSource)&&!memcmp(&trk[0].step[0],&dropSource,sizeof dropSource));

 for(unsigned which=0;which<2;which++)for(unsigned c=0;c<5;c++){
  unsigned cue=kinds[which],cap=GN_SPAN[c];fresh_cues(cap);
  for(unsigned n=1;n<=20;n++){gen_request(cue);queued&=gn.overlay[which].pending==(n<cap?n:cap)&&gn.cue==GN_MAIN;}
  cue_bars(1);queued&=gn.cue==GN_MAIN&&gn.overlay[which].active&&gn.overlay[which].end-gn.overlay[which].start==cap;
  cue_bars(cap);queued&=!gn.overlay[which].active;
  fresh_cues(cap);gen_request(cue);cue_bars(1);unsigned start=gn.overlay[which].start;
  for(unsigned n=2;n<=20;n++){gen_request(cue);active&=gn.cue==GN_MAIN&&gn.overlay[which].start==start&&gn.overlay[which].end-start==(n<cap?n:cap);}
  cue_bars(cap);active&=!gn.overlay[which].active;
 }
 bad+=check("CUES: independent queued overlays accumulate up to every LENGTH cap",queued);
 bad+=check("CUES: independent active overlays extend without restarting",active);
 fresh_cues(4);host_preset(&trk[5],ENGI_DRUM,0);trk[5].engine=trk[5].eng_req;
 for(unsigned j=0;j<NSTEP;j++)trk[5].step[j]=(step_t){.time=ST_NOTE,.hit=8,.vel=80};
 step_t drumSource[NSTEP];memcpy(drumSource,trk[5].step,sizeof drumSource);
 for(unsigned n=0;n<3;n++)gen_request(GN_FILL);cue_bars(1);int drumFill=1;
 for(unsigned bar=0;bar<3;bar++){unsigned repeats=0;for(unsigned j=0;j<16;j++)repeats+=step_ratchet(gen_event(&trk[5],j))>1;drumFill&=repeats>0;cue_bars(1);}
 unsigned afterRepeats=0;for(unsigned j=0;j<16;j++)afterRepeats+=step_ratchet(gen_event(&trk[5],j))>1;
 bad+=check("CUES: drum fills sound through every accumulated bar, then restore untouched source notes",drumFill&&!afterRepeats&&!gn.overlay[0].active&&!memcmp(drumSource,trk[5].step,sizeof drumSource));
 fresh_cues(4);host_preset(&trk[5],ENGI_DRUM,0);trk[5].engine=trk[5].eng_req;gn.targets=3;
 for(unsigned j=0;j<NSTEP;j++)trk[5].step[j]=(step_t){.time=ST_REST};
 gen_request(GN_FILL);cue_bars(1);int phrase=1;
 for(unsigned meter=0;meter<4;meter++){gn.meter=meter;unsigned len=GN_METER[meter];for(unsigned j=0;j<len;j++){const step_t*s=gen_event(&trk[5],j);phrase&=j<len/2?s->time==ST_REST:s->time==ST_NOTE&&(s->hit&~3u)&&s->vel>=88&&step_ratchet(s)==1;}}
 bad+=check("CUES: protected untargeted sparse drums get an audible second-half snare/tom phrase in every meter",phrase);
 gn.meter=0;song.master_q12=4096;int32_t fillAudio[2*CTL];mix_block(fillAudio,CTL);seq_fire(&trk[5],12,div_samples(2),0);unsigned fillFlags=gv.cell[5][12].flags;
 uint64_t fillEnergy=0;for(unsigned block=0;block<32;block++){mix_block(fillAudio,CTL);for(unsigned i=0;i<2*CTL;i++)fillEnergy+=(uint32_t)abs(fillAudio[i]);}
 bad+=check("CUES: generated fill on a source rest reaches the sequencer and audio output",(fillFlags&GV_TRIGGER)&&!(fillFlags&GV_SOURCE)&&fillEnergy>0);
 gn.meter=0;for(unsigned j=0;j<16;j++)trk[5].step[j]=(step_t){.time=ST_NOTE,.hit=3,.vel=73};
 memcpy(drumSource,trk[5].step,sizeof drumSource);int protected=1;
 for(unsigned j=0;j<16;j++){const step_t*s=gen_event(&trk[5],j);protected&=(s->hit&3u)==3&&s->vel==73&&(j<8?step_ratchet(s)==1:step_ratchet(s)==1&&(s->acc&2u));}
 gen_restore();for(unsigned j=0;j<16;j++)protected&=!memcmp(gen_event(&trk[5],j),&drumSource[j],sizeof(step_t));
 bad+=check("CUES: fill adds percussion alongside protected kick/snare and lifecycle reset restores source",protected&&!memcmp(drumSource,trk[5].step,sizeof drumSource));
 for(unsigned cue=GN_INTRO;cue<=GN_OUTRO;cue++){
  fresh_cues(4);gen_request(cue);gen_request(GN_FILL);gen_request(GN_BREAK);cue_bars(1);
  unsigned start=gn.start;int ok=gn.cue==cue&&gn.overlay[0].active&&gn.overlay[1].active;
  gen_request(GN_FILL);gen_request(GN_BREAK);cue_bars(1);
  ok&=gn.cue==(cue==GN_DROP?GN_MAIN:cue)&&gn.overlay[0].active&&gn.overlay[1].active;
  cue_bars(1);ok&=!gn.overlay[0].active&&!gn.overlay[1].active;
  if(cue!=GN_DROP)ok&=gn.cue==cue&&gn.start==start;
  bad+=check("CUES: Fill and Break coexist over form cues without resetting their timeline",ok);
 }
 fresh_cues(4);gen_request(GN_BUILD);cue_bars(1);gen_request(GN_FILL);gen_request(GN_BREAK);cue_bars(3);
 int transitions=gn.cue==GN_BUILD;cue_bars(1);transitions&=gn.cue==GN_DROP;cue_bars(1);transitions&=gn.cue==GN_MAIN;
 bad+=check("CUES: BUILD still reaches DROP and MAIN on schedule",transitions);
 fresh_cues(4);gen_request(GN_OUTRO);cue_bars(1);cue_bars(3);gen_request(GN_FILL);gen_request(GN_BREAK);cue_bars(1);
 bad+=check("CUES: OUTRO reaches TAIL and clears overlays at its original endpoint",gn.cue==GN_TAIL&&!gn.overlay[0].active&&!gn.overlay[1].active);
 fresh_cues(8);for(unsigned i=0;i<4;i++){gen_request(GN_FILL);gen_request(GN_BREAK);}gn.page=GN_FORM;gen_knob(0,-2);
 bad+=check("CUES: Length knob trims both queued overlays",gn.span==2&&gn.overlay[0].pending==2&&gn.overlay[1].pending==2);
 cue_bars(1);gen_request(GN_OUTRO);gen_request(GN_FILL);
 bad+=check("CUES: extending Fill preserves the queued OUTRO",gn.pending==GN_OUTRO&&gn.overlay[0].end-gn.overlay[0].start==2);
 gen_clear_effects();bad+=check("CUES: Clear Effects preserves active and queued cues",gn.pending==GN_OUTRO&&gn.overlay[0].active&&gn.overlay[1].active);
 seq_stop();bad+=check("CUES: STOP clears all active and queued overlays",!gn.pending&&!gn.overlay[0].active&&!gn.overlay[1].active&&!gn.overlay[0].pending&&!gn.overlay[1].pending);
 int lights=1,dark=1,muted=1,actions=1;const uint32_t always=(1u<<7)|(1u<<9)|(1u<<11)|(1u<<12)|(1u<<18)|(1u<<19)|(1u<<26);
 for(unsigned mode=0;mode<LEDS_COUNT;mode++){
  fresh_cues(8);host_anim=0;actual_led_map();settings_leds=mode;ui_leds();
  unsigned on=key_mask(fm1_led),br=key_mask(fm1_led_breath);
  for(unsigned k=0;k<NTRK;k++){unsigned bit=1u<<GN_BLACK[k];lights&=k<2?(on&bit)&&!(br&bit):(br&bit)&&!(on&bit);}
  actions&=(on&always)==always;
  dark&=!key_mask(fm1_led_dim)&&!key_mask(fm1_led_mid)&&!(on&((1u<<21)|(1u<<23)|(1u<<24)));
  gn.muted=1|(1u<<4);trk[1].p[P_MUTE]=1;ui_leds();unsigned any=key_mask(fm1_led)|key_mask(fm1_led_breath)|key_mask(fm1_led_mid)|key_mask(fm1_led_dim);
  muted&=!(any&((1u<<GN_BLACK[0])|(1u<<GN_BLACK[1])|(1u<<GN_BLACK[4])));
 }
 bad+=check("KEYS: affected tracks stay fully lit and other unmuted tracks breathe in every LED mode",lights);
 bad+=check("KEYS: both saved and latched muted track keys stay completely off",muted);
 bad+=check("KEYS: no Performance keyboard key has a static dim or mid-level glow",dark);
 bad+=check("KEYS: family, Lock, Clear and Form/Roles keys remain fully lit",actions);
 gen_exit();printf("Generative cue lengths and key lighting: %s\n",bad?"FAILED":"passed");return !!bad;
}
