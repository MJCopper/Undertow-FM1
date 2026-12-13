/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
int main(void){
 int bad=0;ui_power_on();track_t*t=&trk[5];host_preset(t,ENGI_DRUM,0);t->p[P_VOICE]=V_POLY;
 /* A repeating kick already rings. Change only its incoming velocity. */
 trk_note_on(t,36,100);int32_t b[CTL],oldlast=0;for(unsigned j=0;j<12;j++){memset(b,0,sizeof b);track_render(t,b,CTL);oldlast=b[CTL-1];}
 voice_t*v=0;for(unsigned j=0;j<NVOICE;j++)if(t->v[j].active&&t->v[j].note==36)v=&t->v[j];
 if(!v){puts("No drum voice");return 1;}int32_t oldgain=v->env_out;
 trk_note_on(t,36,20);int preserved=v->env_out==oldgain;memset(b,0,sizeof b);track_render(t,b,CTL);
 printf("Drum retrigger: old gain %d, new first gain preserved %d; waveform boundary %d -> %d (delta %d)\n",oldgain,preserved,oldlast,b[0],abs(b[0]-oldlast));
 bad+=check("VELOCITY: a ringing drum retains its old gain for the retrigger ramp",preserved);
 bad+=check("VELOCITY: velocity-only drum retrigger has no abrupt waveform-level jump",abs(b[0]-oldlast)<=8);
 voice_start(t,v,38,50,0);
 bad+=check("VELOCITY: a reused slot on a different drum lane keeps its fresh attack",v->env_out==50*258);
 int32_t last=0,largest=0;int monotonic=1;
 for(unsigned vel=0;vel<128;vel++){int32_t n=voice_velocity_cutoff(vel,32767);monotonic&=n>=last&&n<=((32767*24)>>7);if(n-last>largest)largest=n-last;last=n;}
 bad+=check("VELOCITY: filter expression is monotonic without a hard accent threshold",monotonic&&largest<=384&&voice_velocity_cutoff(110,32767)==0&&voice_velocity_cutoff(111,32767)==0);
 bad+=check("VELOCITY: maximum accent tone and silent envelopes stay exact",voice_velocity_cutoff(127,32767)==((32767*24)>>7)&&voice_velocity_cutoff(127,0)==0);
 printf("Largest adjacent-velocity filter step: %d (previously %d)\n",largest,(32767*24)>>7);
 return !!bad;
}
