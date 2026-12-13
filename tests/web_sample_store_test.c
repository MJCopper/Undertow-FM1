/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser firmware copy: sample backup hydration and persistence use the real NOR. */
#include "../web/emu/undertow_web.c"
int main(void)
{
    web_nor_erase();web_boot();
    memset(web_obj,255,SMP_USER_BYTES);smp_user_hdr_t *h=(smp_user_hdr_t *)web_obj;memset(h,0,sizeof *h);
    h->magic=SMP_USER_MAGIC;h->version=1;h->nz=1;h->data_len=256;
    h->zone[0]=(smp_zone_t){.n=512,.le=511,.rate=32768,.root16=960,.lo=0,.hi=127};
    memset(web_obj+512,0x12,256);h->crc=st_crc32(web_obj+512,256);
    if(web_restore_object(32,SMP_USER_BYTES)||!usr_nz[0]||smp_user_xip(0)!=nor+FL_SLOT_LO)return 1;
    unsigned erases=web_flash_writes;persist_boot();
    if(!usr_nz[0]||web_flash_writes!=erases)return 2;
    puts("Web firmware copy: sample hydration, NOR-backed playback and owner preservation passed");return 0;
}
