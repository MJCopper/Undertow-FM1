/* SPDX-License-Identifier: GPL-3.0-only */
/* Raw FMINI output corpus, independent of master/limiter precision changes. */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <assert.h>
/* Exercise both directions of live edits, including the smoothing tails.
 * The reference hash comes from the full ladder before specialization. */
static uint64_t live_edits(void)
{
    track_t *t = &trk[0];
    uint64_t hash = 1469598103934665603ull;
    static const unsigned notes[] = {36, 52, 67};
    static const unsigned slots[] = {4, 92, 32, 0};
    for (unsigned j = 0; j < NELEM(slots); j++) {
        host_preset(t, ENGI_FMINI, 0);
        t->p[P_E7] = (int)slots[j] - 64;
        t->p[P_E1] = t->p[P_E2] = 0;
        t->p[P_VOICE] = V_POLY;
        fmini_sm_ok[0] = 0;
        for (unsigned b = 0; b < 5200; b++) {
            if (!b || b == 4500)
                for (unsigned k = 0; k < NELEM(notes); k++)
                    trk_note_on(t, notes[k], 50 + k * 35);
            if (b == 64 || b == 4620) t->p[P_E1] = 76;
            if (b == 120) t->p[P_E2] = 100;
            if (b == 240) t->p[P_E1] = t->p[P_E2] = 0;
            if (b == 4560) t->p[P_E7] = (int)slots[(j + 1) % NELEM(slots)] - 64;
            if (b == 4750) trk_all_off(t);
            int32_t pcm[CTL];
            track_render(t, pcm, CTL);
            for (unsigned i = 0; i < CTL; i++)
                hash = (hash ^ (uint32_t)pcm[i]) * 1099511628211ull;
        }
    }
    return hash;
}

int main(void)
{
    uint64_t hash=1469598103934665603ull;
    host_tracks_init();
    for (int x=0; x<=131072; x++) {
        unsigned i = x >= 65536 ? 256 : x >> 8;
        int y = TANH_SEGMENT[i] & 65535u;
        if (i < 256) y += (((int)(TANH_SEGMENT[i+1] & 65535u) - y) * (x & 255)) >> 8;
        assert(softclip(x) == y && softclip(-x) == -y);
    }
    /* Baseline includes all fields consumed by the engine across its 192 selectable records. */
    for (uint32_t slot=0;slot<FMINI_NSLOT;slot++) {
        for (uint32_t i=0;i<6;i++) {
            uint8_t v=FMINI_FACTORY[slot][i%3];
            hash^=i<3 ? v&7u : v>>3;hash*=1099511628211ull;
        }
        for (uint32_t i=3;i<FG_SIZE;i++) {
            hash^=FMINI_FACTORY[slot][i];hash*=1099511628211ull;
        }
    }
    assert(FG_SIZE==13 && sizeof FMINI_FACTORY==2496);
    assert(hash==0x71f1f2b1983a4e7cull);
    for (int32_t slot=-1;slot<=(int32_t)FMINI_NSLOT;slot++) {
        trk[0].p[P_E7]=(int16_t)(slot-64);
        assert(fmini_g(&trk[0])==FMINI_FACTORY[slot<0 ? 0 : slot>=(int32_t)FMINI_NSLOT ? FMINI_NSLOT-1 : (uint32_t)slot]);
    }
    hash=1469598103934665603ull;
    for(uint32_t slot=0;slot<FMINI_NSLOT;slot++) {
        uint32_t k=slot%NTRK;track_t *t=&trk[k];
        host_preset(t,ENGI_FMINI,0);t->p[P_E7]=(int16_t)slot-64;
        memset(t->v,0,sizeof t->v);voice_t *v=&t->v[0];
        v->active=v->gate=1;v->pitch_cur=v->pitch16=(36+slot%48)*16;
        fmini_note_on(t,v);fmini_sm_ok[k]=0;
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
    assert(live_edits() == 0x4612932f1fe774ccull);
    return 0;
}
