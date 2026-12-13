/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static void percent_picture(const char*dir,const char*name){
 char path[256];snprintf(path,sizeof path,"%s/%s.ppm",dir,name);FILE*f=fopen(path,"wb");if(!f)return;
 fprintf(f,"P6\n240 240\n255\n");for(unsigned i=0;i<240*240;i++){unsigned raw=host_screen[i],c=((raw>>8)|(raw<<8))&65535;unsigned char rgb[3]={(c>>11)*255/31,((c>>5)&63)*255/63,(c&31)*255/31};fwrite(rgb,1,3,f);}fclose(f);
}
int main(int argc,char**argv){
 int bad=0,units=1,values=1,fit=1;gen_exit();memset(&gn_ui,0,sizeof gn_ui);ui_power_on();gen_enter();gen_request(GN_INTRO);seq_start();gen_restore();
 char label[24];
 for(unsigned p=0;p<4;p++)for(unsigned c=0;c<4;c++){
  gn.page=p;gen_label(label,c,&gn);
  units&=(strchr(label,'%')!=0)==(GN_MAX[p][c]==100);
  fit&=text_w(&AF_S,label)<=110&&str_len(GN_LABEL[p][c])+3<=sizeof label;
 }
 bad+=check("PERCENT: every percentage label has units, octave/gate/step controls do not",units);
 bad+=check("PERCENT: all updated labels fit their existing knob columns",fit);
 int answer=1;gn.page=GN_MELODY;
 for(unsigned k=0;k<NTRK;k++){
  gen_t snapshot=gn;snapshot.lead[1]=(uint8_t)k;char expected[]="T1 ANSWER %";expected[1]=(char)('1'+k);
  gen_label(label,3,&snapshot);answer&=str_eq(label,expected)&&text_w(&AF_S,label)<=110;
 }
 bad+=check("PERCENT: Answer names every assigned Lead B track from the display snapshot and fits",answer);
 static const int raw[]={0,1,3,4,5,10,20,30,31,32,33,50,100};
 static const char*const expected[]={"0.0","0.0","0.0","0.1","0.2","1.0","4.0","9.0","9.6","10","10","25","100"};
 char text[24];fmt_fix(text,0,1);int leading=str_eq(text,"0.0");fmt_fix(text,-1,1);leading&=str_eq(text,"-0.1");fmt_fix(text,1,2);leading&=str_eq(text,"0.01");fmt_fix(text,123,2);leading&=str_eq(text,"1.23");
 bad+=check("PERCENT: fixed-point formatting keeps a leading zero and signed precision",leading);
 int fixed=1;char reference[32];const int scale[]={1,10,100,1000};
 for(unsigned d=0;d<4;d++)for(int v=-32768;v<=32767;v+=97){fmt_fix(text,v,d);snprintf(reference,sizeof reference,"%.*f",d,(double)v/scale[d]);fixed&=str_eq(text,reference);}
 bad+=check("PERCENT: shared formatter matches standard fixed point across signed values and precisions",fixed);
 const unsigned cuekeys[]={0,0,1,4,16,64,0,0,64,0};int keys=1;for(unsigned c=0;c<10;c++)keys&=gen_cue_key(c)==cuekeys[c];
 bad+=check("PERCENT: cue-key mapping preserves every cue and invalid state",keys&&!gen_cue_key(UINT32_MAX));
 gn.page=GN_RHYTHM;
 for(unsigned i=0;i<sizeof raw/sizeof *raw;i++){gn.value[0][2]=raw[i];int bar=gen_value(text,2,&gn);values&=str_eq(text,expected[i])&&bar==raw[i]*raw[i]/100&&text_w(&AF_M,text)<=35;}
 bad+=check("PERCENT: scaled repeat has one decimal through 10%, whole above, and unchanged bar scale",values);
 track_t*t=&trk[0];t->p[P_SLEN]=16;t->step[0]=(step_t){.time=ST_NOTE,.n=1,.note={60},.vel=80};
 unsigned low=0,whole=0,none=0,full=0;
 for(unsigned i=0;i<20000;i++){
  gn.pass[0]=i*4+1;
  gn.value[0][2]=4;low+=step_ratchet(gen_event(t,0))>1;
  gn.value[0][2]=10;whole+=step_ratchet(gen_event(t,0))>1;
  gn.value[0][2]=0;none+=step_ratchet(gen_event(t,0))>1;
  gn.value[0][2]=100;full+=step_ratchet(gen_event(t,0))>1;
 }
 bad+=check("PERCENT: 0.1% repeats actually occur; 1%, zero and full probability remain calibrated",low>=5&&low<=80&&whole>100&&whole<350&&!none&&full==20000);
 printf("Repeat event counts in 20000 trials: 0.1%%=%u, 1%%=%u\n",low,whole);
 if(argc>1){
  gn.page=GN_RHYTHM;gn.value[0][0]=35;for(unsigned k=0;k<NTRK;k++){gn.gain[k]=32768;trk[k].p[P_SLEN]=16;for(unsigned j=0;j<16;j++){trk[k].step[j]=(step_t){.time=j%4?ST_REST:ST_NOTE,.n=1,.note={60+k*3},.vel=90};seq_fire(&trk[k],j,div_samples(2),0);}}
  const int preview[]={4,31,50};const char*name[]={"repeat-low","repeat-near-ten","repeat-high"};
  for(unsigned i=0;i<3;i++){gn.value[0][2]=preview[i];ui.force=1;gen_draw();percent_picture(argv[1],name[i]);}
 }
 gen_exit();printf("Generative percentage readouts: %s\n",bad?"FAILED":"passed");return !!bad;
}
