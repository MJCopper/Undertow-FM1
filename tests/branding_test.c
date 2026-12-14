/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
int main(int argc, char **argv)
{
    unsigned bad=0, colours[16]={0}, pixels=0;
    const uint8_t *p=UNDERTOW_RUN;
    while(p<UNDERTOW_RUN+sizeof UNDERTOW_RUN){
        unsigned run=*p++,count=(run>>4)+1;
        if(count==16){if(p==UNDERTOW_RUN+sizeof UNDERTOW_RUN)return 1;count+=*p++;}
        pixels+=count;
    }
    bad+=pixels!=UNDERTOW_W*UNDERTOW_H;
    bad+=UNDERTOW_W*UNDERTOW_H>CV_MAX;
    ui_power_on(); draw_splash();
    for(unsigned py=0;py<240;py++)for(unsigned px=0;px<240;px++){
        unsigned raw=host_screen[py*240+px],c=((raw>>8)|(raw<<8))&65535,found=0;
        for(unsigned k=0;k<16;k++)if(c==UNDERTOW_COL[k]){colours[k]++;found=1;}
        bad+=!found;
        if(py<51||py>=189)bad+=raw!=0;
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
