/* SPDX-License-Identifier: GPL-3.0-only */
/* Main-loop renderer. Snapshot under a short IRQ guard; all drawing follows it. */
enum {
 GEN_HEADING_Y=27, GEN_KNOBS_Y=GEN_HEADING_Y+16,
 GEN_STEP_X=61, GEN_STEP_WIDTH=176, GEN_LANE_Y=GEN_KNOBS_Y+25, GEN_LANE_H=26,
 GEN_LANES_H=NTRK*GEN_LANE_H, GEN_LANES_END=GEN_LANE_Y+GEN_LANES_H,
 GEN_GRAPH_SPLIT=GEN_LANE_Y+2*GEN_LANE_H
};
static int gen_step_center(unsigned step){return GEN_STEP_X+(int)((2u*step+1u)*GEN_STEP_WIDTH/32u);}
typedef struct {
 gen_t g;__typeof__(gv) v;
 uint16_t source[NTRK],ties[NTRK],up[NTRK],down[NTRK];uint8_t original[NTRK][16],mute[NTRK],melodic[NTRK],focus,full;
} gen_screen_t;
static void gen_snapshot(gen_screen_t*s){
#if UNDERTOW_PROFILE
 uint32_t irq_at=OPT_TICKS();
#endif
 fm1_irq_off();memcpy(&s->g,&gn,sizeof gn);s->g.time_ms=gen_elapsed_ms(&s->g);memcpy(&s->v,&gv,sizeof gv);
 s->full=(uint8_t)(ui.force||gn.dirty);gn.dirty=0;ui.force=0;gv.dirty=0;gv.focus=song.sel;
 s->focus=song.sel;
 for(unsigned k=0;k<NTRK;k++){
  unsigned melodic=!drum_engine(trk[k].engine),len=(unsigned)trk[k].p[P_SLEN];s->mute[k]=(uint8_t)trk[k].p[P_MUTE];s->melodic[k]=(uint8_t)melodic;
  if(s->v.page[k]==255)s->v.page[k]=(uint8_t)(trk[k].seq_idx/16u);
  unsigned base=s->v.page[k]*16u;s->source[k]=s->ties[k]=s->up[k]=s->down[k]=0;
  for(unsigned j=0;j<16;j++){
   const step_t*r=base+j<len?&trk[k].step[base+j]:0;
   if(r&&r->time==ST_NOTE&&(r->n||r->hit))s->source[k]|=(uint16_t)(1u<<j);
   if(r&&r->time==ST_TIE)s->ties[k]|=(uint16_t)(1u<<j);
   s->original[k][j]=(uint8_t)(r&&melodic?(r->n?r->note[0]:r->hit?DRUM_LANE_NOTE[__builtin_ctz(r->hit)]:0):0);
  }
 }
#if UNDERTOW_PROFILE
 opt_record(3,OPT_TICKS()-irq_at);
#endif
 fm1_irq_on();
 for(unsigned k=0;k<NTRK;k++)for(unsigned j=0;j<16;j++){
   const gen_cell_t *cell=&s->v.cell[k][j];
   unsigned original=s->original[k][j];
   if(original&&(cell->flags&(GV_VALID|GV_TRIGGER|GV_ORNAMENT))==(GV_VALID|GV_TRIGGER)){
    unsigned pitch=cell->pitch&127u;
    if(pitch>original)s->up[k]|=(uint16_t)(1u<<j);
    if(pitch<original)s->down[k]|=(uint16_t)(1u<<j);
   }
 }
}
/* Nine-pixel notes on eleven-pixel centres leave two clear columns. */
static void gen_trace_at(const gen_screen_t*s,unsigned k,int y,int left){
 uint16_t c=ux.trk[k],dim=ux_mix(T_SURF,c,30);
 for(unsigned j=0;j<16;j++){
  int x=gen_step_center(j)-left,px=x-4;unsigned f=s->v.cell[k][j].flags;
  if(!(f&GV_VALID)&&((s->source[k]>>j)&1u))cv_frame(px,y+1,9,12,dim);
  if((s->ties[k]>>j)&1u)cv_rect(px,y+6,9,2,dim);
  if(!(f&GV_VALID))continue;
  if(f&GV_TRIGGER){
   if((f&(GV_SOURCE|GV_ORNAMENT))==GV_SOURCE){
    unsigned phrase=s->v.cell[k][j].pitch&128u;uint16_t marker=phrase?UI_EFFECT_KNOBS[0]:c;
    cv_rect(px,y+2,9,10,marker);cv_rect(px+1,y+1,7,12,marker);
    if(phrase)cv_rect(px+3,y+5,3,4,T_TEXT);
   }
   else {
    unsigned phrase=!(f&GV_ORNAMENT)&&(s->v.cell[k][j].pitch&128u);
    uint16_t marker=(f&GV_ORNAMENT)?UI_EFFECT_KNOBS[s->v.cell[k][j].pitch&128u?3:1]:phrase?UI_EFFECT_KNOBS[0]:c;
    cv_frame(px,y+1,9,12,marker);cv_rect(px+3,y+5,3,4,phrase?T_TEXT:marker);
   }
   if(((s->up[k]|s->down[k])>>j)&1u){
    int tip=y+(((s->up[k]>>j)&1u)?-3:-1),base=y+(((s->up[k]>>j)&1u)?-1:-3);
    cv_line(x-2,base,x,tip,T_TEXT);cv_line(x,tip,x+2,base,T_TEXT);cv_rect(x,y-3,1,3,T_TEXT);
   }
  }else if(f&GV_SOURCE){
   cv_frame(px,y+1,9,12,dim);cv_line(px,y+12,px+8,y+1,(f&GV_MISS)?T_MID:c);
  }
  if(f&GV_TIE)cv_rect(px,y+6,9,2,T_TEXT);
  if(f&GV_REPEAT){cv_rect(px,y+15,4,2,c);cv_rect(px+5,y+15,4,2,c);}
  if(f&GV_LATE)cv_rect(px+7,y+11,2,2,T_TEXT);
  if(s->g.page<GN_FORM){
   unsigned effects=(s->v.cell[k][j].fx>>(s->g.page*4))&15u;
   for(unsigned knob=0;knob<4;knob++)if((effects>>knob)&1u)
    cv_rect(px+1+(int)knob*2,y+15,1,2,UI_EFFECT_KNOBS[knob]);
  }
 }
}
static void gen_trace(const gen_screen_t*s,unsigned k,int y){gen_trace_at(s,k,y,0);}
/* A display-only feathered column, following the global performance step. */
static void gen_beat_column(const gen_screen_t*s,int offset){
 if(!s->g.running||s->g.cue==GN_TAIL)return;
 unsigned step=s->g.step%16u;
 step_highlight(gen_step_center(step),GEN_LANE_Y-offset,GEN_LANES_H,T_RAISE);
}
/* Centre the 16-pixel detail area above each two-pixel separator. */
static int gen_detail_y(unsigned k){
 return GEN_LANE_Y+(int)k*GEN_LANE_H+(GEN_LANE_H-2-16)/2;
}
static void gen_lane_dividers(int x,int width,int offset){
 for(unsigned k=1;k<=NTRK;k++)cv_rect(x,GEN_LANE_Y+(int)k*GEN_LANE_H-2-offset,width,2,T_BG);
}

static void gen_lanes(const gen_screen_t*s,int offset){
 unsigned page=s->g.page,armed=0;
 if(page<GN_FORM)for(unsigned knob=0;knob<4;knob++)
  if(s->g.value[page][knob])armed|=1u<<knob;
 for(unsigned k=0;k<NTRK;k++){
  int y=gen_detail_y(k)-offset;if(y<0||y>=(int)cv_h)continue;char b[4]={(char)('1'+k),' ',0,0};
  b[2]=k==s->g.drums?'D':k==s->g.lead[0]?'A':k==s->g.lead[1]?'B':'S';
  uint16_t c=ux.trk[k];
  b[1]=(s->g.targets>>k)&1u?'+':' ';
  if(k==s->focus)cv_frame(4,y-1,30,19,c);
  cv_text_in(4,y-2,30,&AF_M,b,c,T_SURF);cv_rect(36,y+2,24,12,T_RAISE);
  int level=s->g.running&&!s->mute[k]?(int)((s->g.gain[k]*24)>>15):0;
  cv_rect(36,y+2,level,12,c);gen_trace(s,k,y+1);
  unsigned indicators=page==GN_SPACE?armed&2u:0;
  if(b[1]=='+'&&(page!=GN_MELODY||s->melodic[k]))indicators=armed;
  for(unsigned knob=0;knob<4;knob++)if((indicators>>knob)&1u)
   cv_rect(37+knob*6,y+16,4,2,UI_EFFECT_KNOBS[knob]);
  if(s->mute[k]||((s->g.muted>>k)&1u)){cv_rect(41,y+2,14,12,T_RAISE);cv_text_in(36,y-2,24,&AF_M,"M",T_TEXT,T_RAISE);}
 }
}
static inline __attribute__((always_inline)) int gen_left(const gen_t*g){
 unsigned cue=g->cue;
 /* Form cues expire before the atomic UI snapshot; their remainder is 1..16. */
 if(cue>=GN_INTRO&&cue<=GN_OUTRO)return (int)(g->active_span-(g->bar-g->start));
 if(cue!=GN_MAIN)return 0;
 int a=g->overlay[0].active?(int)(g->overlay[0].end-g->bar):0;
 int b=g->overlay[1].active?(int)(g->overlay[1].end-g->bar):0;
 return a>b?a:b;
}

static void gen_time_text(char*b,uint32_t ms){
 unsigned sec=ms/1000;fmt_int(b,sec/60);unsigned n=str_len(b);
 b[n++]=':';b[n++]=(char)('0'+sec%60/10);b[n++]=(char)('0'+sec%10);b[n]=0;
}
#if UNDERTOW_PROFILE
#define gen_draw gen_draw_impl
#endif
static void gen_draw(void){
 uint32_t now=fm1_ms;
 if(ui.hot_t&&!--ui.hot_t)gn.dirty=1;
 if(!ui.force&&!gn.dirty&&((!gn.running&&!gn.armed)||gn_ui.guide||now-gn_ui.draw_at<(gv.dirty?33u:67u)))return;
 int fast=!ui.force&&!gn.dirty&&gv.dirty&&!gn_ui.guide&&now-gn_ui.full_at<67u;
 gen_screen_t s;gen_snapshot(&s);gn_ui.draw_at=now;
 if(fast){
  cv_begin(GEN_STEP_WIDTH,GEN_LANES_H,T_SURF);
  if(s.g.running&&s.g.cue!=GN_TAIL)step_highlight(gen_step_center(s.g.step%16u)-GEN_STEP_X,0,GEN_LANES_H,T_RAISE);
  for(unsigned k=0;k<NTRK;k++)gen_trace_at(&s,k,gen_detail_y(k)+1-GEN_LANE_Y,GEN_STEP_X);
  gen_lane_dividers(0,GEN_STEP_WIDTH,GEN_LANE_Y);
  cv_blit(GEN_STEP_X,GEN_LANE_Y);return;
 }
 gn_ui.full_at=now;
 if(gn_ui.guide){
  static const char*const map[2][8]={
   {"F3 INTRO G3 BUILD","A3 DROP B3 OUTRO","C4 RHYTHM D4 MELODY","E4 DYN F4 SPACE","G4 FILL A4 BREAK","B4 LOCK C5 FORM/ROLES","D5 LEADS E5 DRUM F5 ALL","G5 CLR BLACK1-6"},
   {"ALGO TRACK","PRESETS BROWSER","BLACK: TARGET","HOLD BLACK MUTE","FADE 1s","SEL BPM PLAY RUN","ARROWS: PITCH","Original        Added        Skipped"}};
  lcd_fill(0,112,240,16,T_BG);
  for(unsigned half=0;half<2;half++){
   cv_begin(240,112,T_BG);for(unsigned j=0;j<4;j++)cv_text(5,4+j*22,&AF_S,map[gn_ui.guide-1][half*4+j],T_TEXT);
   if(gn_ui.guide==2&&half){cv_rect(42,76,7,7,ux.trk[s.focus]);cv_frame(92,75,7,9,ux.trk[s.focus]);cv_rect(94,78,3,3,ux.trk[s.focus]);cv_frame(148,75,7,9,T_DIM);cv_line(148,83,154,75,ux.trk[s.focus]);}
   cv_text(5,94,&AF_S,"OCT GUIDE   PLAY START/STOP",T_MID);cv_blit(0,half?128:0);
  }return;
 }

 const gen_t*g=&s.g;char b[40];cv_begin(240,s.full?GEN_GRAPH_SPLIT:GEN_HEADING_Y,T_BG);
 cv_text(5,1,&AF_M,GN_CUE[g->cue],ux.trk[2]);
 if(g->cue==GN_TAIL)str_cpy(b,"TAIL",40);
 else if(!g->running)str_cpy(b,"PLAY / INTRO",40);
 else{memcpy(b,"BAR ",4);fmt_int(b+4,g->bar+1);}
 cv_text(110,3,&AF_S,b,T_TEXT);
 if(g->pending){memcpy(b,"NEXT ",5);str_cpy(b+5,GN_CUE[g->pending],35);cv_text(48,3,&AF_S,b,T_MID);}

 int left=gen_left(g);if(left){memcpy(b,"LEFT ",5);fmt_int(b+5,left);cv_text(158,3,&AF_S,b,ux.trk[2]);}
 gen_time_text(b,g->time_ms);cv_text_r(235,3,&AF_S,b,T_TEXT,T_BG);
 unsigned meter=GN_METER[g->meter],pos=g->step-g->start*meter,total=(g->cue>=GN_INTRO&&g->cue<=GN_FILL?g->active_span:1)*meter;
 cv_rect(5,19,230,6,T_RAISE);if(g->running&&g->cue!=GN_TAIL)cv_rect(5,19,(int)((pos%total)*230/total),6,ux.trk[1]);
 if(s.full){
  int heading=GEN_HEADING_Y;
  cv_rect(2,heading,236,GEN_KNOBS_Y-heading,T_SURF);
  const char *title=ui.hot_t?GN_LABEL[g->page][ui.hot_col]:GN_PAGE[g->page];
  cv_text_in(0,heading-2,240,&AF_M,title,ux.trk[2],T_SURF);
  for(unsigned i=0;i<2;i++)if(g->overlay[i].active||g->overlay[i].pending){
   b[0]=i?'B':'F';b[1]=g->overlay[i].pending?'>':':';fmt_int(b+2,g->overlay[i].pending?g->overlay[i].pending:g->overlay[i].end-g->bar);
   cv_text(i?195:5,heading-1,&AF_S,b,ux.trk[i]);
  }
  for(unsigned c=0;c<4;c++){
   const char *label=g->page==GN_RHYTHM&&c==1?"ROTATE":GN_LABEL[g->page][c];
   gen_value(b,c,g);
   if(g->page==GN_MELODY&&c==0){label="PHRASE END";str_cpy(b+str_len(b),"%",2);}
   knob_cell(CARD_X(c),GEN_KNOBS_Y,c,1,label,b,T_TEXT);
  }
 }else{
  /* Playback refreshes the transport and lanes without redrawing controls. */
  cv_blit(0,0);
  cv_begin(240,GEN_GRAPH_SPLIT-GEN_LANE_Y,T_BG);
 }
 for(unsigned part=0;part<2;part++){
  int offset=part?GEN_GRAPH_SPLIT:(s.full?0:GEN_LANE_Y);
  if(part)cv_begin(240,GEN_LANES_END-GEN_GRAPH_SPLIT,T_BG);
  cv_rect(2,GEN_LANE_Y-offset,236,GEN_LANES_H,T_SURF);cv_bg=T_SURF;
  gen_beat_column(&s,offset);gen_lanes(&s,offset);gen_lane_dividers(2,236,offset);
  cv_blit(0,offset);
 }
 if(!s.full)return;
 cv_begin(240,16,T_BG);
 memcpy(b,g->locked?"LOCK ":"VARY ",5);fmt_int(b+5,g->span);unsigned n=str_len(b);b[n++]='B';b[n++]=' ';
 memcpy(b+n,((const char*const[]){"4/4 ","3/4 ","6/8 ","7/8 "})[g->meter],4);n+=4;str_cpy(b+n,g->follow?"FOLLOW":"HOLD",40-n);int status_left=cv_text_r(235,-2,&AF_S,b,T_MID,T_BG);
 fmt_int(b,song.g[G_BPM]);str_cpy(b+str_len(b)," BPM",8);if(120+text_w(&AF_S,b)/2+2>status_left)fmt_int(b,song.g[G_BPM]);int bpm_left=120-text_w(&AF_S,b)/2;cv_text(bpm_left,-2,&AF_S,b,T_TEXT);
 b[0]='T';b[1]=(char)('1'+s.focus);b[2]=' ';sound_name(&trk[s.focus],b+3);cv_text_fit(5,-2,&AF_S,b,ux.trk[s.focus],T_BG,bpm_left-10);cv_blit(0,224);
}

#if UNDERTOW_PROFILE
#undef gen_draw
static void gen_draw(void){uint32_t at=OPT_TICKS();gen_draw_impl();opt_record(4,OPT_TICKS()-at);}
#endif
