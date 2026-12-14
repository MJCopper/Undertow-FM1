/* SPDX-License-Identifier: GPL-3.0-only */
/* Decode the actual string-descriptor replies used by the USB host. */
#define main usb_descriptor_fixture_main
#include "usb_desc_test.c"
#undef main
static int string_is(unsigned index,const char *name)
{
    const uint8_t *p=0;uint16_t n=0;unsigned chars=(unsigned)strlen(name);
    if(!get_desc(0x0300u+index,&p,&n)||n!=2u+2u*chars||p[0]!=n||p[1]!=3)return 0;
    for(unsigned i=0;i<chars;i++)if(p[2u+2u*i]!=(uint8_t)name[i]||p[3u+2u*i])return 0;
    return 1;
}
int main(void)
{
    check("Original USB manufacturer descriptor",string_is(1,"H\374gelton Instruments"));
#ifdef UNDERTOW_LOADER
    check("USB update-loader product descriptor: Felucca Update",string_is(2,"Felucca Update"));
#else
    check("USB audio/MIDI product descriptor: Felucca",string_is(2,"Felucca"));
#endif
    return !!fails;
}
