/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
int main(void)
{
 int bad=0;
 for(uint32_t slot=0;slot<PROJECT_SLOTS;slot++) {
  ui_power_on();
  trk[0].p[P_LEVEL]=(int16_t)(35+slot);
  project_save_as(slot,"SELECTED");
  if(slot>=4){trk[0].p[P_LEVEL]=9;project_save_as(slot&3u,"OTHER");}
  trk[0].p[P_LEVEL]=1;
  go_page(GR_SLOTS);song.g[G_SLOT]=(int16_t)(slot+1u);
  turn(EN_K3,1);press(B_OCTUP);
  bad+=check("project load asks to discard changed session",ui.confirm==CF_LOAD_PROJ&&ui.confirm_trk==slot);
  press(B_OCTUP);
  bad+=check("confirmed load restores the selected A-T slot",proj_cur==slot&&trk[0].p[P_LEVEL]==35+slot&&msg_is("LOADED"));
  confirm_open(CF_OVR_PROJ,slot);press(B_OCTUP);
  bad+=check("overwrite confirmation keeps selected A-T slot",name_on()&&nm.slot==slot);
  press(B_OCTDN);
  confirm_open(CF_ERASE_PROJ,slot);press(B_OCTUP);
  bad+=check("delete confirmation erases only selected A-T slot",!project_used(slot)&&(slot<4||project_used(slot&3u)));
 }
 ui_power_on();trk[0].p[P_LEVEL]=104;project_save_as(19,"PERFORM");
 gen_enter();gen_request(GN_INTRO);seq_start();gn.value[0][0]=55;
 press(B_SAVE);bad+=check("Performance SAV opens projects while playback continues",gn.on&&gn_ui.projects&&gn.running);
 song.g[G_SLOT]=19;turn(EN_SELECT,1);bad+=check("Performance list SELECT reaches slot T",song.g[G_SLOT]==20&&gn_ui.projects);
 press(B_OCTDN);bad+=check("Performance list back retains the groove and transforms",gn.on&&!gn_ui.projects&&gn.running&&gn.value[0][0]==55);
 press(B_SAVE);trk[0].p[P_LEVEL]=5;press(B_OCTUP);
 bad+=check("Performance load restores slot T and returns stopped ready for INTRO",gn.on&&!gn_ui.projects&&!gn.running&&gn.cue==GN_READY&&trk[0].p[P_LEVEL]==104&&gn.value[0][0]==0);
 gen_request(GN_INTRO);seq_start();bad+=check("Loaded Performance project starts with INTRO",gn.running&&gn.cue==GN_INTRO);
 project_erase(18);press(B_SAVE);song.g[G_SLOT]=19;press(B_OCTUP);
 bad+=check("Performance empty slot stays in list without replacing the groove",gn.on&&gn_ui.projects&&gn.running&&trk[0].p[P_LEVEL]==104);
 press(B_SAVE);bad+=check("Performance SAV closes list",gn.on&&!gn_ui.projects);
 printf("Project panel confirmations: %s\n",bad?"FAILED":"passed");return !!bad;
}
