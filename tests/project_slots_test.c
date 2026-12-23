/* SPDX-License-Identifier: GPL-3.0-only */
#define BACKUP_TEST_NO_MAIN 1
#include "backup_test.c"
int main(void)
{
    int bad=0; reset();
    memset(nor+0xA0000,0xA5,112u*1024u); /* obsolete user-song bytes */
    bad+=check("project layout keeps stable object IDs and user-sound addresses",OBJ_UPRESET0==5 && OBJ_UPFM6==8 && OBJ_AUTOSAVE==9 && st_is_root(proj_object(0)) && st_is_root(proj_object(3)) && st_sector(OBJ_UPRESET0,0)==0xDC000);
    project_capture(&proj_scratch);proj_pack2(&proj_slot[0],&proj_scratch,PROJ_SKF);
    st_save(proj_object(0),&proj_slot[0],PROJ_STORE5);
    bad+=check("sixteen extra projects use the shared root journal",PROJECT_SLOTS==20 && st_is_root(proj_object(4)) && st_is_root(proj_object(19)));
    for(uint32_t i=0;i<PROJECT_SLOTS;i++) {
        char name[13]="PROJECT A";name[8]='A'+i;
        bad+=check("save to every project slot",!project_save_as(i,name));
    }
    memset(proj_slot,0,sizeof proj_slot);
    for(uint32_t i=0;i<4;i++)proj_fetch(i);
    for(uint32_t i=0;i<PROJECT_SLOTS;i++) {
        char name[13];int used=project_name(i,name);
        bad+=check("every slot survives clearing RAM and re-reading flash",used && name[8]=='A'+i);
        project_load(i);bad+=check("load every slot without aliasing A-D",proj_cur==i);
    }
    bad+=check("rename the twentieth project",!project_rename(19,"LAST SLOT"));
    char name[13];bad+=check("twentieth name remains independent",project_name(19,name)&&str_eq(name,"LAST SLOT")&&project_name(3,name)&&str_eq(name,"PROJECT D"));
    project_capture(&proj_scratch);proj_scratch.ent[0][0][0]=64;proj_scratch.sum=proj_sum(&proj_scratch);
    proj_pack2(&proj_wire,&proj_scratch,PROJ_SKF);st_save(proj_object(19),&proj_wire,PROJ_STORE5);
    bad+=check("saved projects do not reserve another project local pattern number",proj_slot_refs(63)==0);
    erase_error=1;bad+=check("failed save keeps the twentieth project",project_save_as(19,"FAILED")==2);erase_error=0;
    bad+=check("twentieth project is exported in complete archives",ED_BK_N==45u+PS_SECTORS && ED_BK_PROJECT(44) && ed_bk_slot(44)==19);
    {
        static const uint8_t first[]={0,1,2,3,4,5,6,7,8,9,16,17,18,19,20,21,22,23,24,25,
                                      26,27,28,29,30,31,32,33,34,10,11,12,13,14,15,35,36,37,38,39,40,41,42,43,44};
        int ordered=1;
        for(unsigned i=0;i<ED_BK_N;i++){
            unsigned expected=i<sizeof first?first[i]:i;
            ordered&=ed_bk_index(i)==expected;
        }
        bad+=check("archive manifest retains its protocol object order",ordered);
    }
    uint8_t archived[PROJ_STORE5];memcpy(archived,proj_at(19),sizeof archived);
    bad+=check("backup restore can write slot T through its stable archive ID",!put_all(44,archived,sizeof archived,st_crc32(archived,sizeof archived)) && project_used(19));
    project_load(19);project_clean();
    bad+=check("slot T retains its project indicator and autosave association",(project_mark()&255u)=='T' && favorites.factory[15][0]==20);
    uint32_t musicBeforeClear=autosave_sig();erase_error=1;
    bad+=check("failed project clear keeps the save and working music",project_erase(19)==2&&project_used(19)&&proj_cur==19&&autosave_sig()==musicBeforeClear);erase_error=0;
    bad+=check("delete the twentieth project",!project_erase(19)&&!project_used(19)&&project_used(3)&&autosave_sig()==musicBeforeClear);
    flash_ok=0;
    bad+=check("missing flash cannot claim a volatile save in an extra slot",project_save_as(19,"NO FLASH")!=0);
    flash_ok=1;
    uint32_t writes=erases;
    bad+=check("out-of-range requests cannot wrap into another project",project_save_as(20,"INVALID")!=0 && project_rename(255,"INVALID")!=0 && project_erase(20)!=0 && !project_used(20) && erases==writes);
    int intact=1;for(uint32_t i=0xA0000;i<0xBC000;i++)intact&=nor[i]==0xFF;
    bad+=check("upgrade reset frees the pattern storage",intact);
    /* A load must not discard pending edits when the old pattern cannot be written. */
    project_load(1);
    trk[0].step[0].time = ST_NOTE;
    trk[0].step[0].n = 1;
    trk[0].step[0].note[0] = 71;
    uint8_t pending[BK_REC];
    bad += check("prepare a pending pattern before switching projects",
                 bk_pack(pending, &trk[0]) && !pat_keep_rec(7, pending) && pend_at(7) < PEND_N);
    program_fail_after = 0;
    project_load(2);
    program_fail_after = -1;
    bad += check("failed pattern write keeps the current project and pending edit",
                 proj_cur == 1 && trk[0].step[0].note[0] == 71 && pend_at(7) < PEND_N &&
                 str_eq(ui.msg, "SAVE ERROR"));
    project_load(2);
    bad += check("load can retry after the pattern write succeeds", proj_cur == 2);
    printf("20 project slots: %s\n",bad?"FAILED":"passed");return !!bad;
}
