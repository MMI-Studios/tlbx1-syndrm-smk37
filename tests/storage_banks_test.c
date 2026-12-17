/* SPDX-License-Identifier: GPL-3.0-only */
#include "storage.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static unsigned char flash[0x100000],snapshot[0x100000];
static unsigned operations,fail;
static unsigned reads,fail_read,first_erase;
static int read_flash(void*u,uint32_t a,void*p,unsigned n){(void)u;assert(a<=sizeof flash&&n<=sizeof flash-a);if(++reads==fail_read)return -1;memcpy(p,flash+a,n);return 0;}
static int erase_flash(void*u,uint32_t a){(void)u;assert(af_storage_range(a,4096)&&!(a%4096));if(!operations)first_erase=reads;if(++operations==fail)return -1;memset(flash+a,255,4096);return 0;}
static int program_flash(void*u,uint32_t a,const void*p,unsigned n){(void)u;assert(af_storage_range(a,n));if(++operations==fail)return -1;const unsigned char*b=p;for(unsigned i=0;i<n;i++){assert((flash[a+i]&b[i])==b[i]);flash[a+i]&=b[i];}return 0;}
int main(void){
 af_storage s={0,read_flash,erase_flash,program_flash,0,0};
 unsigned char data[AF_STORE_PATCH_MAX],out[1024];memset(data,7,sizeof data);memset(flash,255,sizeof flash);
 assert(af_storage_mount(&s,123)==AF_STORE_UNOWNED);
 assert(af_storage_patch_save(&s,0,data,sizeof data)==AF_STORE_UNOWNED);assert(!operations);
 flash[AF_STORE_FIRST+4095]=0;assert(af_storage_claim_erased(&s,123)==AF_STORE_UNOWNED);assert(!operations);flash[AF_STORE_FIRST+4095]=255;
 assert(!af_storage_claim_erased(&s,123));
 /* Old ungrouped patch survives the first save into its shared bucket. */
 assert(!af_storage_save(&s,0,data,sizeof data));
 assert(af_storage_patch_load(&s,0,out,sizeof out)==sizeof data&&!memcmp(out,data,sizeof data));
 for(unsigned slot=1;slot<64;slot++){memset(data,(int)slot,sizeof data);assert(!af_storage_patch_save(&s,slot,data,sizeof data));}
 for(unsigned bank=0;bank<4;bank++)assert(af_storage_patch_slots(&s,bank)==65535);
 for(unsigned slot=0;slot<64;slot++){assert(af_storage_patch_load(&s,slot,out,sizeof out)==sizeof data);for(unsigned j=0;j<sizeof data;j++)assert(out[j]==(slot?slot:7));}
 memcpy(snapshot,flash,sizeof flash);reads=operations=0;memset(data,99,sizeof data);assert(!af_storage_patch_save(&s,63,data,sizeof data));unsigned total=operations;
 /* Fail each header, CRC block and group read, including the second
  * A/B selection immediately before erase. No write may be attempted. */
 const unsigned preflight=first_erase;
 assert(preflight>4);
 for(unsigned cut=1;cut<=preflight;cut++){
  memcpy(flash,snapshot,sizeof flash);reads=operations=0;fail_read=cut;
  assert(af_storage_patch_save(&s,63,data,sizeof data)==AF_STORE_IO);
  fail_read=0;
  assert(!operations&&!memcmp(snapshot,flash,sizeof flash));
 }
 for(unsigned cut=1;cut<=total;cut++){
  memcpy(flash,snapshot,sizeof flash);operations=0;fail=cut;assert(af_storage_patch_save(&s,63,data,sizeof data)==AF_STORE_IO);fail=0;
  assert(!af_storage_mount(&s,123));
  for(unsigned slot=0;slot<64;slot++){assert(af_storage_patch_load(&s,slot,out,sizeof out)==sizeof data);for(unsigned j=0;j<sizeof data;j++)assert(out[j]==(slot?slot:7));}
 }
 memcpy(flash,snapshot,sizeof flash);assert(!af_storage_patch_save(&s,63,data,sizeof data));
 assert(af_storage_patch_load(&s,63,out,sizeof out)==sizeof data&&!memcmp(out,data,sizeof data));
 assert(af_storage_patch_load(&s,63,out,1)==AF_STORE_INVALID);
 assert(af_storage_patch_save(&s,64,data,sizeof data)==AF_STORE_INVALID);
 assert(!af_storage_range(0xc0000,1)&&!af_storage_range(0xc1000,1)&&!af_storage_range(0xff000,1));
 assert(!af_storage_range(AF_STORE_FIRST-1,2)&&!af_storage_range(AF_STORE_END-1,2));
 assert(af_storage_mount(&s,124)==AF_STORE_UNOWNED);
 for(unsigned a=0;a<sizeof flash;a++)if(!af_storage_range(a,1))assert(flash[a]==255);
 /* A corrupt grouped table is never treated as a legacy patch or overwritten. */
 assert(!af_storage_mount(&s,123));unsigned char bad[16]={0x41,0x47,0x50,0x32,1,0,0,0};
 assert(!af_storage_save(&s,0,bad,sizeof bad));
 assert(af_storage_patch_load(&s,0,out,sizeof out)==AF_STORE_INVALID);
 operations=0;assert(af_storage_patch_save(&s,0,data,sizeof data)==AF_STORE_INVALID&&!operations);
 puts("64 logical patches: legacy migration, all banks, interrupted group replacement, ownership and bounds passed");return 0;
}
