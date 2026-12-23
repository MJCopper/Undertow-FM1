/* SPDX-License-Identifier: GPL-3.0-only */
/* Immutable pattern records; project maps are atomic SKF5 roots. GC copies a live
 * record with the same key BEFORE erasing its old sector, so roots never move. */
#if PS_ENABLED
#define PS_MAGIC 0x32525053u
#define PS_CONT_MAGIC 0x32435053u
#define PS_SHORT_MAX 471u
#define PS_LATEST 0x8000u
#define PS_LONG 0x4000u
#define PS_CONT 0x2000u
#define PS_KEY_MASK 0x01ffu
typedef struct{uint32_t magic;uint16_t key,version;uint32_t seq,crc,len,rsv[2],hcrc;}ps_hdr_t;
_Static_assert(sizeof(ps_hdr_t)==32 && 2u*sizeof(ps_hdr_t)+BK_REC<=1024,"pattern record fits two units");
_Static_assert(PS_MAP_HIGH_AT>=1341u+1u+2u*GSID_COUNT+NTRK*(4u+SID_COUNT)+1u+(NTRK-1u)*DV_NLANE*11u && PS_MAP_AT+4u+NPAT<=PROJ_STORE5-4u-PROJ_NAME_LEN,"SKF5 local-map padding");
static uint16_t ps_keys[PS_RECORDS];
static uint16_t ps_hold[NPAT];
static uint32_t ps_top;
static uint8_t ps_old_ok,ps_busy,ps_cursor,ps_fault,ps_reserved[64];
/* Archive keys are independent of device keys. Keep both reused and newly
 * allocated records pinned until the last project commits or restore aborts. */
_Static_assert((PS_KEY_MASK+1u)%NPAT==0,"restore map chunks");
static uint16_t ps_restored[PS_KEY_MASK+1u];
static uint8_t ps_restore_active;
/* The main-loop pack buffer is also the immutable write staging buffer. */
#define ps_pending bk_rec
static uint8_t ps_work[BK_REC] __attribute__((section(".pool")));
static uint32_t ps_addr(unsigned i)
{
 if(i<224u)return FL_FREE_LO+i*512u;
 if(i<376u)return bk_sector((i-224u)/8u+1u)+(i%8u)*512u;
 return ST_ROOT_EXT_END+(i-376u)*512u;
}
_Static_assert(ST_ROOT_EXT_END + (PS_RECORDS - 376u) * 512u ==
               (UNDERTOW_USER_SAMPLES ? FL_SLOT_LO : FL_SLOT_HI),
               "FM-1 patterns must end before samples or at the reclaimed sample range");
static int ps_newer(uint32_t a,uint32_t b){return a!=b && a-b<0x80000000u;}
static int ps_find(unsigned key){for(unsigned i=0;i<PS_RECORDS;i++)if((ps_keys[i]&PS_LATEST)&&(ps_keys[i]&PS_KEY_MASK)==key&&key)return (int)i;return -1;}
static int ps_header(const ps_hdr_t*h){return h->magic==PS_MAGIC&&h->version==2&&h->key&&h->key<=PS_KEY_MASK&&
 (h->len==BK_REC||(h->len&&h->len<=PS_SHORT_MAX))&&h->hcrc==st_crc32(h,sizeof *h-4);}
static unsigned ps_pack(const uint8_t *src,uint8_t *dst){
 unsigned i=0,o=0;
 while(i<BK_REC){
  unsigned zeros=0;while(zeros<128u&&i+zeros<BK_REC&&!src[i+zeros])zeros++;
  if(zeros>=2u){if(o+1u>PS_SHORT_MAX)return BK_REC;dst[o++]=(uint8_t)(0x80u|zeros-1u);i+=zeros;continue;}
  unsigned start=i++;while(i<BK_REC&&i-start<128u&&!(src[i]==0&&i+1u<BK_REC&&src[i+1u]==0))i++;
  unsigned n=i-start;if(o+1u+n>PS_SHORT_MAX)return BK_REC;
  dst[o++]=(uint8_t)(n-1u);memcpy(dst+o,src+start,n);o+=n;
 }
 return o;
}
static int ps_unpack(const uint8_t *src,unsigned n,uint8_t *dst){
 unsigned i=0,o=0;
 while(i<n){
  unsigned token=src[i++],count=(token&127u)+1u;if(count>BK_REC-o)return 1;
  if(token&128u)memset(dst+o,0,count);
  else{if(count>n-i)return 1;memcpy(dst+o,src+i,count);i+=count;}
  o+=count;
 }
 return o!=BK_REC;
}
static int ps_read_slot(unsigned i,void *dst){
 ps_hdr_t h;
 if(st_read(ps_addr(i),&h,sizeof h))return -1;
 if(!ps_header(&h))return 1;
 if(h.len==BK_REC){
  ps_hdr_t cont;if(i%8u==7u)return 1;if(st_read(ps_addr(i+1u),&cont,sizeof cont))return -1;
  if(cont.magic!=PS_CONT_MAGIC||cont.version!=h.version||cont.key!=h.key||cont.seq!=h.seq||cont.len!=h.len||
     cont.hcrc!=st_crc32(&cont,sizeof cont-4))return 1;
  if(st_read(ps_addr(i)+32,dst,480u)||st_read(ps_addr(i+1u)+32,(uint8_t*)dst+480u,BK_REC-480u))return -1;
 }else{
  uint8_t *packed=st_buf+1024u;
  if(st_read(ps_addr(i)+32,packed,h.len))return -1;
  if(ps_unpack(packed,h.len,dst))return 1;
 }
 return st_crc32(dst,BK_REC)!=h.crc;
}
static int ps_register(unsigned i,const ps_hdr_t *h){
 int old=ps_find(h->key);ps_hdr_t previous;
 if(old>=0){
  if(st_read(ps_addr((unsigned)old),&previous,sizeof previous))return 1;
  if(!ps_header(&previous)||ps_newer(h->seq,previous.seq))ps_keys[old]&=(uint16_t)~PS_LATEST;
  else old=-2;
 }
 ps_keys[i]=(uint16_t)(h->key|(h->len==BK_REC?PS_LONG:0)|(old==-2?0:PS_LATEST));
 if(h->len==BK_REC)ps_keys[i+1u]=PS_CONT;
 return 0;
}
static int ps_promote(unsigned key){
 int best=-1;ps_hdr_t h,top;
 for(unsigned i=0;i<PS_RECORDS;i++)if(!(ps_keys[i]&PS_CONT)&&(ps_keys[i]&PS_KEY_MASK)==key){
  if(st_read(ps_addr(i),&h,sizeof h))return -1;
  if(ps_header(&h)&&(best<0||ps_newer(h.seq,top.seq))){best=(int)i;top=h;}
 }
 if(best>=0)ps_keys[best]|=PS_LATEST;
 return best;
}
static int ps_read_key(uint32_t key,void *dst){
 if(!key){memset(dst,0,BK_REC);return 1;}
 for(;;){int i=ps_find(key);if(i<0)return 1;int rc=ps_read_slot((unsigned)i,dst);if(!rc)return 0;if(rc<0)return 1;ps_keys[i]=0;if(ps_promote(key)<0)return 1;}
}
static int ps_boot(void){
 memset(ps_active,0,sizeof ps_active);memset(ps_transfer,0,sizeof ps_transfer);memset(ps_hold,0,sizeof ps_hold);
 ps_local=ps_importing=ps_exporting=ps_old_ok=ps_busy=ps_fault=0;ps_top=0;int found=0;
 memset(ps_keys,0,sizeof ps_keys);
 if(!flash_ok)return 0;
 for(unsigned i=0;i<PS_RECORDS;i++){
  ps_hdr_t h;if(st_read(ps_addr(i),&h,sizeof h)){ps_fault=1;return 1;}
  if(ps_header(&h)){int rc=ps_read_slot(i,ps_work);if(rc<0){ps_fault=1;return 1;}if(!rc){if(ps_register(i,&h)){ps_fault=1;return 1;}if(!found||ps_newer(h.seq,ps_top))ps_top=h.seq;found=1;if(h.len==BK_REC)i++;}}
 }
 ps_cursor=(uint8_t)((ps_top/8u)%PS_SECTORS);return 0;
}
static int ps_retry_scan(void){
 uint16_t active[NPAT],hold[NPAT],transfer[NPAT];
 uint8_t local=ps_local,old_ok=ps_old_ok,importing=ps_importing,exporting=ps_exporting;
 memcpy(active,ps_active,sizeof active);memcpy(hold,ps_hold,sizeof hold);memcpy(transfer,ps_transfer,sizeof transfer);
 int rc=ps_boot();
 memcpy(ps_active,active,sizeof active);memcpy(ps_hold,hold,sizeof hold);memcpy(ps_transfer,transfer,sizeof transfer);
 ps_local=local;ps_old_ok=old_ok;ps_importing=importing;ps_exporting=exporting;
 return rc;
}
static int ps_erased(unsigned i){if(st_read(ps_addr(i),st_buf,512))return -1;for(unsigned j=0;j<512;j++)if(st_buf[j]!=255)return 0;return 1;}
static void ps_mark(uint8_t *live,const uint16_t *map){for(unsigned p=0;p<NPAT;p++){unsigned key=map[p];int i=ps_find(key);if(key&&key<=PS_KEY_MASK)ps_reserved[key/8u]|=(uint8_t)(1u<<(key%8u));if(i>=0)live[i]=1;}}
static int ps_roots(uint8_t *live){
 if(ps_fault)return 1;
 memset(live,0,PS_RECORDS);memset(ps_reserved,0,sizeof ps_reserved);ps_mark(live,ps_active);ps_mark(live,ps_hold);ps_mark(live,ps_transfer);
 if(ps_restore_active)
  for(unsigned i=0;i<=PS_KEY_MASK;i+=NPAT)ps_mark(live,ps_restored+i);
 uint8_t best[PROJECT_SLOTS+1u];uint32_t seq[PROJECT_SLOTS+1u];memset(best,255,sizeof best);
 for(unsigned i=0;i<ST_ROOT_COUNT;i++){
  st_hdr_t h;int valid=st_root_head(i,&h);if(valid<0)return 1;if(!valid)continue;
  unsigned s=h.type==OBJ_AUTOSAVE?PROJECT_SLOTS:h.type<OBJ_UPRESET0?h.type-OBJ_PROJECT0:h.type-OBJ_PROJECT4+4u;
  if(s>PROJECT_SLOTS)return 1;
  if(best[s]==255u||st_root_newer(h.seq,seq[s])){best[s]=(uint8_t)i;seq[s]=h.seq;}
 }
 for(unsigned s=0;s<=PROJECT_SLOTS;s++){
  unsigned obj=s<PROJECT_SLOTS?proj_object(s):OBJ_AUTOSAVE;
  if(best[s]==255u)continue;
  st_hdr_t h;int valid=st_root_head(best[s],&h);if(valid!=1||h.type!=obj)return 1;
  if(st_read(st_root_addr(best[s])+ST_PAYLOAD_OFF,st_buf,h.len))return 1;
  int n=st_crc32(st_buf,h.len)==h.crc?(int)h.len:st_load(obj,st_buf,ST_PAYLOAD_MAX);
  if(n < -1)return 1;
  if(n==PROJ_STORE5&&ps_raw_local(st_buf)){
   for(unsigned p=0;p<NPAT;p++){unsigned key=ps_map_key(st_buf,p);int i=ps_find(key);if(key)ps_reserved[key/8u]|=(uint8_t)(1u<<(key%8u));if(i>=0)live[i]=1;}
  }
 }
 return 0;
}
static int ps_program(uint32_t off,const uint8_t *r,unsigned len){
 for(unsigned at=0;at<len;){unsigned n=256u-((off+at)&255u);if(n>len-at)n=len-at;if(st_prog(off+at,r+at,n))return 1;at+=n;}return 0;
}
static int ps_write_slot(unsigned slot,unsigned key,const uint8_t *r){
 unsigned len=ps_pack(r,st_buf+1024u);
 ps_hdr_t h={.magic=PS_MAGIC,.key=(uint16_t)key,.version=2,.seq=++ps_top,.crc=st_crc32(r,BK_REC),.len=len,.rsv={0xffffffffu,0xffffffffu}};
 h.hcrc=st_crc32(&h,sizeof h-4);
 if(len==BK_REC){
  ps_hdr_t cont=h;cont.magic=PS_CONT_MAGIC;cont.hcrc=st_crc32(&cont,sizeof cont-4);
  if(slot%8u==7u||st_prog(ps_addr(slot+1u),&cont,sizeof cont)||ps_program(ps_addr(slot)+32,r,480u)||
     ps_program(ps_addr(slot+1u)+32,r+480u,BK_REC-480u))goto fault;
 }else if(ps_program(ps_addr(slot)+32,st_buf+1024u,len))goto fault;
 if(st_prog(ps_addr(slot),&h,sizeof h)||ps_read_slot(slot,st_buf)||memcmp(st_buf,r,BK_REC)||
    ps_register(slot,&h))goto fault;
 return 0;
fault:
 ps_fault=1;return 1;
}
/* At least one erased sector remains reserved for interruption-safe relocation. */
static int ps_space(unsigned want){
 uint8_t live[PS_RECORDS];if(ps_roots(live))return -1;unsigned sectors=ps_old_ok?PS_SECTORS:28u;int spare=-1,second=-1,partial=-1,victim=-1;unsigned fewest=9;
 for(unsigned turn=0;turn<sectors;turn++){
  unsigned s=(ps_cursor+turn)%sectors,nlive=0,nfree=0,run=0;int freeSlot=-1;
  for(unsigned j=0;j<8;j++){
   unsigned at=8u*s+j;int empty=ps_erased(at);if(empty<0)return -1;
   if(live[at])nlive+=(ps_keys[at]&PS_LONG)?2u:1u;
   if(empty){nfree++;run++;if(run>=want)freeSlot=(int)(at+1u-want);}else run=0;
  }
  if(nfree&&nfree<8u&&freeSlot>=0)partial=freeSlot;
  if(nfree==8u){if(spare<0)spare=(int)s;else if(second<0)second=(int)s;}
  if(nfree<8u&&nlive<fewest&&nlive<=8u-want){fewest=nlive;victim=(int)s;}
 }
 if(spare>=0&&partial>=0)return partial;
 if(second>=0)return second*8;
 if(victim<0)return -1;
 if(fewest){
  if(spare<0)return -1;
  unsigned next=0;
  for(unsigned pass=2;pass;pass--)for(unsigned j=0;j<8;j++){unsigned from=8u*(unsigned)victim+j;
   unsigned units=(ps_keys[from]&PS_LONG)?2u:1u;
   if(live[from]&&units==pass){unsigned key=ps_keys[from]&PS_KEY_MASK;
   if(ps_read_slot(from,ps_work))return -1;
   if(ps_write_slot(8u*(unsigned)spare+next,key,ps_work))return -1;
    next+=units;
   }
  }
 }
 if(st_erase(ps_addr(8u*(unsigned)victim)))return -1;
 ps_cursor=(uint8_t)(((unsigned)victim+1u)%sectors);
 for(unsigned j=0;j<8;j++)ps_keys[8u*(unsigned)victim+j]=0;
 if(spare<0)return ps_space(want);
 return fewest?(spare*8+(int)fewest):victim*8;
}
static int ps_put(const uint8_t *r){
 if(!flash_ok||ps_fault)return -1;
 if(!ps_old_ok){int any=0,legacy=0;for(unsigned s=0;s<=PROJECT_SLOTS;s++){
  unsigned obj=s<PROJECT_SLOTS?proj_object(s):OBJ_AUTOSAVE;
  int n=st_load(obj,st_buf,ST_PAYLOAD_MAX);if(n < -1)return -1;
  if(n==PROJ_STORE5&&proj_fmt_of(st_buf,PROJ_STORE5)){if(ps_raw_local(st_buf))any=1;else legacy=1;}
 }if(any&&!legacy)ps_old_ok=1;}
 if(r==ps_work){memcpy(ps_pending,r,BK_REC);r=ps_pending;}
 uint32_t crc=st_crc32(r,BK_REC);
 for(unsigned i=0;i<PS_RECORDS;i++){
  ps_hdr_t h;
  if(!(ps_keys[i]&PS_LATEST))continue;
  if(st_read(ps_addr(i),&h,sizeof h))return -1;
  if(h.crc!=crc||!ps_header(&h))continue;
  {int rc=ps_read_slot(i,ps_work);if(rc<0)return -1;if(!rc&&!memcmp(ps_work,r,BK_REC))return ps_keys[i]&PS_KEY_MASK;}
 }
 unsigned want=ps_pack(r,st_buf+1024u)==BK_REC?2u:1u;int slot=ps_space(want);if(slot<0)return -1;
 unsigned key=(ps_top%PS_KEY_MASK)+1u,n;for(n=0;n<PS_KEY_MASK;n++){int exists=(ps_reserved[key/8u]>>(key%8u))&1u;for(unsigned i=0;i<PS_RECORDS;i++)exists|=(ps_keys[i]&PS_KEY_MASK)==key;if(!exists)break;key=key%PS_KEY_MASK+1u;}
 if(n==PS_KEY_MASK)return -1;
 if(ps_write_slot((unsigned)slot,key,r))return -1;
 return (int)key;
}
static int ps_map_ok(const uint16_t*map){for(unsigned i=0;i<NPAT;i++)if(map[i]&&ps_read_key(map[i],ps_work))return 0;return 1;}
static int ps_select(const uint8_t *raw){
 uint16_t map[NPAT]={0};uint8_t len[NPAT]={0},div[NPAT]={0};
 if(raw){if(!ps_raw_local(raw))return 1;ps_copy_map(map,raw);}
 for(unsigned id=0;id<NPAT;id++)if(map[id]){if(ps_read_key(map[id],ps_work))return 1;len[id]=(uint8_t)clamp((int)ps_work[2]-64,1,NSTEP);div[id]=(uint8_t)(ps_work[3]-64);}
 memcpy(ps_active,map,sizeof map);memcpy(bk.len,len,sizeof len);memcpy(bk.div,div,sizeof div);memset(pend_id,PAT_NONE,sizeof pend_id);bk_bufc=0;ps_local=1;bk.gen++;return 0;
}
static int ps_snapshot(uint8_t *raw,int all){
 if(ps_local&&all){if(!ps_map_ok(ps_active))return 1;ps_attach(raw,ps_active);return 0;}
 memset(ps_hold,0,sizeof ps_hold);
 for(unsigned id=0;id<NPAT;id++){
  int used=all;for(unsigned e=0;!used&&e<NTRK*NENT;e++)used=raw[PROJ_ENT4+4*e]==id+1;
  if(used&&!pat_read(id,ps_work)){int key=ps_put(ps_work);if(key<0){memset(ps_hold,0,sizeof ps_hold);return 1;}ps_hold[id]=(uint16_t)key;}
 }
 ps_attach(raw,ps_hold);memset(ps_hold,0,sizeof ps_hold);return 0;
}
/* One-time format reset, explicitly replacing legacy migration. The marker
 * survives interruption after the final old root is erased. Clear it last. */
#define PS_CLEAR_MAGIC 0x32524c43u
#define PS_CLEAR_AT (0xA0000u+1020u)
static int ps_clear_old(void){
 fm1_wdt_feed();uint32_t marker=0;
 if(st_read(PS_CLEAR_AT,&marker,4))return 1;
 if(marker!=PS_CLEAR_MAGIC){
  if(st_erase(0xA0000u))return 1;marker=PS_CLEAR_MAGIC;
  if(st_prog(PS_CLEAR_AT,&marker,4))return 1;
 }
 for(unsigned s=0;s<ST_ROOT_COUNT;s++){fm1_wdt_feed();if(st_erase(st_root_addr(s)))return 1;}
 for(unsigned s=1;s<PS_SECTORS;s++){fm1_wdt_feed();if(st_erase(ps_addr(8*s)))return 1;}
 if(st_erase(0xA0000u))return 1;
 memset(proj_slot,0,sizeof proj_slot);memset(&bk,0,sizeof bk);
 memset(pend_id,PAT_NONE,sizeof pend_id);bk_bufc=0;
 return ps_boot()||ps_select(0);
}
static int ps_ensure(void){
 if(!flash_ok)return 1;if(ps_busy)return 0;
 if(ps_fault&&(transport_busy()||ps_retry_scan()))return 1;
 uint32_t marker=0;int legacy=0;
 if(st_read(PS_CLEAR_AT,&marker,4))return 1;
 for(unsigned s=0;s<=PROJECT_SLOTS;s++){
  unsigned obj=s<PROJECT_SLOTS?proj_object(s):OBJ_AUTOSAVE;
  int n=st_load(obj,st_buf,ST_PAYLOAD_MAX);
  if(n < -1)return 1;
  if(n>0&&proj_fmt_of(st_buf,(unsigned)n)&&(n!=PROJ_STORE5||!ps_raw_local(st_buf)))legacy=1;
 }
 if(legacy||marker==PS_CLEAR_MAGIC){
  if(transport_busy())return 1;
  if(ps_clear_old())return 1;
  ui_message("PROJECT STORAGE RESET");
 }
 if(!ps_local){if(transport_busy())return 1;if(ps_select(0))return 1;}
 ps_old_ok=1;return 0;
}

static const uint8_t *ps_backup(unsigned sector,uint32_t *len){
 uint8_t live[PS_RECORDS];if(ps_roots(live)){*len=0;return 0;}
 uint8_t *out=proj_wire_u.raw;unsigned pos=1;out[0]=2;
 for(unsigned j=0;j<8;j++){unsigned i=8u*sector+j;if(live[i]){
  ps_hdr_t h;if(st_read(ps_addr(i),&h,sizeof h)||!ps_header(&h)||ps_read_slot(i,ps_work)){*len=0;return 0;}
  uint16_t key=(uint16_t)(h.key|(j<<9)),n=(uint16_t)h.len;
  if(pos+8u+n>sizeof proj_wire_u.raw){*len=0;return 0;}
  memcpy(out+pos,&key,2);memcpy(out+pos+2,&n,2);memcpy(out+pos+4,&h.seq,4);pos+=8;
  if(n==BK_REC){
   if(st_read(ps_addr(i)+32,out+pos,480u)||st_read(ps_addr(i+1u)+32,out+pos+480u,BK_REC-480u)){*len=0;return 0;}
   if(st_crc32(out+pos,BK_REC)!=h.crc){*len=0;return 0;}
  }else if(st_read(ps_addr(i),st_buf+1024u,32u+n)||ps_unpack(st_buf+1024u+32u,n,ps_work)||
           st_crc32(ps_work,BK_REC)!=h.crc){*len=0;return 0;}
  else memcpy(out+pos,st_buf+1024u+32u,n);
  pos+=n;
 }}
 *len=pos;
 return proj_wire_u.raw;
}
static int ps_backup_restore(unsigned sector,const uint8_t *raw,unsigned len){
 if(sector>=PS_SECTORS||!len||raw[0]!=2)return 2;
 ps_restore_begin();
 unsigned pos=1,used=0;
 while(pos<len){
  uint16_t k,n;if(len-pos<8u)return 2;memcpy(&k,raw+pos,2);memcpy(&n,raw+pos+2,2);pos+=8;
  unsigned slot=k>>9,key=k&PS_KEY_MASK,units=n==BK_REC?2u:1u;
  if((k&0xf000u)||!key||slot+units>8u||n>len-pos||(!n)||(n>PS_SHORT_MAX&&n!=BK_REC))return 2;
  unsigned mask=((1u<<units)-1u)<<slot;if(used&mask)return 2;used|=mask;
  if(n==BK_REC)memcpy(ps_work,raw+pos,BK_REC);else if(ps_unpack(raw+pos,n,ps_work))return 2;
  if((ps_pack(ps_work,st_buf+1024u)==BK_REC)!=(n==BK_REC))return 2;
  pos+=n;
 }
 for(pos=1;pos<len;){
  uint16_t k,n;memcpy(&k,raw+pos,2);memcpy(&n,raw+pos+2,2);pos+=8;
  unsigned key=k&PS_KEY_MASK;
  if(n==BK_REC)memcpy(ps_work,raw+pos,BK_REC);else if(ps_unpack(raw+pos,n,ps_work))return 2;
  if(ps_restored[key]){
   /* An identical retransmission is safe. Reject conflicting duplicate keys. */
   int at=ps_find(ps_restored[key]);
   if(at<0||ps_read_slot((unsigned)at,st_buf))return 4;
   if(memcmp(st_buf,ps_work,BK_REC))return 2;
  }else{
   int mapped=ps_put(ps_work);
   if(mapped<1)return 4;
   ps_restored[key]=(uint16_t)mapped;
  }
  pos+=n;
 }
 return ps_fault?4:0;
}
static void ps_restore_begin(void)
{
 if(ps_restore_active)return;
 memset(ps_restored,0,sizeof ps_restored);
 ps_restore_active=1;
}
static int ps_restore_project(uint8_t *raw)
{
 if(!ps_restore_active||!ps_raw_local(raw))return 0;
 uint16_t map[NPAT];
 ps_copy_map(map,raw);
 for(unsigned i=0;i<NPAT;i++){
  unsigned key=map[i];
  if(key){
   int mapped=key>PS_KEY_MASK?0:ps_restored[key];
   if(mapped<=0)return 1;
   map[i]=(uint16_t)mapped;
  }
 }
 ps_attach(raw,map);
 return 0;
}
static void ps_restore_end(void)
{
 ps_restore_active=0;
}
#else
static int ps_map_ok(const uint16_t*map){(void)map;return 1;}
static int ps_boot(void){ps_local=ps_importing=ps_exporting=0;return 0;}
static int ps_read_key(uint32_t key,void*dst){(void)key;(void)dst;return 1;}
static int ps_put(const uint8_t*r){(void)r;return -1;}
static int ps_select(const uint8_t*r){(void)r;return 0;}
static int ps_snapshot(uint8_t*r,int all){(void)r;(void)all;return 0;}
static int ps_ensure(void){return 0;}
static void ps_restore_begin(void){}
static int ps_restore_project(uint8_t*r){(void)r;return 0;}
static void ps_restore_end(void){}
#endif
