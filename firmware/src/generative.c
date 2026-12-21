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
 {"DENSITY %","ROTATE STEPS","REPEAT %","TIME /64"},{"PHRASE END %","PASSING %","+/-1 OCT %","ECHO %"},
 {"ACCENT %","GATE %","DRIVE %","FILTER %"},{"THROW %","BUS FB %","REVERB %","STEREO %"},
 {"LENGTH","METER","SONG","VAR EVERY"},{"LEAD A","LEAD B","DRUMS","PROTECT"}};
/* Shared limits keep encoder travel and graphical scales consistent. */
static const uint8_t GN_MAX[4][4]={{100,8,100,8},{100,100,100,100},{100,100,100,100},{100,100,100,100}};
static int gen_bipolar(unsigned page,unsigned col){return (0x24bu>>(page*4+col))&1u;}
/* Signed quadratic response: half travel gives a quarter of full effect. */
static __attribute__((noinline)) int gen_amount(int v,int scale){return v*(v<0?-v:v)/scale;}
enum { GN_MIX_PARAMS=7 };
typedef struct {
 volatile uint8_t on,visible,running,armed,cue,pending,finish,dirty;
 uint8_t targets,page,span,active_span,meter,follow,interval,lead[2],drums,protect,locked;
 struct {uint32_t start,end;uint8_t active,pending;} overlay[2];
 int16_t value[4][4];
 uint32_t samples,step,bar,start,seed;
 uint32_t pass[NTRK],lock_epoch[NTRK];
 uint16_t event_fx[NTRK];
 step_t event[NTRK];uint8_t event_valid[NTRK];
 uint8_t lane_pitch[NTRK][NLANE],lane_pitch_mask[NTRK];
 int32_t gain[NTRK],dynamics_gain[NTRK]; /* Dynamics stores its gain relative to unity. */
 int16_t drive_mix[NTRK];
 uint32_t drive_peak[NTRK];
 uint8_t long_gate;
 int16_t saved[NTRK][GN_MIX_PARAMS],put[NTRK][GN_MIX_PARAMS],feedback;
 uint8_t applied,tail_clear,muted;
 uint16_t cue_fade,fade[NTRK],break_fade[NTRK];
 uint32_t tail_samples,tail_quiet;
 uint32_t time_ms; /* Start tick while running/armed; elapsed milliseconds in READY. */
} gen_t;
static gen_t gn;
static int16_t gen_drive_tone[NTRK][3][2] __attribute__((section(".pool")));
static uint32_t gen_silent_keys;
/* Explicit mixer edits can release a performance latch; automation never does. */
static void gen_unmute(unsigned k){gn.muted&=(uint8_t)~(1u<<k);gn.dirty=1;}
static int gen_muted(unsigned k){return trk[k].p[P_MUTE]|((gn.muted>>k)&1u);}

_Static_assert(__builtin_offsetof(gen_t,break_fade)==__builtin_offsetof(gen_t,fade)+sizeof gn.fade,"adjacent fade phases");
/* Display-only history: one bounded page per track, never used by playback. */
enum { GV_SOURCE=1,GV_TRIGGER=2,GV_MISS=4,GV_TIE=8,GV_REPEAT=16,GV_ORNAMENT=32,GV_VALID=64,GV_LATE=128 };
enum { GF_DENSITY=1u<<0, GF_ROTATE=1u<<1, GF_REPEAT=1u<<2, GF_TIMING=1u<<3,
       GF_PHRASE=1u<<4, GF_PASSING=1u<<5, GF_OCTAVE=1u<<6, GF_ECHO=1u<<7,
       GF_ACCENT=1u<<8, GF_GATE=1u<<9, GF_FILTER=1u<<11,
       GF_THROW=1u<<12, GF_FEEDBACK=1u<<13, GF_REVERB=1u<<14, GF_STEREO=1u<<15 };
typedef struct {uint8_t flags,pitch;uint16_t fx;} gen_cell_t;
static struct {gen_cell_t cell[NTRK][16];uint8_t page[NTRK],cursor[NTRK],focus;volatile uint8_t dirty;} gv;
static void gen_vis_clear(unsigned k){if(!gn.on)return;memset(gv.cell[k],0,sizeof gv.cell[k]);gv.page[k]=255;gv.cursor[k]=255;}
static __attribute__((noinline,minsize)) void gen_vis_reset(void){memset(&gv,0,sizeof gv);for(unsigned k=0;k<NTRK;k++)gv.page[k]=gv.cursor[k]=255;}
_Static_assert(sizeof gv<=416,"bounded Performance display history");
static uint32_t gen_hash(uint32_t x) {x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
static unsigned gen_epoch(unsigned k){
 return gn.locked?gn.lock_epoch[k]:(gn.pass[k]?gn.pass[k]-1u:0u);
}
static __attribute__((noinline,minsize)) uint32_t gen_roll(uint32_t k,uint32_t i,uint32_t epoch){
 return gen_hash(gn.seed^(k*0x9e3779b9u)^(i*0x85ebca6bu)^(epoch*0xc2b2ae35u));
}
static __attribute__((noinline,minsize)) uint32_t gen_random(uint32_t k,uint32_t i){
 return gen_roll(k,i,gen_epoch(k)/(gn.interval?gn.interval:4u));
}
/* G5 clears the four effect banks, never performance/session state. */
static __attribute__((noinline)) void gen_clear_effects(void) {
 memset(gn.value,0,sizeof gn.value);memset(gn.event_valid,0,sizeof gn.event_valid);
 gn.long_gate=0;gn.dirty=1;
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
static __attribute__((noinline,minsize)) void gen_stopped(void) {
 if(gn.on){gn.time_ms=gen_elapsed_ms(&gn);gn.running=gn.armed=0;gen_reset_cues(0);memset(gn.break_fade,0,sizeof gn.break_fade);}
}
static void gen_exit(void) {gen_restore();gn.on=gn.visible=gn.running=gn.armed=0;}
static __attribute__((noinline,minsize)) void gen_enter(void) {
 memset(&gn,0,sizeof gn);memset(gen_drive_tone,0,sizeof gen_drive_tone);gen_silent_keys=0;gen_vis_reset();gn.on=gn.visible=1;gn.span=gn.active_span=8;gn.interval=4;gn.targets=3;gn.lead[1]=1;gn.drums=5;gn.protect=1;gn.seed=0x534b4946u;
 for(uint32_t k=0;k<NTRK;k++)gn.gain[k]=32768;gn.dirty=1;
}
static __attribute__((noinline,minsize)) void gen_started(void) {
 if(!gn.on)return;
 unsigned direct=gn.armed==2;gen_vis_reset();gn.running=1;gn.armed=0;gn.samples=gn.step=gn.bar=gn.start=0;gn.cue=direct?GN_MAIN:GN_INTRO;gn.active_span=gn.span; /* STOP/entry already cleared queued actions. */
 memset(gn.event_valid,0,sizeof gn.event_valid);memset(gn.pass,0,sizeof gn.pass);
 memset(gn.drive_mix,0,sizeof gn.drive_mix);gn.long_gate=0;
 for(uint32_t k=0;k<NTRK;k++)gn.gain[k]=direct?32768:0;gn.dirty=1;
}
static __attribute__((noinline,minsize)) void gen_request(uint32_t cue) {
 if(!gn.on||cue<GN_INTRO||cue>=GN_TAIL)return;
 if(!gn.running){if(cue==GN_INTRO){gn.time_ms=fm1_ms;gn.armed=1;}return;}
 if(gn.cue==GN_TAIL){
  gn.cue=GN_MAIN;gn.tail_clear=gn.finish=0;gn.tail_samples=gn.tail_quiet=0;
  if(cue==GN_INTRO){gn.cue=GN_INTRO;gn.pending=gn.cue_fade=0;gn.start=gn.bar;gn.active_span=gn.span;gn.dirty=1;return;}
 }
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
static __attribute__((noinline,minsize)) void gen_tick(uint32_t n,uint32_t period) {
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

static __attribute__((noinline,minsize)) int gen_progress(void) {
 uint32_t elapsed=gn.step-gn.start*GN_METER[gn.meter];
 return clamp((int)(elapsed*127u/(gn.active_span*GN_METER[gn.meter])),0,127);
}
/* Unique ranks even when lead roles overlap the drum or one another.
 * Default order: lead A, lead B, T4, T5, bass (T3), drums. */
static __attribute__((noinline,minsize)) unsigned gen_rank_at(const gen_t*g,unsigned k){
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
static __attribute__((noinline,minsize)) int gen_gain_at(const gen_t*g,uint32_t k,int p) {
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
static __attribute__((noinline,minsize)) void gen_dynamics_audio(unsigned k,int32_t*b,unsigned n){
 int32_t target=0,gain=gn.dynamics_gain[k];
 if(gn.running&&((gn.targets>>k)&1u)){
  int gate=gn.value[GN_DYNAMICS][1];
  if(gate< -30&&!trk[k].seq_n){
   int32_t closed=(-gate-30)*32768/70;
   target-=((target+32768)*closed)>>15;
  }
 }
 if(!gain&&!target)return;
 for(unsigned i=0;i<n;i++){
  gain+=clamp(target-gain,-512,512);
  b[i]=(int32_t)(((int64_t)b[i]*(32768+gain))>>15);
 }
 gn.dynamics_gain[k]=gain;
}
/* Share a slowly falling reference across the mono and side sums. The
 * saturator works relative to the track level, so quiet patches also clip. */
static __attribute__((noinline,minsize)) void gen_drive_reference(unsigned k,const int32_t *b,unsigned n){
 if(!gn.drive_mix[k]&&!(gn.running&&((gn.targets>>k)&1u)&&gn.value[GN_DYNAMICS][2]))return;
 uint32_t peak=256;
 for(unsigned i=0;i<n;i++){
  int32_t x=clamp(b[i],-131072,131072);
  uint32_t magnitude=(uint32_t)(x<0?-x:x);
  if(magnitude>peak)peak=magnitude;
 }
 uint32_t old=gn.drive_peak[k],fall=old-(old>>5);
 gn.drive_peak[k]=peak>fall?peak:fall;
}
/* The wet ceiling falls as the waveform flattens, compensating for its
 * rising RMS. Drive and wet mix both ramp from their previous block. */
static __attribute__((noinline,minsize)) void gen_drive_audio(unsigned k,int32_t *b,unsigned n,unsigned channel){
 int mix=gn.drive_mix[k];
 int target=gn.running&&((gn.targets>>k)&1u)?gn.value[GN_DYNAMICS][2]*256/100:0;
 if(!mix&&!target){
  gen_drive_tone[k][channel][0]=gen_drive_tone[k][channel][1]=0;
  return;
 }
 /* Store the filter history at quarter scale to fit the track buffer pool. */
 int16_t *tone=gen_drive_tone[k][channel];
 int32_t first=mix||!n?0:clamp(b[0],-131068,131068);
 int32_t low=mix?4*(int32_t)tone[0]:first, smooth=mix?4*(int32_t)tone[1]:first;
 int32_t peak=(int32_t)gn.drive_peak[k];
 if(!peak)peak=256;
 int32_t norm=8388608/peak;
 for(unsigned i=0;i<n;i++){
  mix+=clamp(target-mix,-2,2);
  if(!mix)break;
  int32_t x=b[i],input=(clamp(x,-2*peak,2*peak)*norm)>>8;
  /* The upper half adds a harder push and progressively more edge. */
  int32_t edge=mix>128?mix-128:0;
  int32_t push=256+(mix*mix>>5)+edge*16;
  int32_t shaped=softclip((input*push)>>8);
  int32_t wet=((shaped>>3)*peak)>>12;
  wet=wet*(252-(mix*42>>8))>>8;
  low+=(wet-low)/4;
  smooth+=(low-smooth)/3;
  int32_t coarse=smooth+((low-smooth)*edge>>8);
  b[i]=(int32_t)(((int64_t)x*(256-mix)+(int64_t)coarse*mix)>>8);
 }
 tone[0]=mix?(int16_t)(low/4):0;
 tone[1]=mix?(int16_t)(smooth/4):0;
 gn.drive_mix[k]=(int16_t)mix;
}
/* No per-sample cost at neutral unity. Each part owns its ramp, including core 1. */
static __attribute__((noinline)) void gen_audio(uint32_t k,int32_t *b,uint32_t n,unsigned channel) {
 gen_drive_audio(k,b,n,channel);
 gen_dynamics_audio(k,b,n);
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
static const uint8_t GN_PARAM[GN_MIX_PARAMS]={P_FCUT,P_FRES,P_DLY,P_REV,P_PAN,P_FTYPE,P_FDRV};
static int gen_depth(int amount){return amount?amount+gen_amount(amount,370):0;}
/* Reach the dip at the beat so even short attacks hear it. */
static __attribute__((noinline,minsize)) unsigned gen_filter_wave(void){
 unsigned period=div_samples(2),beat=4,step=gn.step;
 if(gn.meter==2)beat=3; /* 6/8 counts two dotted-quarter pulses. */
 if(gn.meter==3){
  step%=14;
  if(step>=8){step-=8;beat=6;} /* 7/8 groups 2+2+3 eighth notes. */
 }
 unsigned phase=((step%beat)*period+gn.samples)*1024u/(beat*period);
 if(phase>=1024)return 0; /* Tempo can change between the clock and the render. */
 return phase<768?(768-phase)/3:phase-768;
}
static __attribute__((noinline,minsize)) void gen_on(void) {
 if(!gn.on||!gn.running)return;
 int build=gn.cue==GN_BUILD?gen_progress():-1,entry=(gn.cue_fade>>7),drop=gn.cue==GN_DROP?256:gn.cue==GN_MAIN?entry:0;
 unsigned filter=gn.value[GN_DYNAMICS][3];
 unsigned wave=filter&&drop<256?gen_filter_wave():0;
 unsigned push=filter>30?filter-30:0;
 push=push*(push+70u)/196u;
 unsigned extreme=filter>60?filter-60:0;
 extreme=extreme*extreme/40u;
 unsigned sweep=wave*(256-drop);
 int delay=gen_depth(gn.value[GN_SPACE][0]),reverb=gen_depth(gn.value[GN_SPACE][2]);
 gn.feedback=song.g[G_DFDBK];song.g[G_DFDBK]=gn.value[GN_SPACE][1]?(int16_t)clamp(gn.feedback+gn.value[GN_SPACE][1]*3/5,0,120):gn.feedback;
 for(unsigned k=0;k<NTRK;k++){
  track_t*t=&trk[k];int16_t*d=gn.put[k];int selected=(gn.targets>>k)&1u;
  /* Reuse the block overlay slots for deltas, then replace them with effective values. */
  memset(d,0,sizeof gn.put[k]);
  if(selected){
   if(filter){
    int from=t->p[P_FTYPE]?t->p[P_FCUT]:127;
    /* Keep the dark point within the midrange and open dark patches further. */
    int depth=(int)filter;
    int low=from-clamp(from-56,0,71)*depth/100;
    int high=from+clamp(96-from,0,48)*depth/100;
    /* Push the existing sweep into saturation above 30%. */
    low-=clamp(low-32,0,16)*(int)push/50;
    low-=clamp(low-16,0,16)*(int)extreme/40;
    high=clamp(high+(int)(push/2+extreme/2),0,127);
    int cutoff=high-((high-low)*(int)wave>>8);
    d[0]=(int16_t)(from-t->p[P_FCUT]+((cutoff-from)*(256-drop)>>8));
    int resonance=t->p[P_FRES];
    int ceiling=clamp(96+(int)(push/2+extreme/3),96,124);
    if(resonance<ceiling)
     d[1]=(int16_t)clamp((int)((filter+filter/4+3u*push+5u*extreme)*sweep>>18),0,ceiling-resonance);
    d[6]=(int16_t)((push+3u*extreme/2u)*sweep>>16);
   }
   d[2]=(int16_t)delay;d[3]=(int16_t)reverb;
   if(drop&&!drum_engine(t->engine))d[3]+=(int16_t)(drop*48>>8);
   if(gn.value[GN_SPACE][3])d[4]=(int16_t)(((int)(gen_random(k,256u+trk[k].seq_idx/4u)%129u)-64)*gn.value[GN_SPACE][3]/100);
  }
  if(build>=0&&entry){
   int v=t->p[P_FCUT],from=t->p[P_FTYPE]||(selected&&gn.value[GN_DYNAMICS][3])?v+d[0]:127;
   d[0]=(int16_t)(from-v+((v+d[0]+build/2-63-from)*entry>>8));
  }
  d[1]+=(int16_t)(build/10);
  d[5]=!t->p[P_FTYPE]&&((selected&&gn.value[GN_DYNAMICS][3])||(build>=0&&entry));
  for(unsigned j=0;j<GN_MIX_PARAMS;j++){
   int v=t->p[GN_PARAM[j]];gn.saved[k][j]=(int16_t)v;
   d[j]=(int16_t)clamp(v+d[j],j==4?-64:0,j==4?64:127);t->p[GN_PARAM[j]]=d[j];
  }
 }
 gn.applied=1;
}
static __attribute__((noinline,minsize)) void gen_off(void) {
 if(!gn.applied)return;
 for(uint32_t k=0;k<NTRK;k++)for(uint32_t j=0;j<GN_MIX_PARAMS;j++)if(trk[k].p[GN_PARAM[j]]==gn.put[k][j])trk[k].p[GN_PARAM[j]]=gn.saved[k][j];
 song.g[G_DFDBK]=gn.feedback;gn.applied=0;
}
static __attribute__((noinline,minsize)) int gen_selected(const track_t *t) {return gn.on&&gn.running&&((gn.targets>>(t-trk))&1u);}
static inline int gen_authored_accent(const step_t *s, int kit)
{
 return (s->flags&SF_ACCENT)||(s->hit&&(kit||!s->n)&&!(s->hit&~s->acc));
}
static __attribute__((noinline,minsize)) int gen_gate(const track_t*t,int gate){
 if(gen_selected(t)){
  int offset=gen_amount(gn.value[GN_DYNAMICS][1],100);
  gate+=offset*(offset<0?gate-1:127-gate)/100;
  if(gate<112&&!drum_engine(t->engine))gate+=((112-gate)*gen_drop_level())>>8;
 }
 return gate;
}
static __attribute__((noinline,minsize)) int32_t gen_nudge(const track_t *t,uint32_t idx) {
 if(!gen_selected(t)||!gn.value[GN_RHYTHM][3])return 0;
 return (int32_t)(gen_random((uint32_t)(t-trk),idx)%9u)*gn.value[GN_RHYTHM][3]/8;
}
static int gen_weak_rank(const step_t*s,uint32_t idx,uint32_t h){
 int strength=(s->vel?s->vel:96)/2+(idx%4u==0?32:idx%2u==0?12:0)+(s->flags&SF_ACCENT?16:0);
 return clamp(strength,0,100)*3/4+(int)(h%25u);
}
static int gen_accent_velocity(int vel,int accent,int manual,unsigned idx){
 int change=accent/5+gen_amount(accent,250)+gen_amount(manual,150);
 if(idx%4u==0)change*=2;else if(idx%2u)change=-change;
 return clamp(vel+change,1,127);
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
enum { GEN_PHRASE=4, GEN_ORNAMENT=64, GEN_ECHO=128 }; /* Runtime-only step flags. */
static __attribute__((noinline,minsize)) int32_t scale_snap(const track_t *t,int32_t n);
static int gen_empty_rest(const step_t*s){return s->time==ST_REST||(s->time==ST_NOTE&&!s->n&&!s->hit);}
static int gen_single_pitch(const step_t*s){
 if(s->time!=ST_NOTE)return -1;
 if(s->n==1&&!s->hit)return s->note[0];
 if(!s->n&&s->hit&&!(s->hit&(s->hit-1u)))return DRUM_LANE_NOTE[__builtin_ctz(s->hit)];
 return -1;
}
static inline __attribute__((always_inline)) unsigned gen_lane_pitch(const step_t*s,unsigned k,unsigned lane){
 return s==&gn.event[k]&&((gn.lane_pitch_mask[k]>>lane)&1u)?gn.lane_pitch[k][lane]:DRUM_LANE_NOTE[lane];
}
static __attribute__((noinline,minsize)) unsigned gen_pitch_lanes(const step_t*s,unsigned k,int shift){
 unsigned fx=0;
 for(unsigned j=0;j<NLANE;j++)if((s->hit>>j)&1u){
  int original=(int)gen_lane_pitch(s,k,j),note=clamp(original+shift,24,108);
  if(note!=original)fx|=GF_OCTAVE;
  gn.lane_pitch[k][j]=(uint8_t)note;gn.lane_pitch_mask[k]|=(uint8_t)(1u<<j);
 }
 return fx;
}

/* Use a weak-beat gap just after an authored note, looking ahead up to one beat. */
static __attribute__((noinline,minsize)) int gen_ornament(track_t*t,step_t*s,unsigned at,unsigned len,uint32_t h){
 const step_t *steps=arp_preview_steps(t);
 int passing=(int)((h>>16)%100u)<gn.value[GN_MELODY][1];
 int echo=(int)((h>>8)%100u)<gn.value[GN_MELODY][3];
 if(!passing&&!echo)return 0;
 const step_t *before=&steps[at?at-1:len-1],*after=&steps[at+1<len?at+1:0];
 int note=gen_single_pitch(before);
 if(note<0||after->time==ST_TIE)return 0;
 unsigned flags=GEN_ORNAMENT|GEN_ECHO;
 if(passing)for(unsigned j=1;j<3&&gen_empty_rest(after);j++){
  if(++at==len)at=0;
  after=&steps[at+1==len?0:at+1];
 }
 int other=gen_single_pitch(after);
 if(passing&&other>=0){
  int low=note<other?note:other,high=note<other?other:note;
  int inner=scale_snap(t,(low+high)/2);
  if(inner<=low)inner=scale_snap(t,high-1);
  if(inner>low&&inner<high&&high-low<=7){note=inner;flags=GEN_ORNAMENT;}
  else if(!echo)return 0;
 }else if(!echo)return 0;
 *s=(step_t){.time=ST_NOTE,.n=1,.note={(uint8_t)note},.flags=(uint8_t)flags,.vel=48};
 return 1;
}
static __attribute__((noinline,minsize)) unsigned gen_pitch(track_t*t,step_t *s,unsigned idx,unsigned at){
 const step_t *steps=arp_preview_steps(t);
 int phrase=gn.value[GN_MELODY][0],octave=gn.value[GN_MELODY][2];
 unsigned fx=0;
 if(s->time!=ST_NOTE||(!phrase&&!octave))return 0;
 unsigned k=(unsigned)(t-trk);
 uint32_t roll=gen_roll(k,idx+512u,gen_epoch(k));
 int single=gen_single_pitch(s);
 if((int)((roll>>16)%100u)<phrase&&single>=0&&(s->hit||!(s->acc&1u))&&!(s->flags&SF_SLIDE)&&steps[at].time==ST_NOTE){
  unsigned end=at+1,len=(unsigned)t->p[P_SLEN];
  while(end<len&&gen_empty_rest(&steps[end]))end++;
  if(end==len&&steps[0].time!=ST_TIE){
   int note=single,degree=(note+120-t->p[P_ROOT])%12;
   if(degree){
    if(degree<=6)note=scale_snap(t,note-1);
    else do {note++;} while(scale_snap(t,note)!=note);
    note=clamp(note,0,127);
    if(note!=single){
     if(s->hit){unsigned lane=(unsigned)__builtin_ctz(s->hit);gn.lane_pitch[k][lane]=(uint8_t)note;gn.lane_pitch_mask[k]|=(uint8_t)(1u<<lane);}
     else s->note[0]=(uint8_t)note;
     s->flags|=GEN_PHRASE;fx|=GF_PHRASE;
    }
   }
  }
 }
 if((int)(roll%100u)<(octave<0?-octave:octave)){
  for(unsigned j=0;j<s->n;j++){int note=clamp(s->note[j]+(octave<0?-12:12),24,108);
   if(note!=s->note[j])fx|=GF_OCTAVE;s->note[j]=(uint8_t)note;}
  if(s->hit)fx|=gen_pitch_lanes(s,k,octave<0?-12:12);
 }
 return fx;
}
static __attribute__((noinline,minsize)) unsigned gen_note_effects(step_t*s,unsigned idx,uint32_t h,int selected,int kit,int drum,int fill){
 unsigned fx=0;
 int automatic=(selected&&gn.cue==GN_DROP?40:0)+(gn.cue==GN_BUILD?gen_progress()/2:0);
 int manual=selected?gn.value[GN_DYNAMICS][0]:0,accent=clamp(manual+automatic,0,100);
 if(accent){int old=s->vel?s->vel:96;s->vel=(uint8_t)gen_accent_velocity(old,accent,manual,idx);
  if(manual&&s->vel!=gen_accent_velocity(old,clamp(automatic,0,100),0,idx))fx|=GF_ACCENT;}
 int repeats=selected?gen_amount(gn.value[GN_RHYTHM][2],10):0;
 if(fill)repeats=900;
 if((int)((h>>8)%1000u)<repeats&&!(drum&&gn.protect&&(s->hit&3u))){
  unsigned before=step_ratchet(s);step_set_ratchet(s,2u+(h>>24)%3u);
  if(!fill&&selected&&gn.value[GN_RHYTHM][2]&&before!=step_ratchet(s))fx|=GF_REPEAT;
 }
 if(gen_authored_accent(s,kit))fx&=~(GF_ACCENT);
 return fx;
}
static __attribute__((noinline,minsize)) unsigned gen_thin(step_t*s,const step_t*source,unsigned idx,uint32_t h,int drum,int thin,int density,int manual_density){
 if(thin<=0||thin<gen_weak_rank(s,idx,h))return 0;
 unsigned old_time=s->time,old_n=s->n,old_hit=s->hit;
 if(drum&&gn.protect){s->hit&=3u;if(!s->hit)s->time=ST_REST;}
 else{s->n=s->hit=0;s->time=ST_REST;}
 return manual_density<0&&-density>=gen_weak_rank(source,idx,h)&&
        (old_time!=s->time||old_n!=s->n||old_hit!=s->hit)?GF_DENSITY:0;
}
static __attribute__((noinline,minsize)) unsigned gen_density_add(track_t*t,step_t*s,unsigned idx,unsigned len,int kit,int manual_density,int build_density,uint32_t h){
 if(kit){*s=(step_t){.time=ST_NOTE,.hit=1u<<3,.vel=48};return manual_density>0&&(int)(h%100u)>=build_density?GF_DENSITY:0;}
 const step_t *steps=arp_preview_steps(t);
 for(uint32_t j=0,at=idx;j<len;j++){at=at?at-1u:len-1u;const step_t *src=&steps[at];if(src->time==ST_NOTE&&(src->n||src->hit)){
  *s=*src;s->vel=(uint8_t)clamp((src->vel?src->vel:96)/2,1,64);
  s->acc=s->probability=s->cond=0;s->nudge=0;s->flags&=(uint8_t)~(SF_ACCENT|SF_SLIDE);step_set_ratchet(s,1);
  return manual_density>0?GF_DENSITY:0;
 }}
 return 0;
}
static __attribute__((noinline,minsize)) int gen_density_gap(const step_t*s){
 return s->time!=ST_NOTE||(!s->n&&!s->hit);
}
static __attribute__((noinline,minsize)) int gen_rotated(const step_t*a,const step_t*b){
 if(a->time!=b->time)return 1;
 if(a->time!=ST_NOTE)return 0;
 return a->n!=b->n||a->hit!=b->hit||a->acc!=b->acc||a->flags!=b->flags||
        a->vel!=b->vel||a->probability!=b->probability||a->cond!=b->cond||
        (a->n&&memcmp(a->note,b->note,a->n));
}
static __attribute__((noinline,minsize)) const step_t *gen_event(track_t *t,uint32_t idx) {
 const step_t *steps=arp_preview_steps(t);
 uint32_t k=(uint32_t)(t-trk),len=(uint32_t)t->p[P_SLEN],h=gen_random(k,idx);
 int kit=drum_engine(t->engine),drum=k==gn.drums&&kit;
 int fill=drum&&gen_fill_active();
 step_t *s=&gn.event[k];int selected=(gn.targets>>k)&1u,rot=selected?gn.value[GN_RHYTHM][1]:0;
 unsigned at=(idx+len+(rot%((int)len)))%len;
 unsigned fx=selected&&at!=idx&&gen_rotated(&steps[at],&steps[idx])?GF_ROTATE:0;gn.event_fx[k]=0;gn.lane_pitch_mask[k]=0;
 *s=steps[at];gn.event_valid[k]=1;
 if(!selected&&gn.cue!=GN_INTRO&&gn.cue!=GN_OUTRO&&gn.cue!=GN_BUILD&&!fill)return s;
 if(drum&&gn.protect)s->hit=(uint8_t)((s->hit&~3u)|(steps[idx].hit&3u));
 int manual_density=selected?gen_amount(gn.value[GN_RHYTHM][0],100):0;
 int build_density=drum&&gn.cue==GN_BUILD?gen_progress()/2:0;
 int density=manual_density+build_density;
 int thin=gen_activity(k);if(density<0&&-density>thin)thin=-density;
 if(thin>0)fx|=gen_thin(s,&steps[at],idx,h,drum,thin,density,manual_density);
 /* On an original rest, Passing gets first choice, then Echo, then Density. */
 if(!kit&&selected&&gen_empty_rest(&steps[at])&&gen_empty_rest(s)&&(idx&3u)&&
    gen_ornament(t,s,at,len,h)){
  if(thin>=gen_weak_rank(s,idx,h)){s->time=ST_REST;s->n=0;}
  else fx|=s->flags&GEN_ECHO?GF_ECHO:GF_PASSING;
  gn.event_fx[k]=(uint16_t)fx;
  return s;
 }
 /* At positive density, ties can re-articulate the held phrase. */
 if(!thin&&density>0&&gen_density_gap(s)&&(int)(h%100u)<density) {
  fx|=gen_density_add(t,s,idx,len,kit,manual_density,build_density,h);
 }
 if(!kit&&selected)fx|=gen_pitch(t,s,idx,at);
 if(s->time==ST_NOTE)fx|=gen_note_effects(s,idx,h,selected,kit,drum,fill);
 if(drum&&gn.protect) {
  const step_t *base=&steps[idx];s->hit=(uint8_t)((s->hit&~3u)|(base->hit&3u));
  if(base->hit&3u){s->time=ST_NOTE;s->vel=base->vel;s->acc=(uint8_t)((s->acc&~3u)|(base->acc&3u));step_set_ratchet(s,step_ratchet(base));s->flags=(uint8_t)((s->flags&~SF_ACCENT)|(base->flags&SF_ACCENT));fx&=~(GF_ACCENT|GF_REPEAT);}
 }
 if(fill)gen_fill_phrase(s,idx);
 gn.event_fx[k]=(uint16_t)fx;
 return s;
}
