/* SPDX-License-Identifier: GPL-3.0-only */
/* Included by runtime.c. First four bytes are enable, route, rate and slew ms. */
static uint8_t g8[68];
static unsigned g8_sel,g8_head,g8_free;
static float g8_gain;
static int g8_valid(unsigned i,unsigned v){
 return i<68&&v<=(i<2?1:i==2?4:i==3?100:15);
}
static void g8_init(void){
 g8_sel=g8_head=g8_free=0;g8_gain=1;
 g8[0]=g8[1]=g8[2]=0;g8[3]=6;
 for(unsigned i=4;i<68;i++)g8[i]=15;
}
static void g8_factory(unsigned id){
 static const char grooves[16][17]={
  "FCA0F080FA00F060","FFFEC8A0FFFFD960","F030B0F040E0F00A","0ACFF80F00BFFFF0",
  "F0B0F05FF080F030","F00FF000F0C00FF0","F740CF90F7400AFF","F000E0F00B00F0C0",
  "FFFFECAB89ACEFFF","F0AA00FFC000F0FF","F80F00F8A00F00CA","FFF0FC80FFFA0AEF",
  "F06F0A00F0B0F09F","CCFFFF80AFFFFC60","F0C000F0A000F0C0","FFFFFA60FF800F00"
 };
 unsigned bank=id/16;
 g8[0]=0;g8[1]=0;
 g8[2]=bank==2?0:(id%5==2?2:id%2);
 g8[3]=bank==2?48:bank==1?2:7;
 for(unsigned i=0;i<64;i++){
  unsigned bar=i/16,k=i%16;
  char c=grooves[((id%16)+bank*3)%16][k];
  unsigned level=c<='9'?c-'0':c-'A'+10;
  // Keep ambient tails audible. Open the second phrase and chop the turnaround.
  if(bar==1&&k>=12)level=15;
  if(bar==2&&k%4==2)level=(steps[SL_KICK][i]||steps[SL_SAMPLE][i])?15:4;
  if(bar==3&&k>=10)level=k%2?0:15-(k-10);
  g8[4+i]=bank==2?7+level/2:level;
 }
 g8_sel=0;
}
static __attribute__((section(".dsp_text"),noinline)) void g8_process(int32_t *out,unsigned n,unsigned step){
 if(!g8[0]&&g8_gain==1)return;
 unsigned mult=1u<<g8[2];
 unsigned phase=playing?(position%64)*step+(clock_wait?0:elapsed):g8_free;
 unsigned scaled=phase*mult;
 unsigned index=scaled/step,rem=scaled%step;
 float alpha=g8[3]?1000.f/(FE_RATE*g8[3]):1.f;
 for(unsigned i=0;i<n;i++){
  g8_head=index&63;
  float target=g8[0]?g8[4+g8_head]*(1.f/15):1;
  float previous=g8_gain;
  g8_gain+=(target-g8_gain)*alpha;
  if(!g8[0]&&(g8_gain>.9999f||g8_gain==previous))g8_gain=1;
  out[2*i]=(int32_t)(out[2*i]*g8_gain);
  out[2*i+1]=(int32_t)(out[2*i+1]*g8_gain);
  if((!playing||!clock_wait)&&(rem+=mult)>=step){rem-=step;index++;}
 }
 g8_free=(phase+n)%(step*64);
}
static void g8_edit(unsigned k,int d){
 if(k==5){g8_sel=(g8_sel+64+16*(d%4))%64;return;}
 if(k>4)return;
 if(k==3)g8_sel=(g8_sel+64+d%64)%64;
 else{
  unsigned i=k==0?0:k==1?2:k==2?3:4+g8_sel;
  int v=g8[i]+d,hi=i==0?1:i==2?4:i==3?100:15;
  g8[i]=v<0?0:v>hi?hi:v;dirty=1;
 }
}
