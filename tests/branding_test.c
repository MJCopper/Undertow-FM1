/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
int main(int argc, char **argv)
{
    unsigned bad=0, colours[8]={0};
    const uint8_t *p=UNDERTOW_SHAPE;
    while(p<UNDERTOW_SHAPE+sizeof UNDERTOW_SHAPE){
        unsigned n=*p++,col=*p++;
        bad+=n<3||col>=8||p+2*n>UNDERTOW_SHAPE+sizeof UNDERTOW_SHAPE;
        for(unsigned i=0;i<n;i++)bad+=p[2*i]>=UNDERTOW_W||p[2*i+1]>=UNDERTOW_H;
        for(unsigned y=0;y<UNDERTOW_H;y++){
            unsigned edges=0;
            for(unsigned i=0,j=n-1;i<n;j=i++)edges+=(p[2*i+1]>y)!=(p[2*j+1]>y);
            bad+=(edges>32)||(edges&1);
        }
        p+=n*2;
    }
    bad+=p!=UNDERTOW_SHAPE+sizeof UNDERTOW_SHAPE;
    ui_power_on(); draw_splash();
    for(unsigned py=0;py<240;py++)for(unsigned px=0;px<240;px++){
        unsigned raw=host_screen[py*240+px],c=((raw>>8)|(raw<<8))&65535,found=0;
        for(unsigned k=0;k<8;k++)if(c==UNDERTOW_COL[k]){colours[k]++;found=1;}
        bad+=!found;
        if(px<12||px>=228||py<60||py>=180)bad+=raw!=0;
    }
    for(unsigned k=0;k<8;k++)bad+=colours[k]<20;
    if(argc>1){FILE*f=fopen(argv[1],"wb");if(!f)return 1;
        fprintf(f,"P6\n240 240\n255\n");
        for(unsigned i=0;i<240*240;i++){
            unsigned raw=host_screen[i],c=((raw>>8)|(raw<<8))&65535;
            unsigned char rgb[3]={(c>>11)*255/31,((c>>5)&63)*255/63,(c&31)*255/31};
            fwrite(rgb,1,3,f);
        }fclose(f);
    }
    printf("Undertow boot logo: %s\n",bad?"FAILED":"passed");return !!bad;
}
