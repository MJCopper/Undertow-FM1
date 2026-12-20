/* SPDX-License-Identifier: GPL-3.0-only */
/* Exact scheduler choices and interrupted-job recovery, without timing hardware. */
#include <stdint.h>
static int worker_on, fault_mode, runs;
static int worker_run(void (*fn)(uint32_t), uint32_t arg);
static int worker_wait(void) { worker_on = 0; return -1; } /* worker is held first */
#define UNDERTOW_CPU2 1
#define C1_ON() worker_on
#define C1_RUN(fn,arg) worker_run(fn,arg)
#define C1_WAIT() worker_wait()
#define C1_SPLIT() 3u
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <assert.h>

static int worker_run(void (*fn)(uint32_t), uint32_t arg)
{
    runs++;
    if (fault_mode == 1) return 1; /* accepted, never started */
    if (fault_mode == 2) {
        MIX_PART(&trk[0], CTL, &mx[1]); /* first track completed */
        mod_begin(&trk[1]);            /* second track interrupted during render */
        trk[1].p[P_E0] = trk[1].pe_old[0]; /* engine-switch fade in progress */
        trk[1].v[0].ph[0] = 12345;
        memset(eng_part(&trk[1]), 17, eng_size(&trk[1]));
        memset(&ins[1], 17, sizeof ins[1]);
        for (uint32_t i=0;i<CTL;i++) mx[1].l[i]=mx[1].r[i]=mx[1].v[i]=1000000;
        return 1;
    }
    fn(arg); return 1; /* completed, but completion acknowledgement lost */
}
static uint32_t reference_split(void)
{
    uint32_t all=0,best=0;
    for(uint32_t k=0;k<NPART;k++)all+=part_cost[k];
    uint32_t lo=all;
    for(uint32_t m=1;m<(1u<<NPART);m++) {
        uint32_t a=0;
        for(uint32_t k=0;k<NPART;k++)if(m>>k&1)a+=part_cost[k];
        uint32_t primary=all-a+C1_PRIMARY_BIAS;
        uint32_t cost=(a>primary?a:primary)+C1_HAND;
        if(cost<lo){lo=cost;best=m;}
    }
    return best;
}
static uint32_t split_score(uint32_t mask)
{
    uint32_t worker = 0, primary = C1_PRIMARY_BIAS;
    for (uint32_t k = 0; k < NPART; k++) {
        if (mask >> k & 1u)
            worker += part_cost[k];
        else
            primary += part_cost[k];
    }
    return mask ? (worker > primary ? worker : primary) + C1_HAND : primary - C1_PRIMARY_BIAS;
}

int main(void)
{
    uint32_t rng=7, previous=0, retained=0;
    for(uint32_t i=0;i<10000;i++) {
        for(uint32_t k=0;k<NPART;k++) {
            rng=rng*1664525u+1013904223u;
            part_cost[k]=(uint16_t)(i<64 ? (i>>k&1)*100 : rng%6001);
        }
        uint32_t expected=reference_split();
        uint32_t worker=0;
        for (uint32_t k=0;k<NPART;k++)
            if (previous >> k & 1u) worker+=part_cost[k];
        if (worker && expected && previous != expected && split_score(previous) <= split_score(expected)+16u) {
            expected=previous;
            retained++;
        }
        assert(mix_split()==expected);
        assert(mix_split()==expected);
        previous=expected;
    }
    assert(retained);
    puts("dualcore: exhaustive split choices with bounded handoff hysteresis");
    for(fault_mode=0;fault_mode<3;fault_mode++) {
        pid_t child=fork();assert(child>=0);
        if(child){int status;waitpid(child,&status,0);assert(WIFEXITED(status)&&WEXITSTATUS(status)==0);continue;}
        host_tracks_init();song.playing=0;
        for(uint32_t k=0;k<NPART;k++) {
            trk_all_off(&trk[k]);memset(trk[k].v,0,sizeof trk[k].v);
            trk[k].p[P_CHOR]=trk[k].p[P_DLY]=trk[k].p[P_REV]=0;
        }
        for(uint32_t k=0;k<2;k++) {
            trk[k].p[P_M1SRC]=MS_MODW;trk[k].p[P_M1DST]=MD_PAN;trk[k].p[P_M1AMT]=64;
            trk[k].mw=127;trk[k].p[P_PAN]=-12;
            trk_note_on(&trk[k],60+4*k,100);
        }
        int16_t params[2][P_COUNT];memcpy(params[0],trk[0].p,sizeof params[0]);memcpy(params[1],trk[1].p,sizeof params[1]);
        int32_t output[CTL*2];worker_on=1;int before=runs;
        mix_block(output,CTL);
        assert(runs==before+1&&!worker_on);
        for(uint32_t k=0;k<2;k++) {
            assert(!memcmp(params[k],trk[k].p,sizeof params[k]));
            for(uint32_t v=0;v<NVOICE;v++)assert(!trk[k].v[v].active);
            assert(!MOD(&trk[k]).on&&!trk[k].tail&&!trk[k].ins_run);
        }
        for(uint32_t i=0;i<CTL*2;i++)assert(output[i]==0);
        trk_note_on(&trk[0],60,100);mix_block(output,CTL);
        assert(runs==before+1); /* next block stays on one core */
        _exit(0);
    }
    puts("dualcore: unstarted, partial and completed failed jobs are discarded without replay; settings and next notes survive");
    return 0;
}
