/* SPDX-License-Identifier: GPL-3.0-only */
/* Original scores rendered and validated with the actual firmware. Build via generate_grooves.mjs. */
#define BACKUP_TEST_NO_MAIN 1
#include "../tests/backup_test.c"
static void ed_v(int32_t v) { uint32_t u=v+8192;ed_b(u);ed_b(u>>7); }
#include "../firmware/src/editor_project_file.c"
typedef struct {
 const char *slug,*name,*style,*key;
 int bpm,swing,spb,bars;
 uint32_t engine[3];const char *patch[3],*kit;
 int roots[4],chords[4][3],melody[8];
} groove_t;
static const groove_t G[]={
 {"dub-lantern","DUB LANTERN","Dub reggae","A minor",74,5,16,64,
  {ENGI_SYNTH,ENGI_SYNTH,ENGI_FMINI},{"DEEP BASS","FULL ORGAN","SYN FLUTE"},"STUDIO KIT",
  {33,33,38,40},{{57,60,64},{57,60,64},{57,62,65},{59,64,67}},{72,76,79,76,74,72,71,69}},
 {"rain-circuit","RAIN CIRCUIT","Liquid drum & bass","F minor",172,0,16,64,
  {ENGI_FM6,2u,ENGI_FMINI},{"FM BASS","SOFT KEYS","FLUTE SOFT"},"TIGHT KIT",
  {41,37,44,39},{{60,63,68},{60,65,68},{63,67,70},{58,63,67}},{77,80,84,82,80,77,75,72}},
 {"copper-coast","COPPER COAST","Bossa nova","C major",126,0,16,32,
  {ENGI_PHYS,ENGI_FM6,ENGI_FMINI},{"UPRIGHT","TINE EP","NYLON"},"PERC KIT",
  {36,33,38,43},{{64,67,71},{60,64,67},{65,69,72},{65,69,71}},{76,74,72,71,69,67,69,71}},
 {"market-sun","MARKET SUN","Afrobeat","D Dorian",110,3,16,48,
  {ENGI_FMINI,ENGI_FMINI,ENGI_SYNTH},{"RUBBER","CLAVI","POLY BRASS"},"PERC KIT",
  {38,38,43,38},{{60,65,69},{60,65,69},{59,62,67},{60,65,69}},{74,77,79,81,84,81,79,77}},
 {"night-bus","NIGHT BUS","UK garage / 2-step","F minor",132,30,16,48,
  {ENGI_FMINI,2u,ENGI_FM6},{"RUBBER SUB","SOFT KEYS","GLASS KEYS"},"CLUB HYBRID",
  {41,37,44,39},{{60,63,68},{60,65,68},{63,67,70},{58,63,67}},{72,75,77,80,79,77,75,72}},
 {"glass-alley","GLASS ALLEY","Half-time trap","C-sharp minor",144,0,16,32,
  {ENGI_FMINI,ENGI_FMINI,2u},{"ROUND SUB","WARM PAD","PD BELL"},"DEEP ANALOG",
  {37,33,40,35},{{61,64,68},{61,64,69},{59,64,68},{59,63,66}},{85,80,76,73,75,76,80,78}},
 {"pixel-harbor","PIXEL HARBOR","Chiptune adventure","E major",150,0,16,48,
  {3u,3u,3u},{"TRI BASS","CHIP BELL","PULSE LD"},"RHYTHM BOX",
  {40,37,33,35},{{64,68,71},{61,64,68},{61,64,69},{59,63,66}},{76,80,83,88,87,83,80,78}},
 {"orbit-waltz","ORBIT WALTZ","Minimal ambient waltz","D major",92,0,12,48,
  {ENGI_FMINI,ENGI_FMINI,ENGI_FM6},{"SUB SINE","VELVET PAD","GLASS BELL"},"PERC KIT",
  {38,35,43,45},{{61,66,69},{62,66,69},{62,67,71},{61,64,69}},{78,81,85,81,78,76,74,73}},
 {"iron-weather","IRON WEATHER","Cinematic industrial","C Phrygian",100,0,16,64,
  {ENGI_SYNTH,5u,ENGI_PHYS},{"DIRTY BASS","MONK CHANT","BOWED METAL"},"WAR DRUMS",
  {36,37,32,34},{{60,61,67},{61,65,68},{56,60,63},{58,61,65}},{72,73,79,73,72,70,68,67}},
 {"seven-stones","SEVEN STONES","Gamelan-inspired 7/8","D pentatonic",112,0,14,64,
  {ENGI_PHYS,ENGI_FM6,ENGI_PHYS},{"MARIMBA","FM MARIMBA","KALIMBA"},"CIRCUIT PERC",
  {38,41,45,43},{{62,65,69},{65,69,72},{62,69,74},{60,67,72}},{74,77,81,84,81,77,74,72}}
};
static uint8_t records[4][BK_REC],raw[PROJ_STORE5];
static const uint32_t tracks[]={0,1,2,5};
static void note(int k,int at,int pitch,int vel) {trk[k].step[at]=(step_t){.note={pitch},.n=1,.time=ST_NOTE,.vel=vel};}
static void tie(int k,int at,int n) {for(int j=1;j<n;j++)trk[k].step[at+j]=(step_t){.time=ST_TIE};}
static void chord(int at,const int *n,int vel,int duration) {
 trk[1].step[at]=(step_t){.note={n[0],n[1],n[2]},.n=3,.time=ST_NOTE,.vel=vel};tie(1,at,duration);
}
static void drum(int at,unsigned hit,int vel) {if(hit)trk[5].step[at]=(step_t){.time=ST_NOTE,.hit=hit,.vel=vel};}
static void patch(int k,uint32_t e,const char *name) {
 uint32_t p;for(p=0;p<ENGINES[e]->npresets;p++)if(str_eq(ENGINES[e]->presets[p].name,name))break;
 if(p==ENGINES[e]->npresets){fprintf(stderr,"missing preset %s\n",name);exit(2);}
 host_preset(&trk[k],e,p);trk[k].user=0;
 fprintf(stderr,"%d: %s / %s\n",k+1,ENGINES[e]->name,name);
}
static void compose(unsigned style) {
 const groove_t *g=&G[style];reset();dx_kits_reset();
 for(int k=0;k<3;k++)patch(k,g->engine[k],g->patch[k]);
 patch(3,ENGI_SYNTH,"INIT SYNTH");patch(4,ENGI_DRUM,"DRUM KIT");patch(5,ENGI_DRUM,g->kit);
 int levels[]={78,47,53,0,0,83};
 for(int k=0;k<NTRK;k++) {
  trk[k].p[P_AMODE]=0;trk[k].p[P_MUTE]=0;trk[k].p[P_SLEN]=g->spb*4;trk[k].p[P_SDIV]=2;
  trk[k].p[P_LEVEL]=levels[k];trk[k].p[P_SGATE]=76;trk[k].p[P_REV]=k==0?0:k==5?12:26;
  trk[k].p[P_DLY]=0;trk[k].p[P_CHOR]=0;
  for(int i=0;i<NSTEP;i++)trk[k].step[i]=(step_t){.time=ST_REST};
 }
 trk[0].p[P_VOICE]=V_MONO;trk[1].p[P_VOICE]=V_POLY;trk[2].p[P_VOICE]=V_MONO;
 trk[1].p[P_PAN]=-12;trk[2].p[P_PAN]=15;
 song.g[G_BPM]=g->bpm;song.g[G_SWING]=g->swing;song.g[G_DTIME]=1;song.g[G_DFDBK]=30;song.g[G_DMODE]=2;song.g[G_RTYPE]=0;
 if(style==0){trk[1].p[P_REL]=22;trk[1].p[P_DLY]=48;trk[2].p[P_DLY]=61;trk[2].p[P_REV]=47;song.g[G_DFDBK]=55;}
 if(style==1){trk[1].p[P_REL]=62;trk[1].p[P_REV]=37;trk[2].p[P_DLY]=20;}
 if(style==2){trk[1].p[P_REV]=22;trk[2].p[P_REL]=38;trk[0].p[P_LEVEL]=86;}
 if(style==3){trk[1].p[P_REL]=16;trk[2].p[P_REL]=25;trk[2].p[P_DLY]=14;}
 if(style==4){trk[1].p[P_REL]=24;trk[1].p[P_SGATE]=48;trk[2].p[P_DLY]=39;trk[0].p[P_LEVEL]=84;}
 if(style==5){trk[0].p[P_GLIDE]=14;trk[0].p[P_LEVEL]=80;trk[1].p[P_ATK]=30;trk[1].p[P_REL]=62;trk[2].p[P_DLY]=31;trk[2].p[P_REV]=44;}
 if(style==6){trk[1].p[P_LEVEL]=36;trk[2].p[P_LEVEL]=46;trk[2].p[P_DLY]=12;trk[2].p[P_SGATE]=56;}
 if(style==7){trk[0].p[P_LEVEL]=90;trk[1].p[P_LEVEL]=75;trk[2].p[P_LEVEL]=88;trk[1].p[P_ATK]=50;trk[1].p[P_REL]=91;trk[1].p[P_REV]=68;trk[2].p[P_DLY]=45;trk[2].p[P_REV]=70;trk[5].p[P_LEVEL]=56;song.g[G_RTYPE]=2;}
 if(style==8){trk[0].p[P_DIST]=27;trk[0].p[P_LEVEL]=67;trk[1].p[P_REV]=57;trk[1].p[P_LEVEL]=36;trk[2].p[P_DLY]=30;trk[2].p[P_LEVEL]=42;trk[5].p[P_REV]=38;}
 if(style==9){trk[0].p[P_VOICE]=V_POLY;trk[0].p[P_LEVEL]=92;trk[1].p[P_LEVEL]=76;trk[2].p[P_LEVEL]=94;trk[1].p[P_REV]=40;trk[2].p[P_DLY]=28;trk[2].p[P_REV]=48;trk[5].p[P_LEVEL]=68;}
 for(int b=0;b<4;b++) {
  int s=b*g->spb,r=g->roots[b];
  switch(style) {
   case 0: {int p[]={0,3,6,10,14};for(int j=0;j<5;j++){note(0,s+p[j],r+(j==3?7:0),j?89:111);if(j==0||j==3)tie(0,s+p[j],2);}for(int j=2;j<16;j+=4)chord(s+j,g->chords[b],j==6?73:61,1);
    if(b%2==0){note(2,s+5,g->melody[b],78);tie(2,s+5,2);note(2,s+11,g->melody[b+1],65);}else{note(2,s+2,g->melody[b+3],77);note(2,s+14,g->melody[b+4],64);}break;}
   case 1: {int p[]={0,6,8,11,14};for(int j=0;j<5;j++){note(0,s+p[j],r+(j==3?12:0),j%2?91:107);if(j==0)tie(0,s,4);}chord(s,g->chords[b],72,12);chord(s+14,g->chords[b],48,2);
    int p2[]={0,3,6,8,11,14};for(int j=0;j<6;j++){note(2,s+p2[j],g->melody[(j+b*2)%8],j%3?66:85);if(j==0||j==3)tie(2,s+p2[j],2);}break;}
   case 2: {int p[]={0,6,8,14};for(int j=0;j<4;j++)note(0,s+p[j],r+(j%2?7:0),j%2?73:94);
    int cp[]={0,3,6,10,13};for(int j=0;j<5;j++)chord(s+cp[j],g->chords[b],j==0?69:54,2);
    int mp[]={0,3,5,8,11,14};for(int j=0;j<6;j++){note(2,s+mp[j],g->melody[(b*2+j)%8],j==0?83:65);if(j==3)tie(2,s+mp[j],2);}break;}
   case 3: {int p[]={0,3,5,7,10,12,15};for(int j=0;j<7;j++)note(0,s+p[j],r+(j==2||j==5?7:j==6?10:0),j%2?84:105);
    int cp[]={2,5,8,11,14};for(int j=0;j<5;j++)chord(s+cp[j],g->chords[b],j%2?56:71,1);
    int mp[]={1,4,7,10,12,15};for(int j=0;j<6;j++)if(b%2==0||j>2)note(2,s+mp[j],g->melody[(j+b)%8],j%3?71:90);break;}
   case 4: {int p[]={0,3,7,10,14};for(int j=0;j<5;j++){note(0,s+p[j],r+(j==2?12:j==4?7:0),j==0?112:91);if(j==0)tie(0,s,2);}
    int cp[]={2,7,10,14};for(int j=0;j<4;j++)chord(s+cp[j],g->chords[b],j%2?61:79,1);
    int mp[]={1,6,11,13};for(int j=0;j<4;j++)note(2,s+mp[j],g->melody[(b+j*2)%8],j%2?63:78);break;}
   case 5: {int p[]={0,6,11,14};for(int j=0;j<4;j++){note(0,s+p[j],r+(j==3?12:0),j==0?114:91);if(j<2)tie(0,s+p[j],3);}chord(s,g->chords[b],60,14);
    int mp[]={0,3,6,8,12,15};for(int j=0;j<6;j++)if(b<2||j%2==0)note(2,s+mp[j],g->melody[(j+b)%8],j%3?59:76);break;}
   case 6: {for(int j=0;j<16;j+=2)note(0,s+j,r+(j%4?12:0),j%4?79:103);chord(s,g->chords[b],59,6);chord(s+8,g->chords[b],50,6);
    for(int j=0;j<16;j++){int ix=(j<8?j:14-j)+b;note(2,s+j,g->melody[(ix+8)%8]+(b==3&&j>11?12:0),j%4?65:91);}break;}
   case 7: {note(0,s,r,83);tie(0,s,10);chord(s,g->chords[b],64,11);
    note(2,s+2,g->melody[b*2],61);tie(2,s+2,3);note(2,s+7,g->melody[b*2+1],51);tie(2,s+7,3);break;}
   case 8: {int p[]={0,3,6,8,10,14};for(int j=0;j<6;j++){note(0,s+p[j],r+(j==3?12:0),j%3?89:117);if(j==1||j==5)trk[0].step[s+p[j]].flags=SF_ACCENT;}chord(s,g->chords[b],65,15);
    note(2,s+2,g->melody[b*2],71);tie(2,s+2,4);note(2,s+10,g->melody[b*2+1],58);tie(2,s+10,4);break;}
   case 9: {int p[]={0,6,10};for(int j=0;j<3;j++)note(0,s+p[j],r+(j==1?12:b==2?5:7),j==0?110:85);
    for(int j=0;j<14;j+=2)note(1,s+j,g->chords[b][(j/2+b)%3],j%6?65:85);
    for(int j=1;j<14;j+=2)note(2,s+j,g->melody[(j/2+b*2)%8],j%6==1?93:70);break;}
  }
  for(int j=0;j<g->spb;j++) {
   unsigned h=0;int vel=84;
   switch(style) {
    case 0:h=(j==8?1u|2u:0)|(j==4||j==12?1u<<6:0)|(j%4==2?1u<<3:0);vel=j==8?110:55;break;
    case 1:h=(j==0||j==6||j==10?1u:0)|(j==4||j==12?2u:0)|(j%2==0?1u<<3:0)|(j==15&&b==3?2u:0);vel=j==4||j==12?112:j%4?68:97;break;
    case 2:h=(j==0||j==6||j==8||j==14?1u:0)|(j==2||j==5||j==8||j==12||j==15?1u<<6:0)|(j%4==2?1u<<3:0);vel=j%4==0?80:56;break;
    case 3:h=(j==0||j==7||j==10?1u:0)|(j==4||j==12?2u:0)|(j%2==0?1u<<3:0)|(j==3||j==6||j==11||j==14?1u<<7:0)|(j==5||j==13?1u<<5:0);vel=j%4==0?107:69;break;
    case 4:h=(j==0||j==7||j==10?1u:0)|(j==4||j==12?2u|4u:0)|(j==2||j==5||j==8||j==11||j==14?1u<<3:0)|(j==15&&b%2?1u<<4:0);vel=j==4||j==12?106:j==7?86:64;break;
    case 5:h=(j==0||j==6||j==11?1u:0)|(j==8?2u|4u:0)|(j%2==0||j==7||j==15?1u<<3:0)|(j==14?1u<<4:0);vel=j==8?111:j%4==0?98:59;break;
    case 6:h=(j%4==0?1u:0)|(j==4||j==12?2u:0)|(j%2==0?1u<<3:0)|(j==15&&b==3?1u<<5:0);vel=j%4?60:99;break;
    case 7:h=(j==0?1u:0)|(j==4||j==8?1u<<6:0)|(j==10?1u<<7:0);vel=j==0?63:37;break;
    case 8:h=(j==0||j==6||j==8?1u:0)|(j==4||j==12?2u|1u<<5:0)|(j==3||j==10||j==15?1u<<7:0)|(j%2==0?1u<<3:0);vel=j==4||j==12?118:j%4==0?104:58;break;
    case 9:h=(j==0||j==6||j==10?1u<<5:0)|(j==4||j==8||j==12?1u<<6:0)|(j==13?1u<<7:0);vel=j==0?99:65;break;
   }
   drum(s+j,h,vel);
   if(style==5&&j==15)step_set_ratchet(&trk[5].step[s+j],b%2?4:2);
  }
 }
}
/* All tracks use four-bar cells. Eight formal sections, with rests and repeats;
 * the shared pool needs only four patterns per project, not one per section. */
static void arrange(unsigned style) {
 const groove_t *g=&G[style];
 static const uint8_t reps32[]={1,1,1,1,1,1,1,1},reps48[]={1,2,2,1,1,1,3,1},reps64[]={1,2,2,1,2,2,4,2};
 static const uint8_t masks[]={9,11,15,5,6,11,15,9}; /* bass, harmony, melody, drums */
 const uint8_t *reps=g->bars==64?reps64:g->bars==48?reps48:reps32;
 for(int role=0;role<4;role++) {
  uint32_t k=tracks[role];
  if(!bk_pack(records[role],&trk[k])||pool_put(role,records[role]))exit(3);
  trk_pid[k]=role+1;
  for(int section=0;section<8;section++) {
   uint32_t mask=masks[section];
   if(style==7&&section==0)mask=3; /* waltz opens as bass and pad */
   if(style==9&&section==0)mask=13;
   lists.ent[k][section][0]=mask&(1u<<role)?role+1:PAT_REST;
   lists.ent[k][section][1]=reps[section]-1;
  }
  lists.cur[k]=0;
 }
 lists.song=SONG_ONCE;sel_set(0);song.seq_mode=0;
 project_capture(&proj_scratch);memset(proj_scratch.name,0,sizeof proj_scratch.name);
 memcpy(proj_scratch.name,g->name,str_len(g->name));
 if(!proj_pack2((project_store_t*)raw,&proj_scratch,PROJ_SKF))exit(4);
 memcpy(ED_BK_RAW,raw,sizeof raw);epf.kind=0;epf.pos=epf.length=sizeof raw;epf.crc=st_crc32(raw,sizeof raw);
 if(epf_validate()) {fprintf(stderr,"project parameter validation failed\n");exit(5);}epf.id=19;if(epf_commit())exit(6);
 fprintf(stderr,"native import into slot T validated\n");
}
static void json_bytes(FILE *f,const char *name,const uint8_t *a,uint32_t n,int comma) {
 fprintf(f,"%s\"%s\":[",comma?",":"",name);for(uint32_t i=0;i<n;i++)fprintf(f,"%s%u",i?",":"",a[i]);fputc(']',f);
}
#ifndef GROOVE_SCORE_ONLY
int main(int argc,char **argv) {
 if(argc!=5)return 1;unsigned id=atoi(argv[1]);if(id>=sizeof G/sizeof G[0])return 1;
 const groove_t *g=&G[id];compose(id);arrange(id);
 rep_n=0;uint8_t begin[]={0};epf_handle(begin,1);if(rep_n<124||rep[1])return 7;
 FILE *f=fopen(argv[2],"w");if(!f)return 8;
 fprintf(f,"{\"slug\":\"%s\",\"name\":\"%s\",\"style\":\"%s\",\"key\":\"%s\",\"bpm\":%d,\"bars\":%d,\"stepsPerBar\":%d,\"firmware\":\"%s\"",g->slug,g->name,g->style,g->key,g->bpm,g->bars,g->spb,UNDERTOW_VERSION);
 json_bytes(f,"compat",rep+2,14,1);fprintf(f,",\"engines\":[");for(uint32_t e=0;e<NENGINES;e++)fprintf(f,"%s\"%s\"",e?",":"",ENGINES[e]->name);fprintf(f,"]");
 json_bytes(f,"project",raw,sizeof raw,1);fprintf(f,",\"patterns\":[");for(int p=0;p<4;p++){if(p)fputc(',',f);fputc('{',f);json_bytes(f,"bytes",records[p],BK_REC,0);fputc('}',f);}fprintf(f,"]}");fclose(f);
 uint8_t end[]={5};epf_handle(end,1);if(!proj_import(&proj_scratch,raw,sizeof raw)||project_restore_runtime(&proj_scratch))return 9;
 song_rewind();transport_req=0;panic_req=0;seq_start();
 double expected=g->bars*g->spb*0.25*60.0/g->bpm;
 uint32_t limit=(uint32_t)((expected+12)*FS/CTL)*CTL,frames=0,stop=0,peak=0,clipped=0,seen[6]={0};uint64_t energy=0;
 FILE *w=fopen(argv[3],"wb");if(!w)return 10;wav_hdr(w,limit);
 for(uint32_t at=0;at<limit;at+=CTL) {
  bank_poll();song_poll();
  if(!song.playing&&!stop)stop=at;
  for(int k=0;k<NTRK;k++)seen[k]|=1u<<lists.cur[k];
  int32_t o[2*CTL];mix_block(o,CTL);
  for(uint32_t j=0;j<2*CTL;j++){uint32_t a=abs(o[j]);if(a>peak)peak=a;clipped+=a>=32767;energy+=(int64_t)o[j]*o[j];}
  for(uint32_t j=0;j<CTL;j++)wav_put(w,o[j*2],o[j*2+1]);frames=at+CTL;
  if(stop&&at-stop>FS*4u)break;
 }
 rewind(w);wav_hdr(w,frames);fclose(w);
 int complete=stop!=0&&fabs((double)stop/FS-expected)<0.5;
 for(int role=0;role<4;role++)complete&=(seen[tracks[role]]&255u)==255u;
 f=fopen(argv[4],"w");fprintf(f,"{\"seconds\":%.3f,\"renderedSeconds\":%.3f,\"peak\":%u,\"clippedSamples\":%u,\"rms\":%.3f,\"allSectionsPlayed\":%s}\n",(double)stop/FS,(double)frames/FS,peak,clipped,sqrt((double)energy/(frames*2)),complete?"true":"false");fclose(f);
 fprintf(stderr,"%s: %.2fs expected %.2fs, peak %u, clipped %u, all sections %s\n",g->name,(double)stop/FS,expected,peak,clipped,complete?"yes":"NO");
 return !complete||!peak||clipped?11:0;
}

#endif /* GROOVE_SCORE_ONLY */
