/* SPDX-License-Identifier: GPL-3.0-only */
/* Integration render of one real portable groove under actual Performance cues. */
/* Run the worker render synchronously on the host with the real 16-voice
 * budget; this exercises both mixing branches without claiming wall-time CPU2 tests. */
#ifdef GROOVE_TWO_CORE
#define C1_ON() 1
#define C1_SPLIT() 0x2au
#define C1_RUN(fn,arg) ((fn)(arg),1)
#define C1_WAIT() 0
#endif
#define BACKUP_TEST_NO_MAIN 1
#include "backup_test.c"
static void ed_v(int32_t v){uint32_t u=v+8192;ed_b(u);ed_b(u>>7);}
#include "../firmware/src/editor_project_file.c"
static int require(int ok,const char*what){if(!ok)fprintf(stderr,"FAIL: %s\n",what);return !ok;}
static void profile(int all){
 gen_restore();gn.targets=all?63:3;
 gn.value[GN_RHYTHM][0]=all?35:25;gn.value[GN_RHYTHM][1]=all?-2:1;gn.value[GN_RHYTHM][2]=all?65:30;gn.value[GN_RHYTHM][3]=all?6:2;
 gn.value[GN_MELODY][0]=all?85:45;gn.value[GN_MELODY][1]=all?10:6;gn.value[GN_MELODY][2]=all?1:0;gn.value[GN_MELODY][3]=all?75:35;
 gn.value[GN_DYNAMICS][0]=all?70:35;gn.value[GN_DYNAMICS][1]=all?19:-6;gn.value[GN_DYNAMICS][2]=all?65:35;gn.value[GN_DYNAMICS][3]=all?60:30;
 gn.value[GN_SPACE][0]=all?40:20;gn.value[GN_SPACE][1]=all?30:15;gn.value[GN_SPACE][2]=all?30:15;gn.value[GN_SPACE][3]=all?65:30;
}
int main(int argc,char **argv){
 if(argc!=4)return 1;reset();dx_kits_reset();if(PS_ENABLED&&ps_ensure())return 2;int bad=0;FILE*f=fopen(argv[1],"rb");if(!f)return 2;
 uint8_t bytes[PROJ_STORE5],r[BK_REC];if(fread(bytes,1,sizeof bytes,f)!=sizeof bytes)return 3;int count=fgetc(f);if(count!=6&&count!=12)return 4;
 for(int i=0;i<count;i++){int id=fgetc(f);if(id<0||id>=NPAT||fread(r,1,BK_REC,f)!=BK_REC||!epf_pattern_ok(r)||pool_put(id,r))return 5;}fclose(f);
 memcpy(ED_BK_RAW,bytes,sizeof bytes);epf.kind=0;epf.id=19;epf.length=epf.pos=sizeof bytes;epf.crc=st_crc32(bytes,sizeof bytes);
 if(epf_validate()||epf_commit())return 6;project_load(19);
 bad+=require(proj_cur==19&&lists.song==SONG_OFF,"slot T loads the looping project");
 int32_t settle[CTL*2];for(unsigned i=0;i<128;i++)mix_block(settle,CTL);
 project_t before,after;project_capture(&before);step_t steps[NTRK][NSTEP];unsigned note_count[NTRK]={0};
 for(unsigned k=0;k<NTRK;k++){
  memcpy(steps[k],trk[k].step,sizeof steps[k]);
  for(unsigned j=0;j<(unsigned)trk[k].p[P_SLEN];j++)note_count[k]+=trk[k].step[j].time==ST_NOTE;
  bad+=require(note_count[k]&&trk[k].p[P_LEVEL]>0&&!trk[k].p[P_AMODE]&&!trk[k].p[P_MUTE],"all six parts active, no arp or saved mute");
 }
 bad+=require(!drum_engine(trk[0].engine)&&!drum_engine(trk[1].engine)&&!drum_engine(trk[2].engine)&&drum_engine(trk[5].engine),"default Performance roles match instruments");
 gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();
 int neutral=1;for(unsigned k=0;k<NTRK;k++)for(unsigned j=0;j<(unsigned)trk[k].p[P_SLEN];j++)neutral&=!memcmp(gen_event(&trk[k],j),&trk[k].step[j],sizeof(step_t));
 bad+=require(neutral,"neutral events preserve the score");profile(1);gn.value[GN_RHYTHM][0]=-100;int anchors=1;
 for(unsigned j=0;j<(unsigned)trk[5].p[P_SLEN];j++)anchors&=(step_lanes(gen_event(&trk[5],j))&3u)==(step_lanes(&trk[5].step[j])&3u);
 bad+=require(anchors,"kick/snare protection survives rotation, thinning, repeats and pitch variation");
 seq_stop();gen_exit();gen_enter();
#ifdef CUE_IMPACT_DEMO
 gn.span=1;
#endif
 gen_request(GN_INTRO);seq_start();
 const uint32_t limit=FS*360u;uint32_t frames=0,peak=0,clipped=0,max_voices=0,last=UINT32_MAX,stop=0,seen=0,fill_seen=0,locked=0,stable=1,hash[NTRK]={0};uint64_t energy=0;unsigned chain_seen[NTRK]={0};
 FILE*w=fopen(argv[2],"wb");if(!w)return 7;wav_hdr(w,limit);
 for(unsigned at=0;at<limit;at+=CTL){
  bank_poll();song_poll();
  for(unsigned k=0;k<NTRK;k++)chain_seen[k]|=1u<<lists.cur[k];
  if(gn.running&&last!=gn.bar){last=gn.bar;
#ifdef CUE_IMPACT_DEMO
   if(last==2)gen_request(GN_BUILD); /* DROP follows the one-bar build */
   if(last==5)gen_request(GN_FILL);
   if(last==7)gen_request(GN_BREAK);
   if(last==10)gen_request(GN_OUTRO);
#else
   if(last==8){profile(0);gen_request(GN_BUILD);}
   if(last==20)gen_request(GN_FILL);
   if(last==22)gen_request(GN_BREAK);
   if(last==24){gn.locked=locked=1;for(unsigned k=0;k<NTRK;k++){gn.lock_epoch[k]=(gn.pass[k]?gn.pass[k]-1:0)/gn.interval;hash[k]=gen_random(k,3);}}
   if(last==26){gen_restore();locked=0;}
   if(last==28)profile(1);
   if(last==30)gn.muted=(1u<<0)|(1u<<3);
   if(last==32)gen_restore();
   if(last==34)gen_request(GN_OUTRO);
#endif
  }
  if(locked)for(unsigned k=0;k<NTRK;k++)stable&=gen_random(k,3)==hash[k];
  seen|=1u<<gn.cue;
  for(unsigned i=0;i<2;i++)if(gn.overlay[i].active)seen|=1u<<(i?GN_BREAK:GN_FILL);
  fill_seen|=gn.overlay[0].active;
  if(!song.playing&&!stop)stop=at;
  int32_t o[CTL*2];mix_block(o,CTL);uint32_t voices=voices_busy();if(voices>max_voices)max_voices=voices;bad+=require(voices<=VOICE_BUDGET,"voice budget bounded");
  for(unsigned j=0;j<CTL*2;j++){unsigned a=abs(o[j]);if(a>peak)peak=a;clipped+=a>=32767;energy+=(int64_t)o[j]*o[j];}
  for(unsigned j=0;j<CTL;j++)wav_put(w,o[2*j],o[2*j+1]);frames+=CTL;
  if(stop&&at-stop>=FS*3u)break;
 }
 rewind(w);wav_hdr(w,frames);fclose(w);
 if(count==12)for(unsigned k=0;k<NTRK;k++)bad+=require(chain_seen[k]==3,"both halves of every eight-bar chain played in Performance HOLD");
 unsigned expected=(1u<<GN_INTRO)|(1u<<GN_MAIN)|(1u<<GN_BUILD)|(1u<<GN_DROP)|(1u<<GN_BREAK)|(1u<<GN_OUTRO)|(1u<<GN_FILL)|(1u<<GN_TAIL);
 bad+=require((seen&expected)==expected&&fill_seen&&stable,"INTRO, BUILD, DROP, FILL, BREAK, LOCK, RESTORE, OUTRO exercised");
 bad+=require(stop&&gn.on&&!gn.running&&gn.cue==GN_READY&&!gn.pending&&!gn.overlay[0].active&&!gn.overlay[1].active&&!gn.locked,"OUTRO returns to clean READY");
 bad+=require(!clipped&&peak>100,"Performance audio is non-silent and unclipped");
 project_capture(&after);bad+=require(!memcmp(&before,&after,sizeof before),"captured project unchanged by performance");
 for(unsigned k=0;k<NTRK;k++)bad+=require(!memcmp(steps[k],trk[k].step,sizeof steps[k]),"source notes unchanged");
 gen_request(GN_INTRO);seq_start();int32_t o[CTL*2];for(unsigned i=0;i<64;i++)mix_block(o,CTL);seq_stop();
 for(unsigned k=0;k<NTRK;k++)bad+=require(!trk[k].seq_n&&!trk[k].rat_left&&!trk[k].nud,"manual STOP clears generated gates and repeats");
 /* Separately stress a full-strength DROP followed by MAIN, outside the musical preview. */
 gen_request(GN_INTRO);seq_start();profile(1);
 for(unsigned family=0;family<4;family++)for(unsigned c=0;c<4;c++)gn.value[family][c]=GN_MAX[family][c];
 gn.value[GN_RHYTHM][1]=8;gn.value[GN_MELODY][2]=1;
 gn.cue=GN_DROP;gn.active_span=1;gn.start=gn.bar;
 unsigned stressPeak=0,stressClips=0,stressFrames=32u*div_samples(2);
 for(unsigned at=0;at<stressFrames;at+=CTL){
  if(at>stressFrames/2)gn.value[GN_RHYTHM][1]=-8;
  bank_poll();song_poll();mix_block(o,CTL);unsigned voices=voices_busy();if(voices>max_voices)max_voices=voices;
  bad+=require(voices<=VOICE_BUDGET,"maximum-macro voice budget bounded");
  for(unsigned j=0;j<CTL*2;j++){unsigned a=abs(o[j]);if(a>stressPeak)stressPeak=a;stressClips+=a>=32767;}
 }
 seq_stop();bad+=require(!stressClips,"maximum-macro audio unclipped");
 for(unsigned k=0;k<NTRK;k++)bad+=require(!trk[k].seq_n&&!trk[k].rat_left&&!trk[k].nud,"maximum-macro STOP clears generated events");
 project_capture(&after);bad+=require(!memcmp(&before,&after,sizeof before),"maximum macros preserve captured project");
 gen_exit();bad+=require(!gn.on&&!song.playing,"exit leaves transport stopped");
 f=fopen(argv[3],"w");if(!f)return 8;

 fprintf(f,"{\"passed\":%s,\"seconds\":%.3f,\"peak\":%u,\"clippedSamples\":%u,\"rms\":%.3f,\"maxVoices\":%u,\"voiceBudget\":%u,\"stressPeak\":%u,\"stressClippedSamples\":%u,\"drumProtection\":%s,\"sourceUnchanged\":%s,\"sixParts\":[",bad?"false":"true",(double)frames/FS,peak,clipped,sqrt((double)energy/(frames*2)),max_voices,VOICE_BUDGET,stressPeak,stressClips,anchors?"true":"false",memcmp(&before,&after,sizeof before)?"false":"true");
 for(unsigned k=0;k<NTRK;k++)fprintf(f,"%s%u",k?",":"",note_count[k]);fprintf(f,"]}\n");fclose(f);
 fprintf(stderr,"Performance project: %s, peak %u, clipped %u, voices %u/%u, max-macro peak %u clips %u\n",bad?"FAIL":"PASS",peak,clipped,max_voices,VOICE_BUDGET,stressPeak,stressClips);return !!bad;
}
