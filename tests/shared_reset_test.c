/* SPDX-License-Identifier: GPL-3.0-only */
/* First-boot layout reset, retry after power/write failure, and protected flash. */
#define BACKUP_TEST_NO_MAIN 1
#include "backup_test.c"
static int store_is_empty(void)
{
    for (uint32_t off=FL_DATA_LO; off<FL_GLOB_HI; off++) {
        if (!FL_STORE_OK(off,1) || ((off>=FL_LAYOUT_TAG_OFF && off<FL_LAYOUT_TAG_OFF+4)||(off>=FL_LAYOUT_TAG2_OFF && off<FL_LAYOUT_TAG2_OFF+4))) continue;
        if(nor[off]!=255)return 0;
    }
    uint32_t tag;memcpy(&tag,nor+FL_LAYOUT_TAG_OFF,4);return tag==FL_LAYOUT_TAG_MAGIC;
}
int main(void)
{
    int bad=0;reset();memset(nor,0,sizeof nor);boot_jedec=0x856014u;
    persist_boot();
    bad+=check("1.2 first boot clears all shared musical storage",flash_ok&&store_is_empty());
    int protected=1;
    for(uint32_t off=0;off<sizeof nor;off++)if(!FL_STORE_OK(off,1)&&nor[off]!=0)protected=0;
    bad+=check("layout clear preserves app, loader, calibration and flash head",protected);
    uint8_t data[8]={1,2,3,4,5,6,7,8};st_save(proj_object(19),data,sizeof data);
    static uint8_t saved[sizeof nor];memcpy(saved,nor,sizeof nor);uint32_t before=erases;
    persist_boot();
    bad+=check("subsequent boot preserves new-layout data without erasing",flash_ok&&erases==before&&!memcmp(nor,saved,sizeof nor));
    reset();boot_jedec=0x856014u;
    {uint32_t old=0x35535455u;memcpy(nor+FL_LAYOUT_TAG_OFF,&old,4);memcpy(nor+FL_LAYOUT_TAG2_OFF,&old,4);}
    nor[FL_SLOT_LO]=42;persist_boot();
    bad+=check("previous layout is reset before allocating its sectors to samples",
               flash_ok&&nor[FL_SLOT_LO]==255&&store_is_empty());
    reset();boot_jedec=0x856014u;erase_error=1;persist_boot();
    bad+=check("failed reset does not publish an owner marker",!flash_ok&&nor[FL_LAYOUT_TAG_OFF]==255);
    erase_error=0;persist_boot();bad+=check("reset retries after an interrupted erase",flash_ok&&store_is_empty());
    reset();boot_jedec=0x856014u;program_fail_after=0;persist_boot();
    bad+=check("failed owner commit leaves reset retryable",!flash_ok&&nor[FL_LAYOUT_TAG_OFF]==255);
    program_fail_after=-1;persist_boot();bad+=check("reset retries after interrupted owner programming",flash_ok&&store_is_empty());
    reset();boot_jedec=0x856014u;program_fail_after=1;persist_boot();
    bad+=check("one committed owner survives a failed mirror write",!flash_ok&&nor[FL_LAYOUT_TAG_OFF]!=255);
    nor[FL_SLOT_LO+1024]=42;program_fail_after=-1;before=erases;persist_boot();
    bad+=check("repairing one owner never clears samples or musical data",flash_ok&&nor[FL_SLOT_LO+1024]==42&&erases==before+1);
    reset();boot_jedec=0x856014u;persist_boot();st_save(proj_object(0),data,sizeof data);
    erase_fail_after=3;int rc=ed_smp_erase(0,1);erase_fail_after=-1;before=erases;
    persist_boot();uint8_t restored[8];int n=st_load(proj_object(0),restored,sizeof restored);
    bad+=check("interrupted sample erase cannot trigger a whole-store reset",rc&&flash_ok&&erases==before&&n==8&&!memcmp(data,restored,8));
    sks_t prefs;settings_export(&prefs);st_save(OBJ_SETTINGS,&prefs,sizeof prefs);
    prefs.bold ^= 1u;
    program_fail_after=0;rc=st_save(OBJ_SETTINGS,&prefs,sizeof prefs);program_fail_after=-1;
    persist_boot();n=st_load(proj_object(0),restored,sizeof restored);
    bad+=check("interrupted settings write preserves the other owner and projects",rc&&flash_ok&&n==8&&!memcmp(data,restored,8));
    return !!bad;
}
