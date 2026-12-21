/* SPDX-License-Identifier: GPL-3.0-only */
#define AUDIO_COUNT 16u
#define AUDIO_LIMIT 4096u
#define AUDIO_SIZE_OK(n) ((n)>=2u&&(n)<=4096u)
/* SPDX-License-Identifier: GPL-3.0-only
 * A/B catalogues point to immutable slot bodies. Publish a replacement
 * only after checking the spare body's complete CRC from flash. */
#define AUDIO_BASE 0xc2000u
#define AUDIO_STRIDE ((AUDIO_LIMIT+4095u)&~4095u)
#define AUDIO_BODY(i) (AUDIO_BASE+8192u+(i)*AUDIO_STRIDE)
#define AUDIO_MAGIC 0x41554431u
_Static_assert(AUDIO_BODY(AUDIO_COUNT+1)<=0xfe000u,"audio partition overflow");
typedef struct {uint32_t page,length,crc;} audio_entry;
typedef struct {
 uint32_t magic,owner,unit,sequence;
 audio_entry slot[AUDIO_COUNT];
 uint32_t checksum;
} audio_index;
_Static_assert(sizeof(audio_index)<=256,"catalogue must fit one flash page");
static audio_index audio_dir;
static unsigned audio_copy,audio_ready;
static struct {unsigned slot,page,length,expected,offset,nonce,active;} audio_tx;
extern void af_audio_load(unsigned slot,unsigned bytes);

static uint32_t audio_crc(const void *p,unsigned n){
 return ~af_store_crc_step(~0u,p,n);
}
static int audio_valid(const audio_index *a){
 if(a->magic!=AUDIO_MAGIC||a->owner!=AF_OWNER||a->unit!=af_store.unit||
    a->checksum!=audio_crc(a,sizeof(*a)-4))return 0;
 unsigned mask=0;
 for(unsigned i=0;i<AUDIO_COUNT;i++){
  const audio_entry *s=&a->slot[i];
  if(!s->length)continue;
  if(!AUDIO_SIZE_OK(s->length)||s->page>AUDIO_COUNT||(mask&(1u<<s->page)))return 0;
  mask|=1u<<s->page;
 }
 return 1;
}
static int audio_check(unsigned page,unsigned length,unsigned expected){
 unsigned crc=~0u;
 uint8_t buf[128];
 for(unsigned pos=0;pos<length;pos+=sizeof buf){
  unsigned n=length-pos;if(n>sizeof buf)n=sizeof buf;
  if(af_flash_read(0,AUDIO_BODY(page)+pos,buf,n))return -1;
  crc=af_store_crc_step(crc,buf,n);
 }
 return ~crc==expected?0:-1;
}
int af_audio_read(unsigned slot,unsigned offset,void *dst,unsigned n){
 if(!audio_ready||slot>=AUDIO_COUNT||!dst)return -1;
 const audio_entry *e=&audio_dir.slot[slot];
 if(offset>e->length||n>e->length-offset)return -1;
 return af_flash_read(0,AUDIO_BODY(e->page)+offset,dst,n);
}
static void audio_invalidate(void){
 audio_ready=audio_tx.active=0;
 for(unsigned i=0;i<AUDIO_COUNT;i++)af_audio_load(i,0);
}
static void audio_probe(void){
 audio_invalidate();
 if(!af_store_device||!af_store.mounted)return;
 audio_index a;
 memset(&audio_dir,0,sizeof audio_dir);
 audio_dir.magic=AUDIO_MAGIC;audio_dir.owner=AF_OWNER;audio_dir.unit=af_store.unit;
 audio_copy=1;
 unsigned found=0,blank=0;
 for(unsigned i=0;i<2;i++){
  if(af_flash_read(0,AUDIO_BASE+i*4096u,&a,sizeof a))return;
  if(a.magic==0xffffffffu)blank++;
  if(audio_valid(&a)&&(!found||(int32_t)(a.sequence-audio_dir.sequence)>0)){
   audio_dir=a;audio_copy=i;found=1;
  }
 }
 if(!found&&!blank)return;
 audio_ready=1;
 for(unsigned i=0;i<AUDIO_COUNT;i++){
  audio_entry *e=&audio_dir.slot[i];
  if(!e->length)continue;
  if(audio_check(e->page,e->length,e->crc)){
   audio_invalidate();
   return;
  }
  af_audio_load(i,e->length);
 }
}
static unsigned audio_commit(void){
 audio_index next=audio_dir,check;
 unsigned copy=audio_copy^1u,a=AUDIO_BASE+4096u*copy;
 audio_tx.active=0;
 if(audio_check(audio_tx.page,audio_tx.length,audio_tx.expected))return 5;
 next.sequence++;
 next.slot[audio_tx.slot]=(audio_entry){audio_tx.page,audio_tx.length,audio_tx.expected};
 next.checksum=audio_crc(&next,sizeof next-4);
 if(af_flash_erase(0,a)||af_flash_program(0,a,&next,sizeof next)||
    af_flash_read(0,a,&check,sizeof check)||memcmp(&next,&check,sizeof check)){
  audio_ready=0;return 4;
 }
 audio_dir=next;audio_copy=copy;
 af_audio_load(audio_tx.slot,audio_tx.length);
 return 0;
}
static unsigned audio_command(const uint8_t *r,unsigned n,uint32_t *v,unsigned *count,uint8_t *data,unsigned *bytes){
 if(!af_store.mounted)return 1;
 if(!audio_ready){af_store_pause();audio_probe();af_store_resume();}
 if(!audio_ready)return 4;
 unsigned cmd=r[4];
 if(cmd==20&&n==12){
  unsigned slot=af_u7(r+7);if(slot>=AUDIO_COUNT)return 3;
  v[0]=AUDIO_COUNT;v[1]=AUDIO_LIMIT;v[2]=audio_dir.slot[slot].length;
  v[3]=audio_dir.slot[slot].crc;*count=4;return 0;
 }
 if(cmd==21&&n==22){
  unsigned size=af_u7(r+17);
  if(!size||size>128||af_audio_read(af_u7(r+7),af_u7(r+12),data,size))return 3;
  *bytes=size;return 0;
 }
 if(cmd==22&&n==37){
  unsigned slot=af_u7(r+17),length=af_u7(r+22),crc=af_u7(r+27);
  if(af_u7(r+7)!=AF_OWNER||af_u7(r+12)!=af_store.unit||slot>=AUDIO_COUNT||
     (length?!AUDIO_SIZE_OK(length):crc!=0)||af_u7(r+32)!=AUDIO_MAGIC)return 3;
  unsigned mask=0,page=0;
  for(unsigned i=0;i<AUDIO_COUNT;i++)if(audio_dir.slot[i].length)mask|=1u<<audio_dir.slot[i].page;
  while(mask&(1u<<page))page++;
  audio_tx.page=page;audio_tx.slot=slot;audio_tx.length=length;
  audio_tx.offset=0;audio_tx.expected=crc;
  audio_tx.nonce=(fm1_ticks()^af_store.unit^(audio_tx.nonce+1u))|1u;
  audio_tx.active=1;
  v[0]=audio_tx.nonce;*count=1;
  if(length)return 0;
  af_store_pause();af_store_claiming=3;unsigned status=audio_commit();
  af_store_claiming=0;af_store_resume();return status;
 }
 if(cmd==23&&n>=27){
  unsigned offset=af_u7(r+12),size=af_u7(r+17);
  if(!audio_tx.active||audio_tx.nonce!=af_u7(r+7)||offset!=audio_tx.offset||
     size>128||!size||n!=27+2*size||size>audio_tx.length-offset||
     (size!=128&&offset+size!=audio_tx.length))return 3;
  for(unsigned i=0;i<size;i++){
   if(r[27+i*2]>127||r[28+i*2]>1)return 3;
   data[i]=r[27+i*2]|(r[28+i*2]<<7);
  }
  if(audio_crc(data,size)!=af_u7(r+22))return 5;
  unsigned address=AUDIO_BODY(audio_tx.page)+offset,status=0;
  af_store_pause();af_store_claiming=3;
  if((!(offset%4096u)&&af_flash_erase(0,address))||af_flash_program(0,address,data,size)){
   audio_tx.active=0;status=4;
  }else{
   audio_tx.offset+=size;
   if(audio_tx.offset==audio_tx.length)status=audio_commit();
  }
  af_store_claiming=0;af_store_resume();
  v[0]=audio_tx.offset;*count=1;return status;
 }
 return 3;
}
