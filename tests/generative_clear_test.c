/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void clear_fixture(unsigned cue){
 gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();
 gn.running=cue!=GN_READY;song.playing=gn.running;gn.cue=(uint8_t)cue;
 trk[0].p[P_SLEN]=16;trk[0].step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
 if(gn.running)seq_fire(&trk[0],0,div_samples(2),0);
 gn.targets=18;gn.muted=41;gn.span=16;gn.active_span=4;gn.meter=3;gn.follow=1;gn.interval=9;
 gn.lead[0]=2;gn.lead[1]=4;gn.drums=5;gn.protect=0;gn.page=GN_ROLES;
 gn.locked=1;gn.seed=0x12345678;gn.armed=1;gn.samples=123456;gn.step=29;gn.bar=3;gn.start=2;
 gn.pending=GN_OUTRO;
 for(unsigned i=0;i<2;i++){gn.overlay[i].active=1;gn.overlay[i].pending=i+1;gn.overlay[i].start=2;gn.overlay[i].end=6+i;}
 gn.tail_samples=1234;gn.tail_quiet=567;gn.tail_clear=cue==GN_TAIL?33:0;gn.finish=cue==GN_TAIL;
 for(unsigned k=0;k<NTRK;k++){
  gn.pass[k]=11+k;gn.lock_epoch[k]=23+k;gn.event_valid[k]=1;
  gn.melody_pos[k]=(int8_t)((int)(k%3)-1);gn.melody_section[k]=k+8;
  gn.fade[k]=(uint16_t)(k*FS/6);gn.break_fade[k]=(uint16_t)(k*FS/7);gn.gain[k]=k*4000;
 }
 for(unsigned p=0;p<4;p++)for(unsigned c=0;c<4;c++)gn.value[p][c]=(int16_t)(gen_bipolar(p,c)?-GN_MAX[p][c]:GN_MAX[p][c]);
 gn_ui.guide=2;gn_ui.track_down=4;gn_ui.track_long=0;gn_ui.track_at[2]=1000;
 song.sel=4;song.g[G_BPM]=137;gn.dirty=0;
}
int main(void){
 int bad=0,states=1,notes=1,settings=1,uiState=1;
 for(unsigned cue=GN_READY;cue<GN_NCUE;cue++){
  clear_fixture(cue);gen_t expected;memcpy(&expected,&gn,sizeof expected);
  track_t tracks[NTRK];memcpy(tracks,trk,sizeof tracks);
  unsigned char oldSong[sizeof song],oldUi[sizeof gn_ui],oldVis[sizeof gv];
  memcpy(oldSong,&song,sizeof song);memcpy(oldUi,&gn_ui,sizeof gn_ui);memcpy(oldVis,&gv,sizeof gv);uint32_t oldRng=rng_state;
  memset(expected.value,0,sizeof expected.value);memset(expected.melody_pos,0,sizeof expected.melody_pos);memset(expected.melody_section,0,sizeof expected.melody_section);memset(expected.event_valid,0,sizeof expected.event_valid);expected.dirty=1;
  gen_key(GN_WHITE[11]);
  states&=!memcmp(&expected,&gn,sizeof gn);
  notes&=!memcmp(tracks,trk,sizeof tracks);
  settings&=!memcmp(oldSong,&song,sizeof song)&&rng_state==oldRng;
  uiState&=!memcmp(oldUi,&gn_ui,sizeof gn_ui)&&!memcmp(oldVis,&gv,sizeof gv);
 }
 bad+=check("CLEAR: only effect values, pitch positions and caches reset in every cue and READY",states);
 bad+=check("CLEAR: sounding notes, source notes, authored timing and presets stay untouched",notes);
 bad+=check("CLEAR: BPM, selected track, transport, project state and RNG stay untouched",settings);
 bad+=check("CLEAR: view, history and pending track-key gestures stay untouched",uiState);
 clear_fixture(GN_MAIN);gn.pending=0;gn.overlay[0].active=0;gn.locked=0;gn.targets=1;
 trk[0].step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
 step_set_ratchet(&gn.event[0],4);gn.event_valid[0]=1;trk[0].rat_left=3;trk[0].rat_pos=div_samples(2);trk[0].fire_idx=0;
 unsigned hits=trk[0].hits;gen_key(GN_WHITE[11]);seq_ratchet(&trk[0],div_samples(2));
 bad+=check("CLEAR: future generated repeats cannot keep using the cached transform",trk[0].hits==hits&&!trk[0].rat_left);
 step_set_ratchet(&trk[0].step[0],2);trk[0].rat_left=1;trk[0].rat_pos=div_samples(2)/2;
 hits=trk[0].hits;gen_key(GN_WHITE[11]);seq_ratchet(&trk[0],div_samples(2));
 bad+=check("CLEAR: authored source repeats continue normally",trk[0].hits>hits&&!trk[0].rat_left);
 gn.muted=1;gen_stopped();int stopped=gn.muted==1&&gn.cue==GN_READY&&!gn.running;
 gn.muted=1;gen_exit();bad+=check("CLEAR: STOP preserves mutes and mode exit still resets the session",stopped&&!gn.on&&!gn.running&&!gn.muted);
 printf("Generative Clear Effects: %s\n",bad?"FAILED":"passed");return !!bad;
}
