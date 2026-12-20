/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void dynamics_fixture(void){
 gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();gn.running=1;gn.cue=GN_MAIN;gn.targets=1;gn.interval=1;
 for(unsigned k=0;k<NTRK;k++){
  trk[k].p[P_SLEN]=16;trk[k].p[P_FCUT]=127;trk[k].p[P_FTYPE]=0;trk[k].p[P_FRES]=0;trk[k].p[P_FDRV]=0;
  for(unsigned j=0;j<16;j++)trk[k].step[j]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
 }
 trk[5].engine=trk[5].eng_req=ENGI_DRUM;
}
int main(void){
 int bad=0;dynamics_fixture();track_t*t=&trk[0];
 int neutral=1;for(unsigned k=0;k<NTRK;k++)for(unsigned j=0;j<16;j++)neutral&=!memcmp(gen_event(&trk[k],j),&trk[k].step[j],sizeof(step_t));
 gen_on();neutral&=t->p[P_FCUT]==127&&t->p[P_FTYPE]==0;gen_off();
 bad+=check("DYNAMICS: zero preserves exact notes and bypassed filters",neutral);
 gn.value[GN_DYNAMICS][0]=100;
 bad+=check("DYNAMICS: full Accent gives wider quarter/eighth/offbeat contrast",gen_event(t,0)->vel==127&&gen_event(t,2)->vel==127&&gen_event(t,1)->vel==1);
 gn.value[GN_DYNAMICS][0]=50;
 bad+=check("DYNAMICS: half Accent gives stronger contrast",gen_event(t,0)->vel==127&&gen_event(t,2)->vel==116&&gen_event(t,1)->vel==44);
 gn.value[GN_DYNAMICS][0]=5;int gentle=gen_event(t,0)->vel==82&&gen_event(t,1)->vel==79;
 gn.value[GN_DYNAMICS][0]=100;t->step[0].vel=120;t->step[1].vel=5;
 bad+=check("DYNAMICS: gentle travel and MIDI limits never produce zero or overflow",gentle&&gen_event(t,0)->vel==127&&gen_event(t,1)->vel==1);
 t->step[0].vel=t->step[1].vel=80;t->step[0].flags=SF_ACCENT;
 bad+=check("DYNAMICS: explicit source accents retain their flag",(gen_event(t,0)->flags&SF_ACCENT)!=0);t->step[0].flags=0;
 gn.value[GN_DYNAMICS][0]=0;gn.cue=GN_DROP;
 bad+=check("DYNAMICS: DROP's automatic Accent retains its original strength",gen_event(t,0)->vel==108);
 gn.cue=GN_MAIN;
 gn.value[GN_DYNAMICS][0]=0;int lo[2]={127,127},hi[2]={0,0};
 for(unsigned i=0;i<2048;i++)for(unsigned n=0;n<2;n++){
  gn.pass[0]=i+1;gn.value[GN_DYNAMICS][2]=n?100:50;int v=gen_event(t,0)->vel;
  if(v<lo[n])lo[n]=v;if(v>hi[n])hi[n]=v;
 }
 bad+=check("DYNAMICS: Velocity reaches +/-40 at half and the MIDI limits at full",lo[0]==40&&hi[0]==120&&lo[1]==1&&hi[1]==127);
 int loud=127,quiet=1;t->step[0].vel=127;
 for(unsigned i=0;i<2048;i++){gn.pass[0]=i+1;int v=gen_event(t,0)->vel;if(v<loud)loud=v;}
 t->step[0].vel=1;
 for(unsigned i=0;i<2048;i++){gn.pass[0]=i+1;int v=gen_event(t,0)->vel;if(v>quiet)quiet=v;}
 bad+=check("DYNAMICS: full Velocity varies loud and quiet source notes by up to 120",loud==7&&quiet==121);
 t->step[0].vel=80;
 gn.locked=1;gn.lock_epoch[0]=42;unsigned locked=gen_event(t,0)->vel;int stable=1;
 for(unsigned j=0;j<64;j++){gn.pass[0]++;stable&=gen_event(t,0)->vel==locked;}gn.locked=0;
 bad+=check("DYNAMICS: LOCK keeps repeatable velocity choices",stable);
 bad+=check("DYNAMICS: untargeted notes stay unchanged",gen_event(&trk[1],0)->vel==80);
 gn.targets=63;gn.value[GN_DYNAMICS][0]=100;trk[5].step[0].hit=3;trk[5].step[0].n=0;
 bad+=check("DYNAMICS: PROTECT retains kick/snare velocity",gen_event(&trk[5],0)->vel==80);
 gn.protect=0;gn.value[GN_DYNAMICS][2]=0;
 bad+=check("DYNAMICS: unprotected drums receive the Accent control",gen_event(&trk[5],0)->vel==127);
 gn.value[GN_DYNAMICS][1]=-25;int shortGate=gen_gate(t,96);
 gn.value[GN_DYNAMICS][1]=25;int longGate=gen_gate(t,24);
 gn.value[GN_DYNAMICS][1]=-100;int minimum=gen_gate(t,96);
 gn.value[GN_DYNAMICS][1]=100;int maximum=gen_gate(t,24);
 bad+=check("DYNAMICS: Gate stays gentle near zero and reaches both endpoints",shortGate==91&&longGate==30&&minimum==1&&maximum==127);
 dynamics_fixture();t=&trk[0];
 unsigned period=div_samples(2);
 int32_t level[CTL];
 gn.value[GN_DYNAMICS][1]=-100;seq_fire(t,0,period,0);
 seq_tick(t,CTL);
 while(t->seq_n)seq_tick(t,CTL);
 for(unsigned block=0;block<3;block++){
  for(unsigned i=0;i<CTL;i++)level[i]=8192;
  gen_dynamics_audio(0,level,CTL);
 }
 bad+=check("DYNAMICS: negative Gate closes ringing audio with a short ramp",level[CTL-1]==0);
 gn.value[GN_DYNAMICS][1]=100;t->step[1].time=ST_REST;
 seq_fire(t,0,period,0);
 int extended=t->seq_n&&t->seq_off==2*period&&(gv.cell[0][0].fx&GF_GATE);
 seq_tick(t,period);seq_fire(t,1,period,0);
 extended&=t->seq_n&&t->seq_off==period;
 seq_tick(t,period);
 bad+=check("DYNAMICS: positive Gate keeps a melodic note through one rest",extended&&!t->seq_n);
 gn.value[GN_DYNAMICS][1]=0;gn.value[GN_DYNAMICS][2]=100;
 int low=32767,high=0,marked=0;
 for(unsigned pass=1;pass<=64;pass++){
  gn.pass[0]=pass;seq_fire(t,0,period,0);
  marked|=(gv.cell[0][0].fx&GF_VELOCITY)!=0;
  for(unsigned block=0;block<4;block++){
   for(unsigned i=0;i<CTL;i++)level[i]=8192;
   gen_dynamics_audio(0,level,CTL);
  }
  if(level[CTL-1]<low)low=level[CTL-1];
  if(level[CTL-1]>high)high=level[CTL-1];
 }
 bad+=check("DYNAMICS: full Velocity swings the rendered lane from silence to nearly twice gain",
            low==0&&high>=16380&&marked);
 gn.targets=1u<<5;trk[5].step[0]=(step_t){.time=ST_NOTE,.hit=1,.vel=80};
 seq_fire(&trk[5],0,period,0);
 bad+=check("DYNAMICS: Velocity keeps protected kick and snare at unity gain",gn.velocity_gain[5]==0);
 dynamics_fixture();t=&trk[0];gn.value[GN_DYNAMICS][3]=100;
 const unsigned phases[]={0,1,2,3,4};const int cutoffs[]={24,59,93,127,24},resonance[]={118,78,39,0,118},drive[]={110,73,36,0,110};int sweep=1;
 for(unsigned j=0;j<5;j++){
  gn.step=phases[j];gen_on();sweep&=t->p[P_FDRV]==drive[j]&&t->p[P_FRES]==resonance[j]&&t->p[P_FCUT]==cutoffs[j]&&t->p[P_FTYPE]==1&&trk[1].p[P_FCUT]==127&&trk[1].p[P_FTYPE]==0;
  gen_off();sweep&=t->p[P_FCUT]==127&&t->p[P_FTYPE]==0&&t->p[P_FRES]==0&&t->p[P_FDRV]==0;
 }
 bad+=check("DYNAMICS: Filter drives and resonates at each beat and restores the source",sweep);
 gn.step=0;gn.value[GN_DYNAMICS][3]=50;gen_on();int half=t->p[P_FCUT]==90&&t->p[P_FDRV]==9;gen_off();
 t->p[P_FCUT]=30;t->p[P_FTYPE]=3;gn.value[GN_DYNAMICS][3]=100;gen_on();int bounded=t->p[P_FCUT]==16&&t->p[P_FTYPE]==3;gen_off();
 bad+=check("DYNAMICS: half Filter depth is useful, extremes clamp and filter types survive",half&&bounded&&t->p[P_FCUT]==30&&t->p[P_FTYPE]==3);
 gn.step=0;gn.samples=div_samples(2)/2;
 gen_on();int between=t->p[P_FCUT];gen_off();
 gn.samples=0;gn.step=3;gen_on();int bright=t->p[P_FCUT];gen_off();
 bad+=check("DYNAMICS: cutoff moves between steps and brightens dark source patches",bright==123&&between>16&&between<bright);
 gn.meter=2;gn.step=3;int meterSync=gen_filter_wave()==256;
 gn.meter=3;gn.step=4;meterSync&=gen_filter_wave()==256;
 gn.step=8;meterSync&=gen_filter_wave()==256;
 gn.step=12;meterSync&=gen_filter_wave()>0;
 gn.step=14;meterSync&=gen_filter_wave()==256;
 bad+=check("DYNAMICS: Filter follows the compound and odd-meter beat boundaries",meterSync);
 dynamics_fixture();t=&trk[0];gn.value[GN_DYNAMICS][3]=100;
 /* Measure the track filter on a low fundamental and an upper harmonic. */
 uint64_t energy[2][2]={{0}};
 const unsigned cycles[]={1,12};
 for(unsigned band=0;band<2;band++)for(unsigned phase=0;phase<2;phase++){
  flt_t filter={0};gn.step=phase?0:3;
  gen_on();
  for(unsigned block=0;block<32;block++){
   int32_t samples[CTL];
   for(unsigned i=0;i<CTL;i++)
    samples[i]=(int32_t)(4096*sin(6.283185307179586*cycles[band]*(block*CTL+i)/512));
   flt_run(&filter,0,samples,CTL,t->p[P_FTYPE],t->p[P_FCUT],t->p[P_FRES],0,t->p[P_FDRV],0);
   if(block>=16)for(unsigned i=0;i<CTL;i++)energy[band][phase]+=(int64_t)samples[i]*samples[i];
  }
  gen_off();
 }
 bad+=check("DYNAMICS: the strong sweep attenuates upper harmonics more than the fundamental",
            energy[0][1]>energy[0][0]/4&&energy[1][1]<energy[1][0]/8);
 dynamics_fixture();project_t before,after;project_capture(&before);gn.targets=63;gn.value[GN_DYNAMICS][0]=100;gn.value[GN_DYNAMICS][2]=100;gn.value[GN_DYNAMICS][3]=100;
 for(unsigned j=0;j<64;j++){gn.step=j;gen_on();for(unsigned k=0;k<NTRK;k++)gen_event(&trk[k],j%16);gen_off();}project_capture(&after);
 bad+=check("DYNAMICS: playing transformations never changes the saved source project",!memcmp(&before,&after,sizeof before));
 printf("Dynamics velocity spans: half %d..%d, full %d..%d\n",lo[0],hi[0],lo[1],hi[1]);
 printf("Generative Dynamics: %s\n",bad?"FAILED":"passed");return !!bad;
}
