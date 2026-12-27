/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#define UI_FONT_KERN_TEST 1
#include "ui_test.c"
static void fresh_graph(void){gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();}
static void dirty_during_snapshot(void){host_irq_on_hook=0;gn.pending=GN_DROP;gn.dirty=1;}
static int level_bar_backgrounds(void){
 gen_screen_t s;memset(&s,0,sizeof s);s.g.running=1;s.g.drums=5;s.mute[1]=1;s.g.muted=1u<<2;
 for(unsigned k=0;k<NTRK;k++)s.g.gain[k]=16384;
 int ok=1;
 for(unsigned half=0;half<2;half++){
  int offset=half?GEN_GRAPH_SPLIT:0;cv_begin(240,half?GEN_LANES_END-GEN_GRAPH_SPLIT:GEN_GRAPH_SPLIT,T_SURF);gen_lanes(&s,offset);
  for(unsigned k=half?2:0;k<(half?NTRK:2);k++){
   unsigned top=GEN_LANE_Y+k*GEN_LANE_H;
   unsigned bottom=GEN_LANE_Y+(k+1)*GEN_LANE_H-2;
   unsigned y=(top+bottom-12)/2-(unsigned)offset;
   ok&=cv_px[(y-1)*240+58]==swap16(T_SURF)&&cv_px[(y+12)*240+58]==swap16(T_SURF);
   ok&=cv_px[(y+11)*240+58]==swap16(T_RAISE);
   ok&=cv_px[y*240+58]==swap16(T_RAISE);
   ok&=cv_px[y*240+38]==swap16(k==1?T_RAISE:ux.trk[k]);
   if(k==1||k==2)ok&=cv_px[y*240+42]==swap16(T_RAISE);
  }
 }
 return ok;
}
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
  unsigned centre=66+11*j,first=240,last=0,count=0;
  for(unsigned x=61;x<240;x++){unsigned raw=host_screen[7*240+x];if((((raw>>8)|(raw<<8))&65535)==ux.trk[0]){if(x<first)first=x;last=x;count++;}}
  ok&=count==9&&first+last==2*centre&&first>=62&&last<=235;
  for(unsigned y=4;y<16;y++)ok&=host_screen[y*240+centre]==swap16(ux.trk[0]);
  for(unsigned x=61;x<240;x++)ok&=host_screen[19*240+x]==swap16(T_BG);
  s.source[0]=0;s.v.cell[0][j].flags=GV_VALID|GV_TRIGGER;
  cv_begin(240,20,T_BG);gen_trace(&s,0,3);cv_blit(0,0);
  first=240;last=count=0;
  for(unsigned x=61;x<240;x++){if(host_screen[4*240+x]==swap16(ux.trk[0])){if(x<first)first=x;last=x;count++;}}
  ok&=count==9&&first+last==2*centre&&host_screen[10*240+centre]==swap16(ux.trk[0]);
  s.up[0]=(uint16_t)(1u<<j);cv_begin(240,20,T_BG);gen_trace(&s,0,3);cv_blit(0,0);
  ok&=host_screen[centre]==swap16(T_TEXT);s.up[0]=0;
  s.down[0]=(uint16_t)(1u<<j);cv_begin(240,20,T_BG);gen_trace(&s,0,3);cv_blit(0,0);
  ok&=host_screen[2*240+centre]==swap16(T_TEXT);s.down[0]=0;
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
static int density_generated_notes_trigger(void){
 int ok=1;
 for(unsigned engine=0;engine<NENGINES;engine++){
  if(!eng_ok(engine)||!eng_allowed(4,engine))continue;
  for(unsigned condition=0;condition<3;condition++){
   fresh_graph();gn.cue=GN_MAIN;gn.targets=1u<<4;gn.value[GN_RHYTHM][0]=100;
   track_t*t=&trk[4];host_preset(t,engine,0);t->p[P_SLEN]=4;
   for(unsigned j=0;j<4;j++)t->step[j]=(step_t){.time=ST_REST};
   if(drum_engine(engine)){
    t->step[0]=(step_t){.time=ST_NOTE,.hit=1,.vel=80};
    if(condition==2)t->step[1].cond=TC_FILL;
    else t->step[1].probability=101;
   }else{
    t->step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
    if(condition==2)t->step[0].cond=TC_FILL;
    else if(condition==1)t->step[0].probability=101;
    else t->step[0].acc=1;
   }
   step_t before=t->step[0],rest=t->step[1];
   unsigned hits=t->hits;seq_fire(t,1,div_samples(2),0);
   ok&=t->hits>hits&&(gv.cell[4][1].fx&GF_DENSITY)!=0;
   ok&=!memcmp(&before,&t->step[0],sizeof before)&&!memcmp(&rest,&t->step[1],sizeof rest);
  }
 }
 return ok;
}
static int density_rearticulates_tie(void){
 int ok=1;
 for(unsigned mode=V_MONO;mode<=V_LEGATO;mode++)for(unsigned rotated=0;rotated<2;rotated++){
  fresh_graph();gn.cue=GN_MAIN;gn.targets=1u<<4;
  track_t*t=&trk[4];host_preset(t,ENGI_SYNTH,0);t->p[P_SLEN]=4;t->p[P_VOICE]=mode;
  for(unsigned j=0;j<4;j++)t->step[j]=(step_t){.time=ST_REST};
  t->step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};t->step[1].time=t->step[2].time=ST_TIE;
  t->seq_idx=0;seq_fire(t,0,div_samples(2),0);
  t->v[0].stage=2;uint32_t age=t->v[0].age;t->seq_idx=1;
  seq_fire(t,1,div_samples(2),0);ok&=t->v[0].age==age&&t->v[0].stage==2;
  t->seq_idx=0;seq_fire(t,0,div_samples(2),0);t->v[0].stage=2;age=t->v[0].age;
  gn.value[GN_RHYTHM][0]=100;gn.value[GN_RHYTHM][1]=rotated;t->seq_idx=1;seq_fire(t,1,div_samples(2),0);
  ok&=(gv.cell[4][1].fx&GF_DENSITY)&&t->v[0].age>age&&t->v[0].stage==1;
 }
 return ok;
}
static int density_on_switched_drum_pattern(void){
 int ok=1;
 for(unsigned empty_note=0;empty_note<2;empty_note++){
  fresh_graph();gn.cue=GN_MAIN;gn.targets=1u<<4;
  track_t*t=&trk[4];host_preset(t,ENGI_DRUM,0);t->p[P_SLEN]=4;
  for(unsigned j=0;j<4;j++)t->step[j]=(step_t){.time=ST_REST};
  grid_hit(t,0,3,1);t->step[0].vel=80;
  if(empty_note)t->step[1]=(step_t){.time=ST_NOTE};
  step_t source=t->step[0],gap=t->step[1];
  host_preset(t,ENGI_FMINI,0);
  uint32_t period=div_samples(2);t->seq_idx=0;t->seq_pos=0;
  seq_fire(t,0,period,0);unsigned hits=t->hits;
  seq_tick(t,period);ok&=t->hits==hits&&!(gv.cell[4][1].flags&GV_TRIGGER);
  gn.value[GN_RHYTHM][0]=-100;seq_fire(t,0,period,0);
  ok&=t->hits==hits&&(gv.cell[4][0].flags&(GV_SOURCE|GV_TRIGGER))==GV_SOURCE;
  gn.value[GN_RHYTHM][0]=100;t->seq_idx=0;t->seq_pos=0;
  seq_fire(t,0,period,0);hits=t->hits;
  seq_tick(t,period);
  ok&=t->seq_idx==1&&t->hits>hits&&(gv.cell[4][1].fx&GF_DENSITY);
  ok&=t->seq_n&&t->seq_notes[0]==DRUM_LANE_NOTE[3];
  ok&=!memcmp(&source,&t->step[0],sizeof source)&&!memcmp(&gap,&t->step[1],sizeof gap);
 }
 return ok;
}
static int switched_drum_rhythm_dynamics(void){
 int ok=1;
 for(unsigned k=0;k<NTRK;k++){
  fresh_graph();gn.cue=GN_MAIN;gn.targets=(uint8_t)(1u<<k);gn.drums=(uint8_t)k;gn.protect=1;
  track_t*t=&trk[k];host_preset(t,ENGI_DRUM,0);t->p[P_SLEN]=4;
  for(unsigned j=0;j<4;j++)t->step[j]=(step_t){.time=ST_REST};
  t->step[0]=(step_t){.time=ST_NOTE,.hit=1,.vel=80};step_t source=t->step[0];
  host_preset(t,ENGI_FMINI,0);t->p[P_QUANT]=QN_OFF;t->p[P_SGATE]=64;
  uint32_t period=div_samples(2);
  gn.value[GN_RHYTHM][1]=1;seq_fire(t,3,period,0);
  ok&=t->seq_n==1&&t->seq_notes[0]==36&&(gv.cell[k][3].fx&GF_ROTATE);
  gn.value[GN_RHYTHM][1]=0;gn.value[GN_RHYTHM][2]=100;gn.overlay[0].active=1;
  seq_fire(t,0,period,0);
  ok&=t->rat_left>0&&(gv.cell[k][0].fx&GF_REPEAT);
  unsigned hits=t->hits;t->rat_pos=step_samples(t,period,0);seq_ratchet(t,period);
  ok&=t->hits>hits;
  gn.overlay[0].active=0;gn.value[GN_RHYTHM][2]=0;gn.value[GN_DYNAMICS][0]=100;gn.value[GN_DYNAMICS][1]=-100;
  seq_fire(t,0,period,0);
  ok&=gn.event[k].vel==127&&t->seq_off==period/128u&&
      (gv.cell[k][0].fx&(GF_ACCENT|GF_GATE))==(GF_ACCENT|GF_GATE);
  gn.value[GN_DYNAMICS][0]=0;gn.value[GN_DYNAMICS][2]=100;
  seq_fire(t,0,period,0);
  ok&=gn.event[k].vel==source.vel&&!memcmp(&source,&t->step[0],sizeof source);
 }
 fresh_graph();gn.cue=GN_MAIN;gn.drums=4;gn.overlay[0].active=1;
 track_t*t=&trk[4];host_preset(t,ENGI_DRUM,0);t->p[P_SLEN]=4;
 t->step[0]=(step_t){.time=ST_NOTE,.hit=1u|(1u<<3),.vel=80};step_set_ratchet(&t->step[0],2);
 uint32_t period=div_samples(2);seq_fire(t,0,period,0);
 t->rat_pos=step_samples(t,period,0);seq_ratchet(t,period);
 ok&=t->seq_n==1&&t->seq_notes[0]==42;
 return ok;
}
static int track_five_effects(void){
 int bad=0;
 for(unsigned engine=0;engine<NENGINES;engine++){
  if(!eng_ok(engine)||!eng_allowed(4,engine))continue;
  fresh_graph();gn.cue=GN_MAIN;
  tap_key(GN_BLACK[4]);
  track_t*t=&trk[4];host_preset(t,engine,0);
  int kit=drum_engine(engine);
  t->p[P_SLEN]=16;t->p[P_QUANT]=QN_OFF;t->p[P_SGATE]=64;
  uint32_t period=div_samples(2);
  t->step[0]=kit?(step_t){.time=ST_NOTE,.hit=4,.vel=80}:(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
  t->step[1]=(step_t){.time=ST_REST};
  t->step[2]=t->step[0];
  step_t source=t->step[0];
  char label[100];

  turn(EN_K2,1);
  seq_fire(t,15,period,0);
  int rhythm=(gv.cell[4][15].flags&GV_TRIGGER)!=0;
  turn(EN_K2,-1);turn(EN_K3,100);turn(EN_K4,8);
  seq_fire(t,0,period,0);
  rhythm&=t->rat_left>0;
  t->nud=0;t->seq_idx=0;
  for(unsigned pass=1;pass<=16&&!t->nud;pass++){
   gn.pass[4]=pass;seq_enter(t,period,16);
  }
  rhythm&=(t->nud&NUD_LATE)!=0;
  snprintf(label,sizeof label,"T5 %s: rhythm",ENGINES[engine]->name);
  bad+=check(label,rhythm);
  if(!rhythm)printf("  Rotate, Repeat or Timing failed\n");

  gen_clear_effects();tap_key(GN_WHITE[5]);
  turn(EN_K3,100);
  seq_fire(t,0,period,0);
  int melody=kit?gn.event[4].hit==source.hit:t->seq_n&&t->seq_notes[0]==72;
  turn(EN_K3,-100);turn(EN_K2,100);turn(EN_K4,100);
  t->step[2].note[0]=64;
  seq_fire(t,1,period,0);
  melody&=kit?!(gv.cell[4][1].flags&GV_TRIGGER):t->seq_n&&t->seq_notes[0]==62;
  turn(EN_K2,-100);
  seq_fire(t,1,period,0);
  melody&=kit?!(gv.cell[4][1].flags&GV_TRIGGER):t->seq_n&&t->seq_notes[0]==60;
  snprintf(label,sizeof label,"T5 %s: Melody",ENGINES[engine]->name);
  bad+=check(label,melody);
  if(!melody)printf("  Passing, Echo or Octaves failed\n");

  gen_clear_effects();tap_key(GN_WHITE[6]);
  turn(EN_K1,100);turn(EN_K2,-100);
  seq_fire(t,0,period,0);
  int dynamics=gn.event[4].vel==127&&gen_gate(t,t->p[P_SGATE])==1&&t->seq_off==period/128u;
  turn(EN_K1,-100);turn(EN_K3,100);
  int32_t audio[CTL];
  for(unsigned i=0;i<CTL;i++)audio[i]=8192;
  gen_drive_reference(4,audio,CTL);gen_drive_audio(4,audio,CTL,0);
  seq_fire(t,0,period,0);
  int driven=audio[CTL-1]!=8192&&gn.event[4].vel==80;
  gn.step=16;t->p[P_FCUT]=127;t->p[P_FTYPE]=0;
  turn(EN_K4,100);gen_on();
  dynamics&=driven&&t->p[P_FCUT]==24&&t->p[P_FTYPE]==1;
  gen_off();
  dynamics&=t->p[P_FCUT]==127&&t->p[P_FTYPE]==0;
  snprintf(label,sizeof label,"T5 %s: dynamics",ENGINES[engine]->name);
  bad+=check(label,dynamics);
  if(!dynamics)printf("  Accent, Gate, Drive or Filter failed\n");

  gen_clear_effects();tap_key(GN_WHITE[7]);
  t->p[P_DLY]=t->p[P_REV]=t->p[P_PAN]=0;song.g[G_DFDBK]=0;
  for(unsigned col=0;col<4;col++)turn(EN_K1+col,100);
  int space=1,pan=0;
  for(unsigned pass=1;pass<=16;pass++){
   gn.pass[4]=pass;gen_on();
   space&=t->p[P_DLY]==127&&t->p[P_REV]==127&&song.g[G_DFDBK]==60;
   pan|=t->p[P_PAN]!=0;
   gen_off();
  }
  space&=pan&&t->p[P_DLY]==0&&t->p[P_REV]==0&&t->p[P_PAN]==0&&song.g[G_DFDBK]==0;
  space&=!memcmp(&source,&t->step[0],sizeof source);
  snprintf(label,sizeof label,"T5 %s: space",ENGINES[engine]->name);
  bad+=check(label,space);
  if(!space)printf("  Throw, Bus FB, Reverb or Stereo failed\n");
 }
 return bad;
}
static int ornament_indicators(void){
 fresh_graph();gn.cue=GN_MAIN;gn.targets=1;gn.page=GN_MELODY;
 track_t*t=&trk[0];host_preset(t,ENGI_SYNTH,0);
 t->p[P_SLEN]=16;t->p[P_SCALE]=1;t->p[P_ROOT]=0;t->p[P_QUANT]=QN_OFF;
 t->step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60}};
 t->step[1]=t->step[2]=t->step[3]=(step_t){.time=ST_REST};
 t->step[4]=(step_t){.time=ST_NOTE,.n=1,.note={64}};
 gn.value[GN_MELODY][1]=100;
 seq_fire(t,1,div_samples(2),0);
 int x=gen_step_center(1),pixel=(gen_detail_y(0)+8)*240+x;
 gen_screen_t view;gen_snapshot(&view);
 cv_begin(240,3*GEN_LANE_H,T_BG);gen_lanes(&view,GEN_LANE_Y);cv_blit(0,GEN_LANE_Y);
 int passing=t->seq_notes[0]==62&&host_screen[pixel]==swap16(UI_EFFECT_KNOBS[1]);
 int indicators=host_screen[(gen_detail_y(0)+16)*240+44]==swap16(UI_EFFECT_KNOBS[1])&&host_screen[(gen_detail_y(1)+16)*240+44]==swap16(T_BG);
 gn.value[GN_MELODY][1]=0;gn.value[GN_MELODY][3]=100;
 seq_fire(t,1,div_samples(2),0);
 gen_snapshot(&view);cv_begin(240,3*GEN_LANE_H,T_BG);gen_lanes(&view,GEN_LANE_Y);cv_blit(0,GEN_LANE_Y);
 int echo=t->seq_notes[0]==60&&host_screen[pixel]==swap16(UI_EFFECT_KNOBS[3]);
 t->step[1]=(step_t){.time=ST_NOTE,.n=1,.note={72}};
 t->step[4]=(step_t){.time=ST_NOTE,.n=1,.note={60}};
 t->step[5]=t->step[6]=t->step[7]=(step_t){.time=ST_REST};
 t->step[8]=(step_t){.time=ST_NOTE,.n=1,.note={64}};
 gn.value[GN_RHYTHM][1]=4;gn.value[GN_MELODY][1]=100;gn.value[GN_MELODY][3]=0;
 seq_fire(t,1,div_samples(2),0);
 gen_snapshot(&view);cv_begin(240,3*GEN_LANE_H,T_BG);gen_lanes(&view,GEN_LANE_Y);cv_blit(0,GEN_LANE_Y);
 int rotated=t->seq_notes[0]==62&&(gv.cell[0][1].flags&GV_SOURCE)&&host_screen[pixel]==swap16(UI_EFFECT_KNOBS[1]);
 return passing&&indicators&&echo&&rotated;
}
static int phrase_end_indicators(void){
 fresh_graph();gn.cue=GN_MAIN;gn.targets=1;gn.page=GN_MELODY;
 track_t*t=&trk[0];host_preset(t,ENGI_SYNTH,0);
 t->p[P_SLEN]=16;t->p[P_SCALE]=1;t->p[P_ROOT]=0;t->p[P_QUANT]=QN_OFF;
 for(unsigned j=0;j<16;j++)t->step[j]=(step_t){.time=ST_REST};
 t->step[10]=(step_t){.time=ST_NOTE,.n=1,.note={62},.vel=90};
 gn.value[GN_MELODY][0]=100;
 seq_fire(t,10,div_samples(2),0);
 gen_screen_t view;gen_snapshot(&view);
 int x=gen_step_center(10);
 cv_begin(240,3*GEN_LANE_H,T_BG);gen_lanes(&view,GEN_LANE_Y);cv_blit(0,GEN_LANE_Y);
 int ok=(gv.cell[0][10].pitch&127u)==60&&(gv.cell[0][10].pitch&128u)&&
  (view.down[0]&(1u<<10))&&host_screen[(gen_detail_y(0)+8)*240+x]==swap16(T_TEXT)&&
  host_screen[(gen_detail_y(0)+8)*240+x-2]==swap16(UI_EFFECT_KNOBS[0])&&t->step[10].note[0]==62;
 gn.value[GN_MELODY][2]=100;seq_fire(t,10,div_samples(2),0);gen_snapshot(&view);
 ok&=(gv.cell[0][10].pitch&127u)==72&&(gv.cell[0][10].pitch&128u)&&(view.up[0]&(1u<<10));
 gn.value[GN_MELODY][2]=0;t->step[10].note[0]=60;
 seq_fire(t,10,div_samples(2),0);
 ok&=!(gv.cell[0][10].pitch&128u);
 t->step[10].note[0]=62;t->step[10].probability=101;
 seq_fire(t,10,div_samples(2),0);
 ok&=!(gv.cell[0][10].flags&GV_TRIGGER)&&!(gv.cell[0][10].pitch&128u);
 t->step[10].probability=0;gn.value[GN_RHYTHM][1]=5;
 seq_fire(t,5,div_samples(2),0);gen_snapshot(&view);
 x=gen_step_center(5);cv_begin(240,3*GEN_LANE_H,T_BG);gen_lanes(&view,GEN_LANE_Y);cv_blit(0,GEN_LANE_Y);
 ok&=(gv.cell[0][5].flags&GV_TRIGGER)&&!(gv.cell[0][5].flags&GV_SOURCE)&&
  (gv.cell[0][5].pitch&128u)&&host_screen[(gen_detail_y(0)+8)*240+x]==swap16(T_TEXT)&&
  host_screen[(gen_detail_y(0)+7)*240+x-4]==swap16(UI_EFFECT_KNOBS[0]);
 return ok;
}
static int note_effect_markers(void){
 fresh_graph();gn.cue=GN_MAIN;gn.targets=1;gn.interval=1;
 track_t*t=&trk[0];host_preset(t,ENGI_SYNTH,0);
 t->p[P_SLEN]=16;t->p[P_SCALE]=1;t->p[P_ROOT]=0;t->p[P_QUANT]=QN_OFF;t->p[P_SGATE]=64;
 for(unsigned j=0;j<16;j++)t->step[j]=(step_t){.time=ST_REST};
 t->step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
 t->step[2]=(step_t){.time=ST_NOTE,.n=1,.note={64},.vel=80};
 t->step[10]=(step_t){.time=ST_NOTE,.n=1,.note={62},.vel=80};
 uint32_t period=div_samples(2);int ok=1;
 gn.value[GN_RHYTHM][0]=100;seq_fire(t,1,period,0);
 ok&=(gv.cell[0][1].fx&GF_DENSITY)!=0;
 gn.value[GN_RHYTHM][0]=-100;seq_fire(t,2,period,0);
 ok&=(gv.cell[0][2].fx&GF_DENSITY)&&!(gv.cell[0][2].flags&GV_TRIGGER);
 gen_clear_effects();gn.value[GN_RHYTHM][1]=2;seq_fire(t,0,period,0);
 ok&=(gv.cell[0][0].fx&GF_ROTATE)!=0;
 seq_fire(t,3,period,0);ok&=!(gv.cell[0][3].fx&GF_ROTATE);
 seq_fire(t,2,period,0);ok&=(gv.cell[0][2].fx&GF_ROTATE)!=0;
 seq_fire(t,14,period,0);ok&=(gv.cell[0][14].fx&GF_ROTATE)!=0;
 step_t saved=t->step[2];t->step[2]=t->step[0];seq_fire(t,0,period,0);
 ok&=!(gv.cell[0][0].fx&GF_ROTATE);t->step[2]=saved;
 gen_clear_effects();gn.value[GN_RHYTHM][2]=100;seq_fire(t,0,period,0);
 ok&=(gv.cell[0][0].fx&GF_REPEAT)!=0;
 gen_clear_effects();gn.value[GN_RHYTHM][3]=8;
 unsigned timing=0;for(unsigned pass=1;pass<=32&&!timing;pass++){
  gn.pass[0]=pass;seq_fire(t,0,period,0);timing=gv.cell[0][0].fx&GF_TIMING;
 }ok&=timing!=0;
 gen_clear_effects();gn.value[GN_MELODY][0]=100;gn.value[GN_MELODY][2]=100;
 seq_fire(t,10,period,0);ok&=(gv.cell[0][10].fx&(GF_PHRASE|GF_OCTAVE))==(GF_PHRASE|GF_OCTAVE);
 gen_clear_effects();gn.value[GN_MELODY][1]=100;seq_fire(t,1,period,0);
 ok&=(gv.cell[0][1].fx&GF_PASSING)!=0;
 gn.value[GN_MELODY][1]=0;gn.value[GN_MELODY][3]=100;seq_fire(t,1,period,0);
 ok&=(gv.cell[0][1].fx&GF_ECHO)!=0;
 gen_clear_effects();gn.value[GN_DYNAMICS][0]=100;gn.value[GN_DYNAMICS][1]=-100;
 gn.value[GN_DYNAMICS][2]=100;gn.value[GN_DYNAMICS][3]=100;
 unsigned dynamics=0;for(unsigned pass=1;pass<=64;pass++){
  gn.pass[0]=pass;seq_fire(t,0,period,0);dynamics=gv.cell[0][0].fx;
  if((dynamics&0xb00u)==0xb00u)break;
 }ok&=(dynamics&0xb00u)==0xb00u;
 gn.page=GN_DYNAMICS;gen_screen_t view;gen_snapshot(&view);
 cv_begin(240,3*GEN_LANE_H,T_BG);gen_lanes(&view,GEN_LANE_Y);cv_blit(0,GEN_LANE_Y);
 int x=gen_step_center(0)-3;
 for(unsigned knob=0;knob<4;knob++)if(knob!=2)ok&=host_screen[(gen_detail_y(0)+16)*240+x+2*knob]==swap16(UI_EFFECT_KNOBS[knob]);
 ok&=host_screen[(gen_detail_y(0)+16)*240+50]==swap16(UI_EFFECT_KNOBS[2]);
 t->step[0].flags=SF_ACCENT;seq_fire(t,0,period,0);
 ok&=!(gv.cell[0][0].fx&GF_ACCENT);
 t->step[0].flags=0;t->step[1].time=ST_TIE;seq_fire(t,0,period,0);
 ok&=t->seq_hold&&!(gv.cell[0][0].fx&GF_GATE);
 t->step[1].time=ST_REST;t->step[0].probability=101;seq_fire(t,0,period,0);
 ok&=!(gv.cell[0][0].flags&GV_TRIGGER)&&!(gv.cell[0][0].fx&0xfffcu);
 t->step[0].probability=0;
 gen_clear_effects();for(unsigned j=0;j<4;j++)gn.value[GN_SPACE][j]=100;
 seq_fire(t,0,period,0);ok&=(gv.cell[0][0].fx&0xf000u)==0xf000u;
 host_preset(&trk[1],ENGI_SYNTH,0);trk[1].p[P_SLEN]=16;
 trk[1].step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
 seq_fire(&trk[1],0,period,0);
 ok&=(gv.cell[1][0].fx&0xf000u)==GF_FEEDBACK;
 gen_clear_effects();gn.targets=1u<<5;gn.drums=5;gn.protect=1;
 track_t*d=&trk[5];host_preset(d,ENGI_DRUM,0);d->p[P_SLEN]=16;
 d->step[0]=(step_t){.time=ST_NOTE,.hit=3,.vel=80};
 gn.value[GN_DYNAMICS][0]=gn.value[GN_DYNAMICS][2]=100;gn.value[GN_RHYTHM][2]=100;
 seq_fire(d,0,period,0);ok&=!(gv.cell[5][0].fx&(GF_ACCENT|GF_REPEAT));
 memset(&view,0,sizeof view);view.v.cell[0][0].flags=GV_VALID|GV_TRIGGER|GV_SOURCE;
 x=gen_step_center(0)-3;
 for(unsigned page=0;page<4;page++){
  view.g.page=page;cv_begin(240,20,T_BG);gen_trace(&view,0,3);cv_blit(0,0);
  uint16_t unmarked[4];for(unsigned knob=0;knob<4;knob++)unmarked[knob]=host_screen[18*240+x+2*knob];
  for(unsigned effect=0;effect<4;effect++){
   view.v.cell[0][0].fx=1u<<(page*4+effect);
   cv_begin(240,20,T_BG);gen_trace(&view,0,3);cv_blit(0,0);
   for(unsigned knob=0;knob<4;knob++)ok&=host_screen[18*240+x+2*knob]==
    (knob==effect?swap16(UI_EFFECT_KNOBS[knob]):unmarked[knob]);
  }
  view.v.cell[0][0].fx=0;
 }
 return ok;
}
static int effect_bank_indicators(void){
 fresh_graph();gn.cue=GN_MAIN;gn.targets=3;
 trk[0].engine=ENGI_SYNTH;trk[1].engine=ENGI_DRUM;trk[2].engine=ENGI_SYNTH;
 int ok=1;
 for(unsigned page=GN_RHYTHM;page<=GN_SPACE;page++){
  gn.page=page;
  for(unsigned knob=0;knob<4;knob++)gn.value[page][knob]=1;
  gen_screen_t view;gen_snapshot(&view);
  cv_begin(240,3*GEN_LANE_H,T_BG);gen_lanes(&view,GEN_LANE_Y);cv_blit(0,GEN_LANE_Y);
  for(unsigned k=0;k<3;k++)for(unsigned knob=0;knob<4;knob++){
   int expected=k==0||(k==1&&page!=GN_MELODY)||(page==GN_SPACE&&knob==1);
   unsigned pixel=(gen_detail_y(k)+16)*240+38+knob*6;
   ok&=host_screen[pixel]==swap16(expected?UI_EFFECT_KNOBS[knob]:T_BG);
  }
 }
 return ok;
}
int main(int argc,char**argv){
 int bad=0;
 bad+=check("GRAPH: Density adds and removes sequencer triggers on T5 across supported engines",density_on_track_five());
 bad+=check("GRAPH: Density additions on T5 trigger despite source ties, chance or conditions",density_generated_notes_trigger());
 bad+=check("GRAPH: Density re-articulates held mono and legato notes on ties",density_rearticulates_tie());
 bad+=check("GRAPH: FMINI on T5 adds notes from a former drum-lane pattern",density_on_switched_drum_pattern());
 bad+=check("GRAPH: Rhythm and Dynamics apply to retained lanes on all melodic tracks despite drum protection",switched_drum_rhythm_dynamics());
 bad+=check("GRAPH: passing crosses a longer gap and Passing/Echo use their own colours",ornament_indicators());
 bad+=check("GRAPH: Phrase End marks changed triggered notes, including rotated notes",phrase_end_indicators());
 bad+=check("GRAPH: every effect has a per-step bank marker, including shared feedback",note_effect_markers());
 bad+=check("GRAPH: every effect bank indicates selected tracks and shared feedback",effect_bank_indicators());
 bad+=track_five_effects();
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
 bad+=check("GRAPH: passed trigger records pitch and repeats",(gv.cell[0][0].flags&(GV_TRIGGER|GV_REPEAT))==(GV_TRIGGER|GV_REPEAT)&&gv.cell[0][0].pitch==80&&gn.event[0].vel==90);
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
 int panels=T_BG==0&&T_SURF==0x0841;
 const unsigned panel_y[]={GEN_LANE_Y,GEN_GRAPH_SPLIT-3,GEN_GRAPH_SPLIT,GEN_LANES_END-3,GEN_HEADING_Y};
 for(unsigned i=0;i<NELEM(panel_y);i++)
  panels&=host_screen[panel_y[i]*240+3]==swap16(T_SURF);
 bad+=check("GRAPH: the track panel and effects heading use the shared surface",panels);
 int padding=1;
 for(unsigned y=GEN_HEADING_Y;y<GEN_HEADING_Y+2;y++)
  for(unsigned x=2;x<238;x++)padding&=host_screen[y*240+x]==swap16(T_SURF);
 bad+=check("GRAPH: two clear panel rows above the effects title",padding);
 int dividers=1;
 for(unsigned k=0;k<NTRK-1;k++){
  unsigned y=GEN_LANE_Y+(k+1)*GEN_LANE_H-2;
  for(unsigned x=2;x<238;x++)for(unsigned j=0;j<2;j++)dividers&=host_screen[(y+j)*240+x]==swap16(T_BG);
  dividers&=host_screen[(y-1)*240+3]==swap16(T_SURF)&&host_screen[(y+2)*240+3]==swap16(T_SURF);
 }
 bad+=check("GRAPH: two black pixels separate each track panel",dividers);
 int progress=T_RAISE!=T_SURF,cells=1;
 for(unsigned y=19;y<25;y++)progress&=host_screen[y*240+234]==swap16(T_RAISE);
 for(unsigned c=0;c<4;c++){
  int x=CARD_X(c);
  cells&=host_screen[(GEN_KNOBS_Y+22)*240+x]==swap16(T_TEXT);
  cells&=host_screen[(GEN_KNOBS_Y+22)*240+x+55]==swap16(T_RAISE);
  cells&=host_screen[(GEN_KNOBS_Y+22)*240+x+56]==swap16(T_BG);
 }
 bad+=check("GRAPH: all four knob cells share ARP's height, width and focus edge",progress&&cells);
 ui.hot_col=2;ui.hot_t=2;ui.force=1;gen_draw();
 unsigned rail=(GEN_KNOBS_Y+22)*240+CARD_X(2)+55;
 int knob_focus=host_screen[rail]==swap16(UI_EFFECT_KNOBS[2]);
 gen_draw();
 knob_focus&=host_screen[rail]==swap16(T_RAISE);
 bad+=check("GRAPH: the turned knob gets the ARP colour edge and it clears on expiry",knob_focus);
 bad+=check("GRAPH: track level bars are centred and mute labels use the control grey",level_bar_backgrounds());
 int shaded=1;for(unsigned k=0;k<NTRK;k++){
  unsigned y=GEN_LANE_Y+k*GEN_LANE_H+1,mid=host_screen[y*240+66],edge=host_screen[y*240+62],outside=host_screen[y*240+72];
  shaded&=(((mid>>8)|(mid<<8))&65535)==T_RAISE&&(((edge>>8)|(edge<<8))&65535)==T_SURF&&(((outside>>8)|(outside<<8))&65535)==T_SURF;
 }
 unsigned previousLuma=0;for(unsigned x=62;x<=66;x++){unsigned raw=host_screen[(GEN_LANE_Y+1)*240+x];unsigned luma=ux_luma(((raw>>8)|(raw<<8))&65535);shaded&=luma>=previousLuma;previousLuma=luma;}
 bad+=check("GRAPH: all six lanes share a beat column with smoothly faded edges",shaded);
 unsigned savedMeter=gn.meter,savedStep=gn.step;int aligned=1;
 for(unsigned m=0;m<4;m++)for(unsigned step=0;step<32;step++){
  gn.meter=(uint8_t)m;gn.step=step;ui.force=1;gen_draw();
  unsigned expected=66+11*(step%16),peakCount=0,peak=0;
  for(unsigned x=61;x<237;x++){
   for(unsigned y=25;y<GEN_HEADING_Y;y++)aligned&=host_screen[y*240+x]==swap16(T_BG);
   unsigned raw=host_screen[(GEN_LANE_Y+1)*240+x],colour=((raw>>8)|(raw<<8))&65535;
   if(colour==T_RAISE){peak=x;peakCount++;}
  }
  aligned&=peakCount==1&&peak==expected;
 }
 bad+=check("GRAPH: dots stay absent and the highlight aligns at every column, meter and page wrap",aligned);
 gn.meter=(uint8_t)savedMeter;gn.step=savedStep;ui.force=1;gen_draw();
 char repeat_value[24];
 gen_value(repeat_value,2,&gn);
 bad+=check("GRAPH: Repeat readout retains the twenty-percent probability",str_eq(repeat_value,"20"));
 unsigned colours=0;for(unsigned i=0;i<240*240;i++){unsigned raw=host_screen[i],rgb=((raw>>8)|(raw<<8))&65535;for(unsigned k=0;k<NTRK;k++)if(rgb==ux.trk[k])colours|=1u<<k;}
 bad+=check("GRAPH: all six Undertow track colours appear in the rendered screen",colours==63);
 project_capture(&b);bad+=check("GRAPH: all page renderers preserve projects, playback and random state",immutable&&!memcmp(&a,&b,sizeof a)&&rng_state==rngBefore);
 ui.force=1;host_irq_on_hook=dirty_during_snapshot;gen_draw();
 bad+=check("GRAPH: an update during snapshot release survives the draw",gn.pending==GN_DROP&&gn.dirty);
 gen_draw();bad+=check("GRAPH: preserved updates are consumed by the next draw",!gn.dirty);gn.pending=0;
 gn.page=GN_RHYTHM;gn.dirty=0;ui.force=0;fm1_ms=1000;gen_draw();unsigned rows=host_blit_rows;fm1_ms=1030;gen_draw();
 bad+=check("GRAPH: animated redraws are capped at 15 Hz",host_blit_rows==rows);fm1_ms=1067;gen_draw();bad+=check("GRAPH: all six enlarged lanes advance when the next frame is due",host_blit_rows==rows+GEN_HEADING_Y+GEN_LANES_H);
 rows=host_blit_rows;gv.dirty=1;fm1_ms=1084;gen_draw();int timely=host_blit_rows==rows&&gv.dirty;
 fm1_ms=1100;gen_draw();timely&=host_blit_rows==rows+GEN_LANES_H&&!gv.dirty;
 bad+=check("GRAPH: note activity refreshes at 33 ms without waiting for the 67 ms idle interval",timely);
 uint16_t incremental[GEN_LANES_H][GEN_STEP_WIDTH];
 for(unsigned y=0;y<GEN_LANES_H;y++)memcpy(incremental[y],host_screen+(GEN_LANE_Y+y)*240+GEN_STEP_X,sizeof incremental[y]);
 ui.force=1;gen_draw();int same_grid=1;
 for(unsigned y=0;y<GEN_LANES_H;y++)same_grid&=!memcmp(incremental[y],host_screen+(GEN_LANE_Y+y)*240+GEN_STEP_X,sizeof incremental[y]);
 bad+=check("GRAPH: note-only DMA region matches a forced complete redraw",same_grid);
 seq_stop();gen_draw();int cleared=1;for(unsigned k=0;k<NTRK;k++){unsigned y=GEN_LANE_Y+k*GEN_LANE_H+1;unsigned raw=host_screen[y*240+66];cleared&=(((raw>>8)|(raw<<8))&65535)==T_SURF;}
 bad+=check("GRAPH: stopping clears the beat-column shading",cleared);gn.dirty=0;ui.force=0;rows=host_blit_rows;fm1_ms+=1000;gen_draw();bad+=check("GRAPH: stopped unchanged screens remain idle",host_blit_rows==rows);
 if(argc>1){ui.force=1;gen_draw();picture(argv[1],"ready");gen_request(GN_INTRO);seq_start();gn.cue=GN_OUTRO;gn.step=100;gn.bar=6;gn.start=0;gn.page=GN_FORM;for(unsigned k=0;k<NTRK;k++)gn.gain[k]=gen_gain(k)*32768/127;ui.force=1;gen_draw();picture(argv[1],"outro");gn.cue=GN_TAIL;for(unsigned k=0;k<NTRK;k++)gn.gain[k]=0;ui.force=1;gen_draw();picture(argv[1],"tail");gn_ui.guide=1;ui.force=1;gen_draw();picture(argv[1],"guide");gn_ui.guide=2;ui.force=1;gen_draw();picture(argv[1],"guide-controls");}
 if(argc>1){gn_ui.guide=0;gen_restore();gn.running=1;gn.cue=GN_MAIN;gn.muted=9;gn.page=GN_RHYTHM;for(unsigned k=0;k<NTRK;k++)gn.gain[k]=((gn.muted>>k)&1u)?0:32768;ui.force=1;gen_draw();picture(argv[1],"muted");}
 if(argc>1){gn.pending=GN_OUTRO;ui.force=1;gen_draw();picture(argv[1],"pending");}
 if(argc>1){gn.pending=0;gen_request(GN_FILL);gen_request(GN_FILL);gen_request(GN_FILL);ui.force=1;gen_draw();picture(argv[1],"queued-fill");gen_request(GN_BREAK);gen_request(GN_BREAK);gen_request(GN_BREAK);gen_request(GN_BREAK);ui.force=1;gen_draw();picture(argv[1],"queued-break");}
 bad+=check("GRAPH: centred BPM leaves room for the longest status",120+text_w(&AF_S,"300")/2+2<=235-text_w(&AF_S,"LOCK 16B 7/8 FOLLOW"));
 bad+=check("GRAPH: persistent history remains below its 512-byte budget",sizeof gv+sizeof gn_ui<=512);
 gen_exit();printf("Generative graphics: %s\n",bad?"FAILED":"passed");return !!bad;
}
