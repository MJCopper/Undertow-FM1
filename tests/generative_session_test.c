/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void setup(void){
 gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();settings_hold=3;gen_enter();
 for(unsigned k=0;k<NTRK;k++){
  trk[k].p[P_AMODE]=0;trk[k].p[P_SLEN]=16;trk[k].p[P_MUTE]=0;
  for(unsigned i=0;i<16;i++)trk[k].step[i]=(step_t){.time=ST_NOTE,.n=1,.note={60+k},.vel=80};
 }
 gen_request(GN_INTRO);seq_start();gn.cue=GN_MAIN;
}
/* Identical DSP state in both processes: only view ownership differs. */
static int background_audio(void){
 int fd[2];if(pipe(fd))return 0;pid_t pid=fork();if(pid<0)return 0;
 if(!pid){close(fd[0]);gn.visible=0;
  for(unsigned i=0;i<512;i++){int32_t b[2*CTL];mix_block(b,CTL);if(write(fd[1],b,sizeof b)!=sizeof b)_exit(2);}
  _exit(0);
 }
 close(fd[1]);int same=1;
 for(unsigned i=0;i<512;i++){
  int32_t b[2*CTL],other[2*CTL];mix_block(b,CTL);size_t got=0;
  while(got<sizeof other){ssize_t n=read(fd[0],(uint8_t*)other+got,sizeof other-got);if(n<=0){same=0;break;}got+=n;}
  same&=!memcmp(b,other,sizeof b);
 }
 close(fd[0]);int status;waitpid(pid,&status,0);return same&&WIFEXITED(status)&&!WEXITSTATUS(status);
}
int main(void){
 int bad=0;gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();settings_hold=3;
 /* Normal-screen holds toggle transport once and never enter Performance. */
 btn_down(B_PLAY);frame();frames(320);
 bad+=check("PLAY HOLD: waits without changing the normal screen or transport",!gn.on&&!song.playing&&!transport_req);
 frames(400);events_block(CTL);unsigned normal_page=ui.page,normal_home=ui.home;
 bad+=check("PLAY HOLD: starts ordinary playback without entering Performance",song.playing&&!gn.on&&!gn.visible&&ui.page==normal_page&&ui.home==normal_home);
 frames(1200);events_block(CTL);btn_up(B_PLAY);frame();
 bad+=check("PLAY HOLD: long hold and release cannot repeat or enter Performance",song.playing&&!gn.on&&!transport_req);
 btn_down(B_PLAY);frame();frames(640);events_block(CTL);btn_up(B_PLAY);frame();
 bad+=check("PLAY HOLD: stops ordinary playback while staying on the normal screen",!song.playing&&!gn.on&&!gn.visible);
 host_ticks=UINT32_MAX-300000u;btn_down(B_PLAY);frame();frames(640);events_block(CTL);btn_up(B_PLAY);frame();
 bad+=check("PLAY HOLD: threshold survives hardware timer wrap",song.playing&&!gn.on&&!gn.visible);
 seq_stop();
 settings_hold=0;btn_down(B_PLAY);frame();frames(192);
 bad+=check("PLAY HOLD: respects the shorter configured HOLD threshold",!song.playing&&!gn.on);
 frames(176);events_block(CTL);btn_up(B_PLAY);frame();
 bad+=check("PLAY HOLD: configured 300 ms hold fires without waiting for 600 ms",song.playing&&!gn.on);
 seq_stop();settings_hold=3;
 btn_down(B_PLAY);frame();project_transfer_busy=1;frames(640);project_transfer_busy=0;btn_up(B_PLAY);frame();
 bad+=check("PLAY HOLD: transfer cancellation cannot turn release into a tap",!gn.on&&!song.playing&&!transport_req);
 press(B_PLAY);bad+=check("PANEL: single PLAY enters stopped Performance",gn.on&&gn.visible&&!song.playing&&!transport_req);
 press(B_PLAY);events_block(CTL);bad+=check("PANEL: second PLAY starts MAIN without INTRO",song.playing&&gn.running&&gn.cue==GN_MAIN&&gn.gain[0]==32768);
 btn_down(B_PLAY);frame();events_block(CTL);bad+=check("PANEL: visible PLAY stops on press",!song.playing&&gn.cue==GN_READY);
 frames(800);btn_up(B_PLAY);frame();events_block(CTL);bad+=check("PANEL: holding/releasing PLAY cannot retrigger or exit",gn.visible&&!song.playing&&!transport_req);
 gen_key(GN_WHITE[0]);events_block(CTL);bad+=check("PANEL: explicit INTRO still starts an introduction",song.playing&&gn.cue==GN_INTRO);
 press(B_FX);gn.value[GN_SPACE][2]=35;gn.muted=2;gn.targets=43;
 btn_down(B_PLAY);frame();frames(640);events_block(CTL);btn_up(B_PLAY);frame();
 bad+=check("PLAY HOLD: hidden Performance stops without losing its setup or opening",!gn.visible&&gn.on&&!song.playing&&gn.value[GN_SPACE][2]==35&&gn.muted==2&&gn.targets==43);
 btn_down(B_PLAY);frame();frames(640);events_block(CTL);btn_up(B_PLAY);frame();
 bad+=check("PLAY HOLD: hidden session restarts directly in MAIN and remains hidden",!gn.visible&&gn.running&&gn.cue==GN_MAIN&&song.playing&&gn.value[GN_SPACE][2]==35);
 btn_down(B_PLAY);frame();frames(320);
 bad+=check("PLAY TAP: a pending tap cannot interrupt ordinary playback",!gn.visible&&song.playing&&!transport_req);
 btn_up(B_PLAY);frame();bad+=check("PLAY TAP: release returns to Performance without changing transport",gn.visible&&song.playing&&!transport_req);
 const uint8_t button[]={B_HOME,B_ENV,B_LFO,B_FX,B_SCL,B_EDIT,B_GLO,B_SAVE,B_ARP,B_SEQ};
 for(unsigned i=0;i<NELEM(button);i++){
  gen_exit();ui_power_on();press(button[i]);unsigned graph=cur_page()->graph,family=cur_fam();
  setup();gn.value[GN_SPACE][2]=35;gn.targets=43;gn.muted=2;gn.locked=1;gn.time_ms=fm1_ms-1234;
  gen_request(GN_FILL);gen_request(GN_BREAK);gen_request(GN_BUILD);gen_t before=gn;
  ui.force=1;frame();uint16_t screen[240*240];memcpy(screen,host_screen,sizeof screen);
  btn_down(button[i]);frame();
  bad+=check("PANEL: navigation press keeps Performance visible until destination commits",gn.visible&&!memcmp(screen,host_screen,sizeof screen));
  btn_up(button[i]);frame();
  bad+=check("PANEL: screen button opens its usual page while performance continues",!gn.visible&&gn.on&&song.playing&&(button[i]==B_HOME?home_lanes():cur_page()->graph==graph&&cur_fam()==family));
  bad+=check("PANEL: navigation preserves cue queues, effects, mutes, LOCK and timer",gn.pending==before.pending&&gn.time_ms==before.time_ms&&!memcmp(gn.overlay,before.overlay,sizeof gn.overlay)&&gn.targets==43&&gn.muted==2&&gn.locked&&gn.value[GN_SPACE][2]==35);
  press(B_PLAY);bad+=check("PANEL: PLAY returns from normal screen without toggling transport",gn.visible&&song.playing&&!transport_req&&gn.pending==before.pending);
  settings_leds=LEDS_OFF;ui_leds();unsigned q=panel.btn[button[i]];led_pos[q]=(uint8_t)q;ui_leds();
  bad+=check("PANEL: normal page indicator does not remain active in Performance",!(fm1_led[q>>3]&(1u<<(q&7)))&&!(fm1_led_breath[q>>3]&(1u<<(q&7))));
 }
 setup();press(B_ARP);frames(100);
 bad+=check("ARP: Performance opens ARP with playback running",arp_seq_page()&&!gn.visible&&gn.on&&song.playing);
 press(B_PLAY);press(B_ARP);frames(100);
 bad+=check("ARP: repeated Performance exit returns to ARP",arp_seq_page()&&!gn.visible&&song.playing);
 press(B_PLAY);press(B_FX);
 bad+=check("FX: Performance covering ARP opens FX",!ui.home&&cur_fam()==FAM_FX&&!gn.visible&&song.playing);
 press(B_PLAY);press(B_ARP);
 bad+=check("ARP: Performance covering FX opens ARP",arp_seq_page()&&!gn.visible&&song.playing);
 /* Repeat HOME from different retained pages; it must land on Tracks, without cycling to another Home view. */
 for(unsigned i=0;i<8;i++){
  setup();if(i&1)open_family(FAM_FX);
  press(B_HOME);bad+=check("PANEL: HOME reliably leaves Performance for Home Tracks",!gn.visible&&home_lanes()&&song.playing);
  press(B_PLAY);bad+=check("PANEL: HOME return leaves no pending gesture",gn.visible&&!ui.home_t0&&!gn_ui.nav&&!gn_ui.enter&&song.playing);
 }
 setup();gn.visible=0;open_family(FAM_FX);layer_shift_lock(1u<<panel.btn[B_FX],fm1_ticks());layer_show();press(B_PLAY);
 bad+=check("PANEL: Performance can retain a deliberately locked underlying FX layer",gn.visible&&ui.lock==LAYER_FX);
 btn_down(B_HOME);frame();bad+=check("PANEL: hidden locked FX layer cannot cause a HOME down flash",gn.visible);
 btn_up(B_HOME);frame();bad+=check("PANEL: HOME commits after unlocking FX without a stale layer frame",!gn.visible&&ui.home&&!ui.layer&&!ui.lock&&song.playing);
 setup();settings_hold=3;btn_down(B_HOME);frame();frames(320);btn_up(B_HOME);frame();
 bad+=check("PANEL: HOME released after the shift preview still lands on Tracks",!gn.visible&&home_lanes()&&!ui.menu);
 setup();btn_down(B_FX);frame();btn_up(B_FX);btn_down(B_PLAY);frame();
 bad+=check("PANEL: simultaneous page release and PLAY commits the page before returning",gn.visible&&cur_fam()==FAM_FX&&!ui.ly&&!ui.layer&&!gn_ui.nav&&!transport_req&&song.playing);
 btn_up(B_PLAY);frame();settings_leds=LEDS_OFF;ui_leds();led_pos[panel.btn[B_FX]]=0;ui_leds();
 unsigned led=led_pos[panel.btn[B_FX]];
 bad+=check("PANEL: FX page indicator is off in Performance",led!=255&&!(fm1_led[led>>3]&(1u<<(led&7)))&&!(fm1_led_breath[led>>3]&(1u<<(led&7))));
 setup();btn_down(B_FX);frame();frames(800);
 bad+=check("PANEL: held FX reveals its actual layer without an old-page frame",!gn.visible&&ui.layer==LAYER_FX&&song.playing);
 btn_up(B_FX);btn_down(B_PLAY);frame();btn_up(B_PLAY);frame();
 bad+=check("PANEL: returning on layer release cleans up layer and keyboard ownership",gn.visible&&!ui.ly&&!ui.layer&&!ui.ly_t0&&kb_mask==layer_bits()&&!kb_lock&&song.playing);
 setup();btn_down(B_HOME);frame();frames(900);btn_up(B_HOME);frame();
 bad+=check("PANEL: holding HOME opens Settings and preserves playback",!gn.visible&&ui.menu==1&&song.playing);
 menu_close();press(B_PLAY);
 setup();gn.value[GN_SPACE][2]=35;btn_down(B_SAVE);frame();frames(900);
 bad+=check("PANEL: held SAV still completes the normal undo gesture",!gn.visible&&(ui.save_t0&2u)&&song.playing);
 btn_up(B_SAVE);frame();press(B_PLAY);
 press(B_SAVE);bad+=check("PANEL: SAV opens ordinary project controls",!gn.visible&&cur_fam()==FAM_SAVE&&cur_page()->graph==GR_SLOTS);
 press(B_PLAY);press(B_PLAY);events_block(CTL);press(B_FX);press(B_PLAY);
 bad+=check("PANEL: returning to a stopped session does not start it",gn.visible&&!song.playing&&!transport_req);
 press(B_HOME);song.master_q12=4096;key_down(7);keyboard_block();
 int32_t live[2*CTL];int audible=0;
 for(unsigned block=0;block<32;block++){
  mix_block(live,CTL);
  for(unsigned j=0;j<2*CTL;j++)audible|=live[j]!=0;
 }
 bad+=check("PANEL: Home plays live notes while the retained Performance session is stopped",
            !gn.visible&&gn.on&&!song.playing&&kb_note[7]!=KB_SILENT&&audible&&gn.gain[song.sel]>0);
 key_up(7);keyboard_block();press(B_PLAY);
 press(B_PLAY);events_block(CTL);bad+=check("PANEL: retained session restarts directly in MAIN",gn.running&&gn.cue==GN_MAIN&&gn.value[GN_SPACE][2]==35);
 press(B_FX);key_down(7);keyboard_block();unsigned owner=kb_trk[7];int note=kb_note[7];press(B_PLAY);key_up(7);keyboard_block();
 bad+=check("PANEL: normal held note receives its release in Performance",note!=KB_SILENT&&!trk[owner].nheld);
 key_down(GN_BLACK[0]);keyboard_block();frame();press(B_FX);keyboard_block();
 bad+=check("PANEL: held performance key cannot become a normal played note",kb_note[GN_BLACK[0]]==KB_SILENT);
 key_up(GN_BLACK[0]);keyboard_block();frame();press(B_PLAY);
 gn.muted&=~2u;key_down(GN_BLACK[1]);frame();frames(300);press(B_FX);frames(700);key_up(GN_BLACK[1]);keyboard_block();frame();
 bad+=check("PANEL: leaving cancels an unfinished mute hold",!(gn.muted&2));
 press(B_PLAY);gn.cue=GN_MAIN;gn.value[GN_DYNAMICS][0]=40;
 bad+=check("PANEL: active six-track audio is identical with Performance hidden",background_audio());
 gen_stopped();gen_exit();seq_start();unsigned idx=trk[0].seq_idx;press(B_PLAY);
 bad+=check("PANEL: entering over ordinary playback adopts MAIN without restarting sequence",gn.visible&&gn.running&&song.playing&&gn.cue==GN_MAIN&&trk[0].seq_idx==idx&&!transport_req);
 printf("Generative background session: %s\n",bad?"FAILED":"passed");return !!bad;
}
