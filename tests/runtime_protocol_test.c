/* SPDX-License-Identifier: GPL-3.0-only */
#define UNDERTOW_PROFILE 1
static unsigned ticks,resets;
#define OPT_TICKS() (++ticks)
#define EDITOR_TEST_NO_MAIN 1
#include "editor_test.c"
static void runtime_profile_values(uint32_t v[17]){for(unsigned i=0;i<17;i++)v[i]=0x81234567u+i;}
static void runtime_profile_reset(void){resets++;}
int main(void){
 reset();uint8_t op=0;int bad=0;
 unsigned n=request(91,&op,1);int valid=n==93&&host_wire[5]==1&&host_wire[6]==17;
 for(unsigned i=0;i<17;i++){
  uint32_t v=0;for(unsigned j=0;j<5;j++)v|=(uint32_t)host_wire[7+i*5+j]<<(j*7);
  valid&=v==0x81234567u+i;
 }
 bad+=check("profiling reply preserves unsigned 32-bit counters",valid&&!resets);
 op=1;request(91,&op,1);bad+=check("profiling reset is explicit",resets==1);
 opt_tracks[0].ticks=240;
 opt_tracks[0].rendered=4;
 opt_tracks[0].released=2;
 op=2;n=request(91,&op,1);
 bad+=check("profiling reports per-track peak and voice counts",
            n==98&&host_wire[5]==2&&host_wire[6]==18
            &&host_wire[7]==10&&host_wire[12]==4&&host_wire[17]==2);
 op=3;bad+=check("profiling rejects malformed operations",!request(91,&op,1)&&resets==1);
 printf("Runtime protocol: %s\n",bad?"FAILED":"passed");return !!bad;
}
