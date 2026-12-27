/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
int main(void)
{
 int bad=0;
 ui_power_on();
 go_page(GR_SLOTS);
 uint32_t empty = graph_project_mask();
 project_save_as(19, "CACHE TEST");
 bad+=check("cached project list sees new slot T immediately",
            graph_project_mask()==(empty | (1u<<19)) && str_eq(graph_project_name(19),"CACHE TEST"));
 project_rename_slot(19, "RENAMED");
 (void)graph_project_mask();
 bad+=check("cached project list sees rename immediately",str_eq(graph_project_name(19),"RENAMED"));
 project_delete_slot(19);
 bad+=check("cached project list sees deletion immediately",graph_project_mask()==empty);
 step_t *st = &trk[0].step[0];
 uint32_t signature = steps_hash(&trk[0]);
 st->probability = 50;
 bad+=check("step redraw detects a probability edit",steps_hash(&trk[0])!=signature);
 signature = steps_hash(&trk[0]);
 st->cond = 1;
 bad+=check("step redraw detects a trigger condition edit",steps_hash(&trk[0])!=signature);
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
 press(B_SAVE);bad+=check("Performance SAV reveals normal screens while playback continues",gn.on&&!gn.visible&&gn.running);
 press(B_HOME);press(B_SAVE);song.g[G_SLOT]=20;
 bad+=check("SAVE opens the normal Projects page",!ui.menu&&cur_fam()==FAM_SAVE&&cur_page()->graph==GR_SLOTS&&gn.running);
 press(B_PLAY);bad+=check("PLAY returns from normal Projects without clearing transforms",gn.visible&&gn.running&&gn.value[0][0]==55);
 press(B_SAVE);press(B_HOME);press(B_SAVE);trk[0].p[P_LEVEL]=5;turn(EN_K3,1);press(B_OCTUP);
 bad+=check("Normal project load confirms while Performance remains active",ui.confirm==CF_LOAD_PROJ&&gn.on&&!gn.visible);
 press(B_OCTUP);
 bad+=check("Confirmed normal project load ends session and restores slot T",!gn.on&&!gn.visible&&!song.playing&&trk[0].p[P_LEVEL]==104&&proj_cur==19);
 gen_enter();gen_request(GN_INTRO);seq_start();bad+=check("Loaded project starts a new Performance with INTRO",gn.running&&gn.cue==GN_INTRO);
 printf("Project panel confirmations: %s\n",bad?"FAILED":"passed");return !!bad;
}
