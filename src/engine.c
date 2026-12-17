/* SPDX-License-Identifier: GPL-3.0-only
 * Desktop TLBX-1 SynDRM voice models (crates/tlbx1-engines/src/syndrm.rs),
 * re-implemented in C for the SMK-37. Envelope times, frequency ranges,
 * metallic ratios, clap bursts and Karplus-Strong feedback follow the desktop
 * formulas. FunDSP filters are replaced by a bounded ladder (Moog) and a
 * topology-preserving state-variable filter; coefficients update once per
 * block of at most 32 frames. No allocation and no automatic voice shedding. */
#include "engine.h"
#include "sine_table.h"
#include "saturation_table.h"
#include "samples.h"

static const float ratios[6]={1.f,1.483f,1.932f,2.546f,2.63f,3.897f};
static float clamp(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}
static float absf(float x){return x<0?-x:x;}
static float exp2fast(float x){x=clamp(x,-30,30);int n=(int)x;if((float)n>x)--n;float f=(x-n)*.69314718056f;float y=1+f*(1+f*(.5f+f*(.166666667f+f*(.041666667f+f*(.008333333f+f*.001388889f)))));while(n>0){y*=2;--n;}while(n<0){y*=.5f;++n;}return y;}
static float sat(float x){float sign=x<0?-1:1;x*=sign;if(x>=8)return sign;float t=x*128;unsigned i=(unsigned)t;return sign*(fe_tanh[i]+(fe_tanh[i+1]-fe_tanh[i])*(t-i));}
static float sine(float p){p-=(float)(int)p;if(p<0)p+=1;float x=p*512;unsigned i=(unsigned)x;if(i>511)i=511;return ve_sine[i]+(ve_sine[i+1]-ve_sine[i])*(x-i);}
static float frac(float p){p-=(float)(int)p;return p<0?p+1:p;}
float fe_wave(unsigned w,float p){return w?2*frac(p)-1:sine(p);}
/* exp(-1/(t*rate)): per-sample decay for a time constant in seconds. */
static float decay_coeff(float t){return exp2fast(-1.442695041f/(clamp(t,1e-6f,60)*FE_RATE));}
static unsigned samples(float t){float n=t*FE_RATE+.5f;return n<1?0:(unsigned)n;}
static float noise(fe_engine*e){e->rng^=e->rng<<13;e->rng^=e->rng>>17;e->rng^=e->rng<<5;return (float)(int32_t)e->rng*(1.f/2147483648.f);}

void fe_init(fe_engine*e){unsigned char*b=(unsigned char*)e;for(unsigned i=0;i<sizeof *e;i++)b[i]=0;for(unsigned i=0;i<FE_COUNT;i++)e->param[i]=me_params[i].discrete?me_params[i].initial:(float)(int)(me_params[i].initial*SD_QUANT+.5f)/SD_QUANT;e->tempo=120;e->rng=0x5eed1234u;e->ks_len=2;}
static void bank_load(fe_engine*e,unsigned slot,unsigned index){const uint8_t*d;uint32_t frames,rate;unsigned bits;float gain;
 if(sb_get(index,&d,&frames,&rate,&bits,&gain))fe_sample_set_packed(e,slot,d,frames,rate,bits,gain);else fe_sample_set(e,slot,0,0,0);}
int fe_set(fe_engine*e,unsigned p,float v){if(p>=FE_COUNT||!(v>=me_params[p].lo&&v<=me_params[p].hi))return 0;
 if(me_params[p].discrete)v=(float)(unsigned)(v+.5f>me_params[p].hi?me_params[p].hi:v+.5f);else v=(float)(int)(v*SD_QUANT+.5f)/SD_QUANT;
 unsigned l=p/SD_KINDS;if(l>=SD_SYNTH&&p%SD_KINDS==SK_V4&&(e->param[p]!=v||!e->sample[l-SD_SYNTH].frames))bank_load(e,l-SD_SYNTH,(unsigned)v);
 e->param[p]=v;return 1;}
void fe_worker_hooks(int (*s)(void (*)(void*),void*),int (*j)(void)){(void)s;(void)j;}
unsigned fe_worker_stats(unsigned i){(void)i;return 0;}
int fe_sample_set_packed(fe_engine*e,unsigned slot,const uint8_t*data,uint32_t frames,uint32_t rate,unsigned bits,float gain){if(slot>=SD_SAMPLES||(frames&&(!data||rate<8000||rate>96000||(bits!=4&&bits!=8&&bits!=12&&bits!=16)||!(gain>0&&gain<=1))))return 0;e->sample[slot].gain=gain;e->lane[SD_SYNTH+slot].live=0;e->sample[slot].data=frames?data:0;e->sample[slot].frames=frames;e->sample[slot].rate=frames?rate:0;e->sample[slot].bits=frames?bits:16;return 1;}
int fe_sample_set(fe_engine*e,unsigned slot,const int16_t*data,uint32_t frames,uint32_t rate){return fe_sample_set_packed(e,slot,(const uint8_t*)data,frames,rate,16,1);}
/* One frame of a slot as -1..1. 12-bit: frames 2n and 2n+1 share bytes 3n..3n+2. */
float fe_sample_at(const sd_sample*s,uint32_t i){if(s->bits==16)return ((const int16_t*)s->data)[i]*(1.f/32768);const uint8_t*b=(const uint8_t*)s->data;
 if(s->bits==8){return (int8_t)b[i]*(1.f/128);}
 const uint8_t*q=b+(i>>1)*3;int v=i&1?(q[1]>>4)|(q[2]<<4):q[0]|((q[1]&15)<<8);return (float)((v^0x800)-0x800)*(1.f/2048);}
unsigned fe_samples_loaded(const fe_engine*e){unsigned n=0;for(unsigned i=0;i<SD_SAMPLES;i++)n+=e->sample[i].frames!=0;return n;}
uint32_t fe_sample_bytes(const fe_engine*e){uint32_t n=0;for(unsigned i=0;i<SD_SAMPLES;i++){const sd_sample*s=&e->sample[i];n+=s->bits==4?s->frames/256u*132u+(s->frames%256u?4u+s->frames%256u/2u:0u):(s->frames*s->bits+7u)/8u;}return n;}
/* IMA ADPCM, decoded forwards one frame at a time (playback never moves more than
 * one frame per output sample: stored rates are at most 22050 Hz and pitch at
 * most +1 octave). Block b starts at byte b*132 with frame b*256 as int16, then
 * the step index; frames 1..255 of the block follow as nibbles, low first. */
static const int16_t ad_step[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,
 544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const int8_t ad_move[8]={-1,-1,-1,-1,2,4,6,8};
static void ad_start(sd_lane*v){const uint8_t*h=(const uint8_t*)v->smp.data;v->ad_pred=(int16_t)(h[0]|h[1]<<8);v->ad_index=h[2]>88?88:h[2];v->ad_frame=0;v->ad_s0=v->ad_s1=v->ad_pred*(1.f/32768);}
static void ad_next(sd_lane*v){uint32_t f=++v->ad_frame,p=f&255u;const uint8_t*b=(const uint8_t*)v->smp.data+(f>>8)*132u;
 if(!p){v->ad_pred=(int16_t)(b[0]|b[1]<<8);v->ad_index=b[2]>88?88:b[2];}
 else{unsigned c=b[4+((p-1)>>1)],code=(p-1)&1?c>>4:c&15u;int step=ad_step[v->ad_index],d=step>>3;if(code&4)d+=step;if(code&2)d+=step>>1;if(code&1)d+=step>>2;
  int x=code&8?v->ad_pred-d:v->ad_pred+d;v->ad_pred=x<-32768?-32768:x>32767?32767:x;int n=(int)v->ad_index+ad_move[code&7];v->ad_index=n<0?0:n>88?88:(unsigned)n;}
 v->ad_s0=v->ad_s1;v->ad_s1=v->ad_pred*(1.f/32768);}
uint32_t fe_adpcm_check(const sd_sample*s){sd_lane v;v.smp=*s;ad_start(&v);uint32_t sum=(uint32_t)v.ad_pred;for(uint32_t i=1;i<s->frames;i++){ad_next(&v);sum+=(uint32_t)v.ad_pred;}return sum;}

static float pv(const fe_engine*e,unsigned l,unsigned k){return (e->locked[l]>>k&1u)?e->lock[l][k]:e->param[SD_P(l,k)];}
static float quantize(unsigned p,float v){const me_param*m=&me_params[p];if(!(v>=m->lo))v=m->lo;if(v>m->hi)v=m->hi;return m->discrete?(float)(unsigned)(v+.5f>m->hi?m->hi:v+.5f):(float)(int)(v*SD_QUANT+.5f)/SD_QUANT;}
int fe_lock(fe_engine*e,unsigned l,unsigned mask,const float*value){if(l>=SD_LANES)return 0;mask&=SD_LOCKABLE;if(mask&&!value)return 0;e->locked[l]=0;for(unsigned k=0;k<SD_KINDS;k++)if(mask>>k&1u){e->lock[l][k]=quantize(SD_P(l,k),value[k]);e->locked[l]|=(uint16_t)(1u<<k);}return 1;}
static float sample_duration(const sd_sample*x){return x->frames&&x->rate?(float)x->frames/(float)x->rate:0;}
static void silence(fe_engine*e,unsigned l){sd_lane*v=&e->lane[l];v->env=v->aux=0;v->attack=0;v->live=0;for(unsigned i=0;i<4;i++)v->burst[i]=0;if(l==SL_PERC1){for(unsigned i=0;i<SD_KS_LINE;i++)e->ks[i]=0;e->ks_pos=0;}}
static void trigger(fe_engine*e,unsigned l,unsigned velocity){
 sd_lane*v=&e->lane[l];v->vel=(velocity>127?127:velocity)/127.f;v->live=1;v->count=0;
 if(l==SL_KICK){unsigned a=samples(pv(e,l,SK_V2)*.01f);if(a)v->attack=a;else v->env=1;v->aux=1;}
 else if(l==SL_SNARE){unsigned a=samples(pv(e,l,SK_V3)*.01f);if(a){v->attack=a;v->env=v->aux=0;}else v->env=v->aux=1;}
 else if(l==SL_CLAP){v->env=1;for(unsigned i=0;i<4;i++)v->burst[i]=0;v->burst[0]=1;}
 else if(l==SL_HAT||l==SL_CRASH){v->attack=samples(l==SL_HAT?.001f:.002f);v->env=0;for(unsigned i=0;i<6;i++)v->ph[i]=v->mph[i]=0;v->hpx=v->hpy=0;}
 else if(l==SL_PERC1){unsigned a=samples(.002f+pv(e,l,SK_V1)*.008f);v->attack=a?a:1;v->peak=1;}
 else if(l==SL_PERC2){v->env=1;v->phase=v->mphase=0;}
 else {const uint8_t*d;uint32_t fr,rate;unsigned bits;float gain;v->smp=e->sample[l-SD_SYNTH];
  if(e->locked[l]>>SK_V4&1u){v->smp.frames=0;if(sb_get((unsigned)e->lock[l][SK_V4],&d,&fr,&rate,&bits,&gain)){v->smp.data=d;v->smp.frames=fr;v->smp.rate=rate;v->smp.bits=bits;v->smp.gain=gain;}}
  float dur=sample_duration(&v->smp);if(!dur){v->live=0;return;}v->pos=0;if(v->smp.bits==4)ad_start(v);unsigned a=samples(pv(e,l,SK_V1)*dur);if(a){v->attack=a;v->env=0;}else{v->env=1;v->attack=0;}}
}
static void cut(fe_engine*e,unsigned group){if(!group)return;for(unsigned l=0;l<SD_LANES;l++)if((unsigned)pv(e,l,SK_CUTBY)==group)silence(e,l);}
void fe_hits(fe_engine*e,const uint8_t velocity[SD_LANES]){for(unsigned l=0;l<SD_LANES;l++)if(velocity[l])cut(e,(unsigned)pv(e,l,SK_GROUP));for(unsigned l=0;l<SD_LANES;l++)if(velocity[l])trigger(e,l,velocity[l]);}
void fe_hit(fe_engine*e,unsigned l,unsigned velocity){if(l>=SD_LANES||!velocity)return;uint8_t v[SD_LANES]={0};v[l]=(uint8_t)(velocity>127?127:velocity);fe_hits(e,v);}
void fe_release(fe_engine*e){for(unsigned l=0;l<SD_LANES;l++)silence(e,l);}
unsigned fe_count(const fe_engine*e){unsigned n=0;for(unsigned l=0;l<SD_LANES;l++)n+=e->lane[l].live!=0;return n;}

/* Per-block lane coefficients. */
typedef struct {unsigned open;float level,drive,coeff,coeff2,step,freq,sweep,mix,cut_f,cut_k,a1,a2,a3,res,alpha,idx,harm;unsigned type,pre,drive_on;} lane_coeff;
static float tan_approx(float w){return w*(1+w*w*(.333333333f+w*w*.133333333f));}
static void filter_coeff(lane_coeff*c,float hz,float res){hz=clamp(hz,20,12000);float g=tan_approx(3.14159265f*hz/FE_RATE),k=1/(.1f+clamp(res,0,1)*.9f);
 c->cut_f=g/(1+g);c->cut_k=k;c->a1=1/(1+g*(g+k));c->a2=g*c->a1;c->a3=g*c->a2;c->res=3.6f*(.1f+clamp(res,0,1)*.9f);}
static float filter(sd_filter*s,float x,const lane_coeff*c){
 if(c->type==0){float z=sat(x-c->res*s->ladder[3]);for(unsigned i=0;i<4;i++){s->ladder[i]+=c->cut_f*(z-s->ladder[i]);s->ladder[i]=clamp(s->ladder[i],-4,4);z=s->ladder[i];}return z;}
 float v3=x-s->ic2,v1=c->a1*s->ic1+c->a2*v3,v2=s->ic2+c->a2*s->ic1+c->a3*v3;s->ic1=clamp(2*v1-s->ic1,-8,8);s->ic2=clamp(2*v2-s->ic2,-8,8);
 return c->type==1?v2:c->type==2?x-c->cut_k*v1-v2:v1;}
static float shape(sd_lane*v,float x,const lane_coeff*c){if(c->pre&&!c->open)x=filter(&v->f,x,c);if(c->drive_on)x=sat(x*c->drive);if(!c->pre&&!c->open)x=filter(&v->f,x,c);return x;}
static float cutoff_hz(float c){return 20*exp2fast(clamp(c,0,1)*9.22881869f);} /* 20 Hz * 600^c */
static float metal(sd_lane*v,const lane_coeff*c){float sum=0;for(unsigned i=0;i<6;i++){float cf=c->freq*ratios[i],mf=cf*c->harm;float m=v->mph[i]<.5f?c->idx:-c->idx;sum+=frac(v->ph[i]+m)<.5f?1.f:-1.f;v->mph[i]=frac(v->mph[i]+mf*(1.f/FE_RATE));v->ph[i]=frac(v->ph[i]+cf*(1.f/FE_RATE));}return sum*(1.f/6);}

void fe_render(fe_engine*e,int32_t*out,unsigned frames){
 lane_coeff c[SD_LANES];unsigned live=0;
 for(unsigned l=0;l<SD_LANES;l++){sd_lane*v=&e->lane[l];if(!v->live)continue;live|=1u<<l;lane_coeff*k=&c[l];
  float a=pv(e,l,SK_V0),b=pv(e,l,SK_V1),d=pv(e,l,SK_V2),g=pv(e,l,SK_V3),h=pv(e,l,SK_V4),drive=0;
  k->type=(unsigned)pv(e,l,SK_FTYPE);k->pre=(unsigned)pv(e,l,SK_PRE);k->level=pv(e,l,SK_LEVEL)*v->vel;
  float hz=cutoff_hz(pv(e,l,SK_CUTOFF));
  if(l==SL_KICK){k->coeff=decay_coeff(.05f+b*1.5f);k->coeff2=decay_coeff((.01f+b*.25f)*clamp(1-.7f*g,.1f,1));unsigned n=samples(d*.01f);k->step=n?1.f/n:1;k->freq=40+a*120;k->sweep=k->freq*g*4;drive=h;k->drive_on=1;}
  else if(l==SL_SNARE){k->coeff=decay_coeff(.03f+b*.4f);k->coeff2=decay_coeff(.02f+b*.2f);unsigned n=samples(g*.01f);k->step=n?1.f/n:1;k->freq=180+a*420;k->mix=d;drive=h;k->drive_on=1;}
  else if(l==SL_CLAP){k->coeff=decay_coeff(.04f+b*.6f);k->coeff2=decay_coeff(.005f+(1-d)*.02f);hz=hz*(.5f+a*1.5f);drive=g;}
  else if(l==SL_HAT||l==SL_CRASH){int hat=l==SL_HAT;k->coeff=decay_coeff(hat?.01f+b*1.49f:.2f+b*3);k->step=1.f/samples(hat?.001f:.002f);k->freq=hat?100+a*11900:80+a*9000;k->harm=(hat?5:6)+d*3;
   k->idx=((hat?10:12)+d*20)*.159154943f;k->idx-=(float)(int)k->idx;k->alpha=exp2fast(-6.28318531f*(4000+7313.7085f*v->env)*1.442695041f/FE_RATE);drive=g;}
  else if(l==SL_PERC1){k->coeff=decay_coeff(.05f+b*1.5f)*(.5f+(1-d)*.45f);k->freq=80+a*6000;k->mix=.3f+d*.7f;drive=g;
   unsigned len=(unsigned)(FE_RATE/k->freq+.5f);if(len<2)len=2;if(len>SD_KS_LINE-1)len=SD_KS_LINE-1;e->ks_len=len;if(e->ks_pos>=len)e->ks_pos%=len;}
  else if(l==SL_PERC2){k->coeff=decay_coeff(.001f+b);k->freq=60+a*520;k->idx=(30*d+5)*.159154943f;drive=g;}
  else {float dur=sample_duration(&v->smp);if(!dur){v->live=0;live&=~(1u<<l);continue;}float at=b*dur,dt=d*(dur-at);unsigned n=samples(at);
   k->step=n?1.f/n:1;k->coeff=dt>0?decay_coeff(dt):0;k->freq=exp2fast((a-.5f)*2)*(float)v->smp.rate/FE_RATE;drive=g;}
  if(l!=SL_KICK&&l!=SL_SNARE){k->drive_on=drive>0;}k->drive=1+drive*8;filter_coeff(k,hz,pv(e,l,SK_RES));
  /* Sample lanes: a low-pass (Moog or SVF) fully open, or a high-pass fully down,
   * bypasses the filter, so a sample plays unfiltered. Synth lanes keep the
   * desktop behaviour (their factory sounds were tuned with it). */
  {float c=pv(e,l,SK_CUTOFF);k->open=l>=SD_SYNTH&&((k->type<=1&&c>=1)||(k->type==2&&c<=0));}
 }
 for(unsigned n=0;n<frames;n++){float sum=0;
  for(unsigned l=0;l<SD_LANES;l++){if(!(live&(1u<<l)))continue;sd_lane*v=&e->lane[l];const lane_coeff*k=&c[l];float y=0;
   if(l==SL_KICK){v->phase=frac(v->phase+(k->freq+v->aux*k->sweep)*(1.f/FE_RATE));y=shape(v,sine(v->phase),k)*v->env;
    if(v->attack){v->env+=(1-v->env)*k->step;if(v->env>1)v->env=1;--v->attack;}else v->env*=k->coeff;v->aux*=k->coeff2;}
   else if(l==SL_SNARE){v->phase=frac(v->phase+k->freq*(1.f/FE_RATE));y=shape(v,sine(v->phase)*v->env*(1-k->mix)+noise(e)*v->aux*k->mix,k);
    if(v->attack){v->env+=(1-v->env)*k->step;v->aux+=(1-v->aux)*k->step;if(v->env>1)v->env=1;if(v->aux>1)v->aux=1;--v->attack;}else{v->env*=k->coeff;v->aux*=k->coeff2;}v->peak=v->env>v->aux?v->env:v->aux;}
   else if(l==SL_CLAP){unsigned t=v->count++;if(t==529||t==1058||t==1588)v->burst[t==529?1:t==1058?2:3]=1;float b=v->burst[0]+v->burst[1]+v->burst[2]+v->burst[3];
    for(unsigned i=0;i<4;i++){v->burst[i]*=k->coeff2;}y=shape(v,noise(e)*v->env*b,k);v->env*=k->coeff;v->peak=v->env;}
   else if(l==SL_HAT||l==SL_CRASH){float x=metal(v,k),hp=k->alpha*(v->hpy+x-v->hpx);v->hpx=x;v->hpy=hp;y=shape(v,hp*v->env,k);
    if(v->attack){v->env+=(1-v->env)*k->step;if(v->env>1)v->env=1;--v->attack;}else v->env*=k->coeff;v->peak=v->env;}
   else if(l==SL_PERC1){unsigned i=e->ks_pos,j=i+1>=e->ks_len?0:i+1;float x=e->ks[i],excite=0;if(v->attack){excite=noise(e)*k->mix;--v->attack;}
    e->ks[i]=(x+e->ks[j])*.5f*k->coeff+excite;e->ks_pos=j;y=shape(v,x,k);v->peak=absf(x)>v->peak*.9995f?absf(x):v->peak*.9995f;if(v->attack)v->peak=1;}
   else if(l==SL_PERC2){float m=sine(v->mphase)*k->idx;y=shape(v,sine(v->phase+m)*v->env,k);v->phase=frac(v->phase+k->freq*(1.f/FE_RATE));v->mphase=frac(v->mphase+k->freq*(1.f/FE_RATE));v->env*=k->coeff;v->peak=v->env;}
   else {const sd_sample*s=&v->smp;unsigned i=(unsigned)v->pos;if(i+1>=s->frames){v->live=0;continue;}float t=v->pos-i,a0,a1;
    if(s->bits==4){while(v->ad_frame<i+1)ad_next(v);a0=v->ad_s0;a1=v->ad_s1;}else{a0=fe_sample_at(s,i);a1=fe_sample_at(s,i+1);}
    float x=(e->vintage?a0:a0+(a1-a0)*t)*s->gain;
    y=shape(v,x*v->env,k);v->pos+=k->freq;if(v->attack){v->env+=(1-v->env)*k->step;if(v->env>1)v->env=1;--v->attack;}else v->env*=k->coeff;v->peak=v->env;}
   sum+=y*k->level;
  }
  float q=sat(sum*.7f)*.25f;int32_t s=(int32_t)(q*32768);out[2*n]=out[2*n+1]=s;
 }
 for(unsigned l=0;l<SD_LANES;l++){sd_lane*v=&e->lane[l];if(!v->live)continue;float level=l==SL_KICK?v->env:v->peak;if(!v->attack&&level<2e-4f){v->live=0;v->env=v->aux=0;}}
}
