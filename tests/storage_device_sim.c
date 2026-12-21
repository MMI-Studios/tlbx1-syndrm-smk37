/* SPDX-License-Identifier: GPL-3.0-only
 * The firmware's storage protocol (src/storage_protocol.h, src/storage.c) on a
 * simulated flash, driven over stdin/stdout by tests/saved_data_test.mjs so the
 * browser client is tested against the real device code.
 *   argv[1]  device unit (as derived from the keyboard's calibration)
 *   argv[2]  "patches" to start with sample patches, "empty" for a fresh area
 * stdin: one request per line as hex bytes without F0/F7, or "LOAD <slot>".
 * stdout: one reply per line as hex bytes with F0/F7, or the patch bytes. */
#include "storage.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t memory[0x100000],reply[320];static unsigned replied,reply_n,paused;
static af_storage af_store;static unsigned af_store_device=1,af_store_claiming;
static int af_flash_read(void*u,uint32_t a,void*p,unsigned n){(void)u;assert(a<=sizeof memory&&n<=sizeof memory-a);memcpy(p,memory+a,n);return 0;}
static int erase(void*u,uint32_t a){(void)u;assert(paused&&af_store_claiming&&af_storage_range(a,4096));memset(memory+a,255,4096);return 0;}
static int program(void*u,uint32_t a,const void*p,unsigned n){(void)u;assert(paused&&af_store_claiming&&af_storage_range(a,n));memcpy(memory+a,p,n);return 0;}
static uint32_t af_store_crc_step(uint32_t c,const uint8_t*p,unsigned n){while(n--){c^=*p++;for(unsigned k=0;k<8;k++)c=(c>>1)^((0u-(c&1))&0xedb88320u);}return c;}
static unsigned af_patch_pending(void){return 0;}static void af_patch_slots_bank(unsigned bank,unsigned n){(void)bank;(void)n;}
static void af_store_pause(void){paused=1;}static void af_store_resume(void){paused=0;}
static uint32_t fm1_ticks(void){return 4321;}static void ota_frame_done(void){}
static int ota_wire_send(const uint8_t*p,unsigned n){assert(n<=sizeof reply);memcpy(reply,p,n);reply_n=n;replied=1;return 0;}
#ifdef AF_AUDIO_STORE
static uint8_t audio_memory[0xfe000-0xc2000];
void af_audio_load(unsigned slot,unsigned bytes){(void)slot;(void)bytes;}
static int audio_read_sim(void*u,uint32_t a,void*p,unsigned n){
 if(a<0xc2000||a>=0xfe000)return af_flash_read(u,a,p,n);
 assert(n<=0xfe000-a);memcpy(p,audio_memory+(a-0xc2000),n);return 0;
}
static int af_flash_erase(void*u,uint32_t a){
 (void)u;assert(paused&&af_store_claiming==3&&a>=0xc2000&&a<=0xfd000&&!(a%4096));
 memset(audio_memory+(a-0xc2000),255,4096);return 0;
}
static int af_flash_program(void*u,uint32_t a,const void*p,unsigned n){
 (void)u;assert(paused&&af_store_claiming==3&&a>=0xc2000&&a<0xfe000&&n<=0xfe000-a&&n<=256-a%256);
 memcpy(audio_memory+(a-0xc2000),p,n);return 0;
}
#define af_flash_read audio_read_sim
#endif
#include "storage_protocol.h"
#undef af_flash_read
int main(int argc,char**argv){
#ifdef AF_AUDIO_STORE
 memset(audio_memory,255,sizeof audio_memory);
#endif
 assert(argc==3);memset(memory,0x5a,sizeof memory);af_store=(af_storage){0,af_flash_read,erase,program,(uint32_t)strtoul(argv[1],0,0),0};
 paused=1;af_store_claiming=1;assert(af_storage_initialize(&af_store,af_store.unit)==0);
 if(!strcmp(argv[2],"patches")){uint8_t patch[AF_STORE_PATCH_MAX];for(unsigned slot=0;slot<64;slot+=3){for(unsigned i=0;i<sizeof patch;i++)patch[i]=(uint8_t)(slot*13+i);assert(af_storage_patch_save(&af_store,slot,patch,sizeof patch)==0);}}
 paused=0;af_store_claiming=0;
 static char line[2048];static uint8_t frame[1024];
 while(fgets(line,sizeof line,stdin)){
  if(!strncmp(line,"LOAD ",5)){uint8_t out[AF_STORE_PATCH_MAX];int n=af_storage_patch_load(&af_store,(unsigned)atoi(line+5),out,sizeof out);if(n<=0)printf("EMPTY\n");else{for(int i=0;i<n;i++)printf("%02x",out[i]);printf("\n");}fflush(stdout);continue;}
  unsigned n=0;for(char*c=line;c[0]&&c[1]&&n<sizeof frame;c+=2){unsigned v;if(sscanf(c,"%2x",&v)!=1)break;frame[n++]=(uint8_t)v;}
  replied=0;int handled=af_store_sysex(frame,n);
  if(!handled||!replied){printf("NONE\n");}else{for(unsigned i=0;i<reply_n;i++)printf("%02x",reply[i]);printf("\n");}
  fflush(stdout);}
 for(unsigned a=0;a<sizeof memory;a++)if(!af_storage_range(a,1))assert(memory[a]==0x5a);
 return 0;}
