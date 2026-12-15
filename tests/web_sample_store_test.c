/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser firmware copy: retired sample hydration cannot overwrite the app. */
#include "../web/emu/undertow_web.c"
int main(void)
{
    web_nor_erase();web_boot();
    memset(nor+FL_SLOT_LO,0x53,SMP_USER_SIZE);
    unsigned writes=web_flash_writes;
    if(web_restore_object(32,SMP_USER_BYTES)!=-1||web_flash_writes!=writes||nor[FL_SLOT_LO]!=0x53)return 1;
    puts("Web firmware copy: retired sample hydration cannot write application flash");return 0;
}
