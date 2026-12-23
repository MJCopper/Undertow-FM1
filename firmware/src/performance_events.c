/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static __attribute__((noinline,minsize)) unsigned gen_effect_marks(track_t*t,const step_t*s,unsigned idx,unsigned k,int triggered,int nudge){
 unsigned fx=gn.event_fx[k];
 if(!triggered)return fx&(GF_DENSITY|GF_ROTATE);
 const step_t *source=arp_preview_steps(t);
 int authored=source[idx].time==ST_NOTE?source[idx].nudge:0;
 int combined=clamp(authored+nudge,-31,31);
 if(nudge&&combined!=clamp(authored,-31,31)&&(combined>=0||(t->nud&NUD_DONE)))fx|=GF_TIMING;
 if((gn.targets>>k)&1u){
  if(gn.value[GN_DYNAMICS][1]){
   int original=t->p[P_SGATE],effective=gen_gate(t,original);
   if(original<112&&!drum_engine(t->engine))original+=((112-original)*gen_drop_level())>>8;
   if(s->flags&GEN_ORNAMENT){if(original>32)original=32;if(effective>32)effective=32;}
   if((gn.long_gate&(1u<<k))||(!t->seq_hold&&original!=effective))fx|=GF_GATE;
  }
  if(gn.value[GN_DYNAMICS][3])fx|=GF_FILTER;
  if(gn.value[GN_SPACE][0])fx|=GF_THROW;
  if(gn.value[GN_SPACE][2])fx|=GF_REVERB;
  if(gn.value[GN_SPACE][3])fx|=GF_STEREO;
 }
 if(gn.value[GN_SPACE][1])fx|=GF_FEEDBACK;
 return fx;
}
/* Observe the final trigger decision, after chance/conditions and note masks.
 * No random calls, allocations, rendering or playback writes. */
static __attribute__((noinline,minsize)) void gen_observe(track_t*t,const step_t*s,unsigned idx,unsigned skip){
 if(!gn.on||!gn.running)return;
 unsigned k=(unsigned)(t-trk),page=idx/16u;
 if(gv.page[k]!=page)gen_vis_clear(k);
 gv.page[k]=(uint8_t)page;gv.cursor[k]=(uint8_t)(idx%16u);gv.dirty|=(uint8_t)(k==gv.focus?3:1);
 const step_t*src=&arp_preview_steps(t)[idx];gen_cell_t*c=&gv.cell[k][idx%16u];
 unsigned hit=s->hit&~(skip>>8),notes=((1u<<s->n)-1u)&~skip;
 unsigned triggered=s->time==ST_NOTE&&!(skip&SEQ_MISS)&&(notes||hit);
 int nudge=triggered?gen_nudge(t,idx):0;
 c->flags=GV_VALID|(src->time==ST_NOTE&&(src->n||src->hit)?GV_SOURCE:0)|
  (skip&SEQ_MISS?GV_MISS:0)|(s->time==ST_TIE?GV_TIE:0)|
  (triggered?GV_TRIGGER:0)|
  (triggered&&step_ratchet(s)>1?GV_REPEAT:0)|(s->flags&GEN_ORNAMENT?GV_ORNAMENT:0)|(triggered&&(nudge||s->nudge)?GV_LATE:0);
 c->pitch=(uint8_t)(drum_engine(t->engine)?hit:t->seq_n?t->seq_notes[0]:s->note[0]);
 c->fx=(uint16_t)gen_effect_marks(t,s,idx,k,triggered,nudge);
 /* The high bit denotes Echo on ornaments, or Phrase End on original notes. */
 if((s->flags&GEN_ECHO)||(triggered&&(s->flags&GEN_PHRASE)))c->pitch|=128u;
}
static __attribute__((noinline,minsize)) void gen_density_rearticulate(track_t*t,const step_t*s,unsigned idx,unsigned skip){
 unsigned k=trk_index(t),len=(unsigned)t->p[P_SLEN];
 if(!gn.on||!gn.running||!(gn.event_fx[k]&GF_DENSITY)||s->time!=ST_NOTE||(skip&SEQ_MISS))return;
 int rot=gn.value[GN_RHYTHM][1];unsigned at=(idx+len+rot%(int)len)%len;
 if(arp_preview_steps(t)[at].time==ST_TIE&&((((1u<<s->n)-1u)&~skip)||(s->hit&~(skip>>8))))seq_release(t);
}
/* (Undertow) step idx plays now: its trig condition and chance (ahead: it is played early, its pass not begun), its
 * automation and locks, then its notes (seq_step) */
