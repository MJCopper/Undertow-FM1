/* SPDX-License-Identifier: GPL-3.0-only */
/* Raw FMINI output corpus, independent of master/limiter precision changes. */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <assert.h>
int main(void)
{
    uint64_t hash=1469598103934665603ull;
    host_tracks_init();
    for(uint32_t slot=0;slot<FMINI_NSLOT;slot++) {
        uint32_t k=slot%NTRK;track_t *t=&trk[k];
        host_preset(t,ENGI_FMINI,0);t->p[P_E7]=(int16_t)slot-64;
        memset(t->v,0,sizeof t->v);voice_t *v=&t->v[0];
        v->active=v->gate=1;v->pitch_cur=v->pitch16=(36+slot%48)*16;
        fmini_note_on(t,v);fmini_sm_ok&=(uint8_t)~(1u<<k);
        vmod_t m={0};m.amp0=m.amp1=24000;m.pitch16=v->pitch16;m.inc=pitch_inc(m.pitch16);
        for(uint32_t b=0;b<96;b++) {
            int32_t out[CTL]={0};
            if(!(b%17)){t->p[P_E0]=(slot+b*3)%128;t->p[P_E1]=(slot*5+b)%128;t->p[P_E2]=(slot+b*7)%128;}
            m.cutoff=((int32_t)(b%19)-9)*200;m.fine=(int32_t)(b%7)-3;
            if(b==70)v->gate=0;
            fmini_block(t);fmini_render(t,v,out,CTL,&m);
            for(uint32_t i=0;i<CTL;i++)for(uint32_t j=0;j<4;j++) {
                hash^=(uint32_t)out[i]>>(j*8)&255u;hash*=1099511628211ull;
            }
        }
    }
    printf("FMINI raw cache corpus: %016llx\n",(unsigned long long)hash);
    assert(hash==0xb96b408b7c38694dull); /* captured before coefficient caching */
    return 0;
}
