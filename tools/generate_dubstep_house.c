/* SPDX-License-Identifier: GPL-3.0-only */
/* Five original eight-bar Dubstep/House projects using the firmware exporter. */
#define LOOP_PACK_SCORE_ONLY 1
#include "generate_loop_pack.c"
static const groove_t DH[]={
 {"sub-circuit","Sub Circuit","Deep dubstep","F minor",140,3,16,8,{ENGI_FMINI,ENGI_FM6,ENGI_FMINI},{"WOBBLE BASS","GLASS BELL","SUB SINE"},"TIGHT KIT",{41,37,44,39},{{65,68,72},{61,65,68},{68,72,75},{63,67,70}},{77,80,84,79,75,72,80,77}},
 {"chrome-teeth","Chrome Teeth","Growling brostep","E minor",145,0,16,8,{ENGI_FMINI,ENGI_SYNTH,ENGI_FMINI},{"GROWL","SYNTH BRASS","SUB SINE"},"ELECTRO KIT",{40,40,36,38},{{64,67,71},{64,67,74},{60,64,67},{62,66,69}},{76,79,83,78,76,74,79,86}},
 {"glass-orbit","Glass Orbit","Melodic dubstep","G minor",150,0,16,8,{ENGI_FMINI,ENGI_FM6,ENGI_FMINI},{"PLUCK SAW","GLASS KEYS","ROUND SUB"},"DEEP ANALOG",{43,39,46,41},{{67,70,74},{63,67,70},{70,74,77},{65,69,72}},{79,82,86,84,82,79,77,81}},
 {"after-hours","After Hours","Deep house","D minor",122,14,16,8,{ENGI_FM6,ENGI_SYNTH,ENGI_FMINI},{"TINE EP","FULL ORGAN","RUBBER SUB"},"CLUB HYBRID",{38,34,41,36},{{62,65,69},{58,62,65},{65,69,72},{60,64,67}},{77,81,84,79,77,76,72,74}},
 {"jack-lantern","Jack Lantern","Jackin house","A minor",126,19,16,8,{ENGI_FMINI,ENGI_SYNTH,ENGI_SYNTH},{"CLAVI","SYNTH BRASS","DEEP BASS"},"CLUB HYBRID",{33,33,38,40},{{60,64,67},{60,64,69},{62,65,69},{59,64,67}},{76,79,81,84,83,79,76,74}}
};
static uint8_t dh_records[12][BK_REC];
static void dh_compose(unsigned id){
 const groove_t*g=&DH[id];reset();dx_kits_reset();if(PS_ENABLED&&ps_ensure())exit(2);
 for(unsigned k=0;k<3;k++)patch(k,g->engine[k],g->patch[k]);
 patch(3,id<3?ENGI_FMINI:ENGI_FM6,id<3?"VELVET PAD":"GLASS BELL");
 patch(4,ENGI_DRUM,"PERC KIT");patch(5,ENGI_DRUM,g->kit);
 for(unsigned k=0;k<NTRK;k++){
  trk[k].p[P_AMODE]=trk[k].p[P_MUTE]=0;trk[k].p[P_SLEN]=64;trk[k].p[P_SDIV]=2;
  trk[k].p[P_LEVEL]=(k==3||k==4)?100:104;trk[k].p[P_SGATE]=k==2?76:48;
  trk[k].p[P_VOICE]=k==1||k==3?V_POLY:V_MONO;
  trk[k].p[P_ATK]=k==3&&id<3?20:0;trk[k].p[P_REL]=k==3?18:12;
  trk[k].p[P_REV]=k==2?0:k==3?28:k==5?8:18;trk[k].p[P_DLY]=k==0&&id==2?18:0;
  trk[k].p[P_CHOR]=0;trk[k].p[P_DIST]=0;trk[k].p[P_PAN]=k==1?12:k==3?-20:k==4?20:0;
  for(unsigned j=0;j<NSTEP;j++)trk[k].step[j]=(step_t){.time=ST_REST};
 }
 if(id<2){trk[0].p[P_FCUT]=id?106:88;trk[0].p[P_FRES]=26;trk[0].p[P_SGATE]=60;}
 if(id==2){trk[0].p[P_REL]=24;trk[2].p[P_GLIDE]=9;}
 song.g[G_BPM]=g->bpm;song.g[G_SWING]=g->swing;song.g[G_DTIME]=1;song.g[G_DFDBK]=25;song.g[G_DMODE]=2;song.g[G_RTYPE]=0;
 for(unsigned bar=0;bar<8;bar++){
  if(bar==4)for(unsigned k=0;k<NTRK;k++){
   if(!bk_pack(dh_records[k],&trk[k]))exit(3);
   for(unsigned j=0;j<NSTEP;j++)trk[k].step[j]=(step_t){.time=ST_REST};
  }
  unsigned hbar=bar%4;int start=(bar%4)*16,root=g->roots[hbar];const int*c=g->chords[hbar];
  for(int j=0;j<16;j++){
   int at=start+j,answer=bar>=4;unsigned hit=0;
   if(id==0){
    if(j==0||j==3||j==10||(answer&&j==14)){note(0,at,root+12+(j==10?7:0),j?68:83);if(j==0)tie(0,at,2);}
    if((bar%2==0&&j==6)||(bar%2&&j==15))note(1,at,g->melody[(bar+j)%8],58);
    if(j==0||j==6||j==11){note(2,at,root,j?82:95);if(j==0)tie(2,at,3);}
    hit=(j==0||j==6||(bar%2&&j==11)?1:0)|(j==8?2:0)|(j%4==2?8:0);
   }else if(id==1){
    if(j==0||j==3||j==6||j==10||j==12||(answer&&j==15)){note(0,at,root+12+(j==6?12:j==12?7:0),j==0?82:70);if(j==10)step_set_ratchet(&trk[0].step[at],2);}
    if(j==2||j==9||j==14)note(1,at,c[(j+bar)%3]+12,j==9?64:54);
    if(j==0||j==5||j==10||j==14)note(2,at,root+(j==14?12:0),88);
    hit=(j==0||j==5||j==10||(answer&&j==14)?1:0)|(j==8?2|4:0)|(j%2==0?8:0);
   }else if(id==2){
    if(j==2||j==5||j==10||j==14){note(0,at,g->melody[(bar*2+j/3)%8]+(answer&&j==14?12:0),j==2?79:65);if(j==10)tie(0,at,2);}
    if(j==0||j==11)support_chord(1,at,c,59,j==0?4:2);
    if(j==0||j==6||j==12){note(2,at,root,j?82:96);if(j==0)tie(2,at,2);}
    hit=(j==0||j==6||j==12?1:0)|(j==8?2|4:0)|(j%4==2?8:0);
   }else if(id==3){
    if(j==1||j==6||j==11||(answer&&j==14))note(0,at,g->melody[(bar+j/2)%8],j==6?78:63);
    if(j==2||j==7||j==10||j==14)support_chord(1,at,c,j==7?62:53,1);
    if(j%4==2){note(2,at,root+(j==14?7:0),j==2?96:82);if(j==6)tie(2,at,2);}
    hit=(j%4==0?1:0)|(j==4||j==12?2|4:0)|(j%2==0?8:0)|(j%4==2?16:0);
   }else{
    if(j==0||j==3||j==6||j==11||j==14)note(0,at,g->melody[(bar*3+j/2)%8],j%4?65:83);
    if(j==2||j==7||j==10||j==15)support_chord(1,at,c,j==7?67:54,1);
    if(j==2||j==5||j==6||j==10||j==13||j==14)note(2,at,root+(j==6?12:j==14?7:0),j%4==2?91:72);
    hit=(j%4==0?1:0)|(j==4||j==12?2|4:0)|(j%2==0?8:0)|(j%4==2?16:0);
   }
   drum(at,hit,j==8&&id<3?104:j%4==0?98:65);
   if((id<3&&(j==3||j==11||j==15))||(id>=3&&(j==3||j==7||j==11||j==15)))trk[4].step[at]=(step_t){.time=ST_NOTE,.hit=(uint8_t)(j==15&&answer?128:32),.vel=(uint8_t)(j==15?55:42)};
   if(id<3&&j==0&&(bar%2==0)){support_chord(3,at,c,45,6);}
   if(id>=3&&((bar%2==0&&j==13)||(bar%2&&j==5)))note(3,at,c[(bar+1)%3]+12,id==3?45:53);
  }
  if((bar==3||bar==7)){drum(start+15,8|32,56);step_set_ratchet(&trk[5].step[start+15],2);}
 }
 memset(lists.ent,0,sizeof lists.ent);memset(lists.snd,0,sizeof lists.snd);memset(lists.cur,0,sizeof lists.cur);
 for(unsigned k=0;k<NTRK;k++)if(!bk_pack(dh_records[k+6],&trk[k]))exit(3);
 for(unsigned p=0;p<12;p++)if(pool_put(p,dh_records[p]))exit(3);
 for(unsigned k=0;k<NTRK;k++){if(pat_load(&trk[k],k+1))exit(3);trk_pid[k]=k+1;lists.ent[k][0][0]=k+1;lists.ent[k][0][1]=REPS_CHAIN;lists.ent[k][1][0]=k+7;}
 lists.song=SONG_OFF;sel_set(0);song.seq_mode=0;
 project_capture(&proj_scratch);memset(proj_scratch.name,0,sizeof proj_scratch.name);memcpy(proj_scratch.name,g->name,str_len(g->name)<12?str_len(g->name):12);
 if(!proj_pack2((project_store_t*)raw,&proj_scratch,PROJ_SKF))exit(4);
 memcpy(ED_BK_RAW,raw,sizeof raw);epf.kind=0;epf.pos=epf.length=sizeof raw;epf.crc=st_crc32(raw,sizeof raw);
 if(epf_validate()||(epf.id=19,epf_commit()))exit(5);
}
int main(int argc,char **argv){
 if(argc!=5)return 1;unsigned id=atoi(argv[1]);if(id>=NELEM(DH))return 1;
 const groove_t *g=&DH[id];dh_compose(id);
 rep_n=0;uint8_t begin[]={0};epf_handle(begin,1);if(rep_n<124||rep[1])return 7;
 FILE *f=fopen(argv[2],"w");if(!f)return 8;
 fprintf(f,"{\"slug\":\"%s\",\"style\":\"%s\",\"key\":\"%s\",\"bpm\":%d,\"swing\":%d",g->slug,g->style,g->key,g->bpm,g->swing);
 json_bytes(f,"compat",rep+2,14,1);fprintf(f,",\"engines\":[");for(unsigned e=0;e<NENGINES;e++)fprintf(f,"%s\"%s\"",e?",":"",ENGINES[e]->name);fprintf(f,"]");
 json_bytes(f,"project",raw,sizeof raw,1);fprintf(f,",\"patterns\":[");for(int p=0;p<12;p++){if(p)fputc(',',f);fputc('{',f);json_bytes(f,"bytes",dh_records[p],BK_REC,0);fputc('}',f);}fprintf(f,"]}");fclose(f);
 uint8_t end[]={5};epf_handle(end,1);if(!proj_import(&proj_scratch,raw,sizeof raw)||project_restore_runtime(&proj_scratch))return 9;
 transport_req=panic_req=0;seq_start();double seconds=3*32*60.0/g->bpm;
 uint32_t music=(uint32_t)(seconds*FS/CTL)*CTL,total=music+FS*3,frames=0,peak=0,clipped=0,alive=1;uint64_t energy=0;unsigned halves[NTRK]={0};
 FILE *w=fopen(argv[3],"wb");if(!w)return 10;wav_hdr(w,total);
 for(unsigned at=0;at<total;at+=CTL){bank_poll();song_poll();if(at<music){alive&=song.playing;for(unsigned k=0;k<NTRK;k++)halves[k]|=1u<<lists.cur[k];}if(at==music)seq_stop();
  int32_t o[CTL*2];mix_block(o,CTL);for(unsigned j=0;j<CTL*2;j++){unsigned a=abs(o[j]);if(a>peak)peak=a;clipped+=a>=32767;energy+=(int64_t)o[j]*o[j];}
  for(unsigned j=0;j<CTL;j++)wav_put(w,o[j*2],o[j*2+1]);frames+=CTL;
 }
 rewind(w);wav_hdr(w,frames);fclose(w);
 int loops=alive&&!song.playing&&lists.song==SONG_OFF;for(int k=0;k<NTRK;k++)loops&=take_pass[k]>=3&&halves[k]==3;
 f=fopen(argv[4],"w");fprintf(f,"{\"loopSeconds\":%.3f,\"previewSeconds\":%.3f,\"peak\":%u,\"clippedSamples\":%u,\"rms\":%.3f,\"threePassesVerified\":%s}\n",32*60.0/g->bpm,(double)frames/FS,peak,clipped,sqrt((double)energy/(frames*2)),loops?"true":"false");fclose(f);
 fprintf(stderr,"%s: three loops %s, peak %u, clips %u\n",g->slug,loops?"OK":"FAILED",peak,clipped);
 return !loops||peak<100||clipped?11:0;
}
