/* SPDX-License-Identifier: GPL-3.0-only
 * Adapted from Melodee storage.c / melodee_smk_store.c root-last commits.
 * Copyright (C) 2026 Leo Kuroshita, Hugelton Instruments (original store).
 * Shared SMK patch bank with instrument-specific ownership. */
#include "storage.h"
#include <string.h>
#define AF_ROOT 0x31504641u
#define AF_LAYOUT 0x20261210u
typedef struct {uint32_t magic,slot,seq,bytes,crc,unit,reserved,hcrc;} af_store_header;
_Static_assert(sizeof(af_store_header)==32,"flash header size");
static uint32_t crc_step(uint32_t c,const void*data,unsigned bytes){const uint8_t*p=data;while(bytes--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return c;}
static uint32_t crc(const void*p,unsigned n){return~crc_step(~0u,p,n);}
int af_storage_range(uint32_t a,unsigned n){return n&&((a>=AF_STORE_FIRST&&a<AF_STORE_END&&n<=AF_STORE_END-a)||(a>=AF_STORE_MARKER&&a<AF_STORE_MARKER+4096&&n<=AF_STORE_MARKER+4096-a));}
static uint32_t address(unsigned slot,unsigned copy){return AF_STORE_FIRST+(slot*2+copy)*4096;}
static int valid(af_storage*s,unsigned slot,unsigned copy,af_store_header*out){af_store_header h;uint8_t block[256];uint32_t a=address(slot,copy),c=~0u;
 if(s->read(s->user,a,&h,sizeof h))return AF_STORE_IO;
 if(h.magic!=AF_ROOT||h.slot!=slot||h.unit!=s->unit||!h.bytes||h.bytes>AF_STORE_MAX||h.hcrc!=crc(&h,28))return 0;
 for(unsigned off=0;off<h.bytes;){unsigned n=h.bytes-off;if(n>sizeof block)n=sizeof block;if(s->read(s->user,a+256+off,block,n))return AF_STORE_IO;c=crc_step(c,block,n);off+=n;}
 if(~c!=h.crc)return 0;if(out)*out=h;return 1;}
static int current(af_storage*s,unsigned slot,af_store_header*out){af_store_header a,b;int va=valid(s,slot,0,&a),vb=valid(s,slot,1,&b);
 /* An unreadable copy could be newer than its readable sibling. */
 if(va<0||vb<0)return AF_STORE_IO;
 if(!va&&!vb)return AF_STORE_EMPTY;
 int copy=vb&&(!va||(b.seq!=a.seq&&b.seq-a.seq<0x80000000u));if(out)*out=copy?b:a;return copy;}
int af_storage_mount(af_storage*s,uint32_t unit){af_store_header h;s->mounted=0;s->unit=unit;if(!s->read||!s->erase||!s->program)return AF_STORE_INVALID;if(s->read(s->user,AF_STORE_MARKER,&h,sizeof h))return AF_STORE_IO;if(h.magic!=AF_OWNER||h.slot!=AF_LAYOUT||h.unit!=unit||h.bytes!=AF_STORE_SLOTS||h.hcrc!=crc(&h,28))return AF_STORE_UNOWNED;s->mounted=1;return AF_STORE_OK;}
int af_storage_initialize(af_storage*s,uint32_t unit){s->mounted=0;s->unit=unit;if(!s->read||!s->erase||!s->program)return AF_STORE_INVALID;
 if(s->erase(s->user,AF_STORE_MARKER))return AF_STORE_IO;
 uint8_t check[256];for(unsigned a=AF_STORE_FIRST;a<AF_STORE_END;a+=4096){if(s->erase(s->user,a))return AF_STORE_IO;for(unsigned off=0;off<4096;off+=256){if(s->read(s->user,a+off,check,256))return AF_STORE_IO;for(unsigned i=0;i<256;i++)if(check[i]!=255)return AF_STORE_IO;}}
 af_store_header h={AF_OWNER,AF_LAYOUT,1,AF_STORE_SLOTS,0,unit,0,0};h.hcrc=crc(&h,28);if(s->program(s->user,AF_STORE_MARKER,&h,sizeof h))return AF_STORE_IO;return af_storage_mount(s,unit);}
int af_storage_claim_erased(af_storage*s,uint32_t unit){uint8_t block[256];s->mounted=0;s->unit=unit;
 if(!s->read||!s->program)return AF_STORE_INVALID;
 for(unsigned sector=0;sector<AF_STORE_SLOTS*2u+1u;sector++){uint32_t a=sector==AF_STORE_SLOTS*2u?AF_STORE_MARKER:AF_STORE_FIRST+sector*4096;for(unsigned off=0;off<4096;off+=256){if(s->read(s->user,a+off,block,256))return AF_STORE_IO;for(unsigned i=0;i<256;i++)if(block[i]!=255)return AF_STORE_UNOWNED;}}
 af_store_header h={AF_OWNER,AF_LAYOUT,1,AF_STORE_SLOTS,0,unit,0,0};h.hcrc=crc(&h,28);if(s->program(s->user,AF_STORE_MARKER,&h,sizeof h))return AF_STORE_IO;return af_storage_mount(s,unit);}
unsigned af_storage_slots(af_storage*s){if(!s->mounted)return 0;unsigned mask=0;for(unsigned slot=0;slot<AF_STORE_SLOTS;slot++)if(current(s,slot,0)>=0)mask|=1u<<slot;return mask;}
int af_storage_save(af_storage*s,unsigned slot,const void*data,unsigned bytes){if(!s->mounted)return AF_STORE_UNOWNED;if(slot>=AF_STORE_SLOTS||!data||!bytes||bytes>AF_STORE_MAX)return AF_STORE_INVALID;
 af_store_header old;int copy=current(s,slot,&old);if(copy==AF_STORE_IO)return AF_STORE_IO;
 uint32_t a=address(slot,copy==0?1:0);uint8_t verify[256];if(s->erase(s->user,a))return AF_STORE_IO;
 for(unsigned off=0;off<bytes;){unsigned n=bytes-off;if(n>256)n=256;if(s->program(s->user,a+256+off,(const uint8_t*)data+off,n)||s->read(s->user,a+256+off,verify,n)||memcmp(verify,(const uint8_t*)data+off,n))return AF_STORE_IO;off+=n;}
 af_store_header h={AF_ROOT,slot,copy<0?1:old.seq+1,bytes,crc(data,bytes),s->unit,0,0};h.hcrc=crc(&h,28);
 if(s->program(s->user,a,&h,sizeof h)||valid(s,slot,copy==0?1:0,0)!=1)return AF_STORE_IO;return AF_STORE_OK;}
#define AF_SETTING 0x53504641u
typedef struct {uint32_t magic,key,value,crc;} af_setting_record;
_Static_assert(sizeof(af_setting_record)==16,"setting record size");
static int setting_ok(const af_setting_record*r){return r->magic==AF_SETTING&&r->crc==crc(r,12);}
static int setting_blank(const af_setting_record*r){return r->magic==~0u&&r->key==~0u&&r->value==~0u&&r->crc==~0u;}
/* Returns index of first blank record (AF_SETTING_RECORDS when full), negative on I/O error. */
static int setting_scan(af_storage*s,uint32_t key,uint32_t*value,unsigned*found){af_setting_record r[16];*found=0;
 for(unsigned i=0;i<AF_SETTING_RECORDS;i+=16){if(s->read(s->user,AF_STORE_MARKER+256+i*16,r,sizeof r))return AF_STORE_IO;
  for(unsigned k=0;k<16;k++){if(setting_blank(&r[k]))return(int)(i+k);if(setting_ok(&r[k])&&r[k].key==key){*value=r[k].value;*found=1;}}}
 return(int)AF_SETTING_RECORDS;}
int af_storage_setting_load(af_storage*s,uint32_t key,uint32_t*value){if(!s->mounted)return AF_STORE_UNOWNED;if(!value)return AF_STORE_INVALID;unsigned found;uint32_t v=0;int at=setting_scan(s,key,&v,&found);if(at<0)return at;if(!found)return AF_STORE_EMPTY;*value=v;return AF_STORE_OK;}
int af_storage_setting_save(af_storage*s,uint32_t key,uint32_t value){if(!s->mounted)return AF_STORE_UNOWNED;unsigned found;uint32_t old=0;int at=setting_scan(s,key,&old,&found);if(at<0)return at;if(found&&old==value)return AF_STORE_OK;
 if(at>=(int)AF_SETTING_RECORDS){af_store_header h;if(s->read(s->user,AF_STORE_MARKER,&h,sizeof h))return AF_STORE_IO;
  /* Full log: erase and immediately restore the verified ownership header first. */
  if(s->erase(s->user,AF_STORE_MARKER)||s->program(s->user,AF_STORE_MARKER,&h,sizeof h)||af_storage_mount(s,s->unit))return AF_STORE_IO;
  at=0;}
 af_setting_record r={AF_SETTING,key,value,0},check;r.crc=crc(&r,12);uint32_t a=AF_STORE_MARKER+256+(uint32_t)at*16;
 if(s->program(s->user,a,&r,sizeof r)||s->read(s->user,a,&check,sizeof check)||memcmp(&r,&check,sizeof r))return AF_STORE_IO;
 return AF_STORE_OK;}
int af_storage_load(af_storage*s,unsigned slot,void*data,unsigned capacity){if(!s->mounted)return AF_STORE_UNOWNED;if(slot>=AF_STORE_SLOTS||!data)return AF_STORE_INVALID;af_store_header h;int copy=current(s,slot,&h);if(copy<0)return copy;if(h.bytes>capacity)return AF_STORE_INVALID;if(s->read(s->user,address(slot,copy)+256,data,h.bytes))return AF_STORE_IO;return(int)h.bytes;}
/* Logical patches share a physical A/B record. The previous committed group
 * remains intact until every replacement byte and its root are verified. */
#define AF_GROUP_MAGIC 0x32504741u
#define AF_GROUP_MEMBERS (64u/AF_STORE_SLOTS)
#define AF_GROUP_HEADER (8u+AF_GROUP_MEMBERS*4u)
static uint8_t af_group_old[AF_STORE_MAX],af_group_new[AF_STORE_MAX];
static uint16_t get16(const uint8_t*p){return(uint16_t)(p[0]|((unsigned)p[1]<<8));}
static void put16(uint8_t*p,unsigned n){p[0]=(uint8_t)n;p[1]=(uint8_t)(n>>8);}
static int group_decode(unsigned bytes,unsigned lengths[AF_GROUP_MEMBERS],unsigned offsets[AF_GROUP_MEMBERS]){
 uint32_t magic=0;if(bytes>=4)memcpy(&magic,af_group_old,4);
 memset(lengths,0,sizeof(unsigned)*AF_GROUP_MEMBERS);
 if(magic!=AF_GROUP_MAGIC){if(!bytes||bytes>AF_STORE_PATCH_MAX)return AF_STORE_INVALID;lengths[0]=bytes;offsets[0]=0;return 0;}
 if(bytes<AF_GROUP_HEADER||get16(af_group_old+4)!=1||get16(af_group_old+6)!=AF_GROUP_MEMBERS)return AF_STORE_INVALID;
 unsigned end=AF_GROUP_HEADER;
 for(unsigned i=0;i<AF_GROUP_MEMBERS;i++){unsigned off=get16(af_group_old+8+i*4),n=get16(af_group_old+10+i*4);
  if(n>AF_STORE_PATCH_MAX||off!=end||n>bytes-end)return AF_STORE_INVALID;offsets[i]=off;lengths[i]=n;end+=n;}
 return end==bytes?0:AF_STORE_INVALID;
}
int af_storage_patch_load(af_storage*s,unsigned slot,void*data,unsigned capacity){
 if(slot>=64||!data)return AF_STORE_INVALID;
 int n=af_storage_load(s,slot%AF_STORE_SLOTS,af_group_old,sizeof af_group_old);if(n<0)return n;
 unsigned sizes[AF_GROUP_MEMBERS],offsets[AF_GROUP_MEMBERS];if(group_decode((unsigned)n,sizes,offsets))return AF_STORE_INVALID;
 unsigned i=slot/AF_STORE_SLOTS;if(!sizes[i])return AF_STORE_EMPTY;if(sizes[i]>capacity)return AF_STORE_INVALID;
 memcpy(data,af_group_old+offsets[i],sizes[i]);return(int)sizes[i];
}
static int af_patch_replace(af_storage*s,unsigned slot,const void*data,unsigned bytes){
 if(slot>=64||!data||bytes>AF_STORE_PATCH_MAX)return AF_STORE_INVALID;
 unsigned sizes[AF_GROUP_MEMBERS]={0},offsets[AF_GROUP_MEMBERS]={0};
 int n=af_storage_load(s,slot%AF_STORE_SLOTS,af_group_old,sizeof af_group_old);
 if(n<0&&n!=AF_STORE_EMPTY)return n;if(n>0&&group_decode((unsigned)n,sizes,offsets))return AF_STORE_INVALID;
 unsigned member=slot/AF_STORE_SLOTS,total=AF_GROUP_HEADER;
 for(unsigned i=0;i<AF_GROUP_MEMBERS;i++)total+=i==member?bytes:sizes[i];
 if(total>AF_STORE_MAX)return AF_STORE_INVALID;
 uint32_t magic=AF_GROUP_MAGIC;memcpy(af_group_new,&magic,4);put16(af_group_new+4,1);put16(af_group_new+6,AF_GROUP_MEMBERS);
 unsigned at=AF_GROUP_HEADER;
 for(unsigned i=0;i<AF_GROUP_MEMBERS;i++){unsigned size=i==member?bytes:sizes[i];put16(af_group_new+8+i*4,at);put16(af_group_new+10+i*4,size);
  if(size)memcpy(af_group_new+at,i==member?data:af_group_old+offsets[i],size);at+=size;}
 return af_storage_save(s,slot%AF_STORE_SLOTS,af_group_new,total);
}
int af_storage_patch_save(af_storage*s,unsigned slot,const void*data,unsigned bytes){
 if(!bytes)return AF_STORE_INVALID;
 return af_patch_replace(s,slot,data,bytes);
}
/* Use the existing group workspace so browsing needs no extra patch buffer. */
int af_library_read(af_storage*s,unsigned slot,unsigned off,uint8_t*out,uint32_t*meta){
 int len=af_storage_patch_load(s,slot,af_group_new,sizeof af_group_new);
 if(len==AF_STORE_EMPTY)len=0;
 if(len<0||off>(unsigned)len)return AF_STORE_INVALID;
 meta[0]=(unsigned)len;meta[1]=crc(af_group_new,(unsigned)len);
 unsigned n=(unsigned)len-off;if(n>128)n=128;
 memcpy(out,af_group_new+off,n);return (int)n;
}
static uint32_t af_library_word(const uint8_t*p){
 uint32_t value;memcpy(&value,p,4);return value;
}
int af_library_write(af_storage*s,unsigned slot,const uint8_t*p,unsigned n){
 if(!p||n>AF_STORE_PATCH_MAX)return AF_STORE_INVALID;
 if(n){
  if(n<16||af_library_word(p)!=0x31505344u||af_library_word(p+4)!=6u)return AF_STORE_INVALID;
  if(af_library_word(p+8)!=196u||(n!=224u&&n!=232u))return AF_STORE_INVALID;
  uint32_t h=2166136261u;
  for(unsigned i=0;i<n-4;i++)h=(h^(p[i]))*16777619u;
  if(h!=af_library_word(p+n-4))return AF_STORE_INVALID;
 }
 return af_patch_replace(s,slot,p,n);
}
unsigned af_storage_patch_slots(af_storage*s,unsigned bank){
 if(bank>=4||!s->mounted)return 0;unsigned mask=0;
 for(unsigned p=0;p<16;p++){unsigned slot=bank*16+p,sizes[AF_GROUP_MEMBERS],offsets[AF_GROUP_MEMBERS];
  int n=af_storage_load(s,slot%AF_STORE_SLOTS,af_group_old,sizeof af_group_old);
  if(n>0&&!group_decode((unsigned)n,sizes,offsets)&&sizes[slot/AF_STORE_SLOTS])mask|=1u<<p;}
 return mask;
}

int af_storage_restore_sector(af_storage*s,unsigned index,uint8_t*sector,uint32_t unit){
 if(!s->read||!s->erase||!s->program||!sector||index>AF_STORE_SLOTS*2u)return AF_STORE_INVALID;
 unsigned blank=1;for(unsigned i=0;i<4096;i++)if(sector[i]!=255){blank=0;break;}
 af_store_header h;memcpy(&h,sector,sizeof h);
 if(index==AF_STORE_SLOTS*2u){
  if(h.magic!=AF_OWNER||h.slot!=AF_LAYOUT||h.bytes!=AF_STORE_SLOTS||h.hcrc!=crc(&h,28))return AF_STORE_INVALID;
 }else if(!blank){
  if(h.magic!=AF_ROOT||h.slot!=index/2u||!h.bytes||h.bytes>AF_STORE_MAX||h.hcrc!=crc(&h,28)||crc(sector+256,h.bytes)!=h.crc)return AF_STORE_INVALID;
 }
 if(!blank){h.unit=unit;h.hcrc=crc(&h,28);memcpy(sector,&h,sizeof h);}
 s->mounted=0;
 uint32_t a=index==AF_STORE_SLOTS*2u?AF_STORE_MARKER:AF_STORE_FIRST+index*4096u;uint8_t check[256];
 if(s->erase(s->user,a))return AF_STORE_IO;
 for(unsigned off=0;off<4096;off+=256){unsigned used=0;for(unsigned i=0;i<256;i++)if(sector[off+i]!=255){used=1;break;}
  if(used&&s->program(s->user,a+off,sector+off,256))return AF_STORE_IO;
  if(s->read(s->user,a+off,check,256)||memcmp(check,sector+off,256))return AF_STORE_IO;}
 return AF_STORE_OK;}

/* Only the explicit updater handoff can retire legacy banks. Keep the
 * calibration gap and final flash sector outside this allowlist. */
static int af_clear_sector(af_storage *s,uint32_t a){
 uint8_t block[256];
 int blank=1;
 for(unsigned pass=0;pass<2;pass++){
  for(unsigned off=0;off<4096;off+=sizeof block){
   if(s->read(s->user,a+off,block,sizeof block))return AF_STORE_IO;
   for(unsigned i=0;i<sizeof block;i++)if(block[i]!=255)blank=0;
  }
  if(blank)return AF_STORE_OK;
  if(pass||s->erase(s->user,a))return AF_STORE_IO;
  blank=1;
 }
 return AF_STORE_IO;
}
int af_storage_switch(af_storage *s,uint32_t unit,unsigned keep,uint8_t *scratch){
 if(!scratch||unit!=s->unit||keep>1)return AF_STORE_INVALID;
 int rc=af_storage_mount(s,unit);
 if(rc!=AF_STORE_UNOWNED)return rc; /* Compatible saves are never reset. */
 if(keep){
#if AF_LEGACY_FIRST
  af_store_header h;
  if(s->read(s->user,AF_LEGACY_MARKER,&h,sizeof h))return AF_STORE_IO;
  if(h.magic!=AF_OWNER||h.slot!=AF_LAYOUT||h.bytes!=AF_STORE_SLOTS||
     h.unit!=unit||h.hcrc!=crc(&h,28))return AF_STORE_INVALID;
#else
  return AF_STORE_INVALID;
#endif
 }
 if(af_clear_sector(s,AF_STORE_MARKER))return AF_STORE_IO;
 for(unsigned a=AF_STORE_FIRST;a<0xbd000u;a+=4096)
  if(af_clear_sector(s,a))return AF_STORE_IO;
 if(keep){
  /* The old copy stays intact until the new marker is committed. */
  for(unsigned i=0;i<=AF_STORE_SLOTS*2u;i++){
   unsigned a=i==AF_STORE_SLOTS*2u?AF_LEGACY_MARKER:AF_LEGACY_FIRST+i*4096;
   if(s->read(s->user,a,scratch,4096))return AF_STORE_IO;
   rc=af_storage_restore_sector(s,i,scratch,unit);
   if(rc)return rc;
  }
  rc=af_storage_mount(s,unit);
 }else rc=af_storage_initialize(s,unit);
 if(rc)return rc;
 for(unsigned a=0xc2000u;a<0xfe000u;a+=4096)
  if(af_clear_sector(s,a))return AF_STORE_IO;
 return AF_STORE_OK;
}
