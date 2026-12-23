/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser firmware copy: sample hydration stays in the relocated slot. */
#include "../web/emu/undertow_web.c"
int main(void)
{
    web_nor_erase();web_boot();
    nor[FL_APP_HI-1]=0x53;
    nor[FL_SLOT_LO-1]=0x37;
    nor[FL_SLOT_HI]=0x42;
    unsigned writes=web_flash_writes;
    memset(web_obj,0,SMP_USER_BYTES);
    if(web_restore_object(32,SMP_USER_BYTES)!=-1||web_flash_writes!=writes)return 1;
    smp_user_hdr_t *h=(smp_user_hdr_t *)web_obj;
    h->magic=SMP_USER_MAGIC;h->version=1;h->nz=1;h->data_len=1;
    h->zone[0]=(smp_zone_t){.n=2,.ls=0,.le=1,.rate=32768,.lo=0,.hi=127};
    web_obj[sizeof *h]=0x19;
    web_obj[SMP_USER_DATA]=0x42;
    h->crc=st_crc32(web_obj+SMP_USER_DATA,h->data_len);
    if(web_restore_object(32,SMP_USER_BYTES)||!usr_nz[0]||
       nor[FL_SLOT_LO+sizeof *h]!=0x19||nor[FL_SLOT_LO+SMP_USER_DATA]!=0x42||nor[FL_APP_HI-1]!=0x53||
       nor[FL_SLOT_LO-1]!=0x37||nor[FL_SLOT_HI]!=0x42)return 1;
    puts("Web firmware copy: sample hydration stays in the relocated slot");return 0;
}
