/* SPDX-License-Identifier: GPL-3.0-only
 * Shared Animate/Melodee effects, adapted at the SynDRM stereo output boundary.
 * No engine dispatch, performance-key layer or dynamic allocator is imported.
 */
#include "effects.h"
#include <stddef.h>
/* Keep buffer operations reachable in SRAM, including the cold FX reset path. */
static void *fx_memset(void *dst,int value,size_t n){unsigned char*p=dst;while(n--)*p++=(unsigned char)value;return dst;}
static void *fx_memcpy(void *dst,const void *src,size_t n){unsigned char*p=dst;const unsigned char*q=src;while(n--)*p++=*q++;return dst;}
#define memset fx_memset
#define memcpy fx_memcpy
#include "effects/tables.h"
#include "effects/helpers.h"
#ifdef AF_HARDWARE
#define FX_POOL __attribute__((section(".pool")))
#else
#define FX_POOL
#endif
#define NELEM(a) (sizeof(a)/sizeof((a)[0]))
#pragma GCC diagnostic ignored "-Wunused-function"
enum {G_BPM,G_CLOCK,G_CRATE,G_CDEPTH,G_DTIME,G_DFDBK,G_DCOLOR,G_DMIX,G_DTYPE,G_DWEAR,G_RTYPE,G_RSIZE,G_RDAMP,G_COUNT};
enum {RES_CHORUS,RES_DELAY,RES_REVERB};
enum {P_DIST};
typedef struct {int16_t p[1];int32_t dist_hp,dist_lp1,dist_lp2;} track_t;
static struct {int16_t g[G_COUNT];} song;
static track_t tracks[2];
static int16_t chorus_memory[2048] FX_POOL,delay_memory[32768] FX_POOL;
static uint32_t reverb_memory[3000] FX_POOL;
static void *resource_get(unsigned id,unsigned bytes){void *p=0;unsigned cap=0;
 if(id==RES_CHORUS){p=chorus_memory;cap=sizeof chorus_memory;}
 else if(id==RES_DELAY){p=delay_memory;cap=sizeof delay_memory;}
 else if(id==RES_REVERB){p=reverb_memory;cap=sizeof reverb_memory;}
 if(bytes>cap)return 0;
 return p;
}
static void resource_release(unsigned id){(void)id;}
#include "effects/host_fx.inc"
static int values[VF_FX_COUNT];
void vf_fx_init(void){
 memset(&fx,0,sizeof fx);memset(&hl,0,sizeof hl);memset(&dl,0,sizeof dl);
 memset(tracks,0,sizeof tracks);memset(values,0,sizeof values);values[VF_LEVEL]=104;
 memset(chorus_memory,0,sizeof chorus_memory);memset(delay_memory,0,sizeof delay_memory);memset(reverb_memory,0,sizeof reverb_memory);
 memset(rev_hold_comb,0,sizeof rev_hold_comb);memset(rev_hold_ap,0,sizeof rev_hold_ap);
 rev_hold_dc=rev_hold_size=rev_hold_damp=0;cho_idle=rev_scan=0;
 cho_buf=dly_buf=rev_comb=0;rev_memory=0;
 memset(&song,0,sizeof song);song.g[G_BPM]=120;song.g[G_CRATE]=40;song.g[G_CDEPTH]=60;
 song.g[G_DTIME]=11;song.g[G_DFDBK]=50;song.g[G_DCOLOR]=51;song.g[G_DMIX]=85;
 song.g[G_DTYPE]=1;song.g[G_DWEAR]=64;song.g[G_RTYPE]=0;song.g[G_RSIZE]=90;song.g[G_RDAMP]=60;
}
int vf_fx_get(unsigned p){return p<VF_FX_COUNT?values[p]:0;}
int vf_fx_set(unsigned p,int v){if(p>=VF_FX_COUNT||v<(p==VF_PAN?-64:0)||v>(p==VF_PAN?63:127))return 0;values[p]=v;return 1;}
void vf_fx_process(int32_t *out,unsigned n,unsigned bpm){
 if(n>CTL)return;
 song.g[G_BPM]=(int16_t)bpm;
 int32_t l[CTL],r[CTL],c[CTL],d[CTL],rv[CTL],wet[CTL];
 for(unsigned i=0;i<n;i++){l[i]=out[i*2];r[i]=out[i*2+1];}
 tracks[0].p[P_DIST]=tracks[1].p[P_DIST]=(int16_t)values[VF_DIST];
 track_dist(&tracks[0],l,n);track_dist(&tracks[1],r,n);
 /* Normalize Animate's level curve at its default 104: default dry output
  * stays at the engine's conservative dry level instead of getting louder. */
 int32_t level=LEVEL_Q12[values[VF_LEVEL]]*4096/LEVEL_Q12[104];
 int pan=values[VF_PAN];int gl=pan>0?4096-pan*4096/63:4096;
 int gr=pan<0?4096+pan*64:4096;
 for(unsigned i=0;i<n;i++){
  l[i]=(int32_t)((int64_t)l[i]*level>>12);r[i]=(int32_t)((int64_t)r[i]*level>>12);
  int32_t mono=(l[i]+r[i])/2;
  c[i]=mono*values[VF_CHORUS]/127;d[i]=mono*values[VF_DELAY]/127;rv[i]=mono*values[VF_REVERB]/127;
  l[i]=l[i]*gl/4096;r[i]=r[i]*gr/4096;
 }
 fx_buses(c,d,rv,wet,n);if(hl.side)rev_side_mix(l,r,n);if(dl.side)dly_side_mix(l,r,n);
 for(unsigned i=0;i<n;i++){out[i*2]=clamp(l[i]+wet[i],-24576,24576);out[i*2+1]=clamp(r[i]+wet[i],-24576,24576);}
}
