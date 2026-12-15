/* SPDX-License-Identifier: GPL-3.0-only */
/* Compare with -DUNDERTOW_SILENT_MIX_FASTPATH=0; the hashes must match. */
#define main hostsim_main
#include "hostsim.c"
#undef main
static int render(unsigned engine,unsigned spread){
 host_tracks_init();gen_enter();gn.running=1;gn.cue=GN_MAIN;gn.targets=63;
 for(unsigned k=0;k<NTRK;k++){
  unsigned e=(engine==ENGI_PHYS||engine==ENGI_GRAIN)&&k>=NHEAVY?ENGI_SYNTH:engine;
  host_preset(&trk[k],e,e==ENGI_SAMPLE?1:0);trk[k].p[P_AMODE]=0;
  trk[k].p[P_SPRD]=spread?80:0;trk[k].p[P_ITYPE]=1;trk[k].p[P_IA]=35;
  gn.gain[k]=32768;trk_note_on(&trk[k],48+k,90);
 }
 uint64_t hash=1469598103934665603ull;int32_t out[2*CTL];
 for(unsigned b=0;b<6000;b++){
  if(b==128)gn.muted=63;
  if(b==1900)for(unsigned k=0;k<NTRK;k++){trk_note_off(&trk[k],48+k);trk_note_on(&trk[k],55+k,100);}
  if(b==3000)gn.muted=0;
  if(b==4700)for(unsigned k=0;k<NTRK;k++)trk_note_off(&trk[k],55+k);
  mix_block(out,CTL);
  for(unsigned j=0;j<2*CTL;j++)hash=(hash^(uint32_t)out[j])*1099511628211ull;
 }
 printf("engine %u spread %u hash %016llx\n",engine,spread,(unsigned long long)hash);
 return 0;
}
int main(void){
 const unsigned engines[]={ENGI_SYNTH,ENGI_FM6,ENGI_PHYS,ENGI_GRAIN,ENGI_FMINI,ENGI_SAMPLE,ENGI_DRUM,2,3,5};
 for(unsigned i=0;i<NELEM(engines);i++)for(unsigned spread=0;spread<2;spread++){
  fflush(stdout);pid_t p=fork();if(p<0)return 1;if(!p){render(engines[i],spread);fflush(stdout);_exit(0);}
  int status;if(waitpid(p,&status,0)<0||!WIFEXITED(status)||WEXITSTATUS(status))return 1;
 }return 0;
}
