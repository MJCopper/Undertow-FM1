/* SPDX-License-Identifier: GPL-3.0-only */
static unsigned profile_tick;
#define UNDERTOW_PROFILE 1
#define OPT_TICKS() (++profile_tick)
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
int main(void){
 int bad=0;ui_power_on();
 track_t*t=&trk[0];host_preset(t,ENGI_SYNTH,0);t->engine=ENGI_SYNTH;
 t->p[P_ITYPE]=t->p[P_FTYPE]=0;t->spread_on=t->lpan_on=0;
 unsigned cheap=part_estimate(t,2);t->p[P_ITYPE]=1;t->spread_on=1;
 bad+=check("OPT: enabled track effects contribute to scheduler cost",part_estimate(t,2)>cheap);
 part_cost_dirty=0;trk_note_on(t,60,100);
 bad+=check("OPT: new notes invalidate cost estimates before handoff",part_cost_dirty&1u);
 c1_refresh_cost();bad+=check("OPT: first-block work is counted before rendering",part_cost[0]>0&&!part_cost_dirty);
 memset(&opt_profile,0,sizeof opt_profile);int32_t out[2*CTL];
 for(unsigned i=0;i<128;i++)mix_block(out,CTL);
 bad+=check("OPT: optional profiler samples one block in sixty-four",opt_profile.samples==2&&opt_profile.max[0]&&opt_profile.max[1]&&opt_profile.max[2]);
 printf("Runtime optimizations: %s\n",bad?"FAILED":"passed");return !!bad;
}
