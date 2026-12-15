/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#define UI_FONT_KERN_TEST 1
#include "ui_test.c"
static void fresh_graph(void){gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();}
static void dirty_during_snapshot(void){host_irq_on_hook=0;gn.pending=GN_DROP;gn.dirty=1;}
static void picture(const char*dir,const char*name){
 char path[256];snprintf(path,sizeof path,"%s/%s.ppm",dir,name);FILE*f=fopen(path,"wb");if(!f)return;
 fprintf(f,"P6\n240 240\n255\n");for(unsigned i=0;i<240*240;i++){unsigned raw=host_screen[i],c=((raw>>8)|(raw<<8))&65535;unsigned char rgb[3]={(c>>11)*255/31,((c>>5)&63)*255/63,(c&31)*255/31};fwrite(rgb,1,3,f);}fclose(f);
}
/* Compare sparse lookup with every original generated pair, including absences. */
static int font_kern_exact(const aafont_t*f,const uint16_t*ref,const int8_t*deltas,unsigned n){
 unsigned i=0;for(unsigned a=0;a<256;a++)for(unsigned b=0;b<256;b++){
  int expected=0;if(i<n&&ref[i]==((a<<8)|b))expected=deltas[i++];
  if(kern(f,a,b)!=expected)return 0;
 }return i==n;
}
static int marker_centres_match(void){
 gen_screen_t s;memset(&s,0,sizeof s);int ok=1;
 for(unsigned j=0;j<16;j++){
  memset(&s.v,0,sizeof s.v);s.source[0]=(uint16_t)(1u<<j);s.v.cell[0][j].flags=GV_VALID|GV_TRIGGER|GV_SOURCE;
  cv_begin(240,20,T_BG);gen_trace(&s,0,3);cv_blit(0,0);
  unsigned centre=84+(2*j+1)*152/32,first=240,last=0,count=0;
  for(unsigned x=84;x<240;x++){unsigned raw=host_screen[7*240+x];if((((raw>>8)|(raw<<8))&65535)==ux.trk[0]){if(x<first)first=x;last=x;count++;}}
  ok&=count==7&&first+last==2*centre;
  for(unsigned x=84;x<240;x++)ok&=host_screen[19*240+x]==swap16(T_BG);
  s.source[0]=0;s.v.cell[0][j].flags=GV_VALID|GV_TRIGGER;
  cv_begin(240,20,T_BG);gen_trace(&s,0,3);cv_blit(0,0);
  first=240;last=count=0;
  for(unsigned x=84;x<240;x++){if(host_screen[6*240+x]==swap16(ux.trk[0])){if(x<first)first=x;last=x;count++;}}
  ok&=count==7&&first+last==2*centre&&host_screen[10*240+centre]==swap16(ux.trk[0]);
  s.up[0]=(uint16_t)(1u<<j);cv_begin(240,20,T_BG);gen_trace(&s,0,3);cv_blit(0,0);
  ok&=host_screen[2*240+centre]==swap16(T_TEXT);s.up[0]=0;
  s.down[0]=(uint16_t)(1u<<j);cv_begin(240,20,T_BG);gen_trace(&s,0,3);cv_blit(0,0);
  ok&=host_screen[5*240+centre]==swap16(T_TEXT);s.down[0]=0;
  s.source[0]=(uint16_t)(1u<<j);s.v.cell[0][j].flags=GV_VALID|GV_SOURCE;
  cv_begin(240,20,T_BG);gen_trace(&s,0,3);cv_blit(0,0);
  ok&=host_screen[10*240+centre]==swap16(ux.trk[0]);
 }return ok;
}

static int density_on_track_five(void){
 int ok=1;
 for(unsigned engine=0;engine<NENGINES;engine++){
  if(!eng_ok(engine)||!eng_allowed(4,engine))continue;
  fresh_graph();gn.cue=GN_MAIN;
  tap_key(GN_BLACK[4]);
  ok&=(gn.targets&(1u<<4))!=0;
  track_t*t=&trk[4];host_preset(t,engine,0);t->p[P_SLEN]=4;
  t->step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60},.hit=drum_engine(engine)?1:0,.vel=80};
  t->step[1]=(step_t){.time=ST_REST};
  turn(EN_K1,100);
  ok&=gn.value[GN_RHYTHM][0]==100;
  seq_fire(t,1,div_samples(2),0);
  ok&=(gv.cell[4][1].flags&(GV_TRIGGER|GV_SOURCE))==GV_TRIGGER;
  if(!drum_engine(engine)){
   t->step[1].time=ST_TIE;
   seq_fire(t,1,div_samples(2),0);
   ok&=(gv.cell[4][1].flags&(GV_TRIGGER|GV_TIE))==GV_TRIGGER&&t->step[1].time==ST_TIE;
   t->step[1].time=ST_REST;
  }
  turn(EN_K1,-200);
  ok&=gn.value[GN_RHYTHM][0]==-100;
  seq_fire(t,0,div_samples(2),0);
  ok&=(gv.cell[4][0].flags&(GV_TRIGGER|GV_SOURCE))==GV_SOURCE;
  ok&=t->step[0].time==ST_NOTE&&t->step[1].time==ST_REST;
 }
 return ok;
}
int main(int argc,char**argv){
 int bad=0;
 bad+=check("GRAPH: Density adds and removes sequencer triggers on T5 across supported engines",density_on_track_five());
 fresh_graph();
 bad+=check("GRAPH: larger coloured notes, additions, skips and pitch arrows fit every column",marker_centres_match());
 trk[0].engine=trk[0].eng_req=ENGI_SYNTH;trk[0].p[P_SLEN]=16;
 trk[0].step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
 gv.page[0]=0;gv.cell[0][0].flags=GV_VALID|GV_TRIGGER;gv.cell[0][0].pitch=67;
 gen_screen_t pitchView;gen_snapshot(&pitchView);int pitchArrows=pitchView.up[0]==1&&!pitchView.down[0];
 gv.cell[0][0].pitch=53;gen_snapshot(&pitchView);pitchArrows&=pitchView.down[0]==1&&!pitchView.up[0];
 trk[0].engine=ENGI_DRUM;gen_snapshot(&pitchView);pitchArrows&=!pitchView.up[0]&&!pitchView.down[0];
 bad+=check("GRAPH: arrows compare played melodic pitch to source and exclude drum kits",pitchArrows);
 fresh_graph();
 bad+=check("GRAPH: K1 green, K2 yellow, K3 orange and K4 distinct red match the physical knobs",
 UI_EFFECT_KNOBS[0]==ux.trk[5]&&UI_EFFECT_KNOBS[1]==ux.trk[2]&&UI_EFFECT_KNOBS[2]==ux.trk[0]&&UI_EFFECT_KNOBS[3]==0xfa08);
 bad+=check("GRAPH: all 262144 font kerning lookups match the original pairs",
 font_kern_exact(&AF_S,AF_S_KREF,AF_S_KDREF,sizeof AF_S_KREF/2)&&font_kern_exact(&AF_M,AF_M_KREF,AF_M_KDREF,sizeof AF_M_KREF/2)&&font_kern_exact(&AF_L,AF_L_KREF,AF_L_KDREF,sizeof AF_L_KREF/2)&&font_kern_exact(&AF_V,AF_V_KREF,AF_V_KDREF,sizeof AF_V_KREF/2));
 host_anim=0;
 uint32_t families=(1u<<7)|(1u<<9)|(1u<<11)|(1u<<12)|(1u<<18)|(1u<<19)|(1u<<26),lit=0,mid=0;ui_leds();
 /* The host keymap is empty; give keys distinct LED positions. */
 for(unsigned k=0;k<27;k++)led_pos[14+k]=(uint8_t)((k/4)*8+1+k%4);
 ui_leds();
 for(unsigned k=0;k<27;k++){unsigned q=led_pos[14+k];if(q!=255){lit|=((fm1_led[q>>3]>>(q&7))&1u)<<k;mid|=((fm1_led_mid[q>>3]>>(q&7))&1u)<<k;}}
 bad+=check("GRAPH: family, Clear, Vary/Lock and Form/Roles keys stay fully lit",(lit&families)==families&&!(mid&families));
 char neutral[24];gen_value(neutral,0,&gn);bad+=check("GRAPH: zero knob values show only the number",str_eq(neutral,"0"));
 track_t*t=&trk[0];t->p[P_AMODE]=0;t->p[P_SLEN]=64;
 for(unsigned j=0;j<NSTEP;j++)t->step[j]=(step_t){.time=ST_REST};
 t->step[0]=(step_t){.time=ST_NOTE,.n=1,.note={80},.vel=90,.probability=101};step_set_ratchet(&t->step[0],4);
 seq_fire(t,0,div_samples(2),0);unsigned f=gv.cell[0][0].flags;
 bad+=check("GRAPH: failed chance is marked without a trigger or repeats",(f&GV_SOURCE)&&(f&GV_MISS)&&!(f&(GV_TRIGGER|GV_REPEAT)));
 t->step[0].probability=0;seq_fire(t,0,div_samples(2),0);
 bad+=check("GRAPH: passed trigger records pitch, velocity and repeats",(gv.cell[0][0].flags&(GV_TRIGGER|GV_REPEAT))==(GV_TRIGGER|GV_REPEAT)&&gv.cell[0][0].pitch==80&&gv.cell[0][0].vel==90);
 gn.value[GN_RHYTHM][0]=100;seq_fire(t,1,div_samples(2),0);
 bad+=check("GRAPH: ghost additions remain distinct from original notes",(gv.cell[0][1].flags&GV_TRIGGER)&&!(gv.cell[0][1].flags&GV_SOURCE));
 gn.value[GN_RHYTHM][0]=-100;seq_fire(t,0,div_samples(2),0);
 bad+=check("GRAPH: thinning is distinct from a failed chance",(gv.cell[0][0].flags&GV_SOURCE)&&!(gv.cell[0][0].flags&(GV_TRIGGER|GV_MISS)));
 gen_restore();t->step[16]=(step_t){.time=ST_TIE};seq_fire(t,16,div_samples(2),0);
 bad+=check("GRAPH: long patterns advance a bounded 16-step page",gv.page[0]==1&&gv.cursor[0]==0&&(gv.cell[0][0].flags&GV_TIE)&&!gv.cell[0][1].flags);
 gen_vis_clear(0);bad+=check("GRAPH: source replacement invalidates history",gv.page[0]==255&&!gv.cell[0][0].flags);
 gen_restore();unsigned targets=gn.targets;track_select(0);turn(EN_ALGO,1);
 bad+=check("GRAPH: ALGORITHM selects the next project track",song.sel==1&&gn.targets==targets&&!gn_ui.guide);
 turn(EN_ALGO,1);bad+=check("GRAPH: ALGORITHM also selects untargeted tracks",song.sel==2&&gn.targets==targets);
 gn.targets=0;turn(EN_ALGO,1);bad+=check("GRAPH: track selection works with no variation targets",song.sel==3);
 track_select(5);turn(EN_ALGO,1);bad+=check("GRAPH: ALGORITHM stops at the final track",song.sel==5);
 track_select(0);turn(EN_ALGO,-1);bad+=check("GRAPH: ALGORITHM stops at the first track",song.sel==0);
 press(B_OCTUP);int help=gn_ui.guide==1;press(B_OCTUP);help&=gn_ui.guide==2;press(B_OCTUP);help&=!gn_ui.guide;press(B_OCTDN);help&=gn_ui.guide==2;
 bad+=check("GRAPH: OCT buttons cycle both help pages and returns to Performance",help&&song.sel==0&&!gn.targets);
 press(B_OCTUP);int bpm=song.g[G_BPM];turn(EN_SELECT,1);bad+=check("GRAPH: SELECT adjusts tempo",song.g[G_BPM]>bpm&&!gn_ui.guide);track_select(2);unsigned engineBefore=trk[2].eng_req,presetBefore=trk[2].preset;
 step_t stepsBefore[NSTEP];memcpy(stepsBefore,trk[2].step,sizeof stepsBefore);
 int16_t otherParams[NTRK][P_COUNT];unsigned otherPresets[NTRK],otherEngines[NTRK];
 for(unsigned k=0;k<NTRK;k++){memcpy(otherParams[k],trk[k].p,sizeof otherParams[k]);otherPresets[k]=trk[k].preset;otherEngines[k]=trk[k].eng_req;}
 turn(EN_PRESET,1);int soundChanged=trk[2].eng_req!=engineBefore||trk[2].preset!=presetBefore,others=1;
 for(unsigned k=0;k<NTRK;k++)if(k!=2)others&=otherPresets[k]==trk[k].preset&&otherEngines[k]==trk[k].eng_req&&!memcmp(otherParams[k],trk[k].p,sizeof otherParams[k]);
 bad+=check("GRAPH: PRESETS cycles the selected sound without editing its sequence or other tracks",soundChanged&&song.sel==2&&!gn.targets&&others&&!memcmp(stepsBefore,trk[2].step,sizeof stepsBefore));
 turn(EN_PRESET,-1);bad+=check("GRAPH: PRESETS cycles back through the usual sound list",trk[2].eng_req==engineBefore&&trk[2].preset==presetBefore);
 track_select(0);gn.targets=63;
 for(unsigned k=0;k<NTRK;k++){
  trk[k].p[P_SLEN]=64;for(unsigned j=0;j<64;j++)trk[k].step[j]=(step_t){.time=j%4?ST_REST:ST_NOTE,.n=1,.note={(uint8_t)(60+k*4+j)},.vel=80};
  for(unsigned j=0;j<16;j++)seq_fire(&trk[k],j,div_samples(2),0);
 }
 int32_t audio[2*CTL];for(unsigned i=0;i<32;i++)mix_block(audio,CTL);
 gn.value[GN_RHYTHM][0]=35;gn.value[GN_RHYTHM][1]=2;gn.value[GN_RHYTHM][2]=45;gn.value[GN_RHYTHM][3]=2;
 gn.value[GN_MELODY][0]=60;gn.value[GN_MELODY][1]=6;gn.value[GN_MELODY][3]=60;
 gn.value[GN_DYNAMICS][0]=35;gn.value[GN_DYNAMICS][1]=-10;gn.value[GN_DYNAMICS][2]=25;gn.value[GN_DYNAMICS][3]=40;
 gn.value[GN_SPACE][0]=50;gn.value[GN_SPACE][1]=20;gn.value[GN_SPACE][2]=30;gn.value[GN_SPACE][3]=60;
 for(unsigned k=0;k<NTRK;k++)for(unsigned j=0;j<16;j++)seq_fire(&trk[k],j,div_samples(2),0);gen_on();gen_off();
 gen_t leftState=gn;leftState.cue=GN_MAIN;leftState.bar=10;memset(leftState.overlay,0,sizeof leftState.overlay);
 int leftOk=gen_left(&leftState)==0;leftState.overlay[0].pending=3;leftOk&=gen_left(&leftState)==0;leftState.overlay[0].pending=0;leftState.overlay[0].active=1;leftState.overlay[0].end=13;leftOk&=gen_left(&leftState)==3;
 leftState.overlay[0].active=0;leftState.overlay[1].active=1;leftState.overlay[1].end=12;leftOk&=gen_left(&leftState)==2;
 leftState.overlay[0].active=1;leftState.bar=11;leftOk&=gen_left(&leftState)==2;
 leftState.overlay[1].end=15;leftOk&=gen_left(&leftState)==4;
 leftState.cue=GN_BUILD;leftState.start=10;leftState.active_span=8;leftOk&=gen_left(&leftState)==7;
 leftState.cue=GN_READY;leftOk&=gen_left(&leftState)==0;
 bad+=check("GRAPH: standalone Fill/Break show LEFT; combined overlays show the longest remainder",leftOk);
 int immutable=1;unsigned rngBefore=rng_state;project_t a,b;project_capture(&a);gn.dirty=0;gen_t before=gn;
 static const char*const names[]={"rhythm","melody","dynamics","space","form","roles"};
 for(unsigned page=0;page<GN_NPAGE;page++){gn.page=(uint8_t)page;before.page=(uint8_t)page;ui.force=1;gen_draw();immutable&=!memcmp(&before,&gn,sizeof gn);if(argc>1)picture(argv[1],names[page]);}
 gn.page=GN_RHYTHM;gn.value[GN_RHYTHM][2]=45;ui.force=1;gen_draw();
 int progress=1;for(unsigned y=19;y<25;y++){unsigned raw=host_screen[y*240+234];progress&=(((raw>>8)|(raw<<8))&65535)==T_SURF;}
 bad+=check("GRAPH: the raised progress bar keeps its height",progress);
 int shaded=1;for(unsigned k=0;k<NTRK;k++){
  unsigned y=32+k*20+18,mid=host_screen[y*240+88],edge=host_screen[y*240+84],outside=host_screen[y*240+94];
  shaded&=(((mid>>8)|(mid<<8))&65535)==T_SURF&&(((edge>>8)|(edge<<8))&65535)==T_BG&&(((outside>>8)|(outside<<8))&65535)==T_BG;
 }
 unsigned previousLuma=0;for(unsigned x=84;x<=88;x++){unsigned raw=host_screen[50*240+x];unsigned luma=ux_luma(((raw>>8)|(raw<<8))&65535);shaded&=luma>=previousLuma;previousLuma=luma;}
 bad+=check("GRAPH: all six lanes share a dark beat column with smoothly faded edges",shaded);
 unsigned savedMeter=gn.meter,savedStep=gn.step;int aligned=1;
 for(unsigned m=0;m<4;m++)for(unsigned step=0;step<32;step++){
  gn.meter=(uint8_t)m;gn.step=step;ui.force=1;gen_draw();
  unsigned expected=84+(2*(step%16)+1)*152/32,peakCount=0,peak=0;
  for(unsigned x=84;x<236;x++){
   for(unsigned y=27;y<31;y++)aligned&=host_screen[y*240+x]==swap16(T_BG);
   unsigned raw=host_screen[50*240+x],colour=((raw>>8)|(raw<<8))&65535;
   if(colour==T_SURF){peak=x;peakCount++;}
  }
  aligned&=peakCount==1&&peak==expected;
 }
 bad+=check("GRAPH: dots stay absent and the highlight aligns at every column, meter and page wrap",aligned);
 gn.meter=(uint8_t)savedMeter;gn.step=savedStep;ui.force=1;gen_draw();
 unsigned fill=host_screen[210*240+50],empty=host_screen[210*240+60];
 bad+=check("GRAPH: Repeat bar matches the displayed twenty-percent probability",(((fill>>8)|(fill<<8))&65535)==UI_EFFECT_KNOBS[2]&&(((empty>>8)|(empty<<8))&65535)==T_SURF);
 unsigned colours=0;for(unsigned i=0;i<240*240;i++){unsigned raw=host_screen[i],rgb=((raw>>8)|(raw<<8))&65535;for(unsigned k=0;k<NTRK;k++)if(rgb==ux.trk[k])colours|=1u<<k;}
 bad+=check("GRAPH: all six Undertow track colours appear in the rendered screen",colours==63);
 project_capture(&b);bad+=check("GRAPH: all page renderers preserve projects, playback and random state",immutable&&!memcmp(&a,&b,sizeof a)&&rng_state==rngBefore);
 ui.force=1;host_irq_on_hook=dirty_during_snapshot;gen_draw();
 bad+=check("GRAPH: an update during snapshot release survives the draw",gn.pending==GN_DROP&&gn.dirty);
 gen_draw();bad+=check("GRAPH: preserved updates are consumed by the next draw",!gn.dirty);gn.pending=0;
 gn.page=GN_RHYTHM;gn.dirty=0;ui.force=0;fm1_ms=1000;gen_draw();unsigned rows=host_blit_rows;fm1_ms=1030;gen_draw();
 bad+=check("GRAPH: animated redraws are capped at 15 Hz",host_blit_rows==rows);fm1_ms=1067;gen_draw();bad+=check("GRAPH: all six enlarged lanes advance when the next frame is due",host_blit_rows==rows+152);
 rows=host_blit_rows;gv.dirty=1;fm1_ms=1084;gen_draw();int timely=host_blit_rows==rows&&gv.dirty;
 fm1_ms=1100;gen_draw();timely&=host_blit_rows==rows+120&&!gv.dirty;
 bad+=check("GRAPH: note activity refreshes at 33 ms without waiting for the 67 ms idle interval",timely);
 uint16_t incremental[120][152];
 for(unsigned y=0;y<120;y++)memcpy(incremental[y],host_screen+(32+y)*240+84,sizeof incremental[y]);
 ui.force=1;gen_draw();int same_grid=1;
 for(unsigned y=0;y<120;y++)same_grid&=!memcmp(incremental[y],host_screen+(32+y)*240+84,sizeof incremental[y]);
 bad+=check("GRAPH: note-only DMA region matches a forced complete redraw",same_grid);
 seq_stop();gen_draw();int cleared=1;for(unsigned k=0;k<NTRK;k++){unsigned raw=host_screen[(50+k*20)*240+88];cleared&=(((raw>>8)|(raw<<8))&65535)==T_BG;}
 bad+=check("GRAPH: stopping clears the beat-column shading",cleared);gn.dirty=0;ui.force=0;rows=host_blit_rows;fm1_ms+=1000;gen_draw();bad+=check("GRAPH: stopped unchanged screens remain idle",host_blit_rows==rows);
 if(argc>1){ui.force=1;gen_draw();picture(argv[1],"ready");gen_request(GN_INTRO);seq_start();gn.cue=GN_OUTRO;gn.step=100;gn.bar=6;gn.start=0;gn.page=GN_FORM;for(unsigned k=0;k<NTRK;k++)gn.gain[k]=gen_gain(k)*32768/127;ui.force=1;gen_draw();picture(argv[1],"outro");gn.cue=GN_TAIL;for(unsigned k=0;k<NTRK;k++)gn.gain[k]=0;ui.force=1;gen_draw();picture(argv[1],"tail");gn_ui.guide=1;ui.force=1;gen_draw();picture(argv[1],"guide");gn_ui.guide=2;ui.force=1;gen_draw();picture(argv[1],"guide-controls");}
 if(argc>1){gn_ui.guide=0;gen_restore();gn.running=1;gn.cue=GN_MAIN;gn.muted=9;gn.page=GN_RHYTHM;for(unsigned k=0;k<NTRK;k++)gn.gain[k]=((gn.muted>>k)&1u)?0:32768;ui.force=1;gen_draw();picture(argv[1],"muted");}
 if(argc>1){gn.pending=GN_OUTRO;ui.force=1;gen_draw();picture(argv[1],"pending");}
 if(argc>1){gn.pending=0;gen_request(GN_FILL);gen_request(GN_FILL);gen_request(GN_FILL);ui.force=1;gen_draw();picture(argv[1],"queued-fill");gen_request(GN_BREAK);gen_request(GN_BREAK);gen_request(GN_BREAK);gen_request(GN_BREAK);ui.force=1;gen_draw();picture(argv[1],"queued-break");}
 bad+=check("GRAPH: centred BPM leaves room for the longest status",120+text_w(&AF_S,"300")/2+2<=235-text_w(&AF_S,"LOCK 16B 7/8 FOLLOW"));
 bad+=check("GRAPH: persistent history remains below its 512-byte budget",sizeof gv+sizeof gn_ui<=512);
 gen_exit();printf("Generative graphics: %s\n",bad?"FAILED":"passed");return !!bad;
}
