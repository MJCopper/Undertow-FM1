/* SPDX-License-Identifier: GPL-3.0-only */
/* Repeatable six-track host timings; RAM/XIP cache effects require hardware.
 * Execute both worker branches synchronously, preserving the device voice slots. */
#define C1_ON() 1
#define C1_SPLIT() 0x2au
#define C1_RUN(fn,arg) ((fn)(arg),1)
#define C1_WAIT() 0
#define main hostsim_main
#include "hostsim.c"
#undef main
static void profile(unsigned mode){
 host_tracks_init();song.g[G_BPM]=140;song.master_q12=1024;
 static const uint8_t engines[NTRK]={ENGI_SYNTH,ENGI_FM6,ENGI_PHYS,5 /* VOICE */,2 /* PHASE */,ENGI_DRUM};
 for(unsigned k=0;k<NTRK;k++){
  host_preset(&trk[k],engines[k],0);trk[k].p[P_SLEN]=16;trk[k].p[P_VOICE]=V_POLY;trk[k].p[P_AMODE]=0;
  for(unsigned j=0;j<16;j++)trk[k].step[j]=(step_t){.time=ST_REST};
  if(k==5)for(unsigned j=0;j<16;j++)trk[k].step[j]=(step_t){.time=ST_NOTE,.hit=(uint8_t)((j%4==0?1:0)|(j%8==4?2:0)|8),.vel=80};
  else for(unsigned j=0;j<16;j+=4)trk[k].step[j]=(step_t){.time=ST_NOTE,.n=4,.note={48+k*3,52+k*3,55+k*3,60+k*3},.vel=80};
 }
 if(mode==1||mode==2){gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();for(unsigned k=0;k<NTRK;k++)gn.gain[k]=32768;}
 else seq_start();
 if(mode==2){gn.targets=63;gn.value[GN_RHYTHM][0]=35;gn.value[GN_RHYTHM][2]=60;gn.value[GN_MELODY][0]=60;gn.value[GN_MELODY][1]=7;gn.value[GN_DYNAMICS][2]=50;gn.value[GN_SPACE][2]=45;}
 if(mode==3){perf_press(PF_R16,1);perf_press(PF_LPF,1);perf_k[1]=70;}
 uint64_t hash=1469598103934665603ull,best=~0ull,energy=0;unsigned maxvoices=0;int32_t out[2*CTL];
 for(unsigned warm=0;warm<256;warm++)mix_block(out,CTL);
 for(unsigned batch=0;batch<4;batch++){
  uint64_t start=now_ns();
  for(unsigned block=0;block<256;block++){
   mix_block(out,CTL);
   for(unsigned i=0;i<2*CTL;i++){hash=(hash^(uint32_t)out[i])*1099511628211ull;energy+=(uint32_t)abs(out[i]);}
   unsigned voices=busy_now();if(voices>maxvoices)maxvoices=voices;
  }
  uint64_t took=now_ns()-start;if(took<best)best=took;
 }
 printf("{\"mode\":\"%s\",\"host_ns_per_stereo_frame\":%.2f,\"max_voices\":%u,\"pcm_hash\":\"%016llx\",\"energy\":%llu}\n",
        ((const char*[]){"normal","generative_neutral","generative_active","performance_fx"})[mode],
        (double)best/(256*CTL),maxvoices,(unsigned long long)hash,(unsigned long long)energy);
 if(!energy)_exit(2);
}
int main(void){
 for(unsigned mode=0;mode<4;mode++){fflush(stdout);pid_t child=fork();if(child<0)return 1;if(!child){profile(mode);fflush(stdout);_exit(0);}int status;if(waitpid(child,&status,0)<0||!WIFEXITED(status)||WEXITSTATUS(status))return 1;}
 return 0;
}
