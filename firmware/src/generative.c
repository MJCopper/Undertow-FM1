/* SPDX-License-Identifier: GPL-3.0-only */
/* RAM-only performance overlay. Source steps and stored parameters remain authoritative. */
enum { GN_FADE=32768 }; /* Q15 phase; 1.5 units/sample gives a ~0.5 s cue fade. */
enum { GN_READY, GN_MAIN, GN_INTRO, GN_BUILD, GN_DROP, GN_OUTRO, GN_BREAK, GN_FILL, GN_TAIL, GN_NCUE };
enum { GN_RHYTHM, GN_MELODY, GN_DYNAMICS, GN_SPACE, GN_FORM, GN_ROLES, GN_NPAGE };
static const uint8_t GN_WHITE[16]={0,2,4,6,7,9,11,12,14,16,18,19,21,23,24,26};
static const uint8_t GN_BLACK[11]={1,3,5,8,10,13,15,17,20,22,25};
static const uint8_t GN_SPAN[5]={1,2,4,8,16},GN_METER[4]={16,12,12,14};
static const char *const GN_CUE[GN_NCUE]={"READY","MAIN","INTRO","BUILD","DROP","OUTRO","BREAK","FILL","TAIL"};
static const char *const GN_PAGE[GN_NPAGE]={"RHYTHM","MELODY","DYNAMICS","SPACE","FORM","ROLES"};
static const char *const GN_LABEL[GN_NPAGE][4]={
 {"DENSITY","ROTATE STEPS","REPEAT","TIME /64"},{"CHANCE","SEMITONES","OCTAVES","T2 ANSWER"},
 {"ACCENT","GATE +/-","VELOCITY","FILTER"},{"THROW","BUS FB","REVERB","STEREO"},
 {"LENGTH","METER","SONG","VAR EVERY"},{"LEAD A","LEAD B","DRUMS","PROTECT"}};
/* Shared limits keep encoder travel and graphical scales consistent. */
static const uint8_t GN_MAX[4][4]={{100,8,100,8},{100,12,1,100},{100,63,100,100},{100,100,100,100}};
static int gen_bipolar(unsigned page,unsigned col){return (0x24bu>>(page*4+col))&1u;}
/* Signed quadratic response: half travel gives a quarter of full effect. */
static __attribute__((noinline)) int gen_amount(int v,int scale){return v*(v<0?-v:v)/scale;}
typedef struct {
 volatile uint8_t on,visible,running,armed,cue,pending,finish,dirty;
 uint8_t targets,page,span,active_span,meter,follow,interval,lead[2],drums,protect,locked;
 struct {uint32_t start,end;uint8_t active,pending;} overlay[2];
 int16_t value[4][4];
 uint32_t samples,step,bar,start,seed;
 uint32_t pass[NTRK],lock_epoch[NTRK],melody_section[NTRK];
 int8_t melody_pos[NTRK]; /* -1, 0, +1 steps from the original melody */
 step_t event[NTRK];uint8_t event_valid[NTRK];
 int32_t gain[NTRK];
 int16_t saved[NTRK][6],put[NTRK][6],feedback;
 uint8_t applied,tail_clear,muted;
 uint16_t cue_fade,fade[NTRK],break_fade[NTRK];
 uint32_t tail_samples,tail_quiet;
 uint32_t time_ms; /* Start tick while running/armed; elapsed milliseconds in READY. */
} gen_t;
static gen_t gn;
static uint32_t gen_silent_keys;
/* Explicit mixer edits can release a performance latch; automation never does. */
static void gen_unmute(unsigned k){gn.muted&=(uint8_t)~(1u<<k);gn.dirty=1;}
static int gen_muted(unsigned k){return trk[k].p[P_MUTE]|((gn.muted>>k)&1u);}

_Static_assert(__builtin_offsetof(gen_t,break_fade)==__builtin_offsetof(gen_t,fade)+sizeof gn.fade,"adjacent fade phases");
/* Display-only history: one bounded page per track, never used by playback. */
enum { GV_SOURCE=1,GV_TRIGGER=2,GV_MISS=4,GV_TIE=8,GV_REPEAT=16,GV_CHORD=32,GV_VALID=64,GV_LATE=128 };
typedef struct {uint8_t flags,pitch,vel,gate;} gen_cell_t;
static struct {gen_cell_t cell[NTRK][16];uint8_t page[NTRK],cursor[NTRK],focus;volatile uint8_t dirty;} gv;
static void gen_vis_clear(unsigned k){if(!gn.on)return;memset(gv.cell[k],0,sizeof gv.cell[k]);gv.page[k]=255;gv.cursor[k]=255;}
static __attribute__((noinline,minsize)) void gen_vis_reset(void){memset(&gv,0,sizeof gv);for(unsigned k=0;k<NTRK;k++)gv.page[k]=gv.cursor[k]=255;}
_Static_assert(sizeof gv<=416,"bounded Performance display history");
static uint32_t gen_hash(uint32_t x) {x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
static uint32_t gen_random(uint32_t k,uint32_t i) {
 uint32_t epoch=(gn.locked?gn.lock_epoch[k]:(gn.pass[k]?gn.pass[k]-1u:0u))/(gn.interval?gn.interval:4u);
 return gen_hash(gn.seed^(k*0x9e3779b9u)^(i*0x85ebca6bu)^(epoch*0xc2b2ae35u));
}
/* C5 clears the four effect banks, never performance/session state. */
static __attribute__((noinline)) void gen_clear_effects(void) {
 memset(gn.value,0,sizeof gn.value);memset(gn.melody_pos,0,sizeof gn.melody_pos);memset(gn.melody_section,0,sizeof gn.melody_section);memset(gn.event_valid,0,sizeof gn.event_valid);gn.dirty=1;
}
static __attribute__((noinline,minsize)) uint32_t gen_elapsed_ms(const gen_t*g){
 return g->running||g->armed?fm1_ms-g->time_ms:g->time_ms;
}
/* Transport cleanup preserves all user controls; mode exit also clears effects. */
static __attribute__((noinline,minsize)) void gen_reset_cues(int clear){
 if(clear){gen_clear_effects();gn.locked=gn.muted=0;}
 memset(gn.overlay,0,sizeof gn.overlay);
 gn.cue_fade=gn.pending=gn.tail_clear=gn.finish=0;gn.tail_samples=gn.tail_quiet=0;
 gn.cue=gn.running?GN_MAIN:GN_READY;gn.dirty=1;
}
static inline __attribute__((always_inline)) void gen_restore(void) {gen_reset_cues(1);}
static __attribute__((noinline)) void gen_stopped(void) {
 if(gn.on){gn.time_ms=gen_elapsed_ms(&gn);gn.running=gn.armed=0;gen_reset_cues(0);memset(gn.break_fade,0,sizeof gn.break_fade);}
}
static void gen_exit(void) {gen_restore();gn.on=gn.visible=gn.running=gn.armed=0;}
static __attribute__((noinline)) void gen_enter(void) {
 memset(&gn,0,sizeof gn);gen_silent_keys=0;gen_vis_reset();gn.on=gn.visible=1;gn.span=gn.active_span=8;gn.interval=4;gn.targets=3;gn.lead[1]=1;gn.drums=5;gn.protect=1;gn.seed=0x534b4946u;
 for(uint32_t k=0;k<NTRK;k++)gn.gain[k]=32768;gn.dirty=1;
}
static __attribute__((noinline)) void gen_started(void) {
 if(!gn.on)return;
 unsigned direct=gn.armed==2;gen_vis_reset();gn.running=1;gn.armed=0;gn.samples=gn.step=gn.bar=gn.start=0;gn.cue=direct?GN_MAIN:GN_INTRO;gn.active_span=gn.span; /* STOP/entry already cleared queued actions. */
 memset(gn.event_valid,0,sizeof gn.event_valid);memset(gn.pass,0,sizeof gn.pass);memset(gn.melody_section,0,sizeof gn.melody_section);
 for(uint32_t k=0;k<NTRK;k++)gn.gain[k]=direct?32768:0;gn.dirty=1;
}
static __attribute__((noinline,minsize)) void gen_request(uint32_t cue) {
 if(!gn.on||cue<GN_INTRO||cue>=GN_TAIL)return;
 if(!gn.running){if(cue==GN_INTRO){gn.time_ms=fm1_ms;gn.armed=1;}return;}
 if(gn.cue==GN_TAIL){gn.cue=GN_MAIN;gn.tail_clear=gn.finish=0;gn.tail_samples=gn.tail_quiet=0;}
 if(cue==GN_FILL||cue==GN_BREAK){
  unsigned i=cue==GN_BREAK;
  if(gn.overlay[i].active){
   if(gn.overlay[i].end-gn.overlay[i].start<gn.span)gn.overlay[i].end++;
  }else if(gn.overlay[i].pending<gn.span)gn.overlay[i].pending++;
 }else{gn.pending=gn.pending==cue?0:(uint8_t)cue;}
 gn.dirty=1;
}
/* Cue changes happen once per bar, outside the hot per-step timing loop. */
static __attribute__((noinline,minsize)) int gen_bar(void){
 gn.bar++;gn.dirty=1;
 for(unsigned i=0;i<2;i++){
  gn.overlay[i].active=gn.bar<gn.overlay[i].end;
  if(gn.overlay[i].pending){gn.overlay[i].start=gn.bar;gn.overlay[i].end=gn.bar+gn.overlay[i].pending;gn.overlay[i].active=1;gn.overlay[i].pending=0;}
 }
 unsigned next;
 if(gn.pending){next=gn.pending;gn.pending=0;gn.cue_fade=0;}
 else if(gn.cue>=GN_INTRO&&gn.bar-gn.start>=gn.active_span){
  if(gn.cue==GN_OUTRO){gn.cue=GN_TAIL;memset(gn.overlay,0,sizeof gn.overlay);gn.tail_samples=gn.tail_quiet=0;gn.tail_clear=0;return 0;}
  next=gn.cue==GN_BUILD?GN_DROP:GN_MAIN;
 }else return 1;
 gn.cue=(uint8_t)next;gn.start=gn.bar;gn.active_span=next==GN_DROP?1:gn.span;
 return 1;
}
static __attribute__((noinline)) void gen_tick(uint32_t n,uint32_t period) {
 if(!gn.on||!gn.running||gn.cue==GN_TAIL||!period)return;
 unsigned cue=gn.cue,fade_n=n+n/2;
 int change=cue==GN_BUILD?(int)fade_n:cue==GN_DROP?GN_FADE:cue==GN_MAIN?-(int)fade_n:-GN_FADE;
 gn.cue_fade=(uint16_t)clamp((int)gn.cue_fade+change,0,GN_FADE);
 gn.samples+=n;
 while(gn.samples>=period){
  gn.samples-=period;gn.step++;
  if(!(gn.step%GN_METER[gn.meter])&&!gen_bar())return;
 }
}

static int gen_progress(void) {
 uint32_t elapsed=gn.step-gn.start*GN_METER[gn.meter];
 return clamp((int)(elapsed*127u/(gn.active_span*GN_METER[gn.meter])),0,127);
}
/* Unique ranks even when lead roles overlap the drum or one another.
 * Default order: lead A, lead B, T4, T5, bass (T3), drums. */
static __attribute__((noinline)) unsigned gen_rank_at(const gen_t*g,unsigned k){
 unsigned rank=0;
 for(unsigned j=0;j<2;j++){
  unsigned id=g->lead[j];if(id==g->drums||(j&&id==g->lead[0]))continue;
  if(k==id)return rank;rank++;
 }
 for(unsigned j=0;j<NTRK;j++){
  unsigned id=(j+3u)%NTRK;if(id==g->drums||id==g->lead[0]||id==g->lead[1])continue;
  if(k==id)return rank;rank++;
 }
 return rank;
}
static int gen_gain_at(const gen_t*g,uint32_t k,int p) {
 if(!g->running)return g->visible?0:127; /* Home still plays live notes in a stopped session. */
 if(g->cue==GN_TAIL)return 0;
 int lead=k==g->lead[0]||k==g->lead[1];
 if(g->cue==GN_INTRO)return clamp(k==g->drums?80+p/3:lead?(k==g->lead[0]?p*2-50:p*3-170):p*2,0,127);
 if(g->cue==GN_OUTRO)return clamp(127-p*(int)NTRK+(int)gen_rank_at(g,k)*127,0,127);
 return 127;
}
static unsigned gen_outro_rank(unsigned k){return gen_rank_at(&gn,k);}
static int gen_gain(uint32_t k){
 unsigned cue=gn.cue;
 int progress=(cue==GN_INTRO||cue==GN_OUTRO)?gen_progress():0;
 return gen_gain_at(&gn,k,progress);
}
/* Cold exact-silence clear stays outside the gain-ramp loop. */
static __attribute__((noinline,minsize)) void gen_zero(int32_t*b,uint32_t n){memset(b,0,n*sizeof *b);}
/* No per-sample cost at neutral unity. Each part owns its ramp, including core 1. */
static __attribute__((noinline)) void gen_audio(uint32_t k,int32_t *b,uint32_t n) {
 int32_t target=gen_gain(k)*32768/127,g=gn.gain[k];
 target=target*(FS-gn.fade[k])/FS;
 target=target*(FS-gn.break_fade[k])/FS;
 if(g==32768&&target==g)return;
 if(!g&&!target){gen_zero(b,n);return;}
 for(uint32_t i=0;i<n;i++) {int32_t d=target-g;g+=d>64?64:d< -64?-64:d;b[i]=(int32_t)(((int64_t)b[i]*g)>>15);}
 gn.gain[k]=g;
}
/* One existing phase counter serves BUILD entry and DROP release. */
static __attribute__((noinline,minsize)) int gen_drop_level(void){unsigned cue=gn.cue;return cue==GN_DROP?256:cue==GN_MAIN?(gn.cue_fade>>7):0;}
static __attribute__((noinline,minsize)) int gen_fill_active(void){return gn.cue==GN_DROP?1:gn.overlay[0].active;}
static const uint8_t GN_PARAM[6]={P_FCUT,P_FRES,P_DLY,P_REV,P_PAN,P_FTYPE};
static __attribute__((noinline)) void gen_on(void) {
 if(!gn.on||!gn.running)return;
 int build=gn.cue==GN_BUILD?gen_progress():-1,entry=(gn.cue_fade>>7),drop=gn.cue==GN_DROP?256:gn.cue==GN_MAIN?entry:0;
 gn.feedback=song.g[G_DFDBK];song.g[G_DFDBK]=gn.value[GN_SPACE][1]?(int16_t)clamp(gn.feedback+gn.value[GN_SPACE][1]*3/5,0,120):gn.feedback;
 for(unsigned k=0;k<NTRK;k++){
  track_t*t=&trk[k];int16_t*d=gn.put[k];int selected=(gn.targets>>k)&1u;
  /* Reuse the block overlay slots for deltas, then replace them with effective values. */
  memset(d,0,sizeof gn.put[k]);
  if(selected){
   int wave=(int)(gn.step%32u);wave=wave<16?wave:32-wave;
   d[0]=(int16_t)(-gn.value[GN_DYNAMICS][3]*wave/16);
   if(drop&&gn.value[GN_DYNAMICS][3]){
    int from=t->p[P_FTYPE]?0:127-t->p[P_FCUT];
    d[0]=(int16_t)(from+((d[0]-from)*(256-drop)>>8));
   }
   d[2]=gn.value[GN_SPACE][0];d[3]=gn.value[GN_SPACE][2];
   if(drop&&!drum_engine(t->engine))d[3]+=(int16_t)(drop*48>>8);
   if(gn.value[GN_SPACE][3])d[4]=(int16_t)(((int)(gen_random(k,256u+trk[k].seq_idx/4u)%129u)-64)*gn.value[GN_SPACE][3]/100);
  }
  if(build>=0&&entry){
   int v=t->p[P_FCUT],from=t->p[P_FTYPE]||(selected&&gn.value[GN_DYNAMICS][3])?v+d[0]:127;
   d[0]=(int16_t)(from-v+((v+d[0]+build/2-63-from)*entry>>8));
  }
  d[1]=(int16_t)(build/10);
  d[5]=!t->p[P_FTYPE]&&((selected&&gn.value[GN_DYNAMICS][3])||(build>=0&&entry));
  for(unsigned j=0;j<6;j++){
   int v=t->p[GN_PARAM[j]];gn.saved[k][j]=(int16_t)v;
   d[j]=(int16_t)clamp(v+d[j],j==4?-64:0,j==4?64:127);t->p[GN_PARAM[j]]=d[j];
  }
 }
 gn.applied=1;
}
static __attribute__((noinline)) void gen_off(void) {
 if(!gn.applied)return;
 for(uint32_t k=0;k<NTRK;k++)for(uint32_t j=0;j<6;j++)if(trk[k].p[GN_PARAM[j]]==gn.put[k][j])trk[k].p[GN_PARAM[j]]=gn.saved[k][j];
 song.g[G_DFDBK]=gn.feedback;gn.applied=0;
}
static int gen_selected(const track_t *t) {return gn.on&&gn.running&&((gn.targets>>(t-trk))&1u);}
static __attribute__((noinline,minsize)) int gen_gate(const track_t*t,int gate){
 if(gen_selected(t)){
  if(gn.value[GN_DYNAMICS][1])gate=clamp(gate+gen_amount(gn.value[GN_DYNAMICS][1],63),1,127);
  if(gate<112&&!drum_engine(t->engine))gate+=((112-gate)*gen_drop_level())>>8;
 }
 return gate;
}
static __attribute__((noinline)) int32_t gen_nudge(const track_t *t,uint32_t idx) {
 if(!gen_selected(t)||!gn.value[GN_RHYTHM][3])return 0;
 return (int32_t)(gen_random((uint32_t)(t-trk),idx)%9u)*gn.value[GN_RHYTHM][3]/8;
}
static int gen_weak_rank(const step_t*s,uint32_t idx,uint32_t h){
 int strength=(s->vel?s->vel:96)/2+(idx%4u==0?32:idx%2u==0?12:0)+(s->flags&SF_ACCENT?16:0);
 return clamp(strength,0,100)*3/4+(int)(h%25u);
}
static int gen_activity(uint32_t k){
 if(gn.cue!=GN_INTRO&&gn.cue!=GN_OUTRO)return 0;
 int p=gen_progress();
 if(gn.cue==GN_INTRO)return k==gn.drums?60-p*60/127:100-gen_gain(k)*100/127;
 return 100-gen_gain(k)*100/127;
}
/* A fill must remain audible with protected kick/snare and sparse source hats. */
static __attribute__((noinline,minsize)) void gen_fill_phrase(step_t *s,uint32_t idx) {
 uint32_t beat=idx%GN_METER[gn.meter],last=GN_METER[gn.meter]/2u;
 if(beat<last)return;
 if(s->time!=ST_NOTE){memset(s,0,sizeof *s);s->time=ST_NOTE;s->vel=104;}
 s->hit|=(uint8_t)(2u|(1u<<(beat-last<3u?5u:6u)));s->acc|=2u;
 step_set_ratchet(s,1u);
}
/* One melody choice per track and two-bar section, independent of note density. */
static uint32_t gen_melody_random(unsigned k){
 uint32_t section=gn.bar/2u;
 return gen_hash(gn.seed^(k*0x9e3779b9u)^(section*0xc2b2ae35u)^0x6d656c6fu);
}
/* Chord voices share one shift; only the supported pitch limits clip it. */
static __attribute__((noinline,minsize)) int gen_melody_pitch(int pitch,int semitones,int octaves){
 return clamp(pitch+semitones+octaves*12,24,108);
}
static __attribute__((noinline,minsize)) void gen_melody_apply(step_t *s,unsigned k,unsigned idx){
  if(s->time!=ST_NOTE)return;
  uint32_t section=gn.bar/2u+1u;
  if(gn.melody_section[k]!=section){
   gn.melody_section[k]=section;
   uint32_t mh=gen_melody_random(k);
   if(!gn.locked&&(int)(mh%100u)<gn.value[GN_MELODY][0]){
    int pos=gn.melody_pos[k];
    /* One full-distance step: outer positions can only step back to centre. */
    gn.melody_pos[k]=(int8_t)(pos?0:(gen_hash(mh^0x70697463u)&1u)?-1:1);
   }
  }
  int pos=gn.melody_pos[k],shift=pos*gn.value[GN_MELODY][1];
  int octaves=0;
  if(gn.value[GN_MELODY][2]){
   /* Independent roll per note event and pattern pass; LOCK repeats the choices. */
   uint32_t pass=gn.locked?gn.lock_epoch[k]:(gn.pass[k]?gn.pass[k]-1u:0u);
   uint32_t oh=gen_hash(gn.seed^(k*0x9e3779b9u)^(idx*0x85ebca6bu)^(pass*0xc2b2ae35u)^0x6f637461u);
   if((int)(oh%100u)<gn.value[GN_MELODY][0])octaves=gn.value[GN_MELODY][2];
  }
  for(uint32_t j=0;j<s->n;j++)
   s->note[j]=(uint8_t)gen_melody_pitch(s->note[j],shift,octaves);
}
static __attribute__((noinline,minsize)) const step_t *gen_event(track_t *t,uint32_t idx) {
 uint32_t k=(uint32_t)(t-trk),len=(uint32_t)t->p[P_SLEN],h=gen_random(k,idx);
 int kit=drum_engine(t->engine),drum=k==gn.drums&&kit;
 int fill=drum&&gen_fill_active();
 step_t *s=&gn.event[k];int selected=(gn.targets>>k)&1u,rot=selected?gn.value[GN_RHYTHM][1]:0;
 *s=t->step[(idx+len+(rot%((int)len)))%len];gn.event_valid[k]=1;
 if(!selected&&gn.cue!=GN_INTRO&&gn.cue!=GN_OUTRO&&gn.cue!=GN_BUILD&&!fill)return s;
 if(drum&&gn.protect)s->hit=(uint8_t)((s->hit&~3u)|(t->step[idx].hit&3u));
 int density=selected?gen_amount(gn.value[GN_RHYTHM][0],100):0;
 if(drum&&gn.cue==GN_BUILD)density+=gen_progress()/3;
 int thin=gen_activity(k);if(density<0&&-density>thin)thin=-density;
 if(thin>0&&thin>=gen_weak_rank(s,idx,h)) {
  if(drum&&gn.protect){s->hit&=3u;if(!s->hit)s->time=ST_REST;}
  else{s->n=s->hit=0;s->time=ST_REST;}
 }
 /* At positive density, ties can re-articulate the held phrase. */
 if(!thin&&density>0&&s->time!=ST_NOTE&&(int)(h%100u)<density) {
  if(kit){s->time=ST_NOTE;s->hit=1u<<3;s->vel=48;}
  else for(uint32_t j=1;j<=len;j++){const step_t *src=&t->step[(idx+len-j)%len];if(src->time==ST_NOTE&&src->n){*s=*src;s->vel=(uint8_t)clamp((src->vel?src->vel:96)/2,1,64);s->flags&=(uint8_t)~SF_ACCENT;step_set_ratchet(s,1);break;}}
 }
 if(!kit&&selected) {
  /* A response may occupy an original B rest only while A is also resting.
   * Borrow the latest preceding A note, not a future note over its lead-in. */
  const track_t *a=&trk[gn.lead[0]];uint32_t alen=(uint32_t)a->p[P_SLEN];
  if(!thin&&k==gn.lead[1]&&t->step[idx].time==ST_REST&&s->time==ST_REST&&a->step[idx%alen].time==ST_REST&&(int)(h%100u)<gn.value[GN_MELODY][3]) {
   for(uint32_t back=1;back<=alen;back++){const step_t*src=&a->step[(idx+alen-back)%alen];if(src->time==ST_NOTE&&src->n){*s=*src;s->n=1;s->vel=64;s->flags&=(uint8_t)~SF_ACCENT;step_set_ratchet(s,1);break;}}
  }
  gen_melody_apply(s,k,idx);
 }
 if(s->time==ST_NOTE) {
  int accent=selected?gn.value[GN_DYNAMICS][0]:0;
  if(selected&&gn.cue==GN_DROP)accent+=40;
  if(gn.cue==GN_BUILD)accent+=gen_progress()/2;
  accent=clamp(accent,0,100);
  int velocity=(int)((h>>16)%81u)-40;
  if(accent){int change=accent/5;if(idx%4u==0)change*=2;else if(idx%2u)change=-change;s->vel=(uint8_t)clamp((s->vel?s->vel:96)+change,1,127);}
  if(selected&&gn.value[GN_DYNAMICS][2])s->vel=(uint8_t)clamp((s->vel?s->vel:96)+velocity*gn.value[GN_DYNAMICS][2]/100,1,127);
  int repeats=selected?gen_amount(gn.value[GN_RHYTHM][2],10):0;
  if(fill)repeats=900;
  if(gn.cue==GN_BUILD)repeats+=gen_progress()/(drum?2:4)*10;
  if((int)((h>>8)%1000u)<repeats&&!(drum&&gn.protect&&(s->hit&3u)))step_set_ratchet(s,2u+(h>>24)%3u);
 }
 if(drum&&gn.protect) {
  const step_t *base=&t->step[idx];s->hit=(uint8_t)((s->hit&~3u)|(base->hit&3u));
  if(base->hit&3u){s->time=ST_NOTE;s->vel=base->vel;s->acc=(uint8_t)((s->acc&~3u)|(base->acc&3u));step_set_ratchet(s,step_ratchet(base));s->flags=(uint8_t)((s->flags&~SF_ACCENT)|(base->flags&SF_ACCENT));}
 }
 if(fill)gen_fill_phrase(s,idx);
 return s;
}
