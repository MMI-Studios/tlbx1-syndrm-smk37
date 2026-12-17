/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "runtime.h"
#include "presets.h"
#include "samples.h"
static double energy(void){double x=0;for(unsigned b=0;b<100;b++){af_render(256);float*p=af_output();for(unsigned i=0;i<512;i++){assert(isfinite(p[i]));assert(fabsf(p[i])<=.751f);x+=p[i]*p[i];}}return x;}
static void press(unsigned b){af_button(b,1,0);af_button(b,0,0);}
static void tap(unsigned p){af_pad(p,1);af_pad(p,0);}
static void shifted_pad(unsigned p){af_button(AC_SHIFT,1,0);tap(p);af_button(AC_SHIFT,0,0);}
#include "patch_banks_test.h"
static void genre_test(void){
 unsigned hashes[48];
 for(unsigned p=0;p<64;p++){
  af_init();vf_set_setting(0,113);vf_set_step(127,61);vf_set_step(SD_STEPS*9+5,40);af_patch_load(p);
  assert(!af_control_get(4));
  for(unsigned i=0;i<FE_COUNT;i++)assert(isfinite(vf_get(i))&&vf_get(i)>=me_params[i].lo&&vf_get(i)<=me_params[i].hi);
  if(p<16){assert(!fp_sequence(p)&&fp_kit(p)<0);assert(vf_setting(0)==113&&vf_step(127)==61&&vf_step(SD_STEPS*9+5)==40);continue;}
  assert(fp_sequence(p)&&af_patch_factory_sequence(p));assert(vf_setting(0)==fp_tempo(p));
  unsigned h=2166136261u,hits=0,kicks=0;
  for(unsigned l=0;l<SD_LANES;l++)for(unsigned i=0;i<SD_STEPS;i++){unsigned v=vf_step(l*SD_STEPS+i);assert(v<=127);hits+=v!=0;kicks+=l==0&&v;h=(h^v)*16777619u;}
  {const uint8_t(*l)[3];unsigned n=fp_locks(p,&l);assert(n>0&&n<=320&&vf_lock_count()==n);for(unsigned i=0;i<n;i++){unsigned s=l[i][0],lane=l[i][1]>>4,k=l[i][1]&15u;assert(s<SD_STEPS&&lane<SD_LANES&&(SD_LOCKABLE>>k&1u)&&vf_step(lane*SD_STEPS+s));for(unsigned j=0;j<i;j++)assert(l[j][0]!=s||l[j][1]!=l[i][1]);}}
  assert(hits>16&&kicks>=4);
  {int k=fp_kit(p);assert(k>=0&&k<(int)SB_KITS&&vf_kit()==(unsigned)k);unsigned sh=0;for(unsigned i=0;i<SD_SAMPLES;i++)assert(vf_get(SD_P(SD_SYNTH+i,SK_V4))==sb_kit((unsigned)k)[i]);for(unsigned i=SD_SYNTH*SD_STEPS;i<SD_LANES*SD_STEPS;i++)sh+=vf_step(i)!=0;assert(sh>16);}for(unsigned j=0;j<p-16;j++)assert(h!=hashes[j]);hashes[p-16]=h;
  press(AC_PLAY);assert(af_control_get(4));assert(energy()>0);af_patch_load(p);assert(af_control_get(4));
 }
}
static void cut_and_sample_test(void){
 fe_engine e;fe_init(&e);int32_t q[64];
 /* Hat in cut group 1 chokes the crash (cut by 1). */
 assert(fe_set(&e,SD_P(SL_HAT,SK_GROUP),1));assert(fe_set(&e,SD_P(SL_CRASH,SK_CUTBY),1));
 fe_hit(&e,SL_CRASH,100);for(unsigned b=0;b<20;b++)fe_render(&e,q,32);assert(e.lane[SL_CRASH].live);
 fe_hit(&e,SL_HAT,100);assert(!e.lane[SL_CRASH].live&&e.lane[SL_HAT].live);
 /* Empty sample lanes are silent; a loaded slot plays and ends. */
 fe_init(&e);fe_hit(&e,SD_SYNTH,127);assert(!e.lane[SD_SYNTH].live);fe_render(&e,q,32);for(unsigned i=0;i<64;i++)assert(!q[i]);
 static int16_t pcm[4410];for(unsigned i=0;i<4410;i++)pcm[i]=(int16_t)((i%100<50?12000:-12000)*(4410-i)/4410);
 assert(!fe_sample_set(&e,7,pcm,10,44100));assert(!fe_sample_set(&e,0,0,10,44100));assert(!fe_sample_set(&e,0,pcm,10,4000));
 assert(fe_sample_set(&e,2,pcm,4410,44100));assert(fe_samples_loaded(&e)==1&&fe_sample_bytes(&e)==8820);
 assert(fe_set(&e,SD_P(SD_SYNTH+2,SK_V2),1));fe_hit(&e,SD_SYNTH+2,127);long long sum=0;for(unsigned b=0;b<200;b++){fe_render(&e,q,32);for(unsigned i=0;i<64;i++)sum+=(long long)q[i]*q[i];}
 assert(sum>0&&!e.lane[SD_SYNTH+2].live);assert(fe_sample_set(&e,2,0,0,0));assert(!fe_samples_loaded(&e));
}
/* Step locks: hold a step pad, K1-K7 lock the Sound bank's knobs, K8 velocity;
 * an active step turns off on release unless edited; locks apply per hit. */
static void lock_test(void){
 af_init();press(AC_SEQ);assert(af_control_get(1)==0&&!af_control_get(7));
 af_pad(2,1);assert(vf_step(2)==100);af_encoder(0,20);assert(vf_lock_count()==1);
 unsigned packed=vf_lock(0);assert(packed>>16==2&&(packed>>12&15u)==SL_KICK&&(packed>>8&15u)==SK_V0&&(packed&255u)==(unsigned)(vf_get(SD_P(0,SK_V0))*SD_QUANT+.5f)+40u);
 af_encoder(5,-30);assert(vf_lock_count()==2);af_encoder(6,5);assert(vf_lock_count()==2); /* K7 (probability) is not lockable */
 press(AC_RIGHT);assert(af_control_get(1)==1&&af_control_get(2)==0);af_encoder(0,2);af_encoder(1,-40);af_encoder(4,3);assert(vf_lock_count()==4); /* filter, cutoff; K5 group not lockable */
 af_draw();assert(ac_display_count()<=64);af_pad(2,0);assert(vf_step(2)==100); /* edited: stays on */
 af_draw();assert(ac_display_count()<=64);
 /* Playback applies the locks to that hit only; knob values are untouched. */
 float knob=vf_get(SD_P(0,SK_V0)),cut=vf_get(SD_P(0,SK_CUTOFF));vf_set_step(0,100);vf_set_setting(0,300);press(AC_PLAY);
 {static int32_t q[64];for(unsigned b=0;b<400;b++)af_render_q15(q,32);}assert(af_control_get(5)>2);
 assert(vf_get(SD_P(0,SK_V0))==knob&&vf_get(SD_P(0,SK_CUTOFF))==cut);press(AC_PLAY);
 /* Engine: locks override until the lane's next trigger; mask 0 restores. */
 {fe_engine x;fe_init(&x);float v[SD_KINDS]={0};v[SK_V0]=1;v[SK_FTYPE]=2.7f;v[SK_GROUP]=3;v[SK_CUTOFF]=NAN;
  assert(fe_lock(&x,SL_KICK,(1u<<SK_V0)|(1u<<SK_FTYPE)|(1u<<SK_GROUP)|(1u<<SK_CUTOFF),v));assert(x.locked[SL_KICK]==((1u<<SK_V0)|(1u<<SK_FTYPE)|(1u<<SK_CUTOFF)));
  assert(x.lock[SL_KICK][SK_FTYPE]==3&&x.lock[SL_KICK][SK_CUTOFF]==0);assert(!fe_lock(&x,SD_LANES,1,v)&&fe_lock(&x,SD_SYNTH,1,v));
  int32_t q[64];long long a=0,b=0;fe_hit(&x,SL_KICK,100);for(unsigned i=0;i<100;i++){fe_render(&x,q,32);for(unsigned j=0;j<64;j++)a+=(long long)q[j]*q[j];}
  assert(fe_lock(&x,SL_KICK,0,0)&&!x.locked[SL_KICK]);fe_release(&x);fe_hit(&x,SL_KICK,100);for(unsigned i=0;i<100;i++){fe_render(&x,q,32);for(unsigned j=0;j<64;j++)b+=(long long)q[j]*q[j];}assert(a!=b);}
 /* REC clears the held step's locks; untouched active steps turn off on release
  * with their locks; sample lanes take no locks; the list has a fixed size. */
 af_pad(2,1);press(AC_REC);assert(vf_lock_count()==0);af_pad(2,0);assert(vf_step(2)==100);
 af_pad(2,1);af_encoder(2,4);af_pad(2,0);assert(vf_lock_count()==1);tap(2);assert(!vf_step(2)&&!vf_lock_count());
 assert(!vf_set_lock(0,SD_LANES,SK_V0,10));assert(!vf_set_lock(0,SD_SYNTH,SK_V4,SB_COUNT+1));assert(!vf_set_lock(0,0,SK_PROB,10));assert(!vf_set_lock(0,0,SK_FTYPE,4));assert(!vf_set_lock(128,0,SK_V0,10));
 vf_clear_locks();unsigned n=0;for(unsigned s=0;s<SD_STEPS;s++)for(unsigned l=0;l<SD_SYNTH;l++)n+=vf_set_lock(s,l,SK_V1,s&255u);assert(n==512&&vf_lock_count()==512);assert(!vf_set_lock(127,6,SK_V2,1));assert(vf_set_lock(0,0,SK_V1,256)&&vf_lock_count()==511);
 {const uint8_t(*l)[3];vf_set_lock(5,0,SK_V0,10);af_patch_load(20);assert(vf_lock_count()==fp_locks(20,&l)&&vf_lock_count()>0);af_patch_load(3);assert(vf_lock_count()==fp_locks(20,&l));vf_clear_locks();} /* a groove replaces the pattern and its locks; a kit keeps them */
 press(AC_SEQ);af_button(AC_SHIFT,1,0);for(unsigned i=0;i<7;i++)press(AC_RIGHT);af_button(AC_SHIFT,0,0);assert(af_control_get(7)==7);af_pad(0,1);af_encoder(0,5);assert(vf_lock_count()==1);if(af_control_get(1)){press(AC_LEFT);}af_encoder(4,1);assert(vf_lock_count()==2);af_draw();assert(ac_display_count()<=64);af_pad(0,0);vf_clear_locks(); /* sample lanes lock too, SAMPLE included */
 /* A SAMPLE lock plays another sound on that step only: lane 8 set to NONE plays
  * the locked sound from the sequencer but stays silent from the keys, and a
  * locked NONE silences a step whose lane has a sound. */
 {static int32_t q[64];long long seq=0,key=0,none=0;af_init();for(unsigned i=0;i<SD_SAMPLES;i++)vf_set(SD_P(SD_SYNTH+i,SK_V4),0);vf_set_step(SD_SYNTH*SD_STEPS,100);assert(vf_set_lock(0,SD_SYNTH,SK_V4,3));
  press(AC_PLAY);for(unsigned b=0;b<60;b++){af_render_q15(q,32);for(unsigned i=0;i<64;i++)seq+=(long long)q[i]*q[i];}press(AC_PLAY);af_release();
  af_key(48+SD_SYNTH,100);for(unsigned b=0;b<60;b++){af_render_q15(q,32);for(unsigned i=0;i<64;i++)key+=(long long)q[i]*q[i];}
  vf_set(SD_P(SD_SYNTH,SK_V4),3);assert(vf_set_lock(0,SD_SYNTH,SK_V4,0));press(AC_PLAY);for(unsigned b=0;b<60;b++){af_render_q15(q,32);for(unsigned i=0;i<64;i++)none+=(long long)q[i]*q[i];}press(AC_PLAY);
  assert(seq>0&&key==0&&none==0);}
 /* A level lock of 0 silences that hit; a manual pad hit still uses the knobs. */
 af_init();vf_set_step(0,100);assert(vf_set_lock(0,SL_KICK,SK_LEVEL,0));press(AC_PLAY);{static int32_t q[64];long long sum=0;for(unsigned b=0;b<60;b++){af_render_q15(q,32);for(unsigned i=0;i<64;i++)sum+=(long long)q[i]*q[i];}assert(sum==0);press(AC_PLAY);
 press(AC_PARA);tap(0);sum=0;for(unsigned b=0;b<60;b++){af_render_q15(q,32);for(unsigned i=0;i<64;i++)sum+=(long long)q[i]*q[i];}assert(sum>0);}
 af_init();
}
/* Built-in sample bank: entries inside the data, kits valid, 12/8-bit decoding,
 * SAMPLE knob loading, kits, factory patches keeping the sample sounds. */
static void bank_test(void){
 unsigned bytes=0;for(unsigned i=1;i<=SB_COUNT;i++){const uint8_t*d;uint32_t f,r;unsigned b;float g;assert(sb_get(i,&d,&f,&r,&b,&g));assert(f>100&&(r==11025||r==22050)&&b==4&&g>.1f&&g<=1);bytes+=f/256*132+(f%256?4+(f%256)/2:0);{sd_sample x={d,f,r,b,g};assert(fe_adpcm_check(&x)==sb_check(i));}assert(sb_label(i)[0]);}
 {const uint8_t*d;uint32_t f,r;unsigned b;float g;assert(!sb_get(0,&d,&f,&r,&b,&g)&&!sb_get(SB_COUNT+1,&d,&f,&r,&b,&g));}assert(bytes==SB_BYTES);
 for(unsigned k=0;k<SB_KITS;k++){const uint8_t*s=sb_kit(k);assert(s&&sb_kit_name(k)[0]);for(unsigned i=0;i<7;i++)assert(s[i]>=1&&s[i]<=SB_COUNT);}
 {/* as tools/sample_bank.py packs 1, 2047, -2048, -1 */static const uint8_t p12[6]={0x01,0xF0,0x7F,0x00,0xF8,0xFF};sd_sample s={p12,4,22050,12,1};assert(fe_sample_at(&s,0)==1.f/2048&&fe_sample_at(&s,1)==2047.f/2048&&fe_sample_at(&s,2)==-1&&fe_sample_at(&s,3)==-1.f/2048);
  static const uint8_t p8[2]={0x7F,0x80};sd_sample t={p8,2,11025,8,1};assert(fe_sample_at(&t,0)==127.f/128&&fe_sample_at(&t,1)==-1);}
 af_init();assert(vf_kit()==0);
 for(unsigned i=0;i<7;i++)assert(vf_get(SD_P(SD_SYNTH+i,SK_V4))==sb_kit(0)[i]);
 assert(vf_kit_load(5)&&vf_kit()==5&&!vf_kit_load(SB_KITS));for(unsigned i=0;i<7;i++)assert(vf_get(SD_P(SD_SYNTH+i,SK_V4))==sb_kit(5)[i]);
 /* Every sound plays, ends and stays bounded at extreme pitch and drive. */
 for(unsigned i=1;i<=SB_COUNT;i++){af_init();assert(vf_set(SD_P(SD_SYNTH+3,SK_V4),(float)i));vf_set(SD_P(SD_SYNTH+3,SK_V0),i%2?0:1);vf_set(SD_P(SD_SYNTH+3,SK_V3),i%3?0:1);af_key(48+SD_SYNTH+3,127);
  double e=0;unsigned b=0;for(;b<800&&af_voice_count();b++){af_render(256);float*o=af_output();for(unsigned j=0;j<512;j++){assert(isfinite(o[j])&&fabsf(o[j])<=.751f);e+=o[j]*o[j];}}assert(e>0&&!af_voice_count());}
 /* Sample lanes: low-pass fully open (the default) and high-pass fully down both
  * bypass the filter (bit-identical output); a low-pass just below open filters.
  * Synth lanes still filter at full cutoff. */
 {double en[3];const float ft[3]={0,2,0},cut[3]={1,0,.99f};unsigned ch=0;for(unsigned i=1;i<=SB_COUNT;i++){if(sb_label(i)[0]=='C'&&sb_label(i)[1]=='H')ch=i;}
  for(unsigned t=0;t<3;t++){af_init();for(unsigned i=0;i<SD_SAMPLES;i++){vf_set(SD_P(SD_SYNTH+i,SK_V4),i==2?(float)ch:0);}vf_set(SD_P(SD_SYNTH+2,SK_FTYPE),ft[t]);vf_set(SD_P(SD_SYNTH+2,SK_CUTOFF),cut[t]);
   af_key(48+SD_SYNTH+2,127);en[t]=0;for(unsigned b=0;b<20;b++){af_render(256);float*o=af_output();for(unsigned j=0;j<512;j++)en[t]+=o[j]*o[j];}}
  assert(en[0]>0&&en[0]==en[1]&&en[2]<en[0]*.7);
  double hat[2];for(unsigned t=0;t<2;t++){af_init();vf_set(SD_P(SL_HAT,SK_FTYPE),0);vf_set(SD_P(SL_HAT,SK_CUTOFF),1);if(t)vf_set(SD_P(SL_HAT,SK_FTYPE),2),vf_set(SD_P(SL_HAT,SK_CUTOFF),0);af_key(48+SL_HAT,127);hat[t]=0;for(unsigned b=0;b<20;b++){af_render(256);float*o=af_output();for(unsigned j=0;j<512;j++)hat[t]+=o[j]*o[j];}}
  assert(hat[0]!=hat[1]);}
 /* Vintage playback (GLOBE > Engine, K2): no interpolation, so a pitched-down
  * sound differs from smooth playback; user patches save it, factory grooves set
  * smooth, Factory 1 kits keep it. */
 {double en[2];float diff=0;static float first[512];for(unsigned t=0;t<2;t++){af_init();vf_set_setting(3,t);vf_set(SD_P(SD_SYNTH,SK_V0),0);af_key(48+SD_SYNTH,127);en[t]=0;
   for(unsigned b=0;b<20;b++){af_render(256);float*o=af_output();for(unsigned j=0;j<512;j++){en[t]+=o[j]*o[j];if(b==2){if(!t)first[j]=o[j];else diff+=fabsf(o[j]-first[j]);}}}}
  assert(en[0]>0&&en[1]>0&&diff>0);
  af_init();while(af_control_get(0)!=V_GLOBAL){press(AC_GLOBE);}
  press(AC_RIGHT);press(AC_RIGHT);assert(af_control_get(6)==2);af_encoder(1,1);assert(vf_setting(3)==1);af_draw();assert(ac_display_count()<=64);af_encoder(1,-1);assert(vf_setting(3)==0);af_encoder(1,1);
  assert(af_patch_save(0));unsigned nb=af_patch_bytes();assert(nb&&af_patch_complete(af_patch_request_id(),1,nb));vf_set_setting(3,0);
  assert(af_patch_load(64));assert(af_patch_complete(af_patch_request_id(),1,nb));assert(vf_setting(3)==1);
  af_patch_load(5);assert(vf_setting(3)==1);af_patch_load(40);assert(vf_setting(3)==0);
  af_patch_buffer()[12+FE_COUNT+7]=2;assert(af_patch_load(64)&&!af_patch_complete(af_patch_request_id(),1,nb));}
 /* Sound view K5 picks a lane's sound; factory patches keep it; NONE is silent. */
 af_init();press(AC_PARA);tap(9);assert(af_control_get(7)==9);float v=vf_get(SD_P(9,SK_V4));af_encoder(4,1);assert(vf_get(SD_P(9,SK_V4))==(v<SB_COUNT?v+1:v));af_draw();assert(ac_display_count()<=64);
 v=vf_get(SD_P(9,SK_V4));af_patch_load(5);assert(vf_get(SD_P(9,SK_V4))==v); /* Factory 1 keeps the sample sounds */
 af_patch_load(40);assert(vf_kit()==(unsigned)fp_kit(40)&&vf_get(SD_P(9,SK_V4))==sb_kit((unsigned)fp_kit(40))[2]); /* grooves load their kit */
 vf_set(SD_P(9,SK_V4),0);af_key(48+9,100);assert(!af_voice_count());
 while(af_control_get(0)!=V_GLOBAL){press(AC_GLOBE);}
 press(AC_RIGHT);press(AC_RIGHT);assert(af_control_get(6)==2);{unsigned k0=vf_kit();af_encoder(0,1);assert(vf_kit()==(k0+1)%SB_KITS);af_encoder(0,-1);af_encoder(0,-1);assert(vf_kit()==(k0+SB_KITS-1)%SB_KITS);}af_draw();assert(ac_display_count()<=64);
 af_init();
}
int main(void){patch_banks_test();bank_test();lock_test();genre_test();cut_and_sample_test();
 /* Keys C3..C#4 play lanes 1-14; the map repeats every 14 semitones. */
 af_init();assert(energy()==0);af_key(48,100);assert(af_voice_count()==1);assert(energy()>0);for(unsigned i=0;i<1500;i++)af_render(256);assert(af_voice_count()==0);
 for(unsigned n=48;n<48+SD_SYNTH;n++){af_key(n,100);}assert(af_voice_count()==SD_SYNTH);af_key(48+SD_SYNTH,100);assert(af_voice_count()==SD_SYNTH+1); /* kit 1 is loaded at power-on */
 for(unsigned i=0;i<SD_SAMPLES;i++){vf_set(SD_P(SD_SYNTH+i,SK_V4),0);}
 af_key(48+SD_SYNTH+1,100);assert(af_voice_count()==SD_SYNTH); /* emptying a lane stops it; empty lanes stay silent */af_release();assert(af_voice_count()==0);
 af_midi(0x90,62,90);assert(af_voice_count()==1);af_midi(0xb0,120,0);assert(af_voice_count()==0);
 /* Every parameter extreme stays bounded with every synth lane sounding. */
 fe_engine e;fe_init(&e);int32_t q[64];for(unsigned p=0;p<FE_COUNT;p++){assert(!fe_set(&e,p,NAN));assert(!fe_set(&e,p,INFINITY));for(unsigned end=0;end<2;end++){assert(fe_set(&e,p,end?me_params[p].hi:me_params[p].lo));for(unsigned l=0;l<SD_SYNTH;l++)fe_hit(&e,l,127);for(unsigned b=0;b<40;b++){fe_render(&e,q,32);for(unsigned i=0;i<64;i++)assert(q[i]>=-16384&&q[i]<=16384);}}fe_set(&e,p,me_params[p].initial);}
 for(unsigned p=0;p<FP_COUNT;p++){fp_load(&e,p);for(unsigned l=0;l<SD_SYNTH;l++)fe_hit(&e,l,100);long long sum=0;for(unsigned b=0;b<3000;b++){fe_render(&e,q,32);for(unsigned i=0;i<64;i++){assert(q[i]>=-16384&&q[i]<=16384);sum+=(long long)q[i]*q[i];}}assert(sum>0);}
 /* Sequencer: lane steps, velocity edits, transport and pad lights. */
 af_init();for(unsigned i=0;i<SD_STEPS;i+=4)vf_set_step(i,100);press(AC_PLAY);assert(af_control_get(4));assert(energy()>0);assert(af_control_get(5)>0);assert(af_button_lights()&(1u<<16));
 press(AC_SEQ);assert(af_control_get(0)==V_SEQUENCE);while(af_control_get(2))press(AC_RIGHT);assert(af_pad_lights(0)==0x1111u);
 af_pad(1,1);assert(vf_step(1)==100);af_encoder(7,-5);assert(vf_step(1)==80);af_pad(1,0);af_encoder(7,5);assert(vf_step(1)==80);tap(1);assert(!vf_step(1));
 af_button(AC_SHIFT,1,0);press(AC_RIGHT);af_button(AC_SHIFT,0,0);assert(af_control_get(7)==1);tap(4);assert(vf_step(SD_STEPS+4)==100&&!vf_step(4+SD_STEPS*2));
 /* Sound view: pads select lanes, K1 edits the selected lane, Left/Right bank. */
 press(AC_PARA);tap(3);assert(af_control_get(7)==3);float pitch=vf_get(SD_P(3,SK_V0));af_encoder(0,-3);assert(fabsf(vf_get(SD_P(3,SK_V0))-(pitch-.03f))<.0001f);
 press(AC_RIGHT);assert(af_control_get(1)==1);af_encoder(1,-10);assert(vf_get(SD_P(3,SK_CUTOFF))<me_params[SD_P(3,SK_CUTOFF)].initial);
 /* Mixer: pads toggle lane sequencing, K1-K7 levels; masks and randomize. */
 shifted_pad(3);assert(af_control_get(0)==V_MIXER);tap(5);assert(vf_get(SD_P(5,SK_ON))==0);tap(5);assert(vf_get(SD_P(5,SK_ON))==1);
 af_encoder(2,-10);assert(vf_get(SD_P(2,SK_LEVEL))<me_params[SD_P(2,SK_LEVEL)].initial);
 shifted_pad(5);assert(af_control_get(0)==V_MASK);af_encoder(5,1);assert(vf_setting(2)&(1u<<SK_LEVEL));af_encoder(5,-1);assert(!(vf_setting(2)&(1u<<SK_LEVEL)));
 float level=vf_get(SD_P(3,SK_LEVEL));af_button(AC_SHIFT,1,0);press(AC_ARP);af_button(AC_SHIFT,0,0);assert(vf_get(SD_P(3,SK_LEVEL))==level);
 for(unsigned b=0;b<AC_BUTTON_COUNT;b++){press(b);for(unsigned n=0;n<12;n++){press(AC_RIGHT);af_draw();assert(ac_display_count()<=64);}}
 for(unsigned p=0;p<16;p++){press(AC_GLOBE);af_button(AC_SHIFT,1,0);press(AC_GLOBE);af_button(AC_SHIFT,0,0);tap(p);af_draw();assert(ac_display_count()<=64);af_button(AC_SHIFT,1,0);af_draw();assert(ac_display_count()<=64);af_button(AC_SHIFT,0,0);}
 /* Global MIDI page (Overload is page 5): send channel, MIDI CLOCK, TRANSPORT. */
 {static int32_t q[64];af_midi(0xFC,0,0);while(af_control_get(0)!=V_GLOBAL)press(AC_GLOBE);press(AC_LEFT);assert(af_control_get(6)==5);press(AC_LEFT);assert(af_control_get(6)==4);af_draw();assert(ac_display_count()>11&&ac_display_count()<=64);press(AC_LEFT);assert(af_control_get(6)==3);af_draw();assert(ac_display_count()<=64);
  assert(af_midi_channel()==0);af_encoder(0,20);assert(af_midi_channel()==15);af_encoder(0,-20);assert(af_midi_channel()==0);
  if(af_control_get(4))press(AC_PLAY);
  af_midi(0xFA,0,0);assert(af_control_get(4)==0);
  af_encoder(2,1);af_midi(0xFA,0,0);assert(af_control_get(4)==1&&af_control_get(5)==0);af_midi(0xFC,0,0);assert(af_control_get(4)==0);
  af_encoder(1,1);af_draw();assert(ac_display_count()<=64);
  af_midi(0xFA,0,0);for(unsigned b=0;b<3000;b++)af_render_q15(q,32);assert(af_control_get(4)==1&&af_control_get(5)==0);
  af_midi(0xF8,0,0);for(unsigned b=0;b<29;b++)af_render_q15(q,32);assert(af_control_get(5)==0);
  for(unsigned t=0;t<5;t++){af_midi(0xF8,0,0);for(unsigned b=0;b<29;b++)af_render_q15(q,32);}assert(af_control_get(5)==0);
  af_midi(0xF8,0,0);for(unsigned b=0;b<29;b++)af_render_q15(q,32);assert(af_control_get(5)==1);
  for(unsigned t=0;t<24;t++){af_midi(0xF8,0,0);for(unsigned b=0;b<29;b++)af_render_q15(q,32);}
  assert(af_control_get(5)==5);assert(vf_setting(0)>=118&&vf_setting(0)<=120);
  af_midi(0xFC,0,0);assert(af_control_get(4)==0);af_midi(0xFB,0,0);assert(af_control_get(4)==1&&af_control_get(5)==5);
  af_midi(0xFC,0,0);af_encoder(1,-1);af_encoder(2,-1);vf_set_setting(0,120);}
 puts("SynDRM lanes, cut groups, sample slots, bounds, banks, sequencing and control checks passed");return 0;
}
