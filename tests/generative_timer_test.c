/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void timer_picture(const char*path){
 FILE*f=fopen(path,"wb");if(!f)return;fprintf(f,"P6\n240 240\n255\n");
 for(unsigned i=0;i<240*240;i++){unsigned c=host_screen[i];c=((c>>8)|(c<<8))&65535;unsigned char p[3]={(c>>11)*255/31,((c>>5)&63)*255/63,(c&31)*255/31};fwrite(p,1,3,f);}fclose(f);
}
int main(int argc,char**argv){
 int bad=0;gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();fm1_ms=10000;
 bad+=check("TIMER: fresh READY starts at zero and remains frozen",gen_elapsed_ms(&gn)==0);
 gen_key(GN_WHITE[0]);fm1_ms=11456;bad+=check("TIMER: INTRO begins timing at the key press before transport startup",gn.armed&&gen_elapsed_ms(&gn)==1456);
 events_block(CTL);bad+=check("TIMER: transport startup does not restart the elapsed clock",gn.running&&gen_elapsed_ms(&gn)==1456);
 fm1_ms=78000;uint32_t stamp=gn.time_ms;gen_request(GN_INTRO);gen_bar();gen_request(GN_BUILD);gen_bar();
 bad+=check("TIMER: queued INTRO and other cues keep a continuous performance clock",gn.time_ms==stamp&&gen_elapsed_ms(&gn)==68000);
 play_press();events_block(CTL);fm1_ms=100000;uint32_t frozen=gn.time_ms;seq_stop();gen_clear_effects();
 bad+=check("TIMER: STOP freezes the duration; repeated STOP and Clear do not reset it",!gn.running&&!gn.armed&&frozen==68000&&gen_elapsed_ms(&gn)==68000);
 fm1_ms=123456;gen_key(GN_WHITE[0]);bad+=check("TIMER: the next INTRO from READY resets to zero",gn.armed&&gen_elapsed_ms(&gn)==0);
 fm1_ms=124456;gn.dirty=0;ui.force=0;gn_ui.draw_at=0;unsigned rows=host_blit_rows;gen_draw();
 bad+=check("TIMER: an armed external-clock/count-in wait still redraws its live timer",host_blit_rows>rows&&gen_elapsed_ms(&gn)==1000);
 seq_stop();gen_draw();rows=host_blit_rows;fm1_ms+=1000;gen_draw();
 bad+=check("TIMER: a stopped frozen timer keeps the screen idle",host_blit_rows==rows&&gen_elapsed_ms(&gn)==1000);
 fm1_ms=200000;gen_key(GN_WHITE[0]);events_block(CTL);gen_request(GN_OUTRO);gen_bar();fm1_ms=205000;
 int tail=gen_elapsed_ms(&gn)==5000;for(unsigned i=0;i<gn.span;i++)gen_bar();fm1_ms=207500;tail&=gn.cue==GN_TAIL&&gen_elapsed_ms(&gn)==7500;
 gn.finish=1;gen_clock(0);fm1_ms=300000;
 bad+=check("TIMER: OUTRO tail remains timed and completed OUTRO freezes its final duration",tail&&gn.cue==GN_READY&&gen_elapsed_ms(&gn)==7500);
 fm1_ms=UINT32_MAX-400u;gen_key(GN_WHITE[0]);fm1_ms=700;bad+=check("TIMER: unsigned subtraction handles the millisecond-clock wrap",gen_elapsed_ms(&gn)==1101);
 seq_stop();fm1_ms=9000;bad+=check("TIMER: wrapped sessions also freeze their correct duration",gen_elapsed_ms(&gn)==1101);
 const uint32_t ms[]={0,999,1000,59999,60000,3599999,3600000,7199999,59999000};
 const char*expected[]={"0:00","0:00","0:01","0:59","1:00","59:59","60:00","119:59","999:59"};int format=1,fit=1;char b[40];
 for(unsigned i=0;i<NELEM(ms);i++){gen_time_text(b,ms[i]);format&=str_eq(b,expected[i]);fit&=235-text_w(&AF_S,b)>=158+text_w(&AF_S,"LEFT 16")+3;}
 bad+=check("TIMER: M:SS formatting keeps seconds padded and continues beyond an hour",format);
 bad+=check("TIMER: timer and cue LEFT fit side by side through 999 minutes",fit);
 gen_exit();gen_enter();gn.running=1;gn.cue=GN_INTRO;gn.span=gn.active_span=16;gn.start=0;gn.bar=4;gn.step=64;gn.time_ms=1000;fm1_ms=7426000;
 gen_screen_t s;gen_snapshot(&s);bad+=check("TIMER: atomic display snapshot contains elapsed time without changing the start tick",s.g.time_ms==7425000&&gn.time_ms==1000);
 ui.force=1;gen_draw();if(argc>1)timer_picture(argv[1]);
 gen_exit();gen_enter();bad+=check("TIMER: a new performance session starts fresh",gen_elapsed_ms(&gn)==0);
 const char*urls[]={"https://github.com/LIkst4/skiff-atlatl","https://github.com/hugelton/Felucca","https://github.com/hugelton","https://github.com/tgies/klattsch","https://github.com/electro-smith/DaisySP","https://github.com/asb2m10/dexed","https://github.com/juanjiant-bit/JIANT","https://github.com/pichenettes/eurorack","https://github.com/curist/fm1-clk320-probe","https://github.com/jpt/barlow","https://github.com/sgossner/VSCO-2-CE","https://github.com/sgossner/VCSL","https://github.com/multimodal-art-projection/YuE","https://doi.org/10.1121/1.383940","https://doi.org/10.1121/1.411872"};
 unsigned link=0;int credits=1;char url[64];for(unsigned i=0;i<NELEM(MENU_CREDITS);i++)if(MENU_CREDITS[i].kind>=MC_URL){credits&=link<NELEM(urls)&&str_eq(menu_credit_text(&MENU_CREDITS[i],url),urls[link]+8);link++;}
 bad+=check("TIMER: compact credit storage preserves every displayed URL",credits&&link==NELEM(urls));
 gen_exit();printf("Generative performance timer: %s\n",bad?"FAILED":"passed");return !!bad;
}
