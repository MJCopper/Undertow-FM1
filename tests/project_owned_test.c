/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef UNDERTOW_VERSION
#define UNDERTOW_VERSION "v2.7.2"
#endif
#define BACKUP_TEST_NO_MAIN 1
#include "backup_test.c"
static void ed_v(int32_t v){uint32_t u=v+8192;ed_b(u);ed_b(u>>7);}
#include "../firmware/src/editor_project_file.c"
static void record(uint8_t*r,unsigned n){
 trk[0].step[0]=(step_t){.time=ST_NOTE,.n=1,.note={(uint8_t)(24+n%80)},.vel=(uint8_t)(40+n/80)};
 trk[0].p[P_SLEN]=16;bk_pack(r,&trk[0]);
}
static void empty_work(void){(void)ps_select(0);lists_clear();memset(trk_pid,0,sizeof trk_pid);for(unsigned k=0;k<NTRK;k++)for(unsigned j=0;j<NSTEP;j++)trk[k].step[j]=(step_t){.time=ST_REST};}
static int read_note(unsigned id){uint8_t r[BK_REC];step_t s;if(pat_read(id,r)||!step_get9(&s,r+BK_STEPS))return -1;return s.note[0];}
static int unit_tests(void){
 int bad=0;uint8_t r[BK_REC];reset();song.playing=1;unsigned beforeErase=erases;bad+=check("project-owned: storage initialization never writes during playback",ps_ensure()!=0&&erases==beforeErase);song.playing=0;record(r,1);pool_put(0,r);record(r,9);pool_put(7,r);lists.ent[0][0][0]=1;project_capture(&proj_scratch);proj_pack2(&proj_wire,&proj_scratch,PROJ_SKF);
 st_save(proj_object(0),&proj_wire,PROJ_STORE5);st_save(proj_object(1),&proj_wire,PROJ_STORE5);proj_fetch(0);proj_fetch(1);
 bad+=check("project-owned: old storage is cleared instead of migrated",!ps_ensure()&&!project_used(0)&&!project_used(1)&&read_note(7)<0&&ps_local);
 record(r,1);pool_put(0,r);project_save(0);project_save(1);
 unsigned cleanErases=erases;bank_boot();bad+=check("project-owned: new storage survives the next boot without another reset",!ps_ensure()&&project_used(0)&&project_used(1)&&erases==cleanErases);
 project_load(0);record(r,8);pool_put(0,r);project_save(0);project_load(1);
 bad+=check("project-owned: edits to a formerly shared pattern stay in one project",read_note(0)==25);project_load(0);bad+=check("project-owned: edited project retains its own pattern",read_note(0)==32);
 project_capture(&proj_scratch);proj_scratch.t[0].p[P_LEVEL]=77;proj_scratch.sum=proj_sum(&proj_scratch);proj_pack2(&proj_wire,&proj_scratch,PROJ_SKF);st_save(proj_object(0),&proj_wire,PROJ_STORE5);
 project_load(0);bad+=check("project-owned: a warm RAM cache cannot hide a newer flash commit",trk[0].p[P_LEVEL]==77);

 /* Every erase boundary in the destructive upgrade reset must resume. */
 int resetCuts=1;
 for(int cut=0;cut<=91;cut++){
  reset();project_capture(&proj_scratch);proj_pack2(&proj_wire,&proj_scratch,PROJ_SKF);
  uint32_t oldMagic=0x314c5053u;memcpy(proj_wire.raw+PS_MAP_AT,&oldMagic,4);
  uint32_t sum=proj_hash(proj_wire.raw,PROJ_STORE5-4);memcpy(proj_wire.raw+PROJ_STORE5-4,&sum,4);
  st_save(proj_object(0),&proj_wire,PROJ_STORE5);st_save(OBJ_AUTOSAVE,&proj_wire,PROJ_STORE5);
  memset(nor+0xDC000,0x5a,0x4000);memset(nor+0xFC000,0x6b,0x2000);
  erase_fail_after=cut;(void)ps_ensure();erase_fail_after=-1;bank_boot();
  resetCuts&=!ps_ensure()&&!project_used(0)&&st_load(OBJ_AUTOSAVE,st_buf,ST_PAYLOAD_MAX)<0;
  for(unsigned j=0;j<0x4000;j++)resetCuts&=nor[0xDC000+j]==0x5a;
  for(unsigned j=0;j<0x2000;j++)resetCuts&=nor[0xFC000+j]==0x6b;
  unsigned savedErases=erases;bank_boot();resetCuts&=!ps_ensure()&&erases==savedErases;
 }
 bad+=check("project-owned: interrupted upgrade reset resumes and preserves settings/sounds",resetCuts);
 reset();empty_work();record(r,1);pool_put(0,r);project_save(0);project_save(1);record(r,8);pool_put(0,r);project_save(0);
 int gc=1;for(unsigned i=0;i<600;i++){record(r,100+i);if(pool_put(1,r)){gc=0;break;}}
 bank_boot();project_load(1);gc&=read_note(0)==25;project_load(0);gc&=read_note(0)==32;
 bad+=check("project-owned: 600 edits trigger cleanup without losing saved projects",gc);
 reset();empty_work();project_save(0);int moved=1;
 for(unsigned i=0;i<PS_RECORDS-4u;i++){record(r,800+i);int key=ps_put(r);if(key<0){moved=0;break;}if(i%4==0){ps_active[i/4]=(uint8_t)key;bk.len[i/4]=16;bk.div[i/4]=2;}}
 moved&=!project_save(0);uint32_t beforeMoves=ps_top;
 for(unsigned i=0;i<60;i++){record(r,1200+i);if(pool_put(63,r)){moved=0;break;}}
 moved&=ps_top-beforeMoves>60;bank_boot();project_load(0);moved&=read_note(0)==24+(800%80);
 bad+=check("project-owned: fragmented live sectors relocate without changing project keys",moved);
 int recordCuts=1;for(int cut=0;cut<=5;cut++){
  reset();empty_work();record(r,1);pool_put(0,r);project_save(0);record(r,8);program_fail_after=cut;(void)pool_put(0,r);program_fail_after=-1;bank_boot();project_load(0);recordCuts&=read_note(0)==25;
 }
 bad+=check("project-owned: torn immutable-record writes cannot alter saved patterns",recordCuts);

 reset();empty_work();project_save(0);
 for(unsigned i=0;i<16;i++){record(r,i);pool_put(i,r);}
 record(r,15);uint32_t beforeRead=read_bytes,beforeTop=ps_top;
 int duplicate=ps_put(r);
 bad+=check("project-owned: CRC filtering avoids reading unrelated pattern payloads",
            duplicate>0&&ps_top==beforeTop&&read_bytes-beforeRead<16u*sizeof(ps_hdr_t)+2u*BK_REC);
 unsigned beforeGC=erases;read_fail_after=0;
 int gcError=ps_space();read_fail_after=-1;
 bad+=check("project-owned: root read errors abort garbage collection without erasing",
            gcError<0&&erases==beforeGC);
 read_fail_after=0;int bootError=ps_boot();read_fail_after=-1;
 unsigned beforeBootWrite=erases;
 int refused=ps_put(r);int recovered=ps_ensure();
 bad+=check("project-owned: incomplete pattern scans cannot allocate until retried",
            bootError&&refused<0&&erases==beforeBootWrite&&!recovered);

 int cuts=1;for(int cut=0;cut<=13;cut++){
  reset();empty_work();record(r,1);pool_put(0,r);project_save(0);record(r,8);pool_put(0,r);
  program_fail_after=cut;int rc=project_save(0);program_fail_after=-1;bank_boot();project_load(0);
  cuts&=read_note(0)==(rc?25:32);
 }
 bad+=check("project-owned: interrupted metadata writes preserve the last committed root",cuts);
 reset();empty_work();int full=1;
 for(unsigned slot=0;slot<20;slot++){empty_work();for(unsigned j=0;j<12;j++){record(r,slot*12+j);if(pool_put(j,r))full=0;}if(project_save(slot))full=0;}
 unsigned added=0;for(unsigned i=0;i<20;i++){record(r,300+i);if(pool_put(20+i,r))break;added++;}
 full&=added<=8;
 bank_boot();for(unsigned slot=0;slot<20;slot++){project_load(slot);full&=read_note(0)==(int)(24+(slot*12)%80);}
 bad+=check("project-owned: full flash fails safely and all twenty projects survive",full);
 reset();empty_work();
 for(unsigned slot=0;slot<3;slot++){empty_work();for(unsigned j=0;j<6;j++){record(r,slot*6+j);pool_put(j,r);}project_save(slot);}
 static uint8_t archive[45+PS_RECORDS/4][3840];static uint32_t lengths[45+PS_RECORDS/4];
 int backed=ed_bk_capture()==0;uint32_t liveLen=0,liveCRC=0;
 backed&=!list(0,&liveLen,&liveCRC);static uint8_t liveCheck[PROJ_STORE5];backed&=!get_all(0,liveCheck,liveLen)&&st_crc32(liveCheck,liveLen)==liveCRC;
 for(unsigned i=0;i<ED_BK_N;i++){unsigned len=0,id=ED_BK_IDS[i];const uint8_t*data=ed_bk_object(id,&len);lengths[id]=len;if(len)memcpy(archive[id],data,len);}
 reset();
 for(unsigned id=45;id<45+PS_RECORDS/4;id++){unsigned rc=put_all(id,archive[id],lengths[id],st_crc32(archive[id],lengths[id]));if(rc)fprintf(stderr,"pattern backup object %u rc %u\n",id,rc);backed&=!rc;}
 for(unsigned i=0;i<ED_BK_N;i++){unsigned id=ED_BK_IDS[i];if(id==0||id>=45||ED_BK_BANK(id)||(id>=32&&id<=34))continue;unsigned rc=put_all(id,archive[id],lengths[id],st_crc32(archive[id],lengths[id]));if(rc)fprintf(stderr,"metadata backup object %u rc %u\n",id,rc);backed&=!rc;}
 unsigned liveRc=put_all(0,archive[0],lengths[0],st_crc32(archive[0],lengths[0]));if(liveRc)fprintf(stderr,"live backup rc %u\n",liveRc);backed&=!liveRc;
 bank_boot();for(unsigned slot=0;slot<3;slot++){project_load(slot);int got=read_note(0);if(got!=(int)(24+slot*6))fprintf(stderr,"restored slot %u note %d expected %u\n",slot,got,24+slot*6);backed&=got==(int)(24+slot*6);}
 bad+=check("project-owned: complete backups carry immutable records to an empty device",backed);
 sks_t leaseSettings={0};settings_export(&leaseSettings);(void)put_begin(1,sizeof leaseSettings,st_crc32(&leaseSettings,sizeof leaseSettings));
 int lease=project_transfer_busy==2;uint8_t start[]={0};rep_n=0;epf_handle(start,1);lease&=rep[1]==3;
 fm1_ms+=15001;ed_bk_poll();lease&=!project_transfer_busy&&ps_local;project_load(0);lease&=read_note(0)==24;
 bad+=check("project-owned: complete restore leases block transfers and expire safely",lease);

 printf("Project-owned storage unit tests: %s\n",bad?"FAILED":"passed");return bad;
}
int main(int argc,char **argv){
 int bad=unit_tests();if(argc<2)return !!bad;
 reset();FILE*f=fopen(argv[1],"rb");if(!f)return 2;unsigned count=(unsigned)fgetc(f);if(!count||count>20)return 3;uint32_t hashes[20][NPAT]={{0}};unsigned expectedPatterns[20]={0};
 for(unsigned slot=0;slot<count;slot++){
  uint8_t meta[PROJ_STORE5],r[BK_REC];if(fread(meta,1,sizeof meta,f)!=sizeof meta)return 4;unsigned n=(unsigned)fgetc(f);expectedPatterns[slot]=n;uint8_t begin[]={0},scope[]={9,(uint8_t)slot};rep_n=0;epf_handle(begin,1);epf_handle(scope,2);
  for(unsigned j=0;j<n;j++){unsigned id=(unsigned)fgetc(f);if(id>=NPAT||fread(r,1,sizeof r,f)!=sizeof r)return 5;
   hashes[slot][id]=st_crc32(r,sizeof r);memcpy(ED_BK_RAW,r,sizeof r);epf.kind=1;epf.id=id;epf.length=epf.pos=sizeof r;epf.crc=st_crc32(r,sizeof r);if(epf_commit())return 6;
  }
  memcpy(ED_BK_RAW,meta,sizeof meta);epf.kind=0;epf.id=slot;epf.length=epf.pos=sizeof meta;epf.crc=st_crc32(meta,sizeof meta);if(epf_commit())return 7;uint8_t end[]={5};epf_handle(end,1);
 }
 fclose(f);bank_boot();int all=1;
 for(unsigned slot=0;slot<count;slot++){
  project_load(slot);all&=proj_cur==slot;unsigned used=0;for(unsigned id=0;id<NPAT;id++)if(pool_used(id)){uint8_t r[BK_REC];used++;all&=!pat_read(id,r)&&st_crc32(r,sizeof r)==hashes[slot][id];}all&=used==expectedPatterns[slot];
  project_t before,after;project_capture(&before);gen_enter();gen_request(GN_INTRO);seq_start();int32_t o[CTL*2];for(unsigned b=0;b<1024;b++){bank_poll();song_poll();mix_block(o,CTL);}seq_stop();gen_exit();project_capture(&after);all&=!memcmp(&before,&after,sizeof before);
  uint8_t begin[]={0};epf_handle(begin,1);all&=!epf_read(0,slot+1);for(unsigned id=0;id<NPAT;id++)if(hashes[slot][id])all&=!epf_read(1,id)&&st_crc32(ED_BK_RAW,BK_REC)==hashes[slot][id];uint8_t end[]={5};epf_handle(end,1);
 }
 bad+=check("project-owned: the complete six-track library coexists, reboots, plays, and exports independently",all);
 printf("Project-owned %u-groove library: %s\n",count,bad?"FAILED":"passed");return !!bad;
}
