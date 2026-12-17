#include "storage.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static uint8_t memory[0x100000],reply[320];static unsigned erases,programs,paused;
static af_storage af_store;static unsigned af_store_device=1,af_store_claiming;
static int af_flash_read(void*u,uint32_t a,void*p,unsigned n){(void)u;assert(a<=sizeof memory&&n<=sizeof memory-a);memcpy(p,memory+a,n);return 0;}
static int erase(void*u,uint32_t a){(void)u;assert(paused&&af_store_claiming&&af_storage_range(a,4096));erases++;memset(memory+a,255,4096);return 0;}
static int program(void*u,uint32_t a,const void*p,unsigned n){(void)u;assert(paused&&af_store_claiming&&af_storage_range(a,n));programs++;memcpy(memory+a,p,n);return 0;}
static uint32_t af_store_crc_step(uint32_t c,const uint8_t*p,unsigned n){while(n--){c^=*p++;for(unsigned k=0;k<8;k++)c=(c>>1)^((0u-(c&1))&0xedb88320u);}return c;}
static unsigned af_patch_pending(void){return 0;}static void af_patch_slots_bank(unsigned bank,unsigned n){(void)bank;(void)n;}
static void af_store_pause(void){paused=1;}static void af_store_resume(void){paused=0;}
static uint32_t fm1_ticks(void){return 1234;}static void ota_frame_done(void){}
static int ota_wire_send(const uint8_t*p,unsigned n){assert(n<=sizeof reply);memcpy(reply,p,n);return 0;}
#include "storage_protocol.h"
static unsigned command(unsigned cmd,const uint32_t*v,unsigned count){uint8_t p[32]={125,77,70,1,0,1,0};p[4]=cmd;for(unsigned i=0;i<count;i++)af_put7(p+7+i*5,v[i]);assert(af_store_sysex(p,7+count*5));return reply[8];}
int main(void){memset(memory,0x5a,sizeof memory);af_store=(af_storage){0,af_flash_read,erase,program,77,0};assert(command(1,0,0)==0);assert(!erases&&!programs);
 assert(command(2,0,0)==0);uint32_t nonce=af_backup.nonce;uint32_t provision[4]={nonce,0,AF_BACKUP_BYTES,0x434f4e46};assert(command(4,provision,4)==3);assert(!erases);
 uint32_t rd[3]={nonce+1,0,128};assert(command(3,rd,3)==3);rd[0]=nonce;rd[1]=128;assert(command(3,rd,3)==3);assert(!erases);
 for(unsigned off=0;off<AF_BACKUP_BYTES;off+=128){rd[1]=off;assert(command(3,rd,3)==0);}assert(!erases&&!programs);
 provision[1]=(~af_backup.crc)^1;assert(command(4,provision,4)==3);assert(!erases);
 provision[1]=~af_backup.crc;memory[AF_STORE_FIRST]^=1;assert(command(4,provision,4)==5);assert(!erases);memory[AF_STORE_FIRST]^=1;
 assert(command(2,0,0)==0);rd[0]=provision[0]=af_backup.nonce;for(unsigned off=0;off<AF_BACKUP_BYTES;off+=128){rd[1]=off;assert(command(3,rd,3)==0);}provision[1]=~af_backup.crc;
 assert(command(4,provision,4)==0);assert(erases==AF_STORE_SLOTS*2u+1u&&programs==1&&af_store.mounted&&!paused);assert(command(4,provision,4)==3);assert(erases==AF_STORE_SLOTS*2u+1u);
 for(unsigned a=0;a<sizeof memory;a++)if(!af_storage_range(a,1))assert(memory[a]==0x5a);
 /* Restore: real patches, backed up, then the area re-owned as another keyboard
  * would see it; the backup streams marker-first and every patch comes back. */
 {static uint8_t image[AF_BACKUP_BYTES],patch[AF_STORE_PATCH_MAX],back[AF_STORE_PATCH_MAX];
  paused=1;af_store_claiming=1;for(unsigned slot=0;slot<64;slot+=5){for(unsigned i=0;i<sizeof patch;i++)patch[i]=(uint8_t)(slot*7+i);assert(af_storage_patch_save(&af_store,slot,patch,sizeof patch)==0);}paused=0;af_store_claiming=0;
  memcpy(image,memory+AF_STORE_FIRST,AF_STORE_SLOTS*2u*4096u);memcpy(image+AF_STORE_SLOTS*2u*4096u,memory+AF_STORE_MARKER,4096);
  paused=1;af_store_claiming=1;assert(af_storage_initialize(&af_store,99)==0);paused=0;af_store_claiming=0;assert(af_store.mounted&&af_store.unit==99&&af_storage_patch_load(&af_store,5,back,sizeof back)<=0);
  static uint8_t stream[AF_BACKUP_BYTES];memcpy(stream,image+AF_STORE_SLOTS*2u*4096u,4096);memcpy(stream+4096,image,AF_STORE_SLOTS*2u*4096u);
  uint32_t whole=~af_store_crc_step(~0u,stream,sizeof stream);
  static uint8_t wire[300];
  #define CHUNK(nonce,off,size,flip) do{memset(wire,0,sizeof wire);wire[0]=125;wire[1]=77;wire[2]=70;wire[3]=1;wire[4]=6;wire[5]=2;uint32_t vv[4]={nonce,off,size,~af_store_crc_step(~0u,stream+(off),size)};for(unsigned k=0;k<4;k++)af_put7(wire+7+k*5,vv[k]);for(unsigned k=0;k<size;k++){uint8_t b=stream[(off)+k]^((flip)&&k==0?1:0);wire[27+k*2]=b&127;wire[28+k*2]=b>>7;}assert(af_store_sysex(wire,27+size*2));}while(0)
  uint32_t begin[3]={AF_BACKUP_BYTES,whole,0x434f4e46};assert(command(5,begin,3)==3); /* wrong confirmation */
  begin[2]=0x52455354;assert(command(5,begin,3)==0);uint32_t rn=af_restore.nonce;unsigned e0=erases;
  CHUNK(rn+1,0,128,0);assert(reply[8]==3);CHUNK(rn,128,128,0);assert(reply[8]==3);CHUNK(rn,0,128,1);assert(reply[8]==3);assert(erases==e0&&af_restore.offset==0);
  for(unsigned off=0;off<AF_BACKUP_BYTES;off+=128){CHUNK(rn,off,128,0);assert(reply[8]==0);if(off==0){CHUNK(rn,0,128,0);assert(reply[8]==0);}} /* one resent chunk is accepted */
  assert(af_store.mounted&&af_store.unit==99&&!paused&&!af_restore.ready);
  for(unsigned slot=0;slot<64;slot+=5){for(unsigned i=0;i<sizeof patch;i++)patch[i]=(uint8_t)(slot*7+i);assert(af_storage_patch_load(&af_store,slot,back,sizeof back)==(int)sizeof patch&&!memcmp(back,patch,sizeof patch));}
  /* Another firmware's backup (different owner) is refused before anything is written. */
  stream[0]^=0x08;whole=~af_store_crc_step(~0u,stream,sizeof stream);begin[1]=whole;assert(command(5,begin,3)==0);rn=af_restore.nonce;e0=erases;unsigned p0=programs;
  for(unsigned off=0;off<4096;off+=128){CHUNK(rn,off,128,0);if(off<3968)assert(reply[8]==0);}assert(reply[8]==7&&erases==e0&&programs==p0&&!af_restore.ready);
  CHUNK(rn,4096,128,0);assert(reply[8]==3);
  for(unsigned a=0;a<sizeof memory;a++)if(!af_storage_range(a,1))assert(memory[a]==0x5a);}
 puts("storage protocol incomplete/nonce/CRC/change gates, full backup, guarded provision and marker-first restore passed");return 0;}
