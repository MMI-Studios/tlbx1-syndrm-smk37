/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared mono capture at engine rate, stereo grain return before track FX. */
enum {GR_ON,GR_MIX,GR_RATE,GR_SIZE,GR_PITCH,GR_SHAPE,GR_SPRAY,GR_FREEZE,
      GR_JITTER,GR_VAR,GR_WIDTH,GR_FB,GR_POS,GR_REVERSE,GR_COUNT};
static const uint8_t gr_default[GR_COUNT]={0,50,24,60,36,70,15,0, 0,0,85,0,30,0};
static const uint8_t gr_max[GR_COUNT]={1,100,64,225,72,100,100,1, 90,90,100,95,100,1};
static const char*const gr_label[GR_COUNT]={"GRANULATOR","MIX %","RATE HZ","SIZE MS","PITCH ST","CONTOUR %","SPRAY %","FREEZE",
 "RATE RAND %","SIZE RAND %","WIDTH %","FEEDBACK %","POSITION %","REVERSE"};
static uint8_t gr[GR_COUNT];
static unsigned budget=12;
#define RING 16384u
static int16_t history[RING] __attribute__((section(".pool")));
typedef struct {float pos,speed,phase,inc,left,right;} grain;
static grain cloud[24];
// Preserve slot summation order and let existing grains finish after budget cuts.
static uint8_t active_slots[24];
static unsigned active_count;
static unsigned writer,filled,until,seed;
static float feedback;
static int gr_valid(unsigned i,unsigned v){
 return i<GR_COUNT&&v<=gr_max[i]&&v>=(i==GR_RATE?1:i==GR_SIZE?4:0);
}
static void gr_reset(void){
 active_count=writer=filled=until=0;seed=0x95347;feedback=0;
 for(unsigned i=0;i<24;i++)cloud[i].inc=0;
}
static void devices_reset(void){
 g8_init();gr_reset();
 for(unsigned i=0;i<GR_COUNT;i++)gr[i]=gr_default[i];
}
static void gr_edit(unsigned i,int d){
 if(i>=GR_COUNT)return;
 int lo=i==GR_RATE?1:i==GR_SIZE?4:0,v=gr[i]+d;
 gr[i]=v<lo?lo:v>gr_max[i]?gr_max[i]:v;
 if(i==GR_ON&&!gr[i])gr_reset();
 dirty=1;
}
static inline float scatter(void){
 seed=1664525u*seed+1013904223u;
 return (seed>>8)*(1.f/8388608)-1;
}
static inline float bounded(float v){return v>32767?32767:v< -32768?-32768:v;}
static __attribute__((section(".dsp_text"),noinline)) void gr_spawn(void){
 until=(unsigned)((FE_RATE/gr[GR_RATE])*(1+scatter()*.01f*gr[GR_JITTER]));
 unsigned j=0;
 while(j<budget&&cloud[j].inc)j++;
 if(j==budget)return;
 // The first free slot has exactly j live predecessors.
 for(unsigned k=active_count;k>j;k--)active_slots[k]=active_slots[k-1];
 active_slots[j]=j;
 active_count++;
 grain*g=cloud+j;
 float back=(gr[GR_POS]+scatter()*gr[GR_SPRAY])*.01f;
 back=back<0?0:back>1?1:back;
 g->pos=writer+RING-2-back*(filled-2);
 if(g->pos>=RING)g->pos-=RING;
 float speed=1;
 int semi=gr[GR_PITCH]-36;
 for(int k=0;k<semi;k++)speed*=1.059463094f;
 for(int k=0;k>semi;k--)speed*=.943874313f;
 g->speed=gr[GR_REVERSE]?-speed:speed;
 float pan=scatter()*.01f*gr[GR_WIDTH];
 g->left=1-pan;g->right=1+pan;
 g->phase=0;
 g->inc=1.f/(88.2f*gr[GR_SIZE]*(1+scatter()*.01f*gr[GR_VAR]));
}
static __attribute__((section(".dsp_text"),noinline)) void gr_process(int32_t*out,unsigned n){
 float mix=gr[GR_MIX]*.01f,fb=gr[GR_FB]*.01f;
 float slope=2.f/(1.01f-.01f*gr[GR_SHAPE]);
 float dry=1-mix;
 for(unsigned i=0;i<n;i++,out+=2){
  // On an empty frozen patch capture one initial loop before holding.
  if(!gr[GR_FREEZE]||(filled<RING&&(filled||out[0]||out[1]))){
   history[writer]=(int16_t)bounded((out[0]+out[1])*.5f+fb*feedback);
   writer=(writer+1)&(RING-1);
   if(filled<RING)filled++;
  }
  if(filled>=2&&!until)gr_spawn();
  if(until)until--;
  float l=0,r=0,weight=0;
  for(unsigned j=0;j<active_count;){
   grain*g=cloud+active_slots[j];
   unsigned a=(unsigned)g->pos,b=(a+1)&(RING-1);
   float x=history[a],y=history[b];
   if(filled<RING){
    if(a>=filled)x=0;
    if(b>=filled)y=0;
   }
   float w=(g->phase<.5f?g->phase:1-g->phase)*slope;
   if(w>1)w=1;
   float v=(x+(y-x)*(g->pos-a))*w;
   l+=v*g->left;r+=v*g->right;weight+=w;
   g->phase+=g->inc;
   if(g->phase>=1){
    g->inc=0;
    active_count--;
    for(unsigned k=j;k<active_count;k++)active_slots[k]=active_slots[k+1];
    continue;
   }
   j++;
   g->pos+=g->speed;
   if(g->pos>=RING)g->pos-=RING;
   if(g->pos<0)g->pos+=RING;
  }
  float gain=weight>1?1/weight:1;
  feedback=(l+r)*.5f*gain;
  out[0]=(int32_t)bounded(out[0]*dry+l*gain*mix);
  out[1]=(int32_t)bounded(out[1]*dry+r*gain*mix);
 }
}
