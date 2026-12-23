/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The editor's full backup (editor_backup.c: LIST / GET / PUT) against simulated NOR flash:
 * CRC before any write, stale runtime copies, USB resets and timeouts, malformed objects, older
 * project formats, settings values and user preset banks kept byte for byte. */
static unsigned char nor[0x100000];
#define SMP_USER_XIP(k) (nor + SMP_USER_BASE + (k) * SMP_USER_SIZE)
#define main hostsim_main
#include "hostsim.c"
#undef main
#include "ui_input_stubs.h"

static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }   /* (MENU > SCREEN OFF: lcd.c) */
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
#define UNDERTOW_FLASH 1
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
static void panel_setup(void) {}

static uint8_t flash_ok = 1;
static int erase_error;
static int erase_fail_after=-1;
static int program_fail_after=-1;
static int read_fail_after=-1;
static int read_fail_once;
static int read_fail_backup_record;
static uint32_t erases, programs, read_bytes;
static int st_read(uint32_t off, void *dst, uint32_t n) {
    read_bytes += n;
    if (read_fail_backup_record && n == (uint32_t)read_fail_backup_record) return -8;
    if (read_fail_after == 0) {
        if (read_fail_once) read_fail_after = -1;
        return -8;
    }
    if (read_fail_after > 0) read_fail_after--;
    memcpy(dst, nor + off, n);
    return 0;
}
static int st_erase(uint32_t off) { if (erase_error || erase_fail_after==0) return -8; if(erase_fail_after>0)erase_fail_after--; memset(nor + off, 0xFF, 4096); erases++; return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n) { programs++;if(program_fail_after==0)return -9;if(program_fail_after>0)program_fail_after--;memcpy(nor + off, src, n); return 0; }
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t boot_jedec;
static uint32_t fl_jedec_ram(void) { return boot_jedec; }
static void fl_plain_window_init(void) {}
#define FL_FAR(fn) (fn)
#include "../firmware/src/storage.c"
#include "../firmware/src/upreset.c"
#include "../firmware/src/project.c"
#include "../firmware/src/ui_project_actions.c"
#include "../firmware/src/bank.c"                 /* (Undertow: the pattern bank, objects 16..31) */

enum { ED_BACKUP_LIST = 65, ED_BACKUP_GET, ED_BACKUP_PUT };
static uint8_t rep[4096];
static uint32_t rep_n;
#define ed_n rep_n
static void ed_b(uint32_t v) { if (rep_n < sizeof rep) rep[rep_n++] = (uint8_t)(v & 127u); }
static uint32_t ed_unpack7(const uint8_t *a, uint32_t na, uint8_t *out, uint32_t max)
{
    uint32_t n = 0;
    while (na && n < max) {
        uint32_t m = *a++, j;
        na--;
        uint32_t k = na > 7u ? 7u : na;
        if (!k || n + k > max || (m >> k))
            return 0;
        for (j = 0; j < k; j++, na--)
            out[n++] = (uint8_t)(*a++ | ((m >> j) & 1u) << 7);
    }
    return na ? 0u : n;
}
static uint8_t ed_smp_buf[512] __attribute__((aligned(4)));
static void fm1_wdt_feed(void) {}
static int ed_flash_stop(void) { return transport_busy(); }
static void audio_silence(void) {}
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; }
static int fl_erase4k(uint32_t off, uint32_t *took) { *took = 0; return st_erase(off); }
static int fl_write(uint32_t off, const void *data, uint32_t n) { return st_prog(off, data, n); }
#include "../firmware/src/editor_samples.c"
#include "../firmware/src/editor_backup.c"
#include <stddef.h>
/* Keep the editor's archive preflight aligned with the firmware layouts. */
_Static_assert(sizeof(sks_t)==656 && offsetof(sks_t,panel)==20 && offsetof(sks_t,fav_filter)==536, "backup settings layout");
_Static_assert(offsetof(panel_t,btn)==4 && offsetof(panel_t,enc)==18 && offsetof(panel_t,dir)==25, "backup panel layout");
_Static_assert(sizeof(up_bank_t)==3080 && sizeof(upf_t)==3728, "backup sound-bank layouts");

static int check(const char *what, int ok)
{
    printf("backup: %-72s %s\n", what, ok ? "ok" : "FAIL");
    return !ok;
}

static void reset(void)
{
    memset(nor, 0xFF, sizeof nor);
    memset(&song, 0, sizeof song);
    sel_set(0);
    memset(trk, 0, sizeof trk);
    memset(proj_slot, 0, sizeof proj_slot);
#if !UP_CATALOGUE
    memset(up_bank, 0, sizeof up_bank);
#endif
    memset(&persist_saved, 0, sizeof persist_saved);
    memset(&settings, 0, sizeof settings);
    memset(&ui, 0, sizeof ui);
    panel = PANEL_DEFAULT;
    settings_init();
    host_tracks_init();
    fm1_ms = 0;
    transport_req = 0;project_transfer_busy=0;
    ps_restore_end();
    usb.resets = 0;
    erase_error = 0;program_fail_after=-1;erase_fail_after=-1;read_fail_after=-1;read_fail_once=0;read_fail_backup_record=0;
    erases = programs = 0;
    ed_bk_valid = ed_bk_put = 0;
    up_boot();
    bank_boot();                                         /* (Undertow: the pattern bank, from the erased flash: empty) */
    lists_clear();                                       /* (phase 5: the lists, power-on's) */
    motion_lost = 0;
}

static uint32_t call(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    rep_n = 0;
    ed_backup_handle(cmd, a, n);
    return rep_n;
}
static void put32(uint8_t *a, uint32_t v) { for (uint32_t i = 0; i < 5u; i++) a[i] = (uint8_t)((v >> (7u * i)) & 127u); }

/* PUT begin: rc */
static uint32_t put_begin(uint32_t id, uint32_t len, uint32_t crc)
{
    uint8_t a[12] = {0, (uint8_t)id};
    put32(a + 2, len);
    put32(a + 7, crc);
    call(ED_BACKUP_PUT, a, sizeof a);
    return rep[2];
}
/* PUT one chunk of data at off: rc */
static uint32_t put_chunk(uint32_t id, uint32_t off, const uint8_t *p, uint32_t n)
{
    uint8_t a[16 + 300];
    uint32_t k = 7;
    a[0] = 1;
    a[1] = (uint8_t)id;
    put32(a + 2, off);
    while (n) {
        uint32_t g = n > 7u ? 7u : n, m = 0, i;
        for (i = 0; i < g; i++) m |= (uint32_t)(p[i] >> 7) << i;
        a[k++] = (uint8_t)m;
        for (i = 0; i < g; i++) a[k++] = p[i] & 127u;
        p += g;
        n -= g;
    }
    call(ED_BACKUP_PUT, a, k);
    return rep[2];
}
static uint32_t put_end(uint32_t id, uint32_t op)   /* op 2 commit, 3 abort */
{
    uint8_t a[2] = {(uint8_t)op, (uint8_t)id};
    call(ED_BACKUP_PUT, a, 2);
    return rep[2];
}
/* a whole object: begin, 256-byte chunks, commit; the first failing rc or the commit's */
static uint32_t put_all(uint32_t id, const void *v, uint32_t len, uint32_t crc)
{
    const uint8_t *p = v;
    uint32_t off, rc = put_begin(id, len, crc);
    for (off = 0; !rc && off < len; off += 256u)
        rc = put_chunk(id, off, p + off, len - off > 256u ? 256u : len - off);
    return rc ? rc : put_end(id, 2);
}
/* LIST: rc; the length and CRC of object id */
static uint32_t list(uint32_t id, uint32_t *len, uint32_t *crc)
{
    uint32_t i;
    call(ED_BACKUP_LIST, 0, 0);
    if (rep[1])
        return rep[1];
    for (i = 0; i < rep[2]; i++) {
        const uint8_t *o = rep + 3 + i * 11u;
        if (o[0] == id) {
            *len = ed_bk_r32(o + 1);
            *crc = ed_bk_r32(o + 6);
        }
    }
    return 0;
}
/* (Undertow) GET a whole object in 256-byte pieces into out: 0 ok */
static uint32_t get(uint32_t id, uint32_t off, uint32_t count);
static uint32_t get_all(uint32_t id, uint8_t *out, uint32_t len)
{
    uint32_t off;
    for (off = 0; off < len; off += 256u) {
        uint32_t n = len - off > 256u ? 256u : len - off;
        if (get(id, off, n) || ed_unpack7(rep + 9, rep_n - 9u, out + off, n) != n)
            return 1;
    }
    return 0;
}
static uint32_t get(uint32_t id, uint32_t off, uint32_t count)
{
    uint8_t a[8] = {(uint8_t)id};
    put32(a + 1, off);
    a[6] = (uint8_t)(count & 127u);
    a[7] = (uint8_t)(count >> 7);
    call(ED_BACKUP_GET, a, sizeof a);
    return rep[1];
}


#ifndef BACKUP_TEST_NO_MAIN
int main(void)
{
    static project_store_t saved;
    sks_t prefs={0}; uint32_t len,crc; int bad=0;
    reset(); settings_init(); settings_export(&prefs);
    bad+=check("current settings restore",!put_all(1,&prefs,sizeof prefs,st_crc32(&prefs,sizeof prefs)));
#if !BOARD_SMK37
    bad+=check("old backup migrates to AUTO immediately and queues persistence",
               usb_level_mode()==2 && fx_usb_auto && !fx_usb_fixed && persist_pending);
    fm1_ms += SETTINGS_IDLE_MS; settings_poll();
    SETTINGS_REV_BYTE &= (uint8_t)~SETTINGS_USB_AUTO;
    ui_prefs |= PREF_USB_FIXED;
    settings_export(&prefs);
    bad+=check("migrated backup preserves FIXED choice",
               !put_all(1,&prefs,sizeof prefs,st_crc32(&prefs,sizeof prefs)) &&
               usb_level_mode()==1 && fx_usb_fixed && !fx_usb_auto && !persist_pending);
#endif
    bad+=check("settings CRC failure rejected",put_all(1,&prefs,sizeof prefs,st_crc32(&prefs,sizeof prefs)^1)==2);
    project_capture(&proj_scratch);
    bad+=check("current project encodes",proj_pack2(&saved,&proj_scratch,PROJ_SKF));
    bad+=check("current project restores",!put_all(4,&saved,sizeof saved,st_crc32(&saved,sizeof saved))&&project_used(2));
    bad+=check("catalogue reports current project",!list(4,&len,&crc)&&len==sizeof saved&&crc==st_crc32(proj_at(2),sizeof saved));
    static uint8_t readback[PROJ_STORE5];
    bad+=check("download preserves project bytes",!get_all(4,readback,sizeof readback)&&!memcmp(readback,proj_at(2),sizeof saved)&&!memcmp(readback,&saved,PS_MAP_AT));
    saved.raw[10]^=1;
    bad+=check("corrupt project rejected",put_all(4,&saved,sizeof saved,st_crc32(&saved,sizeof saved))==2);
    bad+=check("incompatible project length refused",put_begin(4,2048,0)==1);
#if UNDERTOW_USER_SAMPLES
    {
        static uint8_t sample[SMP_USER_BYTES], sample_read[SMP_USER_BYTES];
        smp_user_hdr_t *h=(smp_user_hdr_t *)sample;
        reset();memset(sample,0,sizeof sample);
        h->magic=SMP_USER_MAGIC;h->version=1;h->nz=1;h->data_len=1;
        h->zone[0]=(smp_zone_t){.n=2,.ls=0,.le=1,.rate=32768,.lo=0,.hi=127};
        sample[SMP_USER_DATA]=0x42;h->crc=st_crc32(sample+SMP_USER_DATA,h->data_len);
        nor[FL_APP_HI-1]=0x53;nor[FL_SLOT_LO-1]=0x37;nor[FL_SLOT_HI]=0x42;
        bad+=check("sample archive commits in the relocated slot",
                   !put_all(32,sample,sizeof sample,st_crc32(sample,sizeof sample)) && usr_nz[0]);
        bad+=check("sample archive manifest reports its full image",
                   !list(32,&len,&crc)&&len==sizeof sample&&crc==st_crc32(sample,sizeof sample));
        bad+=check("sample archive downloads unchanged",
                   !get_all(32,sample_read,sizeof sample_read)&&!memcmp(sample,sample_read,sizeof sample));
        usr_nz[0]=0;smp_user_scan(0);
        bad+=check("sample scan reloads the relocated bank",usr_nz[0]&&usr_zone[0][0].n==2);
        bad+=check("sample archive leaves adjacent regions unchanged",
                   nor[FL_APP_HI-1]==0x53&&nor[FL_SLOT_LO-1]==0x37&&nor[FL_SLOT_HI]==0x42);
        const int cuts[]={0,1,60,61,62};int safe=1;
        for(unsigned i=0;i<sizeof cuts/sizeof cuts[0];i++){
            reset();usr_nz[0]=0;
            nor[FL_APP_HI-1]=0x53;nor[FL_SLOT_LO-1]=0x37;nor[FL_SLOT_HI]=0x42;
            program_fail_after=cuts[i];
            int rc=put_all(32,sample,sizeof sample,st_crc32(sample,sizeof sample));
            program_fail_after=-1;smp_user_scan(0);
            safe&=rc&&!usr_nz[0]&&nor[FL_APP_HI-1]==0x53&&
                  nor[FL_SLOT_LO-1]==0x37&&nor[FL_SLOT_HI]==0x42;
        }
        bad+=check("interrupted sample imports cannot touch adjacent storage",safe);
    }
#endif
    return !!bad;
}

#endif /* BACKUP_TEST_NO_MAIN */
