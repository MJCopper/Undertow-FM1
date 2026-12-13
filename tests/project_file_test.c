/* SPDX-License-Identifier: GPL-3.0-only */
#define BACKUP_TEST_NO_MAIN 1
#ifndef UNDERTOW_VERSION
#define UNDERTOW_VERSION "TEST"
#endif
#include "backup_test.c"
static void ed_v(int32_t v) { uint32_t u = (uint32_t)(v + 8192); ed_b(u); ed_b(u >> 7); }
#include "../firmware/src/editor_project_file.c"
static int command(const uint8_t *a, uint32_t n)
{
    rep_n = 0;
    if (!epf_args(a, n)) return -1;
    epf_handle(a, n);
    return rep_n > 1u ? (int)rep[1] : -1;
}
static int stage(uint32_t kind, uint32_t id, const uint8_t *raw, uint32_t len, int validate)
{
    uint8_t a[300] = {2, (uint8_t)kind, (uint8_t)id, (uint8_t)(len & 127u), (uint8_t)(len >> 7)};
    put32(a + 5, st_crc32(raw, len));
    int rc = command(a, 10);
    for (uint32_t p = 0; !rc && p < len; p += 256u) {
        uint32_t count = len - p > 256u ? 256u : len - p, out = 5;
        a[0] = 3; a[3] = p & 127u; a[4] = p >> 7;
        for (uint32_t i = 0; i < count;) {
            uint32_t n = count - i > 7u ? 7u : count - i, mask = 0;
            for (uint32_t j = 0; j < n; j++) mask |= (uint32_t)(raw[p + i + j] >> 7) << j;
            a[out++] = (uint8_t)mask;
            for (uint32_t j = 0; j < n; j++) a[out++] = raw[p + i++] & 127u;
        }
        rc = command(a, out);
    }
    a[0] = validate ? 7u : 4u;
    return rc ? rc : command(a, 3);
}
static void json_bytes(FILE *f, const char *name, const uint8_t *p, uint32_t n, int comma)
{
    fprintf(f, "%s\"%s\":[", comma ? "," : "", name);
    for (uint32_t i = 0; i < n; i++) fprintf(f, "%s%u", i ? "," : "", p[i]);
    fputc(']', f);
}
static int sample_transfers(void)
{
    static uint8_t image[SMP_USER_BYTES], got[SMP_USER_BYTES];
    const uint8_t begin[]={0},end[]={5};uint32_t length=0;int bad=0;reset();memset(usr_nz,0,sizeof usr_nz);
    uint32_t owner=FL_LAYOUT_TAG_MAGIC;memcpy(nor+FL_LAYOUT_TAG_OFF,&owner,4);memcpy(nor+FL_LAYOUT_TAG2_OFF,&owner,4);
    memset(image,255,sizeof image);smp_user_hdr_t *h=(smp_user_hdr_t*)image;memset(h,0,sizeof *h);
    h->magic=SMP_USER_MAGIC;h->version=1;h->nz=1;memcpy(h->name,"TRANSFER",8);h->data_len=256;
    h->zone[0]=(smp_zone_t){.n=512,.le=511,.rate=32768,.root16=60*16,.lo=0,.hi=127};
    memset(image+512,0x12,h->data_len);h->crc=st_crc32(image+512,h->data_len);
    command(begin,1);bad+=check("sample project dependency streams without a bank-sized RAM buffer",!stage(4,0,image,sizeof image,0)&&usr_nz[0]);
    command(end,1);
    const uint8_t *stored=ed_bk_object(32,&length);
    bad+=check("complete backup exposes the exact portable sample bytes",length==sizeof image&&!memcmp(stored,image,sizeof image));
    uint32_t tag=0;memcpy(&tag,nor+FL_LAYOUT_TAG_OFF,4);
    bad+=check("sample project upload preserves the layout owner",tag==FL_LAYOUT_TAG_MAGIC);
    uint32_t before=erases;command(begin,1);
    bad+=check("project import refuses to overwrite an occupied sample bank",stage(4,0,image,sizeof image,0)==4&&before==erases);
    command(end,1);
    memset(nor+SMP_USER_BASE,255,SMP_USER_SIZE);usr_nz[0]=0;
    bad+=check("complete backup restores a sample bank and validates it",!put_all(32,image,sizeof image,st_crc32(image,sizeof image))&&usr_nz[0]);
    ed_bk_release(0);uint32_t crc;list(32,&length,&crc);int rc=get_all(32,got,sizeof got);
    bad+=check("complete sample backup round trips byte-for-byte",!rc&&length==sizeof image&&crc==st_crc32(image,sizeof image)&&!memcmp(got,image,sizeof image));
    memset(nor+SMP_USER_BASE,255,SMP_USER_SIZE);usr_nz[0]=0;
    bad+=check("bad sample restore CRC cannot publish a playable header",put_all(32,image,sizeof image,st_crc32(image,sizeof image)^1)==2&&!usr_nz[0]&&nor[SMP_USER_BASE]==255);
    ed_bk_release(0);reset();memset(usr_nz,0,sizeof usr_nz);command(begin,1);
    uint8_t start[10]={2,4,0,(uint8_t)(SMP_USER_BYTES&127),(uint8_t)(SMP_USER_BYTES>>7)};put32(start+5,st_crc32(image,sizeof image));
    int ok=!command(start,sizeof start);usb.resets++;epf_poll();
    bad+=check("disconnect during sample import abandons its uncommitted header",ok&&!project_transfer_busy&&!usr_nz[0]&&nor[SMP_USER_BASE]==255);
    reset();return bad;
}

int main(int argc, char **argv)
{
    static uint8_t project[PROJ_STORE5], pattern[BK_REC], live[BK_REC], user[320], meta[122], destination[PROJ_STORE5];
    uint8_t begin[] = {0}, end[] = {5};
    int bad = 0, rc;
    reset(); dx_kits_reset();if(PS_ENABLED&&ps_ensure())return 9;
    set_engine_of(&trk[0], ENGI_GRAIN); trk[0].p[P_E0] = 2;
    trk[0].step[0] = (step_t){.note = {60}, .n = 1, .time = ST_NOTE, .vel = 100};
    trk[0].p[P_SLEN] = 16;
    motion.count = motion.on = 1; motion.event[0] = (motion_event_t){.place = 0, .id = P_E0, .value = 2};
    bk_pack(pattern, &trk[0]);
    bad += check("project files: source pattern commits", !pool_put(0, pattern));
    lists.ent[0][0][0] = lists.ent[0][1][0] = trk_pid[0] = 1;
    bad += check("project files: source user sound commits", !up_store(3, "USER SAMPLE"));
    lists.snd[0][1][0] = 0x80u + 3u;
    trk[0].p[P_AMODE] = 3; trk[0].p[P_AGATE] = 89;
    set_engine_of(&trk[1], ENGI_DRUMX); dx_kits[1][1].a[0] = 57;
    set_engine_of(&trk[5], ENGI_DRUMX); dx_kits[5][1].a[0] = 67;
    arp_pat[0].len = 5; arp_pat[0].tr[2] = 7;
    project_capture(&proj_scratch); memcpy(proj_scratch.name, "PORTABLE", 8);
    bad += check("project files: source project encodes", proj_pack2(&proj_slot[0], &proj_scratch, PROJ_SKF));
    trk[0].step[0].note[0] = 62; /* working edit must not change the shared saved pattern */
    uint32_t before = erases, sig = autosave_sig();
    bad += check("project files: begin stopped read-only lease", !command(begin, 1) && project_transfer_busy && rep_n >= 124);
    memcpy(meta, rep + 2, sizeof meta);
    bad += check("project files: current music streams without keeping edits", !epf_read(0, 0));
    memcpy(project, ED_BK_RAW, sizeof project);
    bad += check("project files: working pattern captured", !epf_read(2, 0)); memcpy(live, ED_BK_RAW, sizeof live);
    bad += check("project files: user sound captured", !epf_read(3, 3)); memcpy(user, ED_BK_RAW, sizeof user);
    bad += check("project files: export preserves flash, live state, and saved pattern", before == erases && sig == autosave_sig() &&
                 !pat_read(0, bk_buf) && !memcmp(bk_buf, pattern, sizeof pattern) && memcmp(live, pattern, sizeof live));
    if (argc > 1) {
        FILE *f = fopen(argv[1], "w");
        if (!f) return 1;
        fputc('{', f); json_bytes(f, "compat", meta, 14, 0);
        fprintf(f, ",\"engines\":[");
        for (uint32_t e = 0; e < NENGINES; e++) fprintf(f, "%s\"%s\"", e ? "," : "", ENGINES[e]->name);
        fputc(']', f);
        json_bytes(f, "project", project, sizeof project, 1); json_bytes(f, "saved", proj_slot[0].raw, PROJ_STORE5, 1);
        json_bytes(f, "pattern", pattern, sizeof pattern, 1); json_bytes(f, "live", live, sizeof live, 1); json_bytes(f, "user", user, sizeof user, 1);
        fprintf(f, "}\n"); fclose(f);
    }
    /* Export the actual live blobs while the real audio overlay is active. */
    command(end,1);gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();gn.targets=63;
    gn.value[GN_RHYTHM][0]=100;gn.value[GN_MELODY][0]=100;gn.value[GN_MELODY][2]=1;
    gn.value[GN_DYNAMICS][3]=90;gn.value[GN_SPACE][0]=100;gn.value[GN_SPACE][1]=90;
    uint32_t source_sig=autosave_sig(),no_write=erases;int unchanged=1;int32_t pcm[2*CTL];
    for(unsigned i=0;i<512;i++){mix_block(pcm,CTL);fm1_ms+=10;autosave_poll();}
    unchanged&=autosave_sig()==source_sig&&erases==no_write;
    unchanged&=!epf_read(0,0)&&!memcmp(project,ED_BK_RAW,sizeof project);
    unchanged&=!epf_read(2,0)&&!memcmp(live,ED_BK_RAW,sizeof live);
    bad+=check("project files: active Performance preserves export and autosave without writes",unchanged);
    bad+=check("project files: active transport still refuses manual SAVE",project_save(19)!=0&&erases==no_write);
    seq_stop();gen_exit();
    command(begin,1);
    before = erases;
    bad += check("project files: firmware dry-run validates pattern without flash writes", !stage(1, 1, live, sizeof live, 1) && before == erases && !pool_used(1));
    bad += check("project files: occupied patterns cannot be replaced", stage(1, 0, live, sizeof live, 0) == 4 && !pat_read(0, bk_buf) && !memcmp(bk_buf, pattern, sizeof pattern));
    epf.writing = 0;
    bad += check("project files: a free pattern imports", !stage(1, 1, live, sizeof live, 0) && !pat_read(1, bk_buf) && !memcmp(bk_buf, live, sizeof live));
    bad += check("project files: retrying an identical pattern is idempotent", !stage(1, 1, live, sizeof live, 0));
    live[8 + 4] = 7;
    bad += check("project files: corrupt steps rejected before writing", stage(1, 2, live, sizeof live, 1) == 2 && !pool_used(2));
    epf.writing = 0; live[8 + 4] = pattern[8 + 4];
    user[4] ^= 1;
    bad += check("project files: occupied user sounds cannot be replaced", stage(3, 3, user, sizeof user, 0) == 4);
    epf.writing = 0;
    bad += check("project files: free user sound imports", !stage(3, 0, user, sizeof user, 0) && up_used(0));
    memcpy(destination, proj_slot[0].raw, sizeof destination);
    project[10] = 2; uint32_t sum = proj_hash(project, sizeof project - 4); memcpy(project + sizeof project - 4, &sum, 4);
    erase_error = 1;
    bad += check("project files: failed final commit leaves destination intact", stage(0, 0, project, sizeof project, 0) == 4 && !memcmp(destination, &proj_slot[0], sizeof destination));
    epf.writing = 0; erase_error = 0;
    bad += check("project files: final slot commit preserves current music", !stage(0, 0, project, sizeof project, 0) && trk[0].step[0].note[0] == 62 && project_used(0));
    bad += check("project files: import to the twentieth slot", !stage(0, 19, project, sizeof project, 0) && project_used(19));
    uint8_t last_read[] = {1, 0, 20, 0, 0};
    bad += check("project files: export the twentieth slot", !command(last_read, sizeof last_read) && rep[3] == 20);
    bad += check("project files: closing releases lease", !command(end, 1) && !project_transfer_busy);
    bad+=check("project files: source saves after Performance stops",!project_save(19));
    song.playing = 1; rc = command(begin, 1);
    bad += check("project files: playing transfer is refused without stopping playback", rc == 3 && song.playing);
    song.playing = 0; command(begin, 1); fm1_ms += 15001; epf_poll();
    bad += check("project files: abandoned lease expires", !project_transfer_busy);
    command(begin, 1); usb.resets++; epf_poll();
    bad += check("project files: USB reset abandons staging", !project_transfer_busy);
    /* Complete a genuine autosave round after performing, then restore it. */
    gen_exit();reset();memset(&as,0,sizeof as);autosave_boot(0);
    trk[0].p[P_FCUT]=53;trk[0].p[P_SLEN]=16;trk[0].p[P_AMODE]=0;
    trk[0].step[0]=(step_t){.time=ST_NOTE,.n=1,.note={64},.vel=90};
    gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();gn.targets=63;
    gn.value[GN_DYNAMICS][3]=90;gn.value[GN_SPACE][0]=100;
    for(unsigned j=0;j<128;j++)mix_block(pcm,CTL);seq_stop();
    for(unsigned j=0;j<FS*3u/CTL;j++)mix_block(pcm,CTL);
    for(unsigned j=0;j<24;j++){fm1_ms+=1000;autosave_poll();}
    int wrote=as.writes>0;trk[0].p[P_FCUT]=10;trk[0].step[0].note[0]=40;
    int restored_source=autosave_boot(1);
    bad+=check("project files: completed autosave restores source after Performance",wrote&&restored_source&&trk[0].p[P_FCUT]==53&&trk[0].step[0].note[0]==64&&!gn.on);
    bad += sample_transfers();
    printf("project file tests: %s\n", bad ? "FAILED" : "passed");
    return !!bad;
}
