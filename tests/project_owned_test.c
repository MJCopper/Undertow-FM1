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
#if UP_CATALOGUE
static int catalogue_test(void){
 reset();empty_work();
 up_rec_t sound={.used=UP_USED,.ver=UP_VER_SID,.engine=ENGI_FM6,.np=SID_COUNT,.name="TEST"};
 memset(sound.sid,64,sizeof sound.sid);sound.sid[UP_CATEGORY_SID]=UP_CATEGORY_BASE+1;
 int ok=sizeof up_info+sizeof up_cached<700;
 for(unsigned i=0;i<UP_SLOTS;i++){sound.name[0]='A'+i%26;ok&=!up_put(i,&sound);}
 up_boot();unsigned before=read_bytes;
 for(unsigned i=0;i<UP_SLOTS;i++){
  char name[13];up_name(i,name);
  ok&=up_used(i)&&name[0]=='A'+i%26&&up_engine(i)==ENGI_FM6&&up_category(i)==1;
 }
 ok&=before==read_bytes;
 ok&=!memcmp(up_rec(31),&sound,sizeof sound);
 before=read_bytes;ok&=up_rec(31)->name[0]==sound.name[0]&&before==read_bytes;
 ok&=!up_rename(31,"CHANGED")&&!memcmp(up_rec(31)->name,"CHANGED",7);
 ok&=!up_put(31,0)&&!up_used(31)&&!up_rec(31)->used;
 up_boot();ok&=!up_used(31)&&up_used(30);
 read_fail_after=0;uint32_t len=0;
 ok&=!ed_bk_object(6,&len)&&!len&&up_storage_error();
 read_fail_after=-1;up_boot();ok&=!up_storage_error()&&up_used(0);
 return check("catalogue: no flash access while browsing, refresh on edit and fail closed on read error",ok);
}
#endif
static int unit_tests(void){
 int bad=0;uint8_t r[BK_REC];reset();song.playing=1;unsigned beforeErase=erases;bad+=check("project-owned: storage initialization never writes during playback",ps_ensure()!=0&&erases==beforeErase);song.playing=0;record(r,1);pool_put(0,r);record(r,9);pool_put(7,r);lists.ent[0][0][0]=1;project_capture(&proj_scratch);proj_pack2(&proj_wire,&proj_scratch,PROJ_SKF);
 {
  uint16_t map[NPAT]={0},decoded[NPAT]={0};uint8_t raw[PROJ_STORE5]={0};
  map[0]=256;map[7]=511;map[8]=257;map[63]=510;
  ps_attach(raw,map);ps_copy_map(decoded,raw);
  bad+=check("project-owned: local maps round-trip nine-bit keys",ps_raw_local(raw)&&!memcmp(map,decoded,sizeof map));
 }
 {
  uint8_t input[BK_REC],packed[BK_REC],decoded[BK_REC];int ok=1;
  for(unsigned seed=0;seed<256;seed++){
   uint32_t v=seed+1u;
   for(unsigned j=0;j<BK_REC;j++){v=v*1664525u+1013904223u;input[j]=(v&7u)?0u:(uint8_t)(v>>24);}
   unsigned n=ps_pack(input,packed);if(n<BK_REC)ok&=!ps_unpack(packed,n,decoded)&&!memcmp(input,decoded,BK_REC);
  }
  for(unsigned j=0;j<BK_REC;j++)input[j]=(uint8_t)(j%255u+1u);
  ok&=ps_pack(input,packed)==BK_REC;
  packed[0]=127;ok&=ps_unpack(packed,1,decoded)!=0;
  bad+=check("project-owned: compact codec round-trips and falls back for dense data",ok);
 }
 {
  uint8_t compact[BK_REC],dense[BK_REC],actual[BK_REC],backup[3840];uint32_t len=0;
  reset();empty_work();record(compact,4);
  for(unsigned i=0;i<BK_REC;i++)dense[i]=(uint8_t)(i%255u+1u);
  int key1=ps_put(compact),key2=ps_put(dense);
  int slot1=ps_find((unsigned)key1),slot2=ps_find((unsigned)key2);
  int ok=key1>0&&key2>0&&slot1>=0&&slot2>=0&&slot1/8==slot2/8;
  if(ok){
   ps_active[0]=(uint16_t)key1;ps_active[1]=(uint16_t)key2;
   const uint8_t *data=ps_backup((unsigned)slot1/8u,&len);
   ok=data&&len<=sizeof backup;
   if(ok){
    memcpy(backup,data,len);
    ok=!ps_backup_restore((unsigned)slot1/8u,backup,len)&&
       !ps_read_key((unsigned)key1,actual)&&!memcmp(actual,compact,BK_REC)&&
       !ps_read_key((unsigned)key2,actual)&&!memcmp(actual,dense,BK_REC);
   }
  }
  bad+=check("project-owned: mixed compact and dense sectors survive backup and restore",ok);
 }
  {
   uint8_t old[BK_REC],incoming[BK_REC],actual[BK_REC],archive[BK_REC+9u],project[PROJ_STORE5];
   reset();empty_work();record(old,2);pool_put(0,old);project_save(0);
   unsigned oldkey=ps_active[0];record(incoming,19);
   unsigned packed=ps_pack(incoming,archive+9u);archive[0]=2;
   uint16_t entry=(uint16_t)oldkey,n=(uint16_t)packed;uint32_t seq=1;
   memcpy(archive+1,&entry,2);memcpy(archive+3,&n,2);memcpy(archive+5,&seq,4);
   ps_restore_begin();
   int ok=!ps_backup_restore(0,archive,packed+9u);
   int newkey=ps_restored[oldkey];
   ok&=newkey&&newkey!=oldkey&&!ps_read_key(oldkey,actual)&&!memcmp(actual,old,BK_REC);
   ok&=!ps_read_key(newkey,actual)&&!memcmp(actual,incoming,BK_REC);
   memset(project,0,sizeof project);uint16_t map[NPAT]={0};map[0]=(uint16_t)oldkey;ps_attach(project,map);
   ok&=!ps_restore_project(project);ps_copy_map(map,project);ok&=map[0]==newkey;
   ps_restore_end();
   bad+=check("project-owned: restoring a reused key stages new data without changing saved projects",ok);
  }
 {
  reset();empty_work();
  uint8_t archive[BK_REC+9]={2},project[PROJ_STORE5]={0};
  uint16_t map[NPAT]={511,256},key=511;
  record(r,41);int existing=ps_put(r);
  uint16_t n=ps_pack(r,archive+9);
  memcpy(archive+1,&key,2);memcpy(archive+3,&n,2);
  unsigned writes=programs;
  int ok=existing>0&&!ps_backup_restore(0,archive,n+9)&&!ps_backup_restore(0,archive,n+9);
  key=256;memcpy(archive+1,&key,2);
  ok&=!ps_backup_restore(1,archive,n+9)&&programs==writes;
  ps_attach(project,map);ok&=!ps_restore_project(project);ps_copy_map(map,project);
  ok&=map[0]==existing&&map[1]==existing;
  record(r,42);n=ps_pack(r,archive+9);memcpy(archive+3,&n,2);
  ok&=ps_backup_restore(1,archive,n+9)==2&&programs==writes;
  ps_restore_end();ps_restore_begin();
  ok&=ps_restore_project(project)!=0;ps_restore_end();
  bad+=check("restore remaps high keys without writes, rejects conflicts and forgets cancelled mappings",ok);
 }
 {
  reset();empty_work();int ok=!ps_ensure();
  for(unsigned i=0;i<8;i++){record(r,600+i);ok&=!pool_put(i,r);}
  project_save(0);
  uint8_t archive[BK_REC+9]={2},actual[BK_REC];
  unsigned limit=(PS_SECTORS-2u)*8u;
  for(unsigned i=0;i<=limit;i++){
   record(r,i);uint16_t n=ps_pack(r,archive+9),key=i+1;
   memcpy(archive+1,&key,2);memcpy(archive+3,&n,2);
   int rc=ps_backup_restore(i/8,archive,n+9);
   ok&=i==limit?rc==4:rc==0;
  }
  for(unsigned i=0;i<limit;i++){
   record(r,i);ok&=!ps_read_key(ps_restored[i+1],actual)&&!memcmp(actual,r,BK_REC);
  }
  ps_restore_end();bank_boot();project_load(0);
  for(unsigned i=0;i<8;i++){record(r,600+i);ok&=!pat_read(i,actual)&&!memcmp(actual,r,BK_REC);}
  bad+=check("restore pins staged patterns and refuses overflow without losing prior projects",ok);
 }
 {
  static uint8_t saved_flash[0x100000];
  uint8_t old[BK_REC],incoming[BK_REC],archive[BK_REC+9u];int ok=1;
  reset();empty_work();record(old,3);pool_put(0,old);project_save(0);
  unsigned key=ps_active[0];for(unsigned i=0;i<BK_REC;i++)incoming[i]=(uint8_t)(i%251u+1u);
  unsigned packed=ps_pack(incoming,archive+9u);archive[0]=2;
  uint16_t entry=(uint16_t)key,n=(uint16_t)packed;uint32_t seq=1;
  memcpy(archive+1,&entry,2);memcpy(archive+3,&n,2);memcpy(archive+5,&seq,4);
  memcpy(saved_flash,nor,sizeof nor);
  const int cuts[]={0,31,32,256,512,900,952};
  for(unsigned c=0;c<sizeof cuts/sizeof cuts[0];c++){
   memcpy(nor,saved_flash,sizeof nor);ps_restore_end();program_fail_after=-1;
   bank_boot();project_load(0);ps_restore_begin();program_fail_after=cuts[c];
   (void)ps_backup_restore(0,archive,packed+9u);program_fail_after=-1;ps_restore_end();
   bank_boot();project_load(0);ok&=read_note(0)==27;
  }
  bad+=check("project-owned: interrupted restore writes never damage the prior committed project",ok);
 }
 {
  uint8_t old[BK_REC],newer[BK_REC],actual[BK_REC];
  reset();empty_work();record(old,1);record(newer,8);ps_top=0xfffffffeu;
  int ok=!ps_write_slot(0,42,old)&&!ps_write_slot(1,42,newer)&&!ps_boot();
  ok&=!ps_read_key(42,actual)&&!memcmp(actual,newer,BK_REC);
  bad+=check("project-owned: relocated records select the newest across sequence wrap",ok);
 }
 {
  uint8_t actual[BK_REC];reset();empty_work();record(r,3);
  read_fail_after=0;int failed=ps_write_slot(0,42,r);read_fail_after=-1;
  int blocked=ps_fault&&ps_put(r)<0;
  int recovered=!ps_boot()&&!ps_read_key(42,actual)&&!memcmp(actual,r,BK_REC);
  bad+=check("project-owned: failed post-commit verification requires a fresh scan",
             failed&&blocked&&recovered);
 }
 {
  reset();empty_work();record(r,3);int ok=!pool_put(0,r);
  uint16_t key=ps_active[0];ps_hold[1]=key;ps_transfer[2]=key;
  ps_importing=1;ps_exporting=1;ps_fault=1;
  read_fail_after=0;int failed=ps_ensure();read_fail_after=-1;
  ok&=failed&&ps_fault&&ps_local&&ps_active[0]==key&&ps_hold[1]==key&&
      ps_transfer[2]==key&&ps_importing&&ps_exporting;
  ok&=!ps_ensure()&&!ps_fault&&ps_local&&ps_active[0]==key&&ps_hold[1]==key&&
      ps_transfer[2]==key&&ps_importing&&ps_exporting&&read_note(0)==27;
  bad+=check("project-owned: fault rescans retain active and staged pattern references",ok);
 }
 {
  uint8_t badBackup[]={2,1,0,1,0,0,0,0,0,127};
  reset();empty_work();record(r,1);int key=ps_put(r);unsigned before=erases;
  int rc=ps_backup_restore(0,badBackup,sizeof badBackup);
  uint8_t actual[BK_REC];
  bad+=check("project-owned: malformed backup records cannot erase a sector",
             key>0&&rc==2&&erases==before&&!ps_read_key((unsigned)key,actual)&&!memcmp(actual,r,BK_REC));
 }
 reset();record(r,1);pool_put(0,r);record(r,9);pool_put(7,r);
 lists.ent[0][0][0]=1;project_capture(&proj_scratch);proj_pack2(&proj_wire,&proj_scratch,PROJ_SKF);
 {
  uint8_t live[PS_RECORDS];uint32_t before=read_bytes;
  int ok=!ps_roots(live);
  bad+=check("project-owned: root discovery scans empty journal once",
             ok&&read_bytes-before<=2u*ST_ROOT_COUNT*sizeof(st_hdr_t));
 }
 {
  uint8_t sectors[256]={0};int disjoint=1;
  for(unsigned i=0;i<ST_ROOT_COUNT;i++){uint32_t off=st_root_addr(i);disjoint&=FL_STORE_OK(off,ST_SECTOR)&&!sectors[off/ST_SECTOR]++;}
  for(unsigned i=0;i<PS_SECTORS;i++){uint32_t off=ps_addr(i*8u);disjoint&=FL_STORE_OK(off,ST_SECTOR)&&!sectors[off/ST_SECTOR]++;}
#if UNDERTOW_USER_SAMPLES
  for(uint32_t off=FL_SLOT_LO;off<FL_SLOT_HI;off+=ST_SECTOR)
   disjoint&=FL_STORE_OK(off,ST_SECTOR)&&!sectors[off/ST_SECTOR]++;
#endif
  const unsigned objs[]={OBJ_SETTINGS,OBJ_UPRESET0,OBJ_UPRESET0+1u,OBJ_UPFM6};
  for(unsigned i=0;i<sizeof objs/sizeof objs[0];i++)for(unsigned copy=0;copy<2;copy++){
   uint32_t off=st_sector(objs[i],copy);disjoint&=FL_STORE_OK(off,ST_SECTOR)&&!sectors[off/ST_SECTOR]++;
  }
  disjoint&=!FL_STORE_OK(FL_OTA_LO,ST_SECTOR)&&!FL_STORE_OK(FL_STOCK_OTA_LO,ST_SECTOR)&&
            !FL_STORE_OK(FL_STOCK_OTA_LO+ST_SECTOR,ST_SECTOR)&&
            !FL_STORE_OK(FL_STOCK_OTA_LO-1u,2u)&&!FL_STORE_OK(FL_STOCK_OTA_HI-1u,2u)&&
            !FL_STORE_OK(0xE9000u,ST_SECTOR)&&!FL_STORE_OK(0xFF000u,ST_SECTOR);
  bad+=check("project-owned: journal, records and protected sectors never overlap",disjoint);
 }
  {
   int safe=1;
   for(int cut=0;cut<=2;cut++){
    reset();empty_work();
    up_rec_t old={0},changed;old.used=UP_USED;old.ver=UP_VER_SID;old.engine=ENGI_FM6;old.np=SID_COUNT;
    memcpy(old.name,"OLD",3);memset(old.sid,64,sizeof old.sid);
    uint8_t expected[FM6_PACKED],actual[FM6_PACKED];
    safe&=!up_put_patch(0,&old,FM6_FACTORY[0])&&!upf_get(0,expected);
    changed=old;memcpy(changed.name,"NEW",3);changed.sid[0]++;
    program_fail_after=cut;int rc=up_put_patch(0,&changed,FM6_FACTORY[1]);program_fail_after=-1;
    up_boot();safe&=up_used(0)&&!upf_get(0,actual);
    if(cut<2)safe&=rc==2&&!memcmp(up_rec(0),&old,sizeof old)&&!memcmp(actual,expected,sizeof actual);
    else{
     uint8_t normalized[FP_SIZE+1u],packed[FM6_PACKED];
     fm6_unpack(FM6_FACTORY[1],normalized);fm6_pack(normalized,packed);
     safe&=!rc&&!memcmp(up_rec(0),&changed,sizeof changed)&&!memcmp(actual,packed,sizeof actual);
     safe&=!up_rename(0,"RENAMED")&&!upf_get(0,actual)&&!memcmp(actual,packed,sizeof actual);
    }
   }
   bad+=check("user sounds: interrupted sound-and-patch commits preserve complete versions",safe);
  }
  {
   reset();empty_work();trk[0].eng_req=ENGI_FM6;
   uint8_t voice[FP_SIZE+1u],expected[FM6_PACKED],actual[FM6_PACKED];
   fm6_unpack(FM6_FACTORY[0],voice);fm6_set_patch(0,voice);fm6_pack(voice,expected);
   int ok=!up_store(2,"SAVED")&&!upf_get(2,actual)&&!memcmp(actual,expected,sizeof actual);
   unsigned before=programs,erased=erases;
   ok&=!up_store(2,"SAVED")&&programs==before&&erases==erased;
   up_boot();ok&=up_used(2)&&!upf_get(2,actual)&&!memcmp(actual,expected,sizeof actual);
   bad+=check("user sounds: panel saves commit patches and skip identical writes",ok);
  }
  {
   reset();empty_work();
   up_rec_t sound={0};sound.used=UP_USED;sound.ver=UP_VER_SID;sound.engine=ENGI_FM6;sound.np=SID_COUNT;
   memcpy(sound.name,"PORTABLE",8);memset(sound.sid,64,sizeof sound.sid);
   memcpy(ED_BK_RAW,&sound,sizeof sound);memcpy(ED_BK_RAW+sizeof sound,FM6_FACTORY[1],FM6_PACKED);
   epf.kind=3;epf.id=29;epf.users=0;epf.length=epf.pos=sizeof sound+FM6_PACKED;epf.crc=st_crc32(ED_BK_RAW,epf.length);
   int ok=!epf_commit();up_boot();
   uint8_t expected[FM6_PACKED],actual[FM6_PACKED],voice[FP_SIZE+1u];
   fm6_unpack(FM6_FACTORY[1],voice);fm6_pack(voice,expected);
   ok&=up_used(29)&&!memcmp(up_rec(29),&sound,sizeof sound)&&!upf_get(29,actual)&&!memcmp(actual,expected,sizeof actual);
   ok&=!up_put(29,0);up_boot();ok&=!up_used(29)&&upf_get(29,actual);
   bad+=check("user sounds: portable FM6 imports and deletions survive reboot",ok);
  }
 {
  up_rec_t sound={0};sound.used=UP_USED;sound.ver=UP_VER_SID;sound.engine=ENGI_FM6;sound.np=SID_COUNT;
  memcpy(sound.name,"TEST",4);memset(sound.sid,64,sizeof sound.sid);
  int safe=!up_put(0,&sound)&&!up_put(1,&sound);
  read_fail_after=0;up_boot();read_fail_after=-1;
  unsigned before=erases;
  safe&=up_put(2,&sound)==2&&ed_bk_capture()==4&&erases==before;
  up_boot();safe&=up_used(0)&&up_used(1);
  upf_empty();safe&=!upf_save(0);read_fail_after=0;upf_boot();read_fail_after=-1;
  uint8_t pk[FM6_PACKED]={0},actual[FM6_PACKED];
#if !UNDERTOW_ONDEMAND_FM6
  upf_t beforePatch=upf;
#endif
  upf_set(0,pk);
#if UNDERTOW_ONDEMAND_FM6
  safe&=up_fault!=0&&upf_get(0,actual);
#else
  safe&=!memcmp(&upf,&beforePatch,sizeof upf);
#endif
  uint8_t start[]={0};rep_n=0;epf_handle(start,1);
  before=erases;safe&=upf_save(0)==2&&ed_bk_capture()==4&&rep[1]==4&&erases==before;
#if UNDERTOW_ONDEMAND_FM6
  upf_boot();safe&=!up_fault&&upf_get(0,actual);
#else
  upf_boot();safe&=upf_valid(&upf);
#endif
  bad+=check("user sounds: failed boot reads cannot replace cached banks or FM6 patches",safe);
 }
 {
  reset();empty_work();
  up_rec_t sound={0};sound.used=UP_USED;sound.ver=UP_VER_SID;sound.engine=ENGI_FM6;sound.np=SID_COUNT;
  memcpy(sound.name,"PATCH",5);memset(sound.sid,64,sizeof sound.sid);
  uint8_t expected[FM6_PACKED],actual[FM6_PACKED],changed[FM6_PACKED];
  memcpy(expected,FM6_FACTORY[0],sizeof expected);memcpy(changed,FM6_FACTORY[1],sizeof changed);
  int ok=!up_put(0,&sound);
  upf_set(0,expected);ok&=!upf_save(0)&&!upf_get(0,expected);
  upf_set(0,changed);program_fail_after=0;int failed=upf_save(0);program_fail_after=-1;
  ok&=failed==2&&!upf_get(0,actual)&&!memcmp(actual,expected,sizeof actual);
  bad+=check("user sounds: failed patch save restores the committed cache",ok);
 }
#if UNDERTOW_ONDEMAND_FM6
 {
  reset();empty_work();
  up_rec_t sound={0};sound.used=UP_USED;sound.ver=UP_VER_SID;sound.engine=ENGI_FM6;sound.np=SID_COUNT;
  memcpy(sound.name,"PATCH",5);memset(sound.sid,64,sizeof sound.sid);
  uint8_t patch[FM6_PACKED],packed[UPF_PK],reply[9]={9,0,0,0,0,0,1,0};
  memcpy(patch,FM6_FACTORY[0],sizeof patch);
  int ok=!up_put(0,&sound);
  upf_set(0,patch);ok&=!upf_save(0);
  uint32_t len=0;const uint8_t *raw=ed_bk_object(9,&len);
  upf_t *archive=(upf_t *)raw;upf_compress(patch,packed);
  ok&=raw&&len==sizeof(upf_t)&&upf_valid(archive)&&(archive->used&1u)&&
      archive->e[0].tag==upf_tag(&sound)&&!memcmp(archive->e[0].pk,packed,sizeof packed);
  ed_bk_valid=1;ed_bk_usb=usb.resets;read_fail_after=0;ed_n=0;
  ed_backup_handle(ED_BACKUP_GET,reply,sizeof reply);read_fail_after=-1;
  ok&=rep[0]==9u&&rep[1]==4u&&up_fault;
  bad+=check("user sounds: on-demand FM6 patches export and report read failures",ok);
 }
#endif
 {
  reset();empty_work();
  up_rec_t old={0};old.used=UP_USED;old.ver=UP_VER_SID;old.engine=ENGI_FM6;old.np=SID_COUNT;
  memcpy(old.name,"OLD",3);memset(old.sid,64,sizeof old.sid);
  int safe=!up_put(0,&old),committed=0;
  up_rec_t changed=old;memcpy(changed.name,"NEW",3);
  program_fail_after=0;int failed=up_put(0,&changed);program_fail_after=-1;
  safe&=failed==2&&!up_fault&&up_used(0)&&!memcmp(up_rec(0)->name,"OLD",3);
  for(int cut=0;cut<12;cut++){
   reset();empty_work();
   up_rec_t sound={0};sound.used=UP_USED;sound.ver=UP_VER_SID;sound.engine=ENGI_FM6;sound.np=SID_COUNT;
   memcpy(sound.name,"OLD",3);memset(sound.sid,64,sizeof sound.sid);safe&=!up_put(0,&sound);
   memcpy(sound.name,"NEW",3);read_fail_after=cut;int rc=up_put(0,&sound);read_fail_after=-1;
   if(rc){safe&=up_fault!=0;up_boot();committed|=!memcmp(up_rec(0)->name,"NEW",3);}
   safe&=up_used(0)&&(!memcmp(up_rec(0)->name,"OLD",3)||!memcmp(up_rec(0)->name,"NEW",3));
  }
  bad+=check("user sounds: uncertain bank writes block until a fresh scan",safe&&committed);
 }
 {
  int safe=1,committed=0;
  for(int cut=0;cut<12;cut++){
   reset();empty_work();
   up_rec_t sound={0};sound.used=UP_USED;sound.ver=UP_VER_SID;sound.engine=ENGI_FM6;sound.np=SID_COUNT;
   memcpy(sound.name,"OLD",3);memset(sound.sid,64,sizeof sound.sid);safe&=!up_put(0,&sound);
   unsigned before=up_gen;memcpy(sound.name,"NEW",3);read_fail_once=1;read_fail_after=cut;
   int rc=up_put(0,&sound);read_fail_after=-1;read_fail_once=0;
   if(rc&&!memcmp(up_rec(0)->name,"NEW",3)){committed=1;safe&=!up_fault&&up_gen!=before;}
   safe&=up_used(0)&&(!memcmp(up_rec(0)->name,"OLD",3)||!memcmp(up_rec(0)->name,"NEW",3));
  }
  bad+=check("user sounds: transient verification failures reload committed changes",safe&&committed);
 }
 reset();record(r,1);pool_put(0,r);record(r,9);pool_put(7,r);
 lists.ent[0][0][0]=1;project_capture(&proj_scratch);proj_pack2(&proj_wire,&proj_scratch,PROJ_SKF);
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
  memset(nor+FL_STOCK_OTA_LO,0x3c,FL_STOCK_OTA_HI-FL_STOCK_OTA_LO);
  erase_fail_after=cut;(void)ps_ensure();erase_fail_after=-1;bank_boot();
  resetCuts&=!ps_ensure()&&!project_used(0)&&st_load(OBJ_AUTOSAVE,st_buf,ST_PAYLOAD_MAX)<0;
  for(unsigned j=0;j<0x4000;j++)resetCuts&=nor[0xDC000+j]==0x5a;
  for(unsigned j=0;j<0x2000;j++)resetCuts&=nor[0xFC000+j]==0x6b;
  for(unsigned j=FL_STOCK_OTA_LO;j<FL_STOCK_OTA_HI;j++)resetCuts&=nor[j]==0x3c;
  unsigned savedErases=erases;bank_boot();resetCuts&=!ps_ensure()&&erases==savedErases;
 }
 bad+=check("project-owned: interrupted upgrade reset resumes and preserves settings/sounds",resetCuts);
 {
  reset();empty_work();int kept=1;
  for(unsigned i=0;i<PEND_N;i++){record(r,i+1);kept&=!pat_keep_rec(i,r);}
  record(bk_rec,90);kept&=!pat_keep_now(PEND_N,bk_rec);
  kept&=read_note(PEND_N)==(int)(24+90%80);
  bad+=check("project-owned: flushing pending patterns preserves the incoming record",kept);
 }
  {
   uint8_t dense[BK_REC],actual[BK_REC];int safe=1;
   for(unsigned j=0;j<BK_REC;j++)dense[j]=(uint8_t)(j%255u+1u);
   for(int cut=0;cut<=7;cut++){
    reset();empty_work();record(r,1);pool_put(0,r);project_save(0);
    program_fail_after=cut;(void)ps_put(dense);program_fail_after=-1;
    bank_boot();project_load(0);safe&=read_note(0)==25;
   }
   reset();empty_work();int key=ps_put(dense);
   safe&=key>0&&!ps_read_key((unsigned)key,actual)&&!memcmp(actual,dense,BK_REC);
   bank_boot();safe&=!ps_read_key((unsigned)key,actual)&&!memcmp(actual,dense,BK_REC);
   bad+=check("project-owned: dense raw records and interrupted writes remain safe",safe);
  }
  {
   reset();empty_work();record(r,7);pool_put(0,r);project_save(0);
   int slot=ps_find(ps_active[0]);if(slot>=0)nor[ps_addr((unsigned)slot)+32u]^=1;
   uint32_t len=0,crc=0;
   bad+=check("project-owned: corrupt pattern payload aborts complete backup",slot>=0&&list(0,&len,&crc)==4);
  }
 reset();empty_work();record(r,1);pool_put(0,r);project_save(0);project_save(1);record(r,8);pool_put(0,r);project_save(0);
 int gc=1;for(unsigned i=0;i<600;i++){record(r,100+i);if(pool_put(1,r)){gc=0;break;}}
 bank_boot();project_load(1);gc&=read_note(0)==25;project_load(0);gc&=read_note(0)==32;
 bad+=check("project-owned: 600 edits trigger cleanup without losing saved projects",gc);
 reset();empty_work();project_save(0);int moved=1;
 for(unsigned i=0;i<PS_RECORDS-8u;i++){record(r,800+i);int key=ps_put(r);if(key<0){moved=0;break;}if(i%8==0){ps_active[i/8]=(uint16_t)key;bk.len[i/8]=16;bk.div[i/8]=2;}}
 moved&=!project_save(0);uint32_t beforeMoves=ps_top;
 {
  static uint8_t gc_snapshot[sizeof nor];
  memcpy(gc_snapshot,nor,sizeof nor);
  int safe=1, relocated=0;
  for(int cut=0;cut<=7;cut++){
   memcpy(nor,gc_snapshot,sizeof nor);bank_boot();project_load(0);
   record(r,1600);program_fail_after=cut;(void)pool_put(63,r);program_fail_after=-1;
   bank_boot();project_load(0);safe&=read_note(0)==24+(800%80);
   for(unsigned id=0;id<(PS_RECORDS-8u)/8u;id++)safe&=read_note(id)==(int)(24+(800+8*id)%80);
   relocated|=ps_top>beforeMoves;
  }
  memcpy(nor,gc_snapshot,sizeof nor);bank_boot();project_load(0);
  bad+=check("project-owned: interrupted live-record relocation preserves saved patterns",safe&&relocated);
 }
 for(unsigned i=0;i<60;i++){record(r,1600+i);if(pool_put(63,r)){moved=0;break;}}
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
 int gcError=ps_space(1);read_fail_after=-1;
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
 {
  reset();empty_work();record(r,1);pool_put(0,r);project_save(0);unsigned oldkey=ps_active[0];
  record(r,8);pool_put(0,r);project_save(0);unsigned newkey=ps_active[0];
  st_hdr_t h;int current=st_root_current(proj_object(0),&h);
  int ok=current>=0;
  if(current>=0)nor[st_root_addr((unsigned)current)+ST_PAYLOAD_OFF]^=1u;
  ps_select(0);uint8_t live[PS_RECORDS];ok&=!ps_roots(live);
  int oldslot=ps_find(oldkey),newslot=ps_find(newkey);
  ok&=oldslot>=0&&newslot>=0&&live[oldslot]&&!live[newslot];
  bad+=check("project-owned: root discovery retains older valid root after corruption",ok);
  int failures=1;unsigned before=erases;
  for(int cut=0;cut<(int)ST_ROOT_COUNT+3;cut++){
   read_fail_after=cut;failures&=ps_roots(live)!=0;read_fail_after=-1;
  }
  bad+=check("project-owned: discovery and fallback read errors prevent cleanup",failures&&erases==before);
 }
 reset();empty_work();int full=1;
 memset(nor+FL_STOCK_OTA_LO,0x3c,FL_STOCK_OTA_HI-FL_STOCK_OTA_LO);
 for(unsigned slot=0;slot<20;slot++){empty_work();for(unsigned j=0;j<22;j++){record(r,slot*22+j);if(pool_put(j,r))full=0;}if(project_save(slot))full=0;}
 {int wide=0;for(unsigned i=0;i<NPAT;i++)wide|=ps_active[i]>255u;full&=wide;}
 unsigned added=0;for(unsigned i=0;i<20;i++){record(r,1000+i);if(pool_put(30+i,r))break;added++;}
 full&=added<=PS_RECORDS-8u-440u;
 bank_boot();for(unsigned slot=0;slot<20;slot++){project_load(slot);full&=read_note(0)==(int)(24+(slot*22)%80);}
 for(unsigned j=FL_STOCK_OTA_LO;j<FL_STOCK_OTA_HI;j++)full&=nor[j]==0x3c;
 bad+=check("project-owned: full flash fails safely and all twenty projects survive",full);
 reset();empty_work();
 for(unsigned slot=0;slot<3;slot++){empty_work();for(unsigned j=0;j<6;j++){record(r,slot*6+j);pool_put(j,r);}project_save(slot);}
 static uint8_t archive[45+PS_SECTORS][3840];static uint32_t lengths[45+PS_SECTORS];
 ps_hdr_t failHeader;int failSlot=ps_find(ps_active[0]);int failHeaderOk=failSlot>=0&&!st_read(ps_addr((unsigned)failSlot),&failHeader,sizeof failHeader);
 uint32_t failedLen=0,failedCRC=0;read_fail_backup_record=failHeaderOk?(int)(32u+failHeader.len):1;
 int failedList=list(0,&failedLen,&failedCRC)==4&&rep[0]==(PS_ENABLED?5:1)&&!ed_bk_valid;
 read_fail_backup_record=0;
 bad+=check("project-owned: pattern read failure rejects the entire backup",failedList);
 up_rec_t archivedSound={0};archivedSound.used=UP_USED;archivedSound.ver=UP_VER_SID;
 archivedSound.engine=ENGI_FM6;archivedSound.np=SID_COUNT;memcpy(archivedSound.name,"ARCHIVE",7);
 memset(archivedSound.sid,64,sizeof archivedSound.sid);
 uint8_t archivedPatch[FM6_PACKED],restoredPatch[FM6_PACKED];
 int backed=!up_put_patch(30,&archivedSound,FM6_FACTORY[1])&&!upf_get(30,archivedPatch);
 backed&=ed_bk_capture()==0;uint32_t liveLen=0,liveCRC=0;
 backed&=!list(0,&liveLen,&liveCRC)&&rep[0]==(PS_ENABLED?5:1);static uint8_t liveCheck[PROJ_STORE5];backed&=!get_all(0,liveCheck,liveLen)&&st_crc32(liveCheck,liveLen)==liveCRC;
 for(unsigned i=0;i<ED_BK_N;i++){unsigned len=0,id=ed_bk_index(i);const uint8_t*data=ed_bk_object(id,&len);lengths[id]=len;if(len)memcpy(archive[id],data,len);}
 for(int empty=0;empty<2;empty++){
 if(empty)reset();memset(nor+FL_STOCK_OTA_LO,0x3c,FL_STOCK_OTA_HI-FL_STOCK_OTA_LO);
 for(unsigned id=45;id<45+PS_SECTORS;id++){unsigned rc=put_all(id,archive[id],lengths[id],st_crc32(archive[id],lengths[id]));if(rc)fprintf(stderr,"pattern backup object %u rc %u\n",id,rc);backed&=!rc;}
 for(unsigned i=0;i<ED_BK_N;i++){unsigned id=ed_bk_index(i);if(id==0||id>=45||ED_BK_BANK(id)||(id>=32&&id<=34))continue;unsigned rc=put_all(id,archive[id],lengths[id],st_crc32(archive[id],lengths[id]));if(rc)fprintf(stderr,"metadata backup object %u rc %u\n",id,rc);backed&=!rc;}
 unsigned liveRc=put_all(0,archive[0],lengths[0],st_crc32(archive[0],lengths[0]));if(liveRc)fprintf(stderr,"live backup rc %u\n",liveRc);backed&=!liveRc;
 up_boot();backed&=up_used(30)&&!memcmp(up_rec(30),&archivedSound,sizeof archivedSound)&&
                  !upf_get(30,restoredPatch)&&!memcmp(restoredPatch,archivedPatch,sizeof archivedPatch);
 bank_boot();for(unsigned slot=0;slot<3;slot++){project_load(slot);int got=read_note(0);if(got!=(int)(24+slot*6))fprintf(stderr,"restored slot %u note %d expected %u\n",slot,got,24+slot*6);backed&=got==(int)(24+slot*6);}
 for(unsigned j=FL_STOCK_OTA_LO;j<FL_STOCK_OTA_HI;j++)backed&=nor[j]==0x3c;
 bad+=check(empty?"complete restore to an empty device":"complete restore on the same device reuses identical patterns",backed);
 }
 sks_t leaseSettings={0};settings_export(&leaseSettings);(void)put_begin(1,sizeof leaseSettings,st_crc32(&leaseSettings,sizeof leaseSettings));
 int lease=project_transfer_busy==2;uint8_t start[]={0};rep_n=0;epf_handle(start,1);lease&=rep[1]==3;
 fm1_ms+=15001;ed_bk_poll();lease&=!project_transfer_busy&&ps_local;project_load(0);lease&=read_note(0)==24;
 bad+=check("project-owned: complete restore leases block transfers and expire safely",lease);

#if UP_CATALOGUE
 bad+=catalogue_test();
#endif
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
