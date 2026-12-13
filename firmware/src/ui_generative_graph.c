/* SPDX-License-Identifier: GPL-3.0-only */
/* Main-loop renderer. Snapshot under a short IRQ guard; all drawing follows it. */
enum { GEN_STEP_X=84, GEN_STEP_WIDTH=152 };
static int gen_step_center(unsigned step){return GEN_STEP_X+(int)((2u*step+1u)*GEN_STEP_WIDTH/32u);}
typedef struct {
 gen_t g;__typeof__(gv) v;
 uint16_t source[NTRK],ties[NTRK];uint8_t mute[NTRK],focus,full;
} gen_screen_t;
static void gen_snapshot(gen_screen_t*s){
 fm1_irq_off();memcpy(&s->g,&gn,sizeof gn);s->g.time_ms=gen_elapsed_ms(&s->g);memcpy(&s->v,&gv,sizeof gv);
 s->full=(uint8_t)(ui.force||gn.dirty);gn.dirty=0;ui.force=0;gv.dirty=0;gv.focus=song.sel;
 s->focus=song.sel;
 for(unsigned k=0;k<NTRK;k++){
  unsigned len=(unsigned)trk[k].p[P_SLEN];s->mute[k]=(uint8_t)trk[k].p[P_MUTE];
  if(s->v.page[k]==255)s->v.page[k]=(uint8_t)(trk[k].seq_idx/16u);
  unsigned base=s->v.page[k]*16u;s->source[k]=s->ties[k]=0;
  for(unsigned j=0;j<16;j++){
   const step_t*r=base+j<len?&trk[k].step[base+j]:0;
   if(r&&r->time==ST_NOTE&&(r->n||r->hit))s->source[k]|=(uint16_t)(1u<<j);
   if(r&&r->time==ST_TIE)s->ties[k]|=(uint16_t)(1u<<j);
  }
 }
 fm1_irq_on();
}
static void gen_trace(const gen_screen_t*s,unsigned k,int y){
 for(unsigned j=0;j<16;j++){
  int px=gen_step_center(j)-2;unsigned f=s->v.cell[k][j].flags;
  if((s->source[k]>>j)&1u)cv_rect(px,y+7,5,2,T_DIM);
  if((s->ties[k]>>j)&1u)cv_rect(px-1,y+8,7,1,T_DIM);
  if(f&GV_VALID){
   if(f&GV_TRIGGER){if(f&GV_SOURCE)cv_rect(px,y+2,5,4,ux.trk[k]);else cv_frame(px,y+1,5,5,ux.trk[4]);}
   else if(f&GV_SOURCE){if(f&GV_MISS)cv_rect(px,y+2,5,1,T_MID);else cv_line(px,y+1,px+4,y+5,ux.trk[0]);}
   if(f&GV_TIE)cv_rect(px-1,y+3,7,1,T_TEXT);
   if(f&GV_REPEAT)cv_rect(px+6,y+1,1,5,ux.trk[2]);
   if(f&GV_LATE)cv_rect(px+4,y+6,3,1,T_MID);
  }
 }
}
/* Dots and their column share the same width and edge-fade profile. */
static void gen_feathered_strip(int centre,int top,int height,uint16_t peak){
 for(int dx=-4;dx<=4;dx++){
  int strength=4-(dx<0?-dx:dx);
  cv_rect(centre+dx,top,1,height,ux_mix(T_BG,peak,strength*25));
 }
}
/* A display-only feathered column, following the active global beat dot. */
static void gen_beat_column(const gen_screen_t*s,int offset){
 if(!s->g.running||s->g.cue==GN_TAIL)return;
 unsigned step=(s->g.step%GN_METER[s->g.meter])/2u*2u;
 gen_feathered_strip(gen_step_center(step),32-offset,120,T_SURF);
}

static void gen_lanes(const gen_screen_t*s,int offset){
 for(unsigned k=0;k<NTRK;k++){
  int y=32+(int)k*20-offset;if(y<0||y>=(int)cv_h)continue;char b[8]={'T',(char)('1'+k),' ',0,0,0};
  b[3]=k==s->g.drums?'D':k==s->g.lead[0]?'A':k==s->g.lead[1]?'B':'S';
  uint16_t c=ux.trk[k];
  b[2]=(s->g.targets>>k)&1u?'+':' ';
  if(k==s->focus)cv_frame(2,y,36,17,c);
  cv_text(4,y-2,&AF_M,b,c);cv_rect(40,y+2,40,12,T_SURF);
  int level=s->g.running&&!s->mute[k]?(int)((s->g.gain[k]*40)>>15):0;
  cv_rect(40,y+2,level,12,c);gen_trace(s,k,y+3);
  if(s->mute[k]||((s->g.muted>>k)&1u)){cv_rect(53,y+2,14,12,T_BG);cv_text_in(40,y-2,40,&AF_M,"M",T_TEXT,T_BG);}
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
static void gen_draw(void){
 uint32_t now=fm1_ms;
 if(!ui.force&&!gn.dirty&&((!gn.running&&!gn.armed)||gn_ui.guide||now-gn_ui.draw_at<67u))return;
 gen_screen_t s;gen_snapshot(&s);gn_ui.draw_at=now;
 if(gn_ui.projects){
  cv_begin(240,40,T_BG);cv_text_in(0,4,240,&AF_M,"LOAD PROJECT",ux.trk[2],T_BG);cv_blit(0,0);
  cv_begin(240,128,T_BG);graph_slots();cv_blit(0,40);
  cv_begin(240,72,T_BG);cv_text(5,12,&AF_S,"SELECT: PROJECT",T_TEXT);cv_text(5,34,&AF_S,"OCT+ LOAD / OCT- BACK",T_MID);cv_blit(0,168);return;
 }
 if(gn_ui.guide){
  static const char*const map[2][8]={
   {"F3 INTRO G3 BUILD","A3 DROP B3 OUTRO","C4 RHYTHM D4 MELODY","E4 DYN F4 SPACE","G4 FILL A4 BREAK","B4 LOCK C5 CLR","D5 LEADS E5 DRUM F5 ALL","G5 FORM/ROLES BLACK1-6"},
   {"ALGO TRACK","PRESET SOUND","BLACK: TARGET","HOLD BLACK MUTE","FADE 1s","SEL BPM SAV LOAD","SELECTED FRAME","Original        Added        Skipped"}};
  lcd_fill(0,112,240,16,T_BG);
  for(unsigned half=0;half<2;half++){
   cv_begin(240,112,T_BG);for(unsigned j=0;j<4;j++)cv_text(5,4+j*22,&AF_S,map[gn_ui.guide-1][half*4+j],T_TEXT);
   if(gn_ui.guide==2&&half){cv_rect(42,76,5,4,ux.trk[s.focus]);cv_frame(92,75,5,5,ux.trk[4]);cv_line(148,75,152,79,ux.trk[0]);}
   cv_text(5,94,&AF_S,"OCT-/+ HELP; HOLD PLAY EXIT",T_MID);cv_blit(0,half?128:0);
  }return;
 }

 const gen_t*g=&s.g;char b[40];cv_begin(240,112,T_BG);
 cv_text(5,1,&AF_M,GN_CUE[g->cue],ux.trk[2]);
 if(g->cue==GN_TAIL)str_cpy(b,"TAIL",40);
 else if(!g->running)str_cpy(b,"PRESS INTRO",40);
 else{memcpy(b,"BAR ",4);fmt_int(b+4,g->bar+1);}
 cv_text(110,3,&AF_S,b,T_TEXT);
 if(g->pending){memcpy(b,"NEXT ",5);str_cpy(b+5,GN_CUE[g->pending],35);cv_text(48,3,&AF_S,b,T_MID);}

 int left=gen_left(g);if(left){memcpy(b,"LEFT ",5);fmt_int(b+5,left);cv_text(158,3,&AF_S,b,ux.trk[2]);}
 gen_time_text(b,g->time_ms);cv_text_r(235,3,&AF_S,b,T_TEXT,T_BG);
 unsigned meter=GN_METER[g->meter],pos=g->step-g->start*meter,total=(g->cue>=GN_INTRO&&g->cue<=GN_FILL?g->active_span:1)*meter;
 cv_rect(5,19,230,6,T_SURF);if(g->running&&g->cue!=GN_TAIL)cv_rect(5,19,(int)((pos%total)*230/total),6,ux.trk[1]);
 for(unsigned beat=0;beat<meter;beat+=2){int hot=(g->step%meter)/2==beat/2;gen_feathered_strip(gen_step_center(beat),hot?27:28,hot?4:2,T_MID);}
 gen_beat_column(&s,0);gen_lanes(&s,0);cv_blit(0,0);
 cv_begin(240,s.full?112:40,T_BG);gen_beat_column(&s,112);gen_lanes(&s,112);
 if(!s.full){cv_blit(0,112);return;}
 cv_text_in(0,38,240,&AF_M,GN_PAGE[g->page],ux.trk[2],T_BG);
 /* Both independent overlay counters remain visible with a queued form cue. */
 for(unsigned i=0;i<2;i++)if(g->overlay[i].active||g->overlay[i].pending){
  b[0]=i?'B':'F';b[1]=g->overlay[i].pending?'>':':';fmt_int(b+2,g->overlay[i].pending?g->overlay[i].pending:g->overlay[i].end-g->bar);
  cv_text(i?195:5,40,&AF_S,b,ux.trk[i]);
 }
 for(unsigned c=0;c<4;c++){
  int x=(c&1u)*120,y=56+(int)(c>>1)*28;gen_label(b,c,g);cv_text(x+5,y,&AF_S,b,ux.trk[c]);int value=gen_value(b,c,g);cv_text(x+5,y+10,&AF_M,b,T_TEXT);
  if(g->page<GN_FORM){int v=value,bipolar=gen_bipolar(g->page,c),max=GN_MAX[g->page][c];
   cv_rect(x+40,y+14,70,12,T_SURF);int zero=x+40+(bipolar?34:0),point=zero+v*(bipolar?34:68)/max;cv_rect(point<zero?point:zero,y+14,(point<zero?zero-point:point-zero)+2,12,ux.trk[c]);cv_rect(zero,y+14,1,12,T_DIM);
  }
 }
 cv_blit(0,112);
 cv_begin(240,16,T_BG);
 memcpy(b,g->locked?"LOCK ":"VARY ",5);fmt_int(b+5,g->span);unsigned n=str_len(b);b[n++]='B';b[n++]=' ';
 memcpy(b+n,((const char*const[]){"4/4 ","3/4 ","6/8 ","7/8 "})[g->meter],4);n+=4;str_cpy(b+n,g->follow?"FOLLOW":"HOLD",40-n);int status_left=cv_text_r(235,-2,&AF_S,b,T_MID,T_BG);
 fmt_int(b,song.g[G_BPM]);str_cpy(b+str_len(b)," BPM",8);if(120+text_w(&AF_S,b)/2+2>status_left)fmt_int(b,song.g[G_BPM]);int bpm_left=120-text_w(&AF_S,b)/2;cv_text(bpm_left,-2,&AF_S,b,T_TEXT);
 b[0]='T';b[1]=(char)('1'+s.focus);b[2]=' ';sound_name(&trk[s.focus],b+3);cv_text_fit(5,-2,&AF_S,b,ux.trk[s.focus],T_BG,bpm_left-10);cv_blit(0,224);
}
