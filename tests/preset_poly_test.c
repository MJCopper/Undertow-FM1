/* SPDX-License-Identifier: GPL-3.0-only */
/* Exercise real factory loading and voice allocation, not a second preset parser. */
#define BACKUP_TEST_NO_MAIN 1
#include "backup_test.c"
static int exception(uint32_t e,const char *name)
{
    return e==ENGI_SYNTH && (str_eq(name,"ACID LINE")||str_eq(name,"DRIVEN ACID")||str_eq(name,"OV ACID LINE")||str_eq(name,"SOLO LEAD"));
}
static uint32_t gates(track_t *t) { uint32_t n=0;for(uint32_t i=0;i<NVOICE;i++)n+=t->v[i].active&&t->v[i].gate;return n; }
static int held(track_t *t,uint32_t note) { for(uint32_t i=0;i<NVOICE;i++)if(t->v[i].active&&t->v[i].gate&&t->v[i].note==note)return 1;return 0; }
int main(void)
{
    uint32_t checked=0,exceptions=0;int bad=0;const uint8_t notes[]={60,64,67,71};
    for(uint32_t e=0;e<NENGINES;e++)if(eng_ok(e)&&!ENGINES[e]->oneshot)for(uint32_t p=0;p<ENGINES[e]->npresets;p++){
        reset();set_engine_of(&trk[0],e);trk[0].engine=e;
        trk[0].p[P_AMODE]=3;trk[0].p[P_AGATE]=89;
        apply_preset_to(&trk[0],preset_rank(ENGINES[e],p));
        const char *name=ENGINES[e]->presets[p].name;uint32_t mono=exception(e,name),cap=trk_nvoice(&trk[0]);
        if(trk[0].p[P_VOICE]!=(mono?V_LEGATO:V_POLY)||trk[0].p[P_AMODE]!=3||trk[0].p[P_AGATE]!=89){fprintf(stderr,"wrong mode/ARP: %s %s\n",ENGINES[e]->name,name);bad++;}
        trk[0].p[P_AMODE]=0;
        for(uint32_t i=0;i<4;i++){
            trk_note_on(&trk[0],notes[i],100);
            uint32_t want=mono?1:(i+1<cap?i+1:cap);
            if(gates(&trk[0])!=want||!held(&trk[0],notes[i])){fprintf(stderr,"chord failed: %s %s note %u gates %u/%u\n",ENGINES[e]->name,name,i,gates(&trk[0]),want);bad++;}
        }
        for(uint32_t i=0;i<4;i++)trk_note_off(&trk[0],notes[(uint8_t[]){1,0,3,2}[i]]);
        if(gates(&trk[0])){fprintf(stderr,"stuck note: %s %s\n",ENGINES[e]->name,name);bad++;}
        checked++;exceptions+=mono;
    }
    bad+=check("all factory melodic presets audited; four explicit legato exceptions",checked==387&&exceptions==4);
    reset();host_preset(&trk[0],ENGI_SYNTH,0);trk[0].p[P_VOICE]=V_MONO;
    if(up_store(0,"MY MONO")!=0)bad++;
    trk[0].p[P_VOICE]=V_POLY;up_load(0);
    bad+=check("saved user sound keeps its explicit mono mode",trk[0].p[P_VOICE]==V_MONO);
    static project_t saved;project_capture(&saved);trk[0].p[P_VOICE]=V_POLY;
    bad+=check("saved project keeps its explicit mono mode",!project_restore_runtime(&saved)&&trk[0].p[P_VOICE]==V_MONO);
    reset();host_preset(&trk[0],ENGI_SYNTH,0);trk[0].p[P_VOICE]=V_LEGATO;
    trk_note_on(&trk[0],60,100);trk[0].v[0].env=12345;trk_note_on(&trk[0],64,100);
    bad+=check("manual legato remains single-pitch without retriggering",gates(&trk[0])==1&&held(&trk[0],64)&&trk[0].v[0].env==12345);
    trk_note_off(&trk[0],64);bad+=check("legato returns to the earlier held key",held(&trk[0],60));trk_note_off(&trk[0],60);
    trk[0].p[P_VOICE]=V_UNISON;trk_note_on(&trk[0],60,100);trk_note_on(&trk[0],64,100);
    int uni=1;for(uint32_t i=0;i<NVOICE;i++)if(trk[0].v[i].gate)uni&=trk[0].v[i].note==64;
    bad+=check("manual unison keeps stacked voices on one pitch",uni&&gates(&trk[0])>1);
    trk_note_off(&trk[0],64);trk_note_off(&trk[0],60);bad+=check("manual unison releases cleanly",!gates(&trk[0]));
    reset();for(uint32_t k=0;k<NTRK;k++){host_preset(&trk[k],ENGI_SYNTH,1);trk[k].p[P_VOICE]=V_POLY;for(uint32_t n=0;n<4;n++)trk_note_on(&trk[k],notes[n]+k,90);}
    int budget=voices_busy()<=VOICE_BUDGET;int32_t out[2*CTL];for(uint32_t b=0;b<32;b++)mix_block(out,CTL);
    for(uint32_t k=0;k<NTRK;k++)for(uint32_t n=0;n<4;n++)trk_note_off(&trk[k],notes[n]+k);
    for(uint32_t k=0;k<NTRK;k++)budget&=!gates(&trk[k]);
    bad+=check("six-track chords respect the shared budget and release after voice stealing",budget);
    printf("preset polyphony: %u audited, %u exceptions; %s\n",checked,exceptions,bad?"FAILED":"passed");return !!bad;
}
