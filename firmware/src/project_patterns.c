/* SPDX-License-Identifier: GPL-3.0-only */
/* Immutable pattern records; project maps are atomic SKF5 roots. GC copies a live
 * record with the same key BEFORE erasing its old sector, so roots never move. */
#if PS_ENABLED
#define PS_MAGIC 0x31525053u
#define PS_SECTORS (PS_RECORDS/4u)
typedef struct{uint32_t magic;uint16_t key,version;uint32_t seq,crc,len,rsv[2],hcrc;}ps_hdr_t;
_Static_assert(sizeof(ps_hdr_t)==32 && sizeof(ps_hdr_t)+BK_REC<=1024,"pattern record fits one kilobyte");
_Static_assert(PS_MAP_AT>=1341u+1u+2u*GSID_COUNT+NTRK*(4u+SID_COUNT)+1u+(NTRK-1u)*DV_NLANE*11u && PS_MAP_AT+4u+NPAT<=PROJ_STORE5-4u-PROJ_NAME_LEN,"SKF5 local-map padding");
static uint8_t ps_keys[PS_RECORDS],ps_hold[NPAT];
static uint32_t ps_seq[PS_RECORDS],ps_top;
static uint8_t ps_old_ok,ps_busy,ps_cursor,ps_fault,ps_reserved[256];
/* The main-loop pack buffer is also the immutable write staging buffer. */
#define ps_pending bk_rec
static uint8_t ps_work[BK_REC] __attribute__((section(".pool")));
static uint32_t ps_addr(unsigned i)
{
 if(i<112u)return FL_FREE_LO+i*1024u;
 if(i<192u)return bk_sector((i-112u)/4u)+(i%4u)*1024u;
 return ST_ROOT_EXT_END+(i-192u)*1024u;
}
static int ps_newer(uint32_t a,uint32_t b){return a!=b && a-b<0x80000000u;}
static int ps_find(unsigned key){int best=-1;for(unsigned i=0;i<PS_RECORDS;i++)if(ps_keys[i]==key&&key&&(best<0||ps_newer(ps_seq[i],ps_seq[best])))best=(int)i;return best;}
static int ps_header(const ps_hdr_t*h){return h->magic==PS_MAGIC&&h->version==1&&h->key&&h->key<255u&&h->len==BK_REC&&h->hcrc==st_crc32(h,sizeof *h-4);}
static int ps_read_slot(unsigned i,void *dst){
 ps_hdr_t h;
 if(st_read(ps_addr(i),&h,sizeof h))return -1;
 if(!ps_header(&h))return 1;
 if(st_read(ps_addr(i)+32,dst,BK_REC))return -1;
 return st_crc32(dst,BK_REC)!=h.crc;
}
static int ps_read_key(uint32_t key,void *dst){
 if(!key){memset(dst,0,BK_REC);return 1;}
 for(;;){int i=ps_find(key);if(i<0)return 1;int rc=ps_read_slot((unsigned)i,dst);if(!rc)return 0;if(rc<0)return 1;ps_keys[i]=0;}
}
static int ps_boot(void){
 memset(ps_active,0,sizeof ps_active);memset(ps_transfer,0,sizeof ps_transfer);memset(ps_hold,0,sizeof ps_hold);
 ps_local=ps_importing=ps_exporting=ps_old_ok=ps_busy=ps_fault=0;ps_top=0;int found=0;
 memset(ps_keys,0,sizeof ps_keys);memset(ps_seq,0,sizeof ps_seq);
 if(!flash_ok)return 0;
 for(unsigned i=0;i<PS_RECORDS;i++){
  ps_hdr_t h;if(st_read(ps_addr(i),&h,sizeof h)){ps_fault=1;return 1;}
  if(ps_header(&h)){int rc=ps_read_slot(i,ps_work);if(rc<0){ps_fault=1;return 1;}if(!rc){ps_keys[i]=h.key;ps_seq[i]=h.seq;if(!found||ps_newer(h.seq,ps_top))ps_top=h.seq;found=1;}}
 }
 ps_cursor=(uint8_t)((ps_top/4u)%PS_SECTORS);return 0;
}
static int ps_erased(unsigned i){if(st_read(ps_addr(i),st_buf,1024))return 0;for(unsigned j=0;j<1024;j++)if(st_buf[j]!=255)return 0;return 1;}
static void ps_mark(uint8_t *live,const uint8_t *map){for(unsigned p=0;p<NPAT;p++){int i=ps_find(map[p]);if(map[p])ps_reserved[map[p]]=1;if(i>=0)live[i]=1;}}
static int ps_roots(uint8_t *live){
 if(ps_fault)return 1;
 memset(live,0,PS_RECORDS);memset(ps_reserved,0,sizeof ps_reserved);ps_mark(live,ps_active);ps_mark(live,ps_hold);ps_mark(live,ps_transfer);
 for(unsigned s=0;s<=PROJECT_SLOTS;s++){
  unsigned obj=s<PROJECT_SLOTS?proj_object(s):OBJ_AUTOSAVE;
  int n=st_load(obj,st_buf,ST_PAYLOAD_MAX);
  if(n < -1)return 1;
  if(n==PROJ_STORE5&&ps_raw_local(st_buf)){
   for(unsigned p=0;p<NPAT;p++){unsigned key=st_buf[PS_MAP_AT+4+p];int i=ps_find(key);if(key)ps_reserved[key]=1;if(i>=0)live[i]=1;}
  }
 }
 return 0;
}
static int ps_write_slot(unsigned slot,unsigned key,const uint8_t *r){
 ps_hdr_t h={.magic=PS_MAGIC,.key=(uint16_t)key,.version=1,.seq=++ps_top,.crc=st_crc32(r,BK_REC),.len=BK_REC,.rsv={0xffffffffu,0xffffffffu}};
 h.hcrc=st_crc32(&h,sizeof h-4);
 for(unsigned at=0;at<BK_REC;){unsigned n=256u-((32u+at)&255u);if(n>BK_REC-at)n=BK_REC-at;if(st_prog(ps_addr(slot)+32+at,r+at,n))return 1;at+=n;}
 if(st_prog(ps_addr(slot),&h,sizeof h)||ps_read_slot(slot,st_buf)||memcmp(st_buf,r,BK_REC))return 1;
 ps_keys[slot]=(uint16_t)key;ps_seq[slot]=h.seq;return 0;
}
/* At least one erased sector remains reserved for interruption-safe relocation. */
static int ps_space(void){
 uint8_t live[PS_RECORDS];if(ps_roots(live))return -1;unsigned sectors=ps_old_ok?PS_SECTORS:28u;int spare=-1,second=-1,partial=-1,victim=-1;unsigned fewest=5;
 for(unsigned turn=0;turn<sectors;turn++){
  unsigned s=(ps_cursor+turn)%sectors,nlive=0,nfree=0;int freeSlot=-1;
  for(unsigned j=0;j<4;j++){nlive+=live[4*s+j];if(ps_erased(4*s+j)){nfree++;freeSlot=(int)(4*s+j);}}
  if(nfree&&nfree<4)partial=freeSlot;
  if(nfree==4){if(spare<0)spare=(int)s;else if(second<0)second=(int)s;}
  if(nfree<4&&nlive<fewest){fewest=nlive;victim=(int)s;}
 }
 if(spare>=0&&partial>=0)return partial;
 if(second>=0)return second*4;
 if(victim<0||fewest>=4)return -1;
 if(fewest){
  if(spare<0)return -1;
  unsigned next=0;for(unsigned j=0;j<4;j++){unsigned from=4u*(unsigned)victim+j;if(live[from]){
   unsigned key=ps_keys[from];if(ps_read_slot(from,ps_work)||ps_write_slot(4u*(unsigned)spare+next++,key,ps_work))return -1;
  }}
 }
 if(st_erase(ps_addr(4u*(unsigned)victim)))return -1;
 ps_cursor=(uint8_t)(((unsigned)victim+1u)%sectors);
 for(unsigned j=0;j<4;j++){ps_keys[4u*(unsigned)victim+j]=0;ps_seq[4u*(unsigned)victim+j]=0;}
 if(spare<0)return ps_space();
 return fewest?(spare*4+(int)fewest):victim*4;
}
static int ps_put(const uint8_t *r){
 if(!flash_ok||ps_fault)return -1;
 if(!ps_old_ok){int any=0,legacy=0;for(unsigned s=0;s<=PROJECT_SLOTS;s++){
  unsigned obj=s<PROJECT_SLOTS?proj_object(s):OBJ_AUTOSAVE;
  int n=st_load(obj,st_buf,ST_PAYLOAD_MAX);if(n < -1)return -1;
  if(n==PROJ_STORE5&&proj_fmt_of(st_buf,PROJ_STORE5)){if(ps_raw_local(st_buf))any=1;else legacy=1;}
 }if(any&&!legacy)ps_old_ok=1;}
 if(r!=ps_pending)memcpy(ps_pending,r,BK_REC);
 uint32_t crc=st_crc32(ps_pending,BK_REC);
 for(unsigned i=0;i<PS_RECORDS;i++){
  ps_hdr_t h;
  if(!ps_keys[i])continue;
  if(st_read(ps_addr(i),&h,sizeof h))return -1;
  if(h.crc!=crc||!ps_header(&h))continue;
  if(ps_find(ps_keys[i])==(int)i){int rc=ps_read_slot(i,ps_work);if(rc<0)return -1;if(!rc&&!memcmp(ps_work,ps_pending,BK_REC))return ps_keys[i];}
 }
 int slot=ps_space();if(slot<0)return -1;
 unsigned key=(ps_top%254u)+1u,n;for(n=0;n<254u;n++){int exists=ps_reserved[key];for(unsigned i=0;i<PS_RECORDS;i++)exists|=ps_keys[i]==key;if(!exists)break;key=key%254u+1u;}
 if(n==254u)return -1;
 if(ps_write_slot((unsigned)slot,key,ps_pending))return -1;return (int)key;
}
static int ps_map_ok(const uint8_t*map){for(unsigned i=0;i<NPAT;i++)if(map[i]&&ps_read_key(map[i],ps_work))return 0;return 1;}
static int ps_select(const uint8_t *raw){
 uint8_t map[NPAT]={0};uint8_t len[NPAT]={0},div[NPAT]={0};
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
 for(unsigned s=0;s<=PROJECT_SLOTS;s++){
  unsigned obj=s<PROJECT_SLOTS?proj_object(s):OBJ_AUTOSAVE;
  for(unsigned copy=0;copy<2;copy++){fm1_wdt_feed();if(st_erase(st_sector(obj,copy)))return 1;}
 }
 for(unsigned s=1;s<PS_SECTORS;s++){fm1_wdt_feed();if(st_erase(ps_addr(4*s)))return 1;}
 if(st_erase(0xA0000u))return 1;
 memset(proj_slot,0,sizeof proj_slot);memset(&bk,0,sizeof bk);
 memset(pend_id,PAT_NONE,sizeof pend_id);bk_bufc=0;
 return ps_boot()||ps_select(0);
}
static int ps_ensure(void){
 if(!flash_ok)return 1;if(ps_busy)return 0;
 if(ps_fault&&(transport_busy()||ps_boot()))return 1;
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

#define PS_BACKUP_BYTES (4u*(32u+BK_REC))
static const uint8_t *ps_backup(unsigned sector,uint32_t *len){
 uint8_t live[PS_RECORDS];if(ps_roots(live)){*len=0;return 0;}*len=PS_BACKUP_BYTES;memset(proj_wire_u.raw,0,PS_BACKUP_BYTES);
 for(unsigned j=0;j<4;j++){unsigned i=4*sector+j;if(live[i]){if(st_read(ps_addr(i),proj_wire_u.raw+j*(32u+BK_REC),32u+BK_REC)){*len=0;break;}}}
 return proj_wire_u.raw;
}
static int ps_backup_restore(unsigned sector,const uint8_t *raw,unsigned len){
 if(sector>=PS_SECTORS||len!=PS_BACKUP_BYTES)return 2;
 for(unsigned j=0;j<4;j++){ps_hdr_t h;memcpy(&h,raw+j*(32u+BK_REC),sizeof h);if(h.magic&&(!ps_header(&h)||st_crc32(raw+j*(32u+BK_REC)+32,BK_REC)!=h.crc))return 2;}
 if(st_erase(ps_addr(4*sector)))return 4;
 for(unsigned j=0;j<4;j++){const uint8_t*r=raw+j*(32u+BK_REC);ps_hdr_t h;memcpy(&h,r,32);if(!h.magic)continue;
  for(unsigned off=32;off<32+BK_REC;){unsigned n=256u-(off&255u);if(n>32+BK_REC-off)n=32+BK_REC-off;if(st_prog(ps_addr(4*sector+j)+off,r+off,n))return 4;off+=n;}
  if(st_prog(ps_addr(4*sector+j),r,32))return 4;
 }return ps_boot()?4:0;
}
#else
static int ps_map_ok(const uint8_t*map){(void)map;return 1;}
static int ps_boot(void){ps_local=ps_importing=ps_exporting=0;return 0;}
static int ps_read_key(uint32_t key,void*dst){(void)key;(void)dst;return 1;}
static int ps_put(const uint8_t*r){(void)r;return -1;}
static int ps_select(const uint8_t*r){(void)r;return 0;}
static int ps_snapshot(uint8_t*r,int all){(void)r;(void)all;return 0;}
static int ps_ensure(void){return 0;}
#endif
