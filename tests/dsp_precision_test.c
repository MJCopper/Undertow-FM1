/* SPDX-License-Identifier: GPL-3.0-only */
/* Precision and spectral checks independent of subjective preset loudness. */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <assert.h>
static int32_t wave_sample(uint32_t phase, uint32_t inc)
{
    int32_t blend;uint32_t band=sy_wt_band(inc,&blend);
    return blend?sy_wt_mix(phase,2*256,band,blend):sy_wt(phase,2*256,band);
}
static double component(uint32_t harmonic)
{
    const uint32_t n=32768,k=2972;uint32_t phase=0,inc=k*(1u<<17);
    uint32_t bin=(k*harmonic)%n;double re=0,im=0;
    for(uint32_t i=0;i<n;i++,phase+=inc) {
        double angle=2*M_PI*bin*i/n,x=wave_sample(phase,inc);
        re+=x*cos(angle);im+=x*sin(angle);
    }
    return hypot(re,im);
}
int main(void)
{
    vmod_t m={0},scaled;
    for(int32_t level=0;level<127;level++) for(int32_t amp=0;amp<=32767;amp+=13) {
        m.amp0=m.amp1=amp;const vmod_t *m1=vmod_level(&m,&scaled,level);
        int32_t gain=level*level*2+(level*level>>6);
        assert(m1->amp1==(int32_t)(((int64_t)amp*gain)>>15));
    }
    m.amp0=m.amp1=15;assert(vmod_level(&m,&scaled,126)->amp1==14);
    for(int32_t master=0;master<=4096;master+=256) {
        song.master_q12=master;
        for(int32_t sample=-32768;sample<32768;sample+=997) for(uint32_t frac=0;frac<128;frac+=7) {
            int32_t out[2]={sample,sample};dac_lo[0]=dac_lo[1]=(uint8_t)frac;
            int32_t expected=(int32_t)(((int64_t)(sample*128+(int32_t)frac)*master+2048)>>12);
            usb_fixed_dac(out,1);assert(out[0]*128+dac_lo[0]==expected);
        }
    }
    dc_l=dc_r=dce_l=dce_r=0;fx_lowcut=0;lim_env=36000;
    int32_t l=2047,r=20000*128;master_out(&l,&r);
    assert(l>900&&l<1100); /* the quiet stereo side survives limiting */
    for(int32_t delta=-63;delta<=63;delta++) {
        int32_t last=1024;
        for(uint32_t i=1;i<=CTL;i++) {
            int32_t gain=ctl_lerp(1024,delta,i);
            assert(gain==1024+delta*(int32_t)i/(int32_t)CTL);
            assert(delta>=0?gain>=last:gain<=last);last=gain;
        }
        assert(last==1024+delta);
    }
    double fundamental=component(1);
    for(uint32_t h=6;h<=8;h++) {
        double db=20*log10(component(h)/fundamental);
        printf("WAVE ~4 kHz folded harmonic %u: %.1f dBc\n",h,db);
        assert(db < -70);
    }
    for(uint32_t band=0;band<SYN_WL-1;band++) {
        uint32_t edge=SY_WT_TOP>>(5-band);
        for(uint32_t w=0;w<SYN_WN;w++)for(uint32_t p=0;p<128;p++) {
            int32_t blend;uint32_t b=sy_wt_band(edge-1,&blend);
            int32_t before=blend?sy_wt_mix(p<<25,w*256,b,blend):sy_wt(p<<25,w*256,b);
            b=sy_wt_band(edge,&blend);int32_t after=sy_wt(p<<25,w*256,b);
            assert(abs(after-before)<=2);
        }
    }
    puts("DSP precision: quiet gains, USB unity/fractions, limiter stereo, exact ramps and WAVE spectra passed");
    return 0;
}
