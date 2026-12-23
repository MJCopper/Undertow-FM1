/* SPDX-License-Identifier: GPL-3.0-only */
/* Eleven original four-bar loops; reuse the firmware import/render harness. */
#define GROOVE_SCORE_ONLY 1
#include "generate_grooves.c"
static const groove_t L[]={
 {"mirror-roller","Mirror Roller","Disco funk","E minor",116,5,16,4,{ENGI_FMINI,ENGI_SYNTH,ENGI_SYNTH},{"CLAVI","SYNTH BRASS","DEEP BASS"},"STUDIO KIT",{40,40,45,47},{{64,67,71},{62,67,71},{64,69,72},{66,69,74}},{76,79,83,81,79,76,74,78}},
 {"warehouse-silk","Warehouse Silk","Chicago house","A minor",124,12,16,4,{ENGI_FM6,2,ENGI_FMINI},{"TINE EP","SOFT KEYS","RUBBER SUB"},"CLUB HYBRID",{33,33,38,40},{{60,64,67},{60,64,69},{60,65,69},{59,64,67}},{76,79,81,84,83,79,76,74}},
 {"motor-grid","Motor Grid","Detroit techno","D minor",132,0,16,4,{ENGI_SYNTH,ENGI_FM6,ENGI_SYNTH},{"SYNC LEAD","GLASS KEYS","SUB SAW"},"CLUB HYBRID",{38,38,41,36},{{62,65,69},{62,65,72},{65,69,72},{60,64,67}},{74,81,77,74,72,77,81,84}},
 {"spore-drive","Spore Drive","Psytrance","F-sharp Phrygian",142,0,16,4,{ENGI_SYNTH,ENGI_FM6,ENGI_SYNTH},{"HARD SYNC","GLASS BELL","FAT BASS"},"TIGHT KIT",{42,42,43,40},{{66,69,73},{66,69,73},{67,71,74},{64,67,71}},{78,79,85,81,78,76,79,81}},
 {"concrete-bounce","Concrete Bounce","Big beat","G minor",110,7,16,4,{ENGI_FMINI,ENGI_SYNTH,ENGI_SYNTH},{"CLAVI","SYNTH BRASS","DIRTY BASS"},"STUDIO KIT",{43,43,39,41},{{67,70,74},{65,70,74},{63,67,70},{65,69,72}},{79,82,77,79,86,84,82,77}},
 {"fast-corners","Fast Corners","Footwork","B-flat minor",160,0,16,4,{ENGI_FM6,ENGI_FMINI,ENGI_FMINI},{"GLASS KEYS","WARM PAD","ROUND SUB"},"DEEP ANALOG",{34,34,30,32},{{61,65,68},{61,65,70},{61,65,68},{60,63,67}},{77,80,82,77,75,73,80,84}},
 {"mango-relay","Mango Relay","Reggaeton","D minor",96,0,16,4,{ENGI_FMINI,ENGI_SYNTH,ENGI_FMINI},{"SYN FLUTE","POLY BRASS","RUBBER"},"DEEP ANALOG",{38,34,41,36},{{62,65,69},{62,65,70},{60,65,69},{60,64,67}},{81,77,74,77,79,81,84,79}},
 {"clave-garden","Clave Garden","Salsa tumbao","C minor",104,0,16,4,{ENGI_FMINI,ENGI_SYNTH,ENGI_PHYS},{"NYLON","POLY BRASS","UPRIGHT"},"PERC KIT",{36,41,43,36},{{63,67,70},{65,68,72},{62,65,71},{63,67,72}},{79,75,74,72,77,80,79,74}},
 {"velvet-steps","Velvet Steps","Electro tango","A harmonic minor",120,0,16,4,{ENGI_FMINI,ENGI_SYNTH,ENGI_PHYS},{"NYLON","FULL ORGAN","UPRIGHT"},"PERC KIT",{33,38,40,33},{{60,64,69},{62,65,69},{59,64,68},{60,64,69}},{81,80,77,76,74,71,72,80}},
 {"salt-racer","Salt Racer","Surf rock","E minor",156,0,16,4,{ENGI_FMINI,ENGI_FMINI,ENGI_PHYS},{"NYLON","CLAVI","UPRIGHT"},"STUDIO KIT",{40,36,38,47},{{64,67,71},{64,67,72},{62,66,69},{63,66,71}},{76,79,83,84,83,79,78,75}},
 {"cedar-run","Cedar Run","Bluegrass picking","G major",140,9,16,4,{ENGI_FMINI,ENGI_PHYS,ENGI_PHYS},{"NYLON","KALIMBA","UPRIGHT"},"RHYTHM BOX",{43,36,38,43},{{67,71,74},{64,67,72},{66,69,74},{67,71,74}},{79,83,86,83,81,79,78,74}}
};
static uint8_t loop_records[NTRK][BK_REC];
static void support_chord(int k,int at,const int *notes,int vel,int length){
 trk[k].step[at]=(step_t){.note={notes[0],notes[1]},.n=2,.time=ST_NOTE,.vel=vel};tie(k,at,length);
}
static void support_parts(unsigned id){
 const groove_t*g=&L[id];
 static const uint8_t engine[]={ENGI_SYNTH,ENGI_SYNTH,ENGI_SYNTH,5,ENGI_SYNTH,ENGI_FM6,ENGI_FMINI,ENGI_FM6,ENGI_FMINI,ENGI_SYNTH,ENGI_FMINI};
 static const char*const voice[]={"SWARM PAD","FULL ORGAN","SINE KEY","MONK CHANT","FULL ORGAN","GLASS BELL","NYLON","TINE EP","VELVET PAD","FULL ORGAN","NYLON"};
 static const char*const kit[]={"PERC KIT","PERC KIT","CIRCUIT PERC","CIRCUIT PERC","ELECTRO KIT","DEEP ANALOG","PERC KIT","PERC KIT","PERC KIT","STUDIO KIT","RHYTHM BOX"};
 patch(3,engine[id],voice[id]);patch(4,ENGI_DRUM,kit[id]);
 trk[3].p[P_AMODE]=trk[4].p[P_AMODE]=0;trk[3].p[P_LEVEL]=id==10?60:32;trk[4].p[P_LEVEL]=id==10?29:id==7?57:42;
 trk[3].p[P_VOICE]=V_POLY;trk[3].p[P_PAN]=-23;trk[4].p[P_PAN]=22;
 trk[3].p[P_REV]=id==3?38:24;trk[4].p[P_REV]=9;trk[3].p[P_DLY]=trk[4].p[P_DLY]=0;
 trk[3].p[P_REL]=id==0||id==8?44:14;trk[3].p[P_SGATE]=49;
 if(id==0||id==8){trk[3].p[P_ATK]=35;trk[3].p[P_LEVEL]=id==0?34:28;}
 for(int b=0;b<4;b++)for(int j=0;j<16;j++){
  int s=b*16;unsigned h=0;int v=48;
  switch(id){
   case 0:if(j==0)support_chord(3,s,g->chords[b],54,12);h=j==3||j==7||j==11||j==14?32:0;break;
   case 1:if((b%2==0&&j==6)||(b%2&&j==14))support_chord(3,s+j,g->chords[b],62,1);h=j==3||j==7||j==10||j==15?64:0;break;
   case 2:if(j==0||j==10)note(3,s+j,g->chords[b][b%3]+12,51);h=j==5||j==11?32:j==14?128:0;break;
   case 3:if(b%2==0&&j==0){note(3,s,g->chords[b][0],49);tie(3,s,6);}h=j==3||j==7||j==11||j==15?128:0;break;
   case 4:if(j==0||j==10)support_chord(3,s+j,g->chords[b],60,2);h=j==3||j==11?64:j==14?32:0;break;
   case 5:if(b%2&&j==13)note(3,s+j,g->melody[b+2]+12,57);h=j==1||j==7||j==10||j==13?64:0;break;
   case 6:if(j==2||j==5||j==10||j==13)note(3,s+j,g->chords[b][(j+b)%3],62);h=j==2||j==7||j==10||j==15?32:0;break;
   case 7:if(j==1||j==4||j==7||j==9||j==12||j==15)support_chord(3,s+j,g->chords[b],j%3?59:72,1);h=j==3||j==6||j==10||j==14?32:j==7||j==15?128:0;v=j==6?72:52;break;
   case 8:if(j==0){support_chord(3,s,g->chords[b],51,7);}h=j==7||j==15?64:0;v=37;break;
   case 9:if(j==2||j==10)support_chord(3,s+j,g->chords[b],58,2);if(b==1||b==3)h=j==13||j==15?32:0;break;
   case 10:if(j==2||j==6||j==10||j==14)support_chord(3,s+j,g->chords[b],49,1);h=j==6||j==14?64:0;v=31;break;
  }
  if(h)trk[4].step[s+j]=(step_t){.time=ST_NOTE,.hit=h,.vel=v};
 }
}
static void loop_compose(unsigned id){
 const groove_t *g=&L[id];reset();dx_kits_reset();if(PS_ENABLED&&ps_ensure())exit(2);
 for(int k=0;k<3;k++)patch(k,g->engine[k],g->patch[k]);
 patch(3,ENGI_SYNTH,"INIT SYNTH");patch(4,ENGI_DRUM,"DRUM KIT");patch(5,ENGI_DRUM,g->kit);
 int levels[]={53,43,77,0,0,79};
 for(int k=0;k<NTRK;k++){
  trk[k].p[P_AMODE]=0;trk[k].p[P_MUTE]=0;trk[k].p[P_SLEN]=64;trk[k].p[P_SDIV]=2;
  trk[k].p[P_LEVEL]=levels[k];trk[k].p[P_SGATE]=64;trk[k].p[P_REV]=k==2?0:k==5?9:22;
  trk[k].p[P_DLY]=0;trk[k].p[P_CHOR]=0;trk[k].p[P_REL]=k==1?30:18;
  for(int j=0;j<NSTEP;j++)trk[k].step[j]=(step_t){.time=ST_REST};
 }
 trk[0].p[P_VOICE]=V_MONO;trk[1].p[P_VOICE]=V_POLY;trk[2].p[P_VOICE]=V_MONO;
 trk[0].p[P_PAN]=-10;trk[1].p[P_PAN]=13;
 song.g[G_BPM]=g->bpm;song.g[G_SWING]=g->swing;song.g[G_DTIME]=1;song.g[G_DFDBK]=28;song.g[G_DMODE]=2;song.g[G_RTYPE]=0;
 if(id==2||id==3){trk[0].p[P_DLY]=30;trk[0].p[P_FCUT]=78;trk[0].p[P_FRES]=30;}
 if(id==4)trk[2].p[P_DIST]=22;
 if(id==5){trk[1].p[P_ATK]=28;trk[1].p[P_REL]=58;trk[2].p[P_GLIDE]=9;}
 if(id==9){trk[0].p[P_REV]=57;trk[0].p[P_DLY]=16;trk[0].p[P_DIST]=12;}
 if(id==10){trk[0].p[P_REV]=16;trk[0].p[P_LEVEL]=94;trk[1].p[P_LEVEL]=82;trk[2].p[P_LEVEL]=104;trk[5].p[P_LEVEL]=65;}
 for(int b=0;b<4;b++){
  int s=b*16,r=g->roots[b];
  for(int j=0;j<16;j++){
   unsigned h=0;int v=j%4==0?101:j%2?54:72;
   switch(id){
    case 0: if(j%2==0)note(2,s+j,r+(j%4?12:0)+(j==14?7:0),j%4?79:105);
     if(j%4==2||j==13)note(0,s+j,g->melody[(b+j/2)%8],j==2?88:66);
     if(j==2||j==6||j==11||j==14)chord(s+j,g->chords[b],j==6?73:58,1);
     h=(j%4==0?1:0)|(j==4||j==12?2|4:0)|(j%2==0?8:0)|(j%4==2?16:0);break;
    case 1: if(j==0||j==3||j==6||j==10||j==14)note(2,s+j,r+(j==6?12:j==14?7:0),j?86:108);
     if(j==2||j==7||j==10||j==14)chord(s+j,g->chords[b],j==7?76:62,1);
     if((b%2==0&&(j==1||j==6||j==13))||(b%2&&j==11))note(0,s+j,g->melody[(b+j/3)%8],75);
     h=(j%4==0?1:0)|(j==4||j==12?4:0)|(j%2==0?8:0)|(j%4==2?16:0)|(j==15&&b==3?2:0);break;
    case 2: if(j%4!=3)note(2,s+j,r+(j==10?12:0),j%4?70:97);
     if(j==1||j==4||j==7||j==10||j==14)note(0,s+j,g->melody[(j/2+b)%8],j%2?74:94);
     if(j==3||j==11)chord(s+j,g->chords[b],60,1);
     h=(j%4==0?1:0)|(j==4||j==12?4:0)|(j%2==0?8:0)|(j==3||j==10?128:0);break;
    case 3: if(j%4)note(2,s+j,r+(j==15&&b==3?12:0),j%4==1?101:78);
     if(j==0||j==3||j==6||j==9||j==12||j==14)note(0,s+j,g->melody[(j+b*3)%8],j%3?62:83);
     if(j==2||j==10)note(1,s+j,g->chords[b][b%3]+12,55);
     h=(j%4==0?1:0)|(j==4||j==12?4:0)|(j%4==2?16:0)|(j%2?8:0);break;
    case 4: if(j==0||j==3||j==6||j==8||j==11||j==14)note(2,s+j,r+(j==8?12:j==14?10:0),j%4?84:110);
     if(j==0||j==3||j==7||j==10||j==14)note(0,s+j,g->melody[(b*2+j)%8],j%2?68:89);
     if(j==2||j==8||j==13)chord(s+j,g->chords[b],70,1);
     h=(j==0||j==6||j==10?1:0)|(j==4||j==12?2|4:0)|(j%2==0?8:0)|(j==7||j==15?2:0);break;
    case 5: if(j==0||j==3||j==6||j==9||j==12||j==14){note(2,s+j,r+(j==9?12:0),j?89:112);if(j==0)tie(2,s,2);}
     if(j==0||j==3||j==6||j==8||j==11||j==14)note(0,s+j,g->melody[(j+b)%8],j%3?68:90);
     if(j==0||j==8)chord(s+j,g->chords[b],57,6);
     h=(j==0||j==3||j==10?1:0)|(j==4||j==7||j==12||j==15?4:0)|(j==2||j==5||j==8||j==11||j==14?8:0);break;
    case 6: if(j==0||j==6||j==8||j==14)note(2,s+j,r+(j==6||j==14?7:0),j%8?83:104);
     if(j==0||j==3||j==6||j==10||j==12||j==15)note(0,s+j,g->melody[(b*2+j/2)%8],j%3?69:87);
     if(j==3||j==7||j==11||j==14)chord(s+j,g->chords[b],62,1);
     h=(j==0||j==8?1:0)|(j==3||j==6||j==11||j==14?2|4:0)|(j%2==0?8:0)|(j==7||j==15?128:0);break;
    case 7: if(j==6||j==14){note(2,s+j,r+(j==6?7:12),98);tie(2,s+j,2);}
     if(j==0||j==3||j==6||j==8||j==11||j==14)note(0,s+j,g->chords[b][(j/2+b)%3]+12,j%2?67:84);
     if(j==2||j==7||j==10||j==15)chord(s+j,g->chords[b],j==7?77:60,1);
     h=(j==0||j==8?1:0)|(j==0||j==6||j==12?64:0)|(j==2||j==5||j==8||j==11||j==14?32:0)|(j%4==2?128:0);break;
    case 8: if(j==0||j==3||j==6||j==8||j==12)note(2,s+j,r+(j==6?7:0),j==0?106:79);
     if(j==0||j==3||j==6||j==8||j==11||j==14){note(0,s+j,g->melody[(b*2+j/2)%8],j==0?91:72);if(j==8)tie(0,s+j,2);}
     if(j==0||j==6||j==8||j==14)chord(s+j,g->chords[b],68,1);
     h=(j==0||j==8?1:0)|(j==3||j==6||j==12?64:0)|(j%4==0?8:0);break;
    case 9: if(j%2==0)note(2,s+j,r+(j%8==4?7:j%8==6?12:0),j%4?78:100);
     if(j%2==0){note(0,s+j,g->melody[(b*2+j/2)%8],j%4?72:97);step_set_ratchet(&trk[0].step[s+j],2);}
     if(j==2||j==6||j==10||j==14)chord(s+j,g->chords[b],57,1);
     h=(j==0||j==8||j==10?1:0)|(j==4||j==12?2:0)|(j%2==0?8:0)|(j==14&&b==3?32:0);break;
    case 10: if(j%4==0)note(2,s+j,r+(j%8?7:0),j%8?83:100);
     note(0,s+j,g->chords[b][(j+(j/3))%3]+12,j%4?63:91);
     if(j%4==2)chord(s+j,g->chords[b],55,1);
     h=(j%8==0?1:0)|(j%4==2?64:0)|(j%2==0?8:0);v=j%4==2?57:39;break;
   }
   drum(s+j,h,v);
  }
  /* A small end-of-phrase turn, not a separate arrangement section. */
  if(b==3&&(id==0||id==1||id==4||id==5)){
   drum(s+15,8|32,58);step_set_ratchet(&trk[5].step[s+15],2);
  }
 }
 support_parts(id);
 for(int k=0;k<NTRK;k++)trk[k].p[P_LEVEL]=(k==3||k==4)?100:104;
 memset(lists.ent,0,sizeof lists.ent);memset(lists.snd,0,sizeof lists.snd);memset(lists.cur,0,sizeof lists.cur);
 for(int k=0;k<NTRK;k++){if(!bk_pack(loop_records[k],&trk[k])||pool_put(k,loop_records[k]))exit(3);trk_pid[k]=k+1;lists.ent[k][0][0]=k+1;}
 lists.song=SONG_OFF;sel_set(0);song.seq_mode=0;
 project_capture(&proj_scratch);memset(proj_scratch.name,0,sizeof proj_scratch.name);memcpy(proj_scratch.name,g->name,str_len(g->name)<12?str_len(g->name):12);
 if(!proj_pack2((project_store_t*)raw,&proj_scratch,PROJ_SKF))exit(4);
 memcpy(ED_BK_RAW,raw,sizeof raw);epf.kind=0;epf.pos=epf.length=sizeof raw;epf.crc=st_crc32(raw,sizeof raw);
 if(epf_validate()||(epf.id=19,epf_commit()))exit(5);
}
#ifndef LOOP_PACK_SCORE_ONLY
int main(int argc,char **argv){
 if(argc!=5)return 1;unsigned id=atoi(argv[1]);if(id>=NELEM(L))return 1;
 const groove_t *g=&L[id];loop_compose(id);
 rep_n=0;uint8_t begin[]={0};epf_handle(begin,1);if(rep_n<124||rep[1])return 7;
 FILE *f=fopen(argv[2],"w");if(!f)return 8;
 fprintf(f,"{\"slug\":\"%s\",\"style\":\"%s\",\"key\":\"%s\",\"bpm\":%d,\"swing\":%d",g->slug,g->style,g->key,g->bpm,g->swing);
 json_bytes(f,"compat",rep+2,14,1);fprintf(f,",\"engines\":[");for(unsigned e=0;e<NENGINES;e++)fprintf(f,"%s\"%s\"",e?",":"",ENGINES[e]->name);fprintf(f,"]");
 json_bytes(f,"project",raw,sizeof raw,1);fprintf(f,",\"patterns\":[");for(int p=0;p<NTRK;p++){if(p)fputc(',',f);fputc('{',f);json_bytes(f,"bytes",loop_records[p],BK_REC,0);fputc('}',f);}fprintf(f,"]}");fclose(f);
 uint8_t end[]={5};epf_handle(end,1);if(!proj_import(&proj_scratch,raw,sizeof raw)||project_restore_runtime(&proj_scratch))return 9;
 transport_req=panic_req=0;seq_start();double seconds=3*16*60.0/g->bpm;
 uint32_t music=(uint32_t)(seconds*FS/CTL)*CTL,total=music+FS*3,frames=0,peak=0,clipped=0,alive=1;uint64_t energy=0;
 FILE *w=fopen(argv[3],"wb");if(!w)return 10;wav_hdr(w,total);
 for(unsigned at=0;at<total;at+=CTL){bank_poll();song_poll();if(at<music)alive&=song.playing;if(at==music)seq_stop();
  int32_t o[CTL*2];mix_block(o,CTL);for(unsigned j=0;j<CTL*2;j++){unsigned a=abs(o[j]);if(a>peak)peak=a;clipped+=a>=32767;energy+=(int64_t)o[j]*o[j];}
  for(unsigned j=0;j<CTL;j++)wav_put(w,o[j*2],o[j*2+1]);frames+=CTL;
 }
 rewind(w);wav_hdr(w,frames);fclose(w);
 int loops=alive&&!song.playing&&lists.song==SONG_OFF;for(int k=0;k<NTRK;k++)loops&=take_pass[k]>=3;
 f=fopen(argv[4],"w");fprintf(f,"{\"loopSeconds\":%.3f,\"previewSeconds\":%.3f,\"peak\":%u,\"clippedSamples\":%u,\"rms\":%.3f,\"threePassesVerified\":%s}\n",16*60.0/g->bpm,(double)frames/FS,peak,clipped,sqrt((double)energy/(frames*2)),loops?"true":"false");fclose(f);
 fprintf(stderr,"%s: three loops %s, peak %u, clips %u\n",g->slug,loops?"OK":"FAILED",peak,clipped);
 return !loops||peak<100||clipped?11:0;
}

#endif /* LOOP_PACK_SCORE_ONLY */
