/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static struct {gen_t g;int16_t global[NELEM(song.g)],params[NTRK][P_COUNT];unsigned sel;int master;} keep;
static void save_controls(void){
 memcpy(&keep.g,&gn,sizeof gn);memcpy(keep.global,song.g,sizeof song.g);keep.sel=song.sel;keep.master=song.master_q12;
 for(unsigned k=0;k<NTRK;k++)memcpy(keep.params[k],trk[k].p,sizeof trk[k].p);
}
static int controls_ok(void){
 int ok=!memcmp(keep.g.value,gn.value,sizeof gn.value)&&!memcmp(keep.g.lead,gn.lead,sizeof gn.lead)&&!memcmp(keep.g.lock_epoch,gn.lock_epoch,sizeof gn.lock_epoch);
 ok&=gn.targets==keep.g.targets&&gn.muted==keep.g.muted&&gn.locked==keep.g.locked&&gn.seed==keep.g.seed;
 ok&=gn.page==keep.g.page&&gn.span==keep.g.span&&gn.meter==keep.g.meter&&gn.follow==keep.g.follow&&gn.interval==keep.g.interval&&gn.drums==keep.g.drums&&gn.protect==keep.g.protect;
 ok&=song.sel==keep.sel&&song.master_q12==keep.master&&!memcmp(keep.global,song.g,sizeof song.g);
 for(unsigned k=0;k<NTRK;k++)ok&=!memcmp(keep.params[k],trk[k].p,sizeof trk[k].p);
 return ok;
}
static void transport_fixture(void){
 gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();
 for(unsigned k=0;k<NTRK;k++){
  trk[k].p[P_SLEN]=16;trk[k].p[P_LEVEL]=75+k;trk[k].p[P_MUTE]=k==3;
  trk[k].p[P_DLY]=k*4;trk[k].p[P_REV]=k*3;
  for(unsigned j=0;j<16;j++)trk[k].step[j]=(step_t){.time=ST_NOTE,.n=1,.note={60+k},.vel=80};
 }
 gen_request(GN_INTRO);seq_start();gn.cue=GN_MAIN;
 gn.targets=42;gn.muted=17;gn.locked=1;gn.seed=1234;gn.page=GN_SPACE;gn.span=4;gn.meter=2;gn.interval=7;gn.lead[0]=1;gn.lead[1]=3;gn.drums=5;
 for(unsigned p=0;p<4;p++)for(unsigned c=0;c<4;c++)gn.value[p][c]=GN_MAX[p][c]<20?GN_MAX[p][c]:20;
 for(unsigned k=0;k<NTRK;k++){gn.lock_epoch[k]=k+7;gn.fade[k]=(gn.muted>>k)&1u?FS:0;}
 song.g[G_BPM]=137;song.sel=4;song.master_q12=3500;
 save_controls();
}
static void transport_bars(unsigned n){for(unsigned i=0;i<n*GN_METER[gn.meter];i++)gen_tick(100,100);}
int main(void){
 int bad=0;transport_fixture();gen_request(GN_FILL);gen_request(GN_BREAK);gen_request(GN_OUTRO);gn.cue_fade=1234;gn.break_fade[0]=FS/2;
 gn.fade[1]=FS/3;uint16_t beforeFades[NTRK];memcpy(beforeFades,gn.fade,sizeof beforeFades);
 play_press();events_block(CTL);
 bad+=check("TRANSPORT: PLAY STOP preserves macros, mutes, volume, tempo, selection, LOCK and roles",controls_ok()&&gn.on&&!gn.running&&gn.cue==GN_READY&&!memcmp(beforeFades,gn.fade,sizeof beforeFades));
 int cleared=!gn.pending&&!gn.armed&&!gn.finish&&!gn.tail_clear&&!gn.cue_fade;
 for(unsigned k=0;k<NTRK;k++)cleared&=!gn.break_fade[k]&&!trk[k].rat_left&&!trk[k].nud&&!trk[k].seq_n;
 for(unsigned i=0;i<2;i++)cleared&=!gn.overlay[i].active&&!gn.overlay[i].pending;
 bad+=check("TRANSPORT: STOP still releases notes and cancels queued/transient actions",cleared);
 uint16_t fades[NTRK];memcpy(fades,gn.fade,sizeof fades);gen_key(GN_WHITE[0]);events_block(CTL);
 bad+=check("TRANSPORT: INTRO restart retains all controls and mute fade positions",controls_ok()&&gn.running&&gn.cue==GN_INTRO&&!memcmp(fades,gn.fade,sizeof fades));
 gn.cue=GN_MAIN;int32_t audio[CTL];for(unsigned i=0;i<CTL;i++)audio[i]=10000;gen_audio(0,audio,CTL,0);int silent=1;for(unsigned i=0;i<CTL;i++)silent&=!audio[i];
 bad+=check("TRANSPORT: a latched fully muted track stays silent on restart",silent);
 gen_request(GN_INTRO);transport_bars(1);int intro=controls_ok()&&gn.cue==GN_INTRO;transport_bars(gn.span);
 bad+=check("TRANSPORT: queued INTRO and its completion preserve settings",intro&&controls_ok()&&gn.cue==GN_MAIN);
 gen_request(GN_OUTRO);transport_bars(1);int outro=controls_ok()&&gn.cue==GN_OUTRO;transport_bars(gn.span);
 bad+=check("TRANSPORT: OUTRO and TAIL preserve settings",outro&&controls_ok()&&gn.cue==GN_TAIL);
 int32_t out[2*CTL];for(unsigned i=0;i<FS*10u/CTL&&song.playing;i++){memset(out,0,sizeof out);gen_tail_audio(out,CTL);gen_clock(0);}
 bad+=check("TRANSPORT: completed OUTRO returns READY without resetting controls",controls_ok()&&gn.cue==GN_READY&&!song.playing&&!gn.running);
 gen_key(GN_WHITE[0]);events_block(CTL);bad+=check("TRANSPORT: INTRO after completed OUTRO keeps the same performance setup",controls_ok()&&gn.cue==GN_INTRO);
 gen_clear_effects();int clear=1;for(unsigned p=0;p<4;p++)for(unsigned c=0;c<4;c++)clear&=!gn.value[p][c];
 bad+=check("TRANSPORT: explicit Clear Effects still resets only macros",clear&&gn.muted==17&&gn.targets==42&&song.g[G_BPM]==137&&song.sel==4);
 gen_exit();gen_enter();bad+=check("TRANSPORT: leaving and re-entering still creates a fresh session",!gn.muted&&!gn.locked&&!gn.value[GN_SPACE][0]);
 for(unsigned phase=0;phase<3;phase++){
  transport_fixture();gn.span=1;gen_request(GN_OUTRO);transport_bars(2);
  int tail=gn.cue==GN_TAIL&&song.playing;
  gn.tail_clear=phase==0?0:phase==1?1:33;gn.finish=phase==2;
  gen_key(GN_WHITE[0]);
  int intro=gn.cue==GN_INTRO&&!gn.pending&&!gn.tail_clear&&!gn.finish&&gen_progress()==0;
  int gains=1;for(unsigned k=0;k<NTRK;k++)gains&=gen_gain(k)==(k==gn.drums?80:0);
  events_block(CTL);
  bad+=check("TRANSPORT: INTRO during OUTRO tail starts at intro levels without a MAIN burst",
             tail&&intro&&gains&&song.playing&&gn.running&&gn.cue==GN_INTRO&&!gn.finish);
  int32_t lead[CTL],drums[CTL];for(unsigned i=0;i<CTL;i++)lead[i]=drums[i]=10000;
  gn.gain[1]=gn.gain[5]=0;gen_audio(1,lead,CTL,0);gen_audio(5,drums,CTL,0);
  int lead_silent=1;for(unsigned i=0;i<CTL;i++)lead_silent&=lead[i]==0;
  bad+=check("TRANSPORT: restarted INTRO mutes the lead while bringing in drums",
             lead_silent&&drums[CTL-1]>0);
  transport_bars(1);
  bad+=check("TRANSPORT: INTRO interrupted from the tail completes normally",gn.cue==GN_MAIN);
 }
 gen_exit();printf("Generative transport retention: %s\n",bad?"FAILED":"passed");return !!bad;
}
