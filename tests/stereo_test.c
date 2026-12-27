/* SPDX-License-Identifier: GPL-3.0-only */
/* Production USB format, stereo sample fidelity under six-track mixing and ring boundaries. */
#define UNDERTOW_UAC 1
#define UNDERTOW_CDC 0
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <assert.h>
int main(void)
{
    assert(lvl_mul(INT32_MAX, 16384, lvl_limit(16384), 2u * lvl_limit(16384)) == 524287);
    assert(lvl_mul(INT32_MIN, 16384, lvl_limit(16384), 2u * lvl_limit(16384)) == -524287);
    assert(lvl_mul(-12345, 3072, lvl_limit(3072), 2u * lvl_limit(3072)) == -9259);
    assert(!lvl_mul(INT32_MIN, 0, lvl_limit(0), UINT32_MAX));
    assert(pan_q6(1048574, 64) == 1048574);
    assert(pan_q6(-1048574, 64) == -1048574);
    assert(pan_q6(1048574, 32) == 524287);
    const uint8_t *cfg=CFG_DESC_PLAIN;
    unsigned terminal=0,format=0,endpoint=0;
    for(unsigned i=0;i<sizeof CFG_DESC_PLAIN;i+=cfg[i]) {
        assert(cfg[i] && i+cfg[i]<=sizeof CFG_DESC_PLAIN);
        const uint8_t *d=cfg+i;
        if(d[1]==0x24 && d[2]==2 && d[0]==12) terminal=d[7]==2 && d[8]==3;
        if(d[1]==0x24 && d[2]==2 && d[0]==11)
            format=d[4]==2 && d[5]==2 && d[6]==16 && d[7]==1 && (d[8]|d[9]<<8|d[10]<<16)==44100;
        if(d[1]==5 && d[2]==0x84) endpoint=(d[4]|d[5]<<8)==184;
    }
    assert(terminal && format && endpoint && sizeof ua_ring==8192);
    puts("stereo: two channels, L/R placement, 16-bit 44.1 kHz, 184-byte maximum packet");

    host_tracks_init();
    static const uint8_t engines[NTRK]={ENGI_FMINI,ENGI_FM6,ENGI_SYNTH,ENGI_PHYS,ENGI_SYNTH,ENGI_FM6};
    for(unsigned k=0;k<NTRK;k++) {
        host_preset(&trk[k],engines[k],0);
        trk[k].p[P_PAN]=(k&1)?24:-24;
        trk_note_on(&trk[k],48+3*k,100);
    }
    uac.feed=1;
    uint32_t nonzero=0,stereo=0;
    for(unsigned block=0;block<96;block++) {
        int32_t out[2*CTL]; mix_block(out,CTL);
        uint32_t start=ua_w; uac_tap(out,dac_lo,CTL,256);
        assert(ua_w-start==CTL);
        for(unsigned i=0;i<CTL;i++) {
            uint32_t frame=ua_ring[UA_AT(start+i)];
            int32_t l=(int16_t)frame,r=(int16_t)(frame>>16);
            assert(abs(l-uac_s16(out[2*i]))<=2 && abs(r-uac_s16(out[2*i+1]))<=2);
            nonzero|=frame;stereo|=l!=r;
        }
        ua_r=ua_w;
    }
    assert(nonzero && stereo);
    uac.feed=0;uint32_t before=ua_w;int32_t zero[2*CTL]={0};
    uac_tap(zero,dac_lo,CTL,256);assert(ua_w==before);
    puts("stereo: six-track master including effects preserved to USB dither precision; inactive reader writes nothing");

    memset(&uac,0,sizeof uac);usb.up=usb.config=uac.alt=uac.flowing=1;
    uac.last = 0x12345678u;
    uac.starved = 1;
    uac_render_start();assert(uac.go && ua_w-ua_r==UA_PRIME && !uac.last && !uac.starved);
    ua_r=ua_w=UA_N-20;uac.acc=0;uac.fill_min=UA_PRIME;
    int32_t input[88];static const uint8_t lo[88];uint32_t packet[UA_MAXF];
    for(unsigned i=0;i<44;i++) { input[2*i]=100+i;input[2*i+1]=-100-(int32_t)i; }
    uac_tap(input,lo,44,256);assert(uac_packet(packet)==44);
    for(unsigned i=0;i<44;i++) assert((int16_t)packet[i]==input[2*i] && (int16_t)(packet[i]>>16)==input[2*i+1]);
    uint32_t last=packet[43],under=uac.underruns;
    unsigned n=uac_packet(packet);assert(uac.underruns==under+1);
    for(unsigned i=0;i<n;i++) assert(packet[i]==last);
    uac_tap(input, lo, 44, 256);
    assert(uac_packet(packet) == 44);
    assert((int16_t)packet[0] == 137 && (int16_t)(packet[0] >> 16) == -138);
    assert((int16_t)packet[7] == 107 && (int16_t)(packet[7] >> 16) == -107);
    assert(!uac.starved);
    ua_w=ua_r+UA_N;before=ua_w;uac_tap(input,lo,44,256);
    assert(ua_w==before && uac.overruns==1);
    puts("stereo: priming, wrapped stereo packets, underrun hold, recovery and bounded overflow passed");
    return 0;
}
