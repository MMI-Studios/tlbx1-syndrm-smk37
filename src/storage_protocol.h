/* Shared by hardware and synthetic-flash protocol tests. No autonomous writes. */
#define AF_BACKUP_BYTES (AF_STORE_SLOTS*2u*4096u+4096u)
static struct {uint32_t nonce,offset,crc,last_offset,last_count;unsigned ready;} af_backup;
/* REST2: preflight the marker-first image without writing, then replay
 * in physical order with the ownership marker last. Distinct wire offsets
 * disambiguate retries at the boundary between the two passes. */
#define AF_RESTORE_CONFIRM 0x52535432u
static struct {
 uint32_t nonce,offset,crc,expect,last_offset,last_count,last_crc;
 uint32_t checks[AF_BACKUP_BYTES/4096u];
 unsigned ready;
 uint8_t sector[4096];
} af_restore;
static unsigned af_restore_sector(unsigned off){
 unsigned commit=off>=AF_BACKUP_BYTES;
 unsigned index=(off%AF_BACKUP_BYTES)/4096u;
 uint32_t crc=~af_store_crc_step(~0u,af_restore.sector,4096);
 if(!commit){
  index=index?index-1:AF_STORE_SLOTS*2u;
  if(af_storage_validate_sector(index,af_restore.sector))return 7;
  af_restore.checks[index]=crc;
  if(af_restore.offset==AF_BACKUP_BYTES&&~af_restore.crc!=af_restore.expect)return 5;
  return 0;
 }
 if(crc!=af_restore.checks[index])return 5;
 af_store_pause();
 af_store_claiming=1;
 int rc=index?0:af_storage_begin_restore(&af_store);
 if(!rc)rc=af_storage_restore_sector(&af_store,index,af_restore.sector,af_store.unit);
 if(!rc&&af_restore.offset==2u*AF_BACKUP_BYTES)rc=af_storage_mount(&af_store,af_store.unit);
 af_store_claiming=0;
 af_store_resume();
 if(rc)return rc==AF_STORE_INVALID?7:4;
 if(af_restore.offset==2u*AF_BACKUP_BYTES){
  for(unsigned bank=0;bank<4;bank++)af_patch_slots_bank(bank,af_storage_patch_slots(&af_store,bank));
 }
 return 0;
}
static uint32_t af_u7(const uint8_t*p){uint32_t v=0;for(unsigned i=0;i<5;i++)v|=(uint32_t)(p[i]&127)<<(i*7);return v;}
static void af_put7(uint8_t*p,uint32_t v){for(unsigned i=0;i<5;i++){p[i]=v&127;v>>=7;}}
static int af_backup_read(unsigned offset,void*out,unsigned bytes){return af_storage_backup_read(&af_store,offset,out,bytes);}
static int af_store_reply(const uint8_t*request,unsigned status,const uint32_t*values,unsigned count,const uint8_t*data,unsigned bytes){uint8_t wire[320];unsigned at=0;wire[at++]=0xf0;for(unsigned i=0;i<7;i++)wire[at++]=i==4?request[i]|0x40:request[i];wire[at++]=status;for(unsigned i=0;i<count;i++){af_put7(wire+at,values[i]);at+=5;}for(unsigned i=0;i<bytes;i++){wire[at++]=data[i]&127;wire[at++]=data[i]>>7;}wire[at++]=0xf7;return ota_wire_send(wire,at);}
#ifdef AF_AUDIO_STORE
#include "audio_store.h"
#endif
static int af_store_sysex(const uint8_t*p,unsigned n){if(n<7||p[0]!=0x7d||p[1]!=0x4d||p[2]!=0x46||p[3]!=1)return 0;uint8_t req[300],data[128];if(n>sizeof req){ota_frame_done();return 1;}memcpy(req,p,n);ota_frame_done();unsigned cmd=req[4],status=0,count=0,bytes=0;uint32_t v[7]={0};
 {unsigned end=(cmd==6||cmd==11||cmd==23)&&n>=27?27:n;for(unsigned at=11;at<end;at+=5)if(req[at]>15){(void)af_store_reply(req,3,0,0,0,0);return 1;}}
 if(cmd==2||cmd==4||cmd==5||cmd==8||cmd==12||cmd==22)af_restore.ready=0;
 if(cmd==1&&n==7){v[0]=af_store_device;v[1]=af_store.mounted;v[2]=af_store.unit;v[3]=af_backup.nonce;v[4]=AF_BACKUP_BYTES;v[5]=af_backup.offset;v[6]=~af_backup.crc;count=7;}
 else if(!af_store_device)status=1;
 else if(af_patch_pending())status=2;
#ifdef AF_AUDIO_STORE
 else if(cmd>=20&&cmd<=23)status=audio_command(req,n,v,&count,data,&bytes);
#endif
 else if(cmd==13&&n==7){
  int rc=af_storage_restore_pending(&af_store);
  if(rc==AF_STORE_IO)status=4;
  else{v[0]=rc==AF_STORE_OK;count=1;}
 }
 else if(cmd==7&&n==7){
  v[0]=AF_OWNER;v[1]=af_store.unit;v[2]=af_store.mounted;count=3;
 }
 else if(cmd>=9&&cmd<=12){
  /* One user patch at a time. Neither browsing nor staging writes flash. */
  static struct {uint32_t nonce,slot,size,crc,old,offset;uint8_t data[AF_STORE_PATCH_MAX];} edit;
  if(!af_store.mounted)status=1;
  else if(cmd==9&&n==17){
   unsigned slot=af_u7(req+7),off=af_u7(req+12);
   int len=af_library_read(&af_store,slot,off,data,v);
   if(len<0)status=4;
   else {count=2;bytes=(unsigned)len;}
  }else if(cmd==10&&n==37){
   unsigned slot=af_u7(req+17),size=af_u7(req+22);
   if(af_u7(req+7)!=AF_OWNER||af_u7(req+12)!=af_store.unit||slot>=64||size>AF_STORE_PATCH_MAX)status=3;
   else{
    edit.slot=slot;edit.size=size;edit.crc=af_u7(req+27);edit.old=af_u7(req+32);
    edit.offset=0;edit.nonce=fm1_ticks()^(edit.nonce+1)^af_store.unit;
    if(!edit.nonce)edit.nonce=1;
    v[0]=edit.nonce;count=1;
   }
  }else if(cmd==11&&n>=27){
   unsigned off=af_u7(req+12),size=af_u7(req+17);
   if(!edit.nonce||af_u7(req+7)!=edit.nonce||off!=edit.offset||!size||size>128||
      size>edit.size-off||n!=27+size*2)status=3;
   else{
    for(unsigned i=0;i<size;i++){
     if(req[28+i*2]>1||req[27+i*2]>127){status=3;break;}
     data[i]=req[27+i*2]|(req[28+i*2]<<7);
    }
    if(!status&&~af_store_crc_step(~0u,data,size)!=af_u7(req+22))status=3;
    if(!status){memcpy(edit.data+off,data,size);edit.offset+=size;v[0]=edit.offset;count=1;}
   }
  }else if(cmd==12&&n==17&&edit.nonce&&af_u7(req+7)==edit.nonce&&af_u7(req+12)==0x50415443u){
   edit.nonce=0;
   if(edit.size!=edit.offset||~af_store_crc_step(~0u,edit.data,edit.size)!=edit.crc)status=3;
   else if(af_library_read(&af_store,edit.slot,0,data,v)<0)status=4;
   else if(v[1]!=edit.old)status=5;
   else{
    af_restore.ready=af_backup.ready=0;
    af_store_pause();
    int rc=af_library_write(&af_store,edit.slot,edit.data,edit.size);
    af_store_resume();
    if(rc)status=rc==AF_STORE_INVALID?3:4;
    else af_patch_slots_bank(edit.slot/16,af_storage_patch_slots(&af_store,edit.slot/16));
   }
  }else status=3;
 }
 else if(cmd==8&&n==27){
  uint32_t owner=af_u7(req+7),unit=af_u7(req+12),keep=af_u7(req+17),confirm=af_u7(req+22);
  if(owner!=AF_OWNER||unit!=af_store.unit||keep>1||confirm!=0x53574150u)status=3;
  else{
   af_backup.ready=af_restore.ready=0;
   af_store_pause();af_store_claiming=2;
   #ifdef AF_AUDIO_STORE
   if(!af_store.mounted)audio_invalidate();
   #endif
   int rc=af_storage_switch(&af_store,unit,keep,af_restore.sector);
   af_store_claiming=0;af_store_resume();
   status=rc==AF_STORE_INVALID?7:rc?4:0;
   for(unsigned bank=0;bank<4;bank++)af_patch_slots_bank(bank,af_storage_patch_slots(&af_store,bank));
  }
 }
 else if(cmd==2&&n==7){af_backup.nonce=fm1_ticks()^af_store.unit^(af_backup.nonce+1);if(!af_backup.nonce)af_backup.nonce=1;af_backup.offset=0;af_backup.crc=~0u;af_backup.last_count=0;af_backup.ready=1;v[0]=af_backup.nonce;v[1]=AF_BACKUP_BYTES;v[2]=0;count=3;}
 else if(cmd==3&&n==22){uint32_t nonce=af_u7(req+7),off=af_u7(req+12),size=af_u7(req+17);if(!af_backup.ready||nonce!=af_backup.nonce||!size||size>128||off>AF_BACKUP_BYTES||size>AF_BACKUP_BYTES-off||(off!=af_backup.offset&&(off!=af_backup.last_offset||size!=af_backup.last_count)))status=3;
 else if(af_backup_read(off,data,size))status=4;else{v[0]=nonce;v[1]=off;v[2]=size;count=3;bytes=size;if(off==af_backup.offset){af_backup.crc=af_store_crc_step(af_backup.crc,data,size);af_backup.last_offset=off;af_backup.last_count=size;af_backup.offset+=size;}}}
 else if(cmd==4&&n==27){uint32_t nonce=af_u7(req+7),crc=af_u7(req+12),size=af_u7(req+17),confirm=af_u7(req+22);if(!af_backup.ready||nonce!=af_backup.nonce||af_backup.offset!=AF_BACKUP_BYTES||size!=AF_BACKUP_BYTES||crc!=~af_backup.crc||confirm!=0x434f4e46)status=3;else{uint32_t check=~0u;for(unsigned off=0;off<AF_BACKUP_BYTES;off+=128){if(af_backup_read(off,data,128)){status=4;break;}check=af_store_crc_step(check,data,128);}if(!status&&~check!=crc)status=5;if(!status){af_store_pause();af_store_claiming=1;int rc=af_storage_initialize(&af_store,af_store.unit);af_store_claiming=0;af_store_resume();status=rc?4:0;for(unsigned bank=0;bank<4;bank++)af_patch_slots_bank(bank,af_storage_patch_slots(&af_store,bank));}af_backup.ready=0;}}
 else if(cmd==5&&n==22){
  uint32_t size=af_u7(req+7),crc=af_u7(req+12),confirm=af_u7(req+17);
  if(size!=AF_BACKUP_BYTES||confirm!=AF_RESTORE_CONFIRM)status=3;
  else if(!af_store.mounted&&af_storage_restore_pending(&af_store))status=8;
  else{
   af_restore.nonce=fm1_ticks()^af_store.unit^(af_restore.nonce+0x9e3779b9u);
   if(!af_restore.nonce)af_restore.nonce=1;
   af_restore.offset=0;af_restore.crc=~0u;af_restore.expect=crc;
   af_restore.last_count=0;af_restore.ready=1;af_backup.ready=0;
   v[0]=af_restore.nonce;v[1]=2u*AF_BACKUP_BYTES;count=2;
  }
 }
 else if(cmd==6&&n>=27){
  uint32_t nonce=af_u7(req+7),off=af_u7(req+12),size=af_u7(req+17),ccrc=af_u7(req+22);
  if(!af_restore.ready||nonce!=af_restore.nonce||!size||size>128||n!=27+size*2u||
     off>=2u*AF_BACKUP_BYTES||size>2u*AF_BACKUP_BYTES-off||(off%4096u)+size>4096u)status=3;
  else{
   for(unsigned i=0;i<size;i++){
    uint8_t lo=req[27+i*2],hi=req[28+i*2];
    if(lo>127||hi>1){status=3;break;}
    data[i]=(uint8_t)(lo|hi<<7);
   }
   if(!status&&~af_store_crc_step(~0u,data,size)!=ccrc)status=3;
   if(!status&&off!=af_restore.offset){
    /* Keep only the last successful acknowledgement, including completion. */
    if(off!=af_restore.last_offset||size!=af_restore.last_count||ccrc!=af_restore.last_crc)status=3;
   }else if(!status){
    memcpy(af_restore.sector+off%4096u,data,size);
    if(off<AF_BACKUP_BYTES)af_restore.crc=af_store_crc_step(af_restore.crc,data,size);
    af_restore.last_offset=off;af_restore.last_count=size;af_restore.last_crc=ccrc;
    af_restore.offset+=size;
    if(af_restore.offset%4096u==0)status=af_restore_sector(off);
    if(status)af_restore.ready=0;
   }
   if(!status){v[0]=nonce;v[1]=af_restore.offset;v[2]=af_store.mounted;count=3;}
  }
 }
 else status=6;
 (void)af_store_reply(req,status,v,count,data,bytes);return 1;}
