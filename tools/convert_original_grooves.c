/* SPDX-License-Identifier: GPL-3.0-only */
/* Round-trip the originals through the current firmware and relocate whole tracks. */
#define GROOVE_SCORE_ONLY 1
#include "generate_grooves.c"
static const uint8_t order[NTRK]={2,3,0,1,4,5}; /* lead, second lead, bass, pad, percussion, drums */
static uint32_t destination(uint32_t old){for(uint32_t k=0;k<NTRK;k++)if(order[k]==old)return k;return old;}
static void relocate(project_t *out,const project_t *src){
 *out=*src;
 for(uint32_t k=0;k<NTRK;k++){
  uint32_t old=order[k];out->t[k]=src->t[old];
  memcpy(out->fm6[k],src->fm6[old],FM6_PACKED);memcpy(out->arp[k],src->arp[old],16);
  memcpy(out->ent[k],src->ent[old],sizeof out->ent[k]);memcpy(out->snd[k],src->snd[old],sizeof out->snd[k]);out->cur[k]=src->cur[old];
  const uint32_t refs[]={P_FOLLOW,P_DKSRC};for(unsigned j=0;j<2;j++){int16_t*v=&out->t[k].p[refs[j]];if(*v>0&&*v<=NTRK)*v=destination(*v-1)+1;}
 }
 out->sel=(uint8_t)destination(src->sel);
 /* Only T1..T4 move, so keep the legacy T5/T6 scene extension verbatim. */
 for(unsigned s=0;s<SCENES;s++){
  uint32_t bits=src->scene[3*s]|src->scene[3*s+1]<<8|src->scene[3*s+2]<<16,v=0;
  for(unsigned k=0;k<4;k++)v|=((bits>>(5*order[k]))&31u)<<(5*k)|((bits>>(20+order[k]))&1u)<<(20+k);
  for(unsigned j=0;j<3;j++)out->scene[3*s+j]=(uint8_t)(v>>(8*j));
 }
 if(src->dx_per_track){
  dx_lane_t kits[NTRK][DV_NLANE];
  for(unsigned k=0;k<NTRK;k++){unsigned old=order[k];const dx_lane_t*kit=src->dx_on?src->dx:DX_KIT_DEF;
   if(old&&dx_kit_ok(src->dx_other[old-1]))kit=src->dx_other[old-1];memcpy(kits[k],kit,sizeof kits[k]);}
  out->dx_on=1;memcpy(out->dx,kits[0],sizeof out->dx);memcpy(out->dx_other,kits+1,sizeof out->dx_other);
 }
 out->sum=proj_sum(out);
}
int main(int argc,char **argv){
 if(argc!=6)return 1;reset();dx_kits_reset();if(PS_ENABLED&&ps_ensure())return 2;FILE*f=fopen(argv[1],"rb");if(!f)return 2;
 uint8_t original[PROJ_STORE5],converted[PROJ_STORE5],r[BK_REC];if(fread(original,1,sizeof original,f)!=sizeof original)return 3;
 int count=fgetc(f);if(count!=6)return 4;
 for(int i=0;i<count;i++){int id=fgetc(f);if(id<0||id>=NPAT||fread(r,1,BK_REC,f)!=BK_REC||!epf_pattern_ok(r))return 5;
  /* These four scores have no recorded automation; never silently lose it. */
  if(r[7]&127u)return 6;
  if(pool_put(id,r))return 7;
 }
 fclose(f);project_t before,after;
 if(!proj_import(&before,original,sizeof original))return 8;
 if(before.song!=SONG_OFF)return 9;relocate(&after,&before);
 memset(after.name,0,sizeof after.name);memcpy(after.name,argv[5],str_len(argv[5])<12?str_len(argv[5]):12);
 for(unsigned k=0;k<NTRK;k++)after.t[k].p[P_LEVEL]=(k==3||k==4)?100:104;
 after.sum=proj_sum(&after);
 for(unsigned k=0;k<NTRK;k++){
  unsigned old=order[k];if(after.t[k].engine!=before.t[old].engine||after.t[k].preset!=before.t[old].preset||after.t[k].user!=before.t[old].user)return 10;
  if(memcmp(after.ent[k],before.ent[old],sizeof after.ent[k])||memcmp(after.fm6[k],before.fm6[old],FM6_PACKED)||memcmp(after.arp[k],before.arp[old],16))return 10;
  for(unsigned p=0;p<P_COUNT;p++)if(p!=P_FOLLOW&&p!=P_DKSRC&&p!=P_LEVEL&&after.t[k].p[p]!=before.t[old].p[p])return 11;
 }
 if(!proj_pack2((project_store_t*)converted,&after,PROJ_SKF))return 12;
 memcpy(ED_BK_RAW,converted,sizeof converted);epf.kind=0;epf.pos=epf.length=sizeof converted;epf.crc=st_crc32(converted,sizeof converted);epf.id=19;
 if(epf_validate()||epf_commit())return 13;
 f=fopen(argv[2],"w");rep_n=0;uint8_t begin[]={0};epf_handle(begin,1);if(rep_n<124||rep[1])return 14;
 fprintf(f,"{");json_bytes(f,"project",converted,sizeof converted,0);json_bytes(f,"compat",rep+2,14,1);fprintf(f,"}\n");fclose(f);uint8_t end[]={5};epf_handle(end,1);
 if(project_restore_runtime(&after))return 15;
 uint32_t longest=0;for(unsigned k=0;k<NTRK;k++){uint32_t samples=div_samples(trk[k].p[P_SDIV])*trk[k].p[P_SLEN];if(samples>longest)longest=samples;}
 transport_req=panic_req=0;seq_start();uint32_t music=(longest*3/CTL)*CTL,total=music+FS*3,frames=0,peak=0,clipped=0,alive=1;uint64_t energy=0;
 FILE*w=fopen(argv[3],"wb");if(!w)return 16;wav_hdr(w,total);
 for(uint32_t at=0;at<total;at+=CTL){bank_poll();song_poll();if(at<music)alive&=song.playing;if(at==music)seq_stop();int32_t o[CTL*2];mix_block(o,CTL);
  for(unsigned j=0;j<CTL*2;j++){unsigned a=abs(o[j]);if(a>peak)peak=a;clipped+=a>=32767;energy+=(int64_t)o[j]*o[j];}
  for(unsigned j=0;j<CTL;j++)wav_put(w,o[2*j],o[2*j+1]);frames+=CTL;
 }
 rewind(w);wav_hdr(w,frames);fclose(w);int loops=alive&&!song.playing;for(unsigned k=0;k<NTRK;k++)loops&=take_pass[k]>=3;
 f=fopen(argv[4],"w");fprintf(f,"{\"peak\":%u,\"clippedSamples\":%u,\"previewSeconds\":%.3f,\"rms\":%.3f,\"threePassesVerified\":%s}\n",peak,clipped,(double)frames/FS,sqrt((double)energy/(frames*2)),loops?"true":"false");fclose(f);
 fprintf(stderr,"original converted: loops %s, peak %u, clips %u\n",loops?"OK":"FAIL",peak,clipped);return !loops||peak<100||clipped?17:0;
}
