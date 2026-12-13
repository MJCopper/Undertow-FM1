/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void fresh(void) {gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();}
static void hold_play(void) {btn_down(B_PLAY);frame();frames(640);btn_up(B_PLAY);frame();}
static void key(uint32_t n) {key_down(n);frame();key_up(n);frame();}
static void material(void) {
 for(uint32_t k=0;k<NTRK;k++) {
  trk[k].p[P_SLEN]=16;trk[k].p[P_AMODE]=0;
  for(uint32_t j=0;j<16;j++)trk[k].step[j]=(step_t){.time=ST_REST};
  if(k<3)for(uint32_t j=0;j<16;j+=4)trk[k].step[j]=(step_t){.time=ST_NOTE,.n=1,.note={60+k*4+j/4},.vel=80};
 }
 for(uint32_t j=0;j<16;j++)if(j%2==0)trk[5].step[j]=(step_t){.time=ST_NOTE,.hit=(j%4==0?1:8)|(j==4||j==12?2:0),.vel=95};
}
static void bars(uint32_t n) {for(uint32_t j=0;j<n*GN_METER[gn.meter];j++)gen_tick(100,100);}
/* Fork before transport start: both renderers inherit identical DSP/RNG state.
 * Compare every PCM word and DAC low bit, with real effects enabled. */
static int neutral_render(void) {
 int fds[2];if(pipe(fds))return 0;pid_t child=fork();if(child<0)return 0;
 if(!child){close(fds[0]);gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();for(unsigned k=0;k<NTRK;k++)gn.gain[k]=32768;
  for(unsigned j=0;j<2048;j++){int32_t out[2*CTL];mix_block(out,CTL);if(write(fds[1],out,sizeof out)!=sizeof out||write(fds[1],dac_lo,2*CTL)!=2*CTL)_exit(2);}_exit(0);}
 close(fds[1]);seq_start();int same=1;
 for(unsigned j=0;j<2048;j++){int32_t out[2*CTL],other[2*CTL];uint8_t low[2*CTL];mix_block(out,CTL);
  unsigned char *dst=(unsigned char*)other;size_t at=0;while(at<sizeof other){ssize_t n=read(fds[0],dst+at,sizeof other-at);if(n<=0){same=0;break;}at+=n;}
  at=0;while(at<sizeof low){ssize_t n=read(fds[0],low+at,sizeof low-at);if(n<=0){same=0;break;}at+=n;}
  same&=!memcmp(out,other,sizeof out)&&!memcmp(dac_lo,low,sizeof low);
 }close(fds[0]);int status;waitpid(child,&status,0);seq_stop();return same&&WIFEXITED(status)&&!WEXITSTATUS(status);
}
int main(void) {
 int bad=0;
 /* Exercise held frames, not just down/up edges: ticks are microseconds here,
  * and 24 ticks/us on the device. A tap must never meet the hold threshold. */
 for(uint32_t ms=16;ms<=560;ms+=136) {
  fresh();material();btn_down(B_PLAY);frame();frames(ms);
  bad+=check("GEN: short PLAY stays outside Performance until release",!gn.on&&!song.playing&&!transport_req);
  btn_up(B_PLAY);frame();events_block(CTL);
  bad+=check("GEN: short PLAY release starts normal playback",song.playing&&!gn.on);
 }
 fresh();material();btn_down(B_PLAY);frame();frames(576);frame();
 bad+=check("GEN: 592 ms held is below the Performance threshold",!gn.on&&!song.playing&&!transport_req);
 frame();bad+=check("GEN: 608 ms held enters stopped Performance",gn.on&&gn.cue==GN_READY&&!song.playing&&!transport_req);
 btn_up(B_PLAY);frame();bad+=check("GEN: releasing a true hold does not start playback",gn.on&&!song.playing&&!transport_req);
 fresh();material();host_ticks=UINT32_MAX-300000u;hold_play();
 bad+=check("GEN: PLAY hold survives hardware timer wrap",gn.on&&gn.cue==GN_READY&&!song.playing);
 fresh();material();
 btn_down(B_PLAY);frame();
 bad+=check("GEN: stopped PLAY press does not start audio",!song.playing&&!transport_req&&!gn.on);
 frames(640);bad+=check("GEN: hold PLAY enters READY without a start",gn.on&&!gn.running&&gn.cue==GN_READY&&!song.playing&&!transport_req);
 btn_up(B_PLAY);frame();bad+=check("GEN: long-press release cannot become a tap",!song.playing&&!transport_req);
 key(0);events_block(CTL);bad+=check("GEN: INTRO starts the transport and cue",song.playing&&gn.running&&gn.cue==GN_INTRO);
 bars(7);bad+=check("GEN: default INTRO remains active through seven bars",gn.cue==GN_INTRO);
 bars(1);bad+=check("GEN: default INTRO lasts eight bars",gn.cue==GN_MAIN&&gn.bar==8);
 gen_request(GN_BUILD);bad+=check("GEN: cues wait for the next bar",gn.cue==GN_MAIN&&gn.pending==GN_BUILD);
 bars(1);bad+=check("GEN: BUILD launches at the bar",gn.cue==GN_BUILD&&!gn.pending);
 bars(8);bad+=check("GEN: BUILD completes with DROP",gn.cue==GN_DROP);
 bars(1);bad+=check("GEN: DROP returns to MAIN",gn.cue==GN_MAIN);
 gen_request(GN_BUILD);gen_request(GN_OUTRO);gen_request(GN_OUTRO);
 bad+=check("GEN: latest cue replaces pending; same pending cue cancels",!gn.pending);
 gen_request(GN_OUTRO);bars(1);bars(8);events_block(CTL);
 bad+=check("GEN: OUTRO waits for effect tails",song.playing&&gn.cue==GN_TAIL);
 int32_t tail[2*CTL];for(unsigned j=0;j<FS*9/CTL&&song.playing;j++)mix_block(tail,CTL);
 bad+=check("GEN: OUTRO stops and stays READY",!song.playing&&gn.on&&gn.cue==GN_READY&&!gn.pending&&!gn.overlay[0].active);
 hold_play();bad+=check("GEN: hold PLAY exits stopped",!gn.on&&!song.playing);
 fresh();material();gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();
 int curve=gen_amount(63,63)==63&&gen_amount(-63,63)==-63&&gen_amount(0,100)==0&&gen_amount(50,100)==25&&gen_amount(-50,100)==-25&&gen_amount(100,100)==100&&gen_amount(-100,100)==-100;
 for(int v=-99;v<=100;v++)curve&=gen_amount(v,100)>=gen_amount(v-1,100);
 bad+=check("GEN: response curves are monotonic, gentle and retain both extremes",curve);
 int rangeLimits=1;for(unsigned p=0;p<4;p++)for(unsigned c=0;c<4;c++){
  gn.page=(uint8_t)p;gen_knob(c,1000);rangeLimits&=gn.value[p][c]==GN_MAX[p][c];
  gen_knob(c,-2000);rangeLimits&=gn.value[p][c]==(gen_bipolar(p,c)?-GN_MAX[p][c]:0);
 }bad+=check("GEN: every encoder obeys the shared musical range",rangeLimits);gen_restore();
 gn.page=GN_MELODY;gen_knob(1,100);bad+=check("GEN: Distance clamps to twelve semitones",gn.value[GN_MELODY][1]==12);
 gn.page=GN_RHYTHM;gen_knob(3,-100);int early=1,seenEarly=0;
 for(unsigned j=0;j<16;j++){int n=gen_nudge(&trk[0],j);early&=n>=-8&&n<=0;seenEarly|=n<0;}
 bad+=check("GEN: negative Timing produces bounded early shifts",early&&seenEarly);
 track_t*timed=&trk[0];timed->p[P_DIR]=DIR_FWD;unsigned next=4;
 while(next<16&&!gen_nudge(timed,next))next++;
 timed->seq_idx=(uint8_t)(next-1);timed->nud=0;seq_enter(timed,div_samples(2),16);
 bad+=check("GEN: early Timing schedules the next step before its boundary",next<16&&(timed->nud&NUD_EARLY)&&timed->early_idx==next&&timed->early_at<step_samples(timed,div_samples(2),next-1));
 gen_restore();gn.value[GN_DYNAMICS][1]=32;timed->p[P_SGATE]=64;seq_fire(timed,0,div_samples(2),0);
 bad+=check("GEN: half Gate travel adds sixteen units then restores the source",gv.cell[0][0].gate==80&&timed->p[P_SGATE]==64);
 gen_restore();char value[24];gn.page=GN_RHYTHM;gn.value[0][2]=50;gen_value(value,2,&gn);
 bad+=check("GEN: Repeats displays its actual curved probability",str_eq(value,"25"));
 gn.page=GN_DYNAMICS;gn.value[GN_DYNAMICS][1]=-32;gen_value(value,1,&gn);bad+=check("GEN: Gate displays its signed effective offset",str_eq(value,"-16"));
 seq_stop();gen_exit();
 fresh();material();press(B_PLAY);events_block(CTL);bad+=check("GEN: normal PLAY tap still starts",song.playing&&!gn.on);
 hold_play();bad+=check("GEN: holding from playback stops then enters",gn.on&&!song.playing);
 for(uint32_t k=0;k<27;k++) {key_down(k);keyboard_block();key_up(k);keyboard_block();}
 bad+=check("GEN: keyboard controls cannot sound notes or MIDI",!gates()&&!trk[0].nheld);
 fresh();material();gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();
 project_t before,after;project_capture(&before);step_t stored[NTRK][NSTEP];for(uint32_t k=0;k<NTRK;k++)memcpy(stored[k],trk[k].step,sizeof stored[k]);
 int neutral=1;for(uint32_t k=0;k<NTRK;k++)for(uint32_t j=0;j<16;j++)neutral&=!memcmp(gen_event(&trk[k],j),&trk[k].step[j],sizeof(step_t));
 bad+=check("GEN: neutral event overlay is byte-identical",neutral);
 uint32_t first=gen_random(0,3);gn.pass[0]=4;
 bad+=check("GEN: variation repeats for four passes",gen_random(0,3)==first);
 gn.pass[0]=5;bad+=check("GEN: variation refreshes on the fifth pass",gen_random(0,3)!=first);gn.pass[0]=0;
 gn.targets=63;gn.value[GN_RHYTHM][0]=80;gn.value[GN_RHYTHM][1]=-3;gn.value[GN_RHYTHM][2]=90;gn.value[GN_RHYTHM][3]=8;
 gn.value[GN_MELODY][0]=100;gn.value[GN_MELODY][1]=12;gn.value[GN_MELODY][2]=1;
 gn.value[GN_DYNAMICS][0]=80;gn.value[GN_DYNAMICS][1]=-22;gn.value[GN_DYNAMICS][2]=90;gn.value[GN_DYNAMICS][3]=60;
 gn.value[GN_SPACE][0]=70;gn.value[GN_SPACE][1]=80;gn.value[GN_SPACE][2]=75;gn.value[GN_SPACE][3]=100;
 uint32_t synthesis_rng=rng_state;int deterministic=1,anchors=1,bounded=1;gn.locked=1;for(uint32_t k=0;k<NTRK;k++)gn.lock_epoch[k]=2;
 for(uint32_t j=0;j<16;j++) {
  step_t a=*gen_event(&trk[0],j);gn.bar+=7;gn.pass[0]+=13;step_t b=*gen_event(&trk[0],j);deterministic&=!memcmp(&a,&b,sizeof a);
  const step_t *d=gen_event(&trk[5],j);anchors&=(d->hit&3)==(trk[5].step[j].hit&3);bounded&=step_ratchet(d)<=4;
  bounded&=gen_nudge(&trk[0],j)>=0&&gen_nudge(&trk[0],j)<=8;
 }
 bad+=check("GEN: LOCK is deterministic; drum anchors and limits hold",deterministic&&anchors&&bounded);
 bad+=check("GEN: event transformations leave synthesis RNG untouched",rng_state==synthesis_rng);
 int16_t params[NTRK][P_COUNT];for(uint32_t k=0;k<NTRK;k++)memcpy(params[k],trk[k].p,sizeof params[k]);int feedback=song.g[G_DFDBK];
 gen_on();bad+=check("GEN: effective parameters change only within the render block",memcmp(params[0],trk[0].p,sizeof params[0])!=0);gen_off();
 int restored=song.g[G_DFDBK]==feedback;for(uint32_t k=0;k<NTRK;k++)restored&=!memcmp(params[k],trk[k].p,sizeof params[k]);
 project_capture(&after);int immutable=!memcmp(&before,&after,sizeof before);
 for(uint32_t k=0;k<NTRK;k++)immutable&=!memcmp(stored[k],trk[k].step,sizeof stored[k]);
 bad+=check("GEN: source steps and captured project remain unchanged",restored&&immutable);
 gen_restore();gen_on();gen_off();bad+=check("GEN: RESTORE neutralises macros and pending state",!gn.locked&&!gn.pending&&gn.cue==GN_MAIN&&gn.value[0][0]==0);
 gn.value[GN_SPACE][0]=80;gen_on();trk[0].p[P_DLY]=15;gen_off();gen_restore();
 bad+=check("GEN: removing the overlay preserves an intervening manual source edit",trk[0].p[P_DLY]==15);
 for(uint32_t meter=0;meter<4;meter++) {
  seq_stop();gn.meter=meter;gn.span=2;gen_request(GN_INTRO);seq_start();bars(2);
  bad+=check("GEN: cue length follows configured meter",gn.cue==GN_MAIN&&gn.bar==2);
 }
 seq_stop();gn.page=GN_ROLES;gen_knob(0,2);gen_knob(1,2);gn.page=GN_FORM;gen_knob(2,1);gen_knob(3,4);
 bad+=check("GEN: roles and FOLLOW are session settings",gn.lead[0]==2&&gn.lead[1]==3&&gn.follow&&gn.interval==8);
 gen_request(GN_INTRO);seq_start();uint32_t old_meter=gn.meter;gen_knob(1,1);bad+=check("GEN: meter cannot change under a running cue",gn.meter==old_meter);
 fresh();material();gen_enter();gen_request(GN_INTRO);seq_start();gn.cue=GN_MAIN;gn.value[GN_RHYTHM][2]=100;
 gen_request(GN_OUTRO);press(B_PLAY);events_block(CTL);
 bad+=check("GEN: PLAY stops and cancels every pending action",!song.playing&&!gn.pending&&gn.cue==GN_READY&&!gates());
 fresh();ui.menu=1;hold_play();bad+=check("GEN: long PLAY in a menu never enters the mode",!gn.on);ui.menu=0;
 fresh();gen_enter();project_capture(&before);project_restore_runtime(&before);bad+=check("GEN: project restore exits and clears the overlay",!gn.on&&!gn.running&&!song.playing);
 fresh();material();gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();
 int32_t unity[32],original[32];for(uint32_t i=0;i<32;i++)unity[i]=original[i]=(int32_t)i*317-4000;
 gn.gain[0]=32768;gen_audio(0,unity,32);bad+=check("GEN: neutral audio gain is bit-identical",!memcmp(unity,original,sizeof unity));
 fresh();material();gen_enter();gen_request(GN_INTRO);seq_start();gen_key(14);
 bad+=check("GEN: FILL queues for the next bar",gn.overlay[0].pending==1&&!gn.overlay[0].active);
 bars(1);bad+=check("GEN: FILL runs for exactly one bar",gn.overlay[0].active&&gn.bar==gn.overlay[0].start);bars(1);bad+=check("GEN: FILL ends automatically",!gn.overlay[0].active);
 gen_request(GN_BREAK);bars(1);bad+=check("GEN: BREAK queues selected attenuation without an instant gain jump",gn.overlay[1].active&&gn.cue==GN_INTRO);bars(1);bad+=check("GEN: BREAK ends without replacing INTRO",!gn.overlay[1].active&&gn.cue==GN_INTRO);
 /* HOLD loops chains but leaves the stored SONG mode untouched. FOLLOW ends ONCE. */
 for(uint32_t follow=0;follow<2;follow++) {
  fresh();material();trk[0].p[P_SLEN]=4;uint8_t rec[BK_REC];bk_pack(rec,&trk[0]);pool_put(0,rec);
  trk[0].step[0].note[0]=67;bk_pack(rec,&trk[0]);pool_put(1,rec);
  lists.ent[0][0][0]=1;lists.ent[0][0][1]=REPS_CHAIN;lists.ent[0][1][0]=2;lists.cur[0]=0;lists.song=SONG_ONCE;pat_load(&trk[0],0);
  gen_enter();gn.follow=follow;gen_request(GN_INTRO);seq_start();int visited=0;int32_t out[2*CTL];
  for(uint32_t j=0;j<4000;j++){bank_poll();song_poll();visited|=1u<<lists.cur[0];mix_block(out,CTL);}
  bad+=check(follow?"GEN: FOLLOW honours SONG ONCE and returns READY":"GEN: HOLD plays both chain parts without changing SONG",follow?(!song.playing&&gn.cue==GN_READY):(song.playing&&(visited&3)==3&&lists.song==SONG_ONCE));
 }
 fresh();material();song.g[G_CLOCK]=1;events_block(CTL);gen_enter();gen_request(GN_INTRO);transport_req=1;events_block(CTL);
 for(uint32_t j=0;j<110;j++){fm1_ms+=21;midi_enqueue(0x0fu|(0xF8u<<8),1);events_block(CTL);}
 bad+=check("GEN: external MIDI clock advances performance bars",gn.running&&gn.bar>=1);
 fm1_ms+=600;events_block(CTL);bad+=check("GEN: clock loss stops generated notes and returns READY",!song.playing&&gn.cue==GN_READY&&!gn.pending);
 gen_key(0);events_block(CTL);for(uint32_t j=0;j<110;j++){fm1_ms+=21;midi_enqueue(0x0fu|(0xF8u<<8),1);events_block(CTL);}
 bad+=check("GEN: INTRO recovers after external clock loss",gn.running&&song.playing&&gn.bar>=1);
 fresh();btn_down(B_PLAY);frame();project_transfer_busy=1;frames(640);project_transfer_busy=0;frame();btn_up(B_PLAY);frame();
 bad+=check("GEN: a hold spanning a file transfer cannot trigger later",!gn.on&&!transport_req);gen_exit();
 fresh();material();for(unsigned k=0;k<NTRK;k++){trk[k].p[P_DLY]=30;trk[k].p[P_REV]=20;}
 bad+=check("GEN: full neutral render and DAC low bits match normal playback",neutral_render());
 fresh();material();gen_enter();press(B_PLAY);events_block(CTL);
 bad+=check("GEN: READY PLAY explains INTRO without starting",gn_ui.intro_hint&&!song.playing&&!gn.armed);
 gen_request(GN_INTRO);seq_start();gen_restore();gen_request(GN_FILL);gen_request(GN_BUILD);
 bad+=check("GEN: BUILD and FILL queue independently",gn.pending==GN_BUILD&&gn.overlay[0].pending==1&&!gn.overlay[0].active);
 gen_request(GN_FILL);gen_request(GN_FILL);bad+=check("GEN: repeating pending FILL adds a bar",gn.pending==GN_BUILD&&gn.overlay[0].pending==3);
 trk[0].step[0].vel=80;gn.value[GN_DYNAMICS][0]=25;int gentle=gen_event(&trk[0],0)->vel;gn.value[GN_DYNAMICS][0]=100;
 bad+=check("GEN: accents increase gradually without binary accent flags",gentle==90&&gen_event(&trk[0],0)->vel==120&&!(gen_event(&trk[0],0)->flags&SF_ACCENT));
 gn.value[GN_DYNAMICS][0]=0;gn.cue=GN_BUILD;gn.step=48;gn.start=0;gn.active_span=4;
 bad+=check("GEN: BUILD increases accents automatically",gen_event(&trk[0],0)->vel>80);gen_restore();
 step_t weak={.time=ST_NOTE,.n=1,.vel=35},strong={.time=ST_NOTE,.n=1,.vel=110,.flags=SF_ACCENT};
 int ranked=1;for(unsigned h=0;h<100;h++)ranked&=gen_weak_rank(&weak,3,h)<gen_weak_rank(&strong,0,h);
 bad+=check("GEN: thinning ranks weak offbeats before accented anchors",ranked);
 gn.cue=GN_INTRO;gn.step=0;gn.targets=3;bad+=check("GEN: INTRO also thins untargeted support parts",gen_event(&trk[2],0)->time==ST_REST);
 gen_restore();gn.value[GN_MELODY][3]=100;trk[1].step[1].time=ST_REST;trk[0].step[1].time=ST_REST;
 bad+=check("GEN: lead response borrows a preceding note into both leads' rests",gen_event(&trk[1],1)->time==ST_NOTE&&gen_event(&trk[1],1)->vel==64);
 trk[0].step[1].time=ST_TIE;bad+=check("GEN: response respects a sustained lead",gen_event(&trk[1],1)->time==ST_REST);
 gen_restore();gn.value[GN_SPACE][3]=100;gn.locked=1;trk[0].seq_idx=4;gen_on();int pan=trk[0].p[P_PAN];gen_off();gn.step+=1024;gn.pass[0]+=29;gen_on();
 bad+=check("GEN: LOCK repeats stereo choices across later passes",trk[0].p[P_PAN]==pan);gen_off();
 gn.cue=GN_TAIL;gn.tail_samples=gn.tail_quiet=0;gn.tail_clear=0;int32_t silent[2*CTL]={0};
 for(unsigned j=0;j<FS/CTL;j++)gen_tail_audio(silent,CTL);
 bad+=check("GEN: outro cannot finish on a short silent gap",!gn.tail_clear&&!gn.finish);
 gn.tail_samples=FS*8u-CTL;gn.tail_quiet=0;for(unsigned j=0;j<2*CTL;j++)silent[j]=100;
 gen_tail_audio(silent,CTL);bad+=check("GEN: non-decaying tails have a bounded finish",gn.tail_clear==1);
 for(unsigned j=0;j<32;j++)gen_tail_audio(silent,CTL);
 bad+=check("GEN: tail clearing finishes in bounded slices",gn.finish&&gn.tail_clear==33);events_block(CTL);
 bad+=check("GEN: tail finish keeps mode latched in READY",gn.on&&!song.playing&&gn.cue==GN_READY&&!gn.tail_clear);
 fresh();material();cin_bars=1;song.rec=1;transport_req=1;events_block(CTL);
 bad+=check("GEN: ordinary armed PLAY still starts count-in",seq_counting()&&!song.playing);
 hold_play();events_block(CTL);bad+=check("GEN: holding PLAY cancels count-in and enters stopped READY",gn.on&&!seq_counting()&&!song.playing);
 gen_request(GN_INTRO);transport_req=1;events_block(CTL);
 bad+=check("GEN: explicit INTRO starts directly without record count-in",song.playing&&gn.running&&!seq_counting());cin_bars=0;
 gn.cue=GN_TAIL;gn.tail_clear=33;gn.finish=1;gen_restore();events_block(CTL);
 bad+=check("GEN: RESTORE cancels a completed tail stop before dispatch",song.playing&&!gn.finish&&gn.cue==GN_MAIN);
 /* Every role gets a distinct fade interval; drums are last. */
 fresh();material();gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();gn.cue=GN_OUTRO;gn.start=0;gn.active_span=16;
 unsigned order[NTRK]={0,1,3,4,2,5};int staggered=1,monotonic=1,previous[NTRK];
 for(unsigned k=0;k<NTRK;k++)previous[k]=127;
 for(unsigned step=0;step<16*16;step++){
  gn.step=step;unsigned fading=0;
  for(unsigned rank=0;rank<NTRK;rank++){
   int g=gen_gain(order[rank]);monotonic&=g<=previous[rank];previous[rank]=g;
   fading+=g>0&&g<127;
   if(rank&&g<127)staggered&=gen_gain(order[rank-1])==0;
  }staggered&=fading<=1;
 }
 bad+=check("GEN: OUTRO fades each track separately with drums last",staggered&&monotonic&&gen_gain(5)>0&&gen_gain(2)==0);
 /* Stereo components must share exactly the mono ramp, including silence. */
 gn.step=128;gn.gain[0]=32768;trk[0].lpan_on=1;trk[0].spread_on=0;int stereo_fade=1;int32_t mono[CTL];
 for(unsigned block=0;block<32;block++){
  for(unsigned i=0;i<CTL;i++)mono[i]=SPREAD_BUF(&trk[0])[i]=LPAN_BUF(&trk[0])[i]=1000;
  gen_part_audio(&trk[0],mono,CTL);
  stereo_fade&=!memcmp(mono,SPREAD_BUF(&trk[0]),sizeof mono)&&!memcmp(mono,LPAN_BUF(&trk[0]),sizeof mono);
 }
 for(unsigned i=0;i<CTL;i++)stereo_fade&=mono[i]==0;
 bad+=check("GEN: mono and both stereo side sums fade together to silence",stereo_fade&&gn.gain[0]==0);trk[0].lpan_on=0;
 gn.lead[0]=gn.lead[1]=gn.drums=2;unsigned ranks=0;for(unsigned k=0;k<NTRK;k++)ranks|=1u<<gen_outro_rank(k);
 bad+=check("GEN: overlapping roles still give every track a unique outro",ranks==63&&gen_outro_rank(2)==5);
 gen_restore();bad+=check("GEN: RESTORE immediately restores every fade target",gen_gain(0)==127&&gen_gain(5)==127);
 /* Run real audio with six busy tracks and maximum bounded transformations. */
 fresh();material();for(uint32_t k=0;k<5;k++)for(uint32_t j=0;j<16;j+=4)trk[k].step[j]=(step_t){.time=ST_NOTE,.n=3,.note={48+k,52+k,55+k},.vel=90};gen_enter();gn.targets=63;gen_request(GN_INTRO);seq_start();gen_restore();gn.value[0][0]=100;gn.value[0][2]=100;
 int32_t audio[2*CTL];for(uint32_t b=0;b<2048;b++){bank_poll();song_poll();mix_block(audio,CTL);}
 int limits=voices_busy()<=VOICE_BUDGET;seq_stop();for(uint32_t k=0;k<NTRK;k++)limits&=!trk[k].rat_left&&!trk[k].nud;
 bad+=check("GEN: real render respects the voice budget and clears scheduled repeats",limits);
 gen_exit();printf("Generative performance: %s\n",bad?"FAILED":"passed");return !!bad;
}
