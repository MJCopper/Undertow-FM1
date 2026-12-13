static void song_rewind(void);
/* SPDX-License-Identifier: GPL-3.0-only */
/* PLAY owns the gesture; all performance settings are session-only. */
static struct {uint32_t at,held_keys,draw_at,track_at[NTRK];uint8_t down,long_done,blocked,guide,intro_hint,was_ready,track_down,track_long,projects;} gn_ui;
static uint32_t gen_cue_key(uint32_t cue){
 return cue>=GN_INTRO&&cue<=GN_OUTRO?1u<<GN_WHITE[cue-GN_INTRO]:cue==GN_TAIL?1u<<6:0;
}
static uint32_t gen_active_bit(void){return gen_cue_key(gn.cue);}
static __attribute__((noinline,minsize)) uint32_t gen_leds(uint32_t *breath) {
 uint32_t bits=0x5ad5ad5u; /* fixed white-key map GN_WHITE; avoid rebuilding it each frame */
 if(!gn.running)bits&=~((1u<<2)|(1u<<4)|(1u<<6)|(1u<<14)|(1u<<16));
 for(uint32_t j=0;j<5;j++)if(gn.span==GN_SPAN[j])bits|=1u<<GN_BLACK[j+6];
 *breath=gn.pending?gen_cue_key(gn.pending):gn.cue==GN_READY?1u:0;
 for(unsigned i=0;i<2;i++)if(gn.overlay[i].pending)*breath|=1u<<(i?16:14);
 for(unsigned j=0;j<NTRK;j++)if(!((gn.muted>>j)&1u)&&!trk[j].p[P_MUTE]){if((gn.targets>>j)&1u)bits|=1u<<GN_BLACK[j];else *breath|=1u<<GN_BLACK[j];}
 return bits&~*breath;
}
static __attribute__((noinline,minsize)) void gen_length(unsigned span){
 gn.span=(uint8_t)span;for(unsigned i=0;i<2;i++)if(gn.overlay[i].pending>span)gn.overlay[i].pending=(uint8_t)span;
}
static __attribute__((noinline,minsize)) void gen_knob(uint32_t col,int32_t steps) {
 if(gn.page<GN_FORM) {
  int hi=GN_MAX[gn.page][col],lo=gen_bipolar(gn.page,col)?-hi:0;
  if(hi==100)steps=accel(EN_K1+col,steps,-100);
  gn.value[gn.page][col]=(int16_t)clamp(gn.value[gn.page][col]+steps,lo,hi);
 } else if(gn.page==GN_FORM) {
  if(col==0){uint32_t j=0;while(j<4&&GN_SPAN[j]<gn.span)j++;gen_length(GN_SPAN[clamp((int)j+steps,0,4)]);}
  if(col==1&&!gn.running)gn.meter=(uint8_t)clamp((int)gn.meter+steps,0,3);
  if(col==2){if(!gn.running)gn.follow=steps>0;}
  if(col==3)gn.interval=(uint8_t)clamp((int)gn.interval+steps,1,16);
 } else if(!gn.running) {
  if(col<2){uint8_t *v=&gn.lead[col];*v=(uint8_t)clamp((int)*v+steps,0,NTRK-1);}
  if(col==2)gn.drums=(uint8_t)clamp((int)gn.drums+steps,0,NTRK-1);
  if(col==3)gn.protect=steps>0;
 }
 gn.dirty=1;
}
static void gen_focus(int delta){
 track_select((uint32_t)clamp((int)song.sel+(delta>0?1:-1),0,NTRK-1));gn.dirty=1;
}
static __attribute__((noinline,minsize)) void gen_key(uint32_t key) {
 for(uint32_t j=0;j<11;j++)if(key==GN_BLACK[j]) {
  if(j<NTRK){gn.targets^=(uint8_t)(1u<<j);}else{gen_length(GN_SPAN[j-6]);}gn.dirty=1;return;
 }
 uint32_t j;for(j=0;j<16&&key!=GN_WHITE[j];j++) {}if(j==16)return;
 if(j<4) {
  if(!gn.running&&j==0) {
   gn_ui.intro_hint=0;gen_request(GN_INTRO);transport_req=1;
  } else gen_request(GN_INTRO+j);
 } else if(j<8)gn.page=(uint8_t)(j-4);
 else if(j==8)gen_request(GN_FILL);
 else if(j==9)gen_request(GN_BREAK);
 else if(j==10){gn.locked^=1;if(gn.locked)for(uint32_t k=0;k<NTRK;k++)gn.lock_epoch[k]=(gn.pass[k]?gn.pass[k]-1u:0u)/gn.interval;}
 else if(j==11)gen_clear_effects();
 else if(j==12)gn.targets=(uint8_t)((1u<<gn.lead[0])|(1u<<gn.lead[1]));
 else if(j==13){gn.targets=(uint8_t)(1u<<gn.drums);}
 else if(j==14)gn.targets=(1u<<NTRK)-1u;
 else if(j==15)gn.page=gn.page==GN_FORM?GN_ROLES:GN_FORM;
 gn.dirty=1;
}
/* Track taps choose variation targets; a 600 ms hold toggles a latched mute. */
static __attribute__((noinline,minsize)) void gen_track_keys(uint32_t now){
 for(unsigned k=0;k<NTRK;k++){
  unsigned bit=1u<<k,held=((fm1_in.notes&~gn_ui.held_keys)>>GN_BLACK[k])&1u;
  if(held&&!(gn_ui.track_down&bit)){gn_ui.track_down|=bit;gn_ui.track_at[k]=now;}
  if(gn_ui.track_down&bit){
   if(!(gn_ui.track_long&bit)){
    if(now-gn_ui.track_at[k]>=600u*1000u*FM1_TICKS_PER_US){gn_ui.track_long|=bit;gn.muted^=bit;gn.dirty=1;}
    else if(!held)gen_key(GN_BLACK[k]);
   }
   if(!held){gn_ui.track_down&=(uint8_t)~bit;gn_ui.track_long&=(uint8_t)~bit;}
  }
 }
}
static int gen_input(uint32_t pressed,uint32_t keys,uint32_t now) {
 uint32_t play=1u<<panel.btn[B_PLAY],buttons=fm1_in.buttons;
 if(BOARD_SMK37||ui.menu||ui.confirm||ui.uboot||name_on()||project_transfer_busy||practice_active()) {
  if(gn_ui.down||buttons&play)gn_ui.blocked=1;
  gn_ui.down=gn_ui.track_down=gn_ui.track_long=0;gn_ui.held_keys|=fm1_in.notes;return 0;
 }
 if(gn_ui.blocked){if(!(buttons&play))gn_ui.blocked=0;return 0;}
 if(!gn.on&&!gn_ui.down&&(pressed&play)) {
  if(buttons&~play || ui.lock || ui.ly)return 0;
  gn_ui.down=1;gn_ui.at=now;gn_ui.long_done=0;
  if(song.playing||seq_counting()){play_press();gn_ui.long_done=2;}
 }
 if(gn.on&&!gn_ui.down&&(pressed&play)) {
  gn_ui.down=1;gn_ui.at=now;gn_ui.track_down=gn_ui.track_long=0;gn_ui.held_keys|=fm1_in.notes;gn_ui.long_done=2;gn_ui.was_ready=gn.cue==GN_READY;transport_req=2;gn.dirty=1;
 }
 if(gn_ui.down) {
  /* now is TIMER4 ticks, matching ui_input's other hold gestures. */
  if((buttons&play)&&now-gn_ui.at>=600u*1000u*FM1_TICKS_PER_US&&gn_ui.long_done!=1) {
   transport_stop_now();
   if(gn.on) {
    for(uint32_t k=0;k<NTRK;k++){trk_all_off(&trk[k]);for(uint32_t v=0;v<NVOICE;v++)trk[k].v[v].active=0;memset(eng_part(&trk[k]),0,eng_size(&trk[k]));}
    gen_exit();
   } else {
    gen_enter();gn_ui.track_down=gn_ui.track_long=0;gn_ui.draw_at=0;gn_ui.projects=gn_ui.guide=gn_ui.intro_hint=0;gn_ui.held_keys=fm1_in.notes;
    ui.layer=ui.lock=ui.ly=0;ui.ly_t0=0;
    perf_latched=0;perf_kill=1;perf_k[0]=perf_k[1]=perf_k[2]=perf_k[3]=0;
    for(uint32_t k=0;k<NTRK;k++){midi_forget_track(k);trk_all_off(&trk[k]);arp_forget(&trk[k]);trk[k].nheld=trk[k].arp_phys=0;}
    for(uint32_t k=0;k<27;k++)kb_note[k]=KB_SILENT;
   }
   gn_ui.long_done=1;ui.force=1;
  }
  if(!(buttons&play)) {
   uint32_t action=gn_ui.long_done;gn_ui.down=0;
   if(!action)play_press();
   if(action==2&&gn.on&&gn_ui.was_ready){gn_ui.intro_hint=1;ui_message("PRESS INTRO");gn.dirty=1;}
   if(!gn.on){ui.force=1;return 1;}
  }
  enc_drop();return 1;
 }
 if(!gn.on)return 0;
 if(gn_ui.projects){
  int32_t d=panel_enc(EN_SELECT);if(!d)d=panel_enc(EN_K1);
  if(d){song.g[G_SLOT]=(int16_t)clamp(song.g[G_SLOT]+(d>0?1:-1),1,PROJECT_SLOTS);gn.dirty=1;}
  if(pressed&(1u<<panel.btn[B_OCTUP])){
   uint32_t slot=(uint32_t)song.g[G_SLOT]-1u;
   if(project_used(slot)){project_load(slot);if(!gn.on){gen_enter();gn_ui.projects=0;gn_ui.held_keys=fm1_in.notes;}ui.force=1;}
   else ui_message("EMPTY SLOT");
  }
  if(pressed&((1u<<panel.btn[B_OCTDN])|(1u<<panel.btn[B_SAVE]))){gn_ui.projects=0;gn_ui.held_keys=fm1_in.notes;ui.force=1;}
  enc_drop();return 1;
 }
 if(pressed&(1u<<panel.btn[B_SAVE])){gn_ui.projects=1;gn_ui.guide=0;gn_ui.track_down=gn_ui.track_long=0;gn_ui.held_keys=fm1_in.notes;ui.force=1;enc_drop();return 1;}
 int page=(pressed&(1u<<panel.btn[B_OCTUP]))?1:(pressed&(1u<<panel.btn[B_OCTDN]))?-1:0;
 if(page){gn_ui.guide=(uint8_t)((gn_ui.guide+3+page)%3);gn.dirty=1;}
 gn_ui.held_keys&=fm1_in.notes;keys&=~gn_ui.held_keys;
 /* Rewind uses its own IRQ guard; do it before publishing the INTRO request. */
 if((keys&1u)&&!gn.running&&gn.follow)song_rewind();
 fm1_irq_off();
 gen_track_keys(now);keys&=~0x252au;
 for(uint32_t k=0;k<27;k++)if((keys>>k)&1u)gen_key(k);
 for(uint32_t k=0;k<4;k++){int32_t d=panel_enc(EN_K1+k);if(d)gen_knob(k,d);}
 fm1_irq_on();
 int32_t inspect=panel_enc(EN_ALGO);if(inspect)gen_focus(inspect);
 int32_t tempo=panel_enc(EN_SELECT);if(tempo){song.g[G_BPM]=(int16_t)clamp(song.g[G_BPM]+accel(EN_SELECT,tempo,200),GP[G_BPM].min,GP[G_BPM].max);gn.dirty=1;}
 int32_t preset=panel_enc(EN_PRESET);if(preset){preset_step(preset);gn.dirty=1;}
 enc_drop();return 1;
}
static inline __attribute__((always_inline)) void gen_label(char*b,uint32_t col,const gen_t*g){
 /* Labels fit the 24-byte buffer; Answer follows the snapshot's Lead B role. */
 unsigned slot=g->page*4u+col;
 const char*s=GN_LABEL[g->page][col];char*p=b;while((*p++=*s++));
 if(slot==7)b[1]=(char)('1'+g->lead[1]);
 if((0xfd95u>>slot)&1u){p[-1]=' ';p[0]='%';p[1]=0;}
}
static inline __attribute__((always_inline)) int gen_value(char *b,uint32_t col,const gen_t*g) {
 if(g->page<GN_FORM){int v=g->value[g->page][col];
  if(g->page==GN_RHYTHM&&col==2){v=gen_amount(v,10);int whole=v/10;fmt_fix(b,v<=100?v:whole,v<=100);return whole;}
  if(g->page==GN_DYNAMICS&&col==1)v=gen_amount(v,63);
  fmt_int(b,v);return v;}
 if(g->page==GN_FORM) {
  if(col==0)fmt_int(b,g->span);
  if(col==1)str_cpy(b,((const char *const[]){"4/4","3/4","6/8","7/8"})[g->meter],24);
  if(col==2)str_cpy(b,g->follow?"FOLLOW":"HOLD LOOP",24);
  if(col==3)fmt_int(b,g->interval);
 } else {
  if(col<2)fmt_int(b,g->lead[col]+1);
  if(col==2)fmt_int(b,g->drums+1);
  if(col==3)str_cpy(b,g->protect?"ON":"OFF",24);
 }
 return 0;
}
#include "ui_generative_graph.c"
