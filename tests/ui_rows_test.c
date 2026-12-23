/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <assert.h>

/* Optional output directory for the exact RGB565 frames used for manual review. */
static void capture(const char *dir, unsigned id)
{
    if (!dir) return;
    char path[256];
    snprintf(path,sizeof path,"%s/%02u.rgb565",dir,id);
    FILE *f = fopen(path,"wb");
    assert(f && fwrite(host_screen,sizeof host_screen,1,f)==1);
    fclose(f);
}
int main(int argc,char **argv)
{
    const char *dir = argc>1 ? argv[1] : NULL;
    unsigned visits = 0;
    for (unsigned e=0;e<NENG_SHOWN;e++) {
        ui_power_on();
        set_engine_of(TSEL,eng_vis(e));
        TSEL->engine = TSEL->eng_req;
        for (unsigned i=0;i<NPAGES;i++) {
            if (!page_visible(i)) continue;
            ui.home=0; ui.page=i; page_entered();
            if (page_step(1)) { assert(page_step(-1)); assert(ui.page==i); }
            if (page_step(-1)) { assert(page_step(1)); assert(ui.page==i); }
            if (!page_editor(cur_page())) continue;
            visits++;
            for (unsigned k=0;k<4;k++) {
                int16_t *v;
                const param_desc_t *d = page_desc(cur_page(),k,&v);
                int16_t tr[P_COUNT], gl[G_COUNT];
                memcpy(tr,TSEL->p,sizeof tr);
                memcpy(gl,song.g,sizeof gl);
                ui.ml.on = 1;
                ui.ml.pick = 0;
                if (d) {
                    unsigned id = (unsigned)(v - (cur_page()->scope == SC_GLOBAL ? song.g : TSEL->p));
                    assert(v==(cur_page()->scope==SC_GLOBAL ? song.g : TSEL->p)+id);
                    for (int j=0;j<3;j++) {
                        *v = d->min+(d->max-d->min)*j/2;
                        ui_prefs = j==2 ? PREF_LARGE : 0;
                        ui_hints_off = j==1;
                        ui.force=1; ui_draw();
                        if (synth_editor_open()) assert(graph_y() == Y_LABEL + SYNTH_EDIT_ROWS * CARD_H && !graph_h());
                        else assert(graph_y()+graph_h()==foot_y()-4);
                        edit_param(k,j==2?-1:1);
                        assert(*v>=d->min && *v<=d->max);
                    }
                    if (d->min < d->max && cur_page()->scope != SC_GLOBAL) {
                        assert(ui.ml.pick && ui.ml.id == id && ui.ml.trk == song.sel);
                        if (motion_param(id)) {
                            song.playing = song.rec = 1;
                            memset(&motion,0,sizeof motion);
                            edit_param(k,-1);
                            assert(motion.count==1 && MOTION_ID(&motion.event[0])==id);
                            memset(&motion,0,sizeof motion);
                            song.playing = song.rec = 0;
                        }
                    } else assert(!ui.ml.pick);
                    *v = (cur_page()->scope==SC_GLOBAL ? gl : tr)[id];
                } else {
                    edit_param(k,1);
                    assert(!ui.ml.pick);
                }
                ui.ml.on = 0;
                assert(!memcmp(tr,TSEL->p,sizeof tr) && !memcmp(gl,song.g,sizeof gl));
            }
        }
    }
    ui_power_on();
    for (unsigned i=0;i<NPAGES;i++) {
        if (!page_editor(&PAGES[i]) || !page_visible(i)) continue;
        ui.home=0; ui.page=i; page_entered(); frame();
        capture(dir,i);
        printf("%02u %s\n",i,cur_page()->title);
    }
    ui_power_on();
    set_engine_of(TSEL, ENGI_SYNTH);
    TSEL->engine = TSEL->eng_req;
    ui_prefs &= ~PREF_BPM_LOCK;
    static const uint8_t synth_first_param[] = {
        P_E0, P_E4, P_SYSUB, P_SYACC, P_SYMBRT, P_SYPME, P_SYF2
    };
    open_family(FAM_EDIT);
    int bpm = song.g[G_BPM];
    for (unsigned row = 0; row < NELEM(synth_first_param); row++) {
        assert(cur_page()->id[0] == synth_first_param[row]);
        assert(synth_editor_open() && !graph_h());
        frame();
        assert(host_screen[(Y_LABEL + row * CARD_H + 20) * 240 + CARD_X(0)] == swap16(T_TEXT));
        assert(host_screen[(graph_y() + 4) * 240 + 120] == swap16(T_BG));
        turn(EN_SELECT, 1);
    }
    assert(cur_page()->editor == ED_VOICE && song.g[G_BPM] == bpm);
    turn(EN_SELECT, -1);
    assert(cur_page()->id[0] == P_SYF2);
    capture(dir, 93);
    open_family(FAM_EDIT);
    assert(cur_page()->editor == ED_VOICE);
    open_family(FAM_EDIT);
    assert(cur_page()->id[0] == P_SYF2);
    set_engine_of(TSEL, ENGI_FM6);
    ui.home = 1;
    open_family(FAM_EDIT);
    assert(!synth_editor_open() && !page_editor(cur_page()));
    open_family(FAM_EDIT);
    assert(cur_page()->graph == GR_FMOP || cur_page()->id[0] == P_E4);

    go_page(GR_FMENV);
    fm_env_row = 0;
    frame();
    unsigned rate = 5u * FP_OP + FP_R1;
    uint8_t old = fm6_patch[song.sel][rate];
    turn(EN_K1, old < 99u ? 1 : -1);
    assert(fm6_patch[song.sel][rate] != old);
    turn(EN_SELECT, 7);
    assert(fm_env_row == 7u);
    unsigned output = FP_OL; /* Last operator is stored first in the patch. */
    old = fm6_patch[song.sel][output];
    turn(EN_K2, old < 99u ? 1 : -1);
    assert(fm6_patch[song.sel][output] != old);
    turn(EN_SELECT, 1);
    assert(cur_page()->graph != GR_FMENV);
    turn(EN_SELECT, -1);
    assert(cur_page()->graph == GR_FMENV && fm_env_row == 7u);

    set_engine_of(TSEL, ENGI_DRUM);
    TSEL->engine = TSEL->eng_req;
    go_page(GR_LANES);
    frame();
    turn(EN_K1, 2);
    unsigned lane = page_lane();
    turn(EN_SELECT, 1);
    assert(cur_page()->graph == GR_LMIX && page_lane() == lane);
    int16_t pan = TSEL->p[P_LPAN0 + lane];
    turn(EN_K3, pan < 63 ? 1 : -1);
    assert(TSEL->p[P_LPAN0 + lane] != pan);
    turn(EN_SELECT, -1);
    assert(cur_page()->graph == GR_LANES && page_lane() == lane);

    go_page(GR_TFLT); turn(EN_SELECT,1);
    unsigned filter=ui.page;
    press(B_HOME); press(B_FX);
    assert(ui.page==filter);
    turn(EN_PRESET,1); assert(pb.open);
    turn(EN_K2,1); assert(pb.filter && pb.paused && pb.count[PC_ALL]);
    capture(dir,90);
    press(B_OCTDN); assert(ui.page==filter && !pb.open);
    go_page(GR_SLOTS); frame();
    int slot = song.g[G_SLOT];
    btn_down(B_HOME); turn(EN_PRESET,1); btn_up(B_HOME);
    assert(pb.open && pb.paused && song.g[G_SLOT]==slot);
    press(B_OCTDN); assert(!pb.open && !ui.menu && cur_page()->graph==GR_SLOTS);
    go_page(GR_ARPSEQ);frame();capture(dir,91);
    hold(B_HOME);ui.menu_sel=MI_TCH1;press(B_OCTUP);assert(ui.menu==4);
    turn(EN_PRESET,5); assert(ui.menu_sel==MI_TCH6);
    capture(dir,92);
    press(B_OCTDN);assert(ui.menu==1 && ui.menu_sel==MI_TCH1);
    printf("%u engine/editor combinations passed\n",visits);
    return 0;
}
