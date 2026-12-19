/* SPDX-License-Identifier: GPL-3.0-only */
#include "samples.h"
typedef struct {uint32_t offset,frames,rate;uint8_t bits;uint16_t gain;char label[6];uint32_t check;} sb_entry;
#include "sample_bank.h"
#ifdef AF_HARDWARE
static uint8_t user_pcm[16][4096] __attribute__((section(".pool")));
static unsigned user_frames[16];
extern int af_audio_read(unsigned slot,unsigned offset,void *dst,unsigned n);
extern void sd_refresh_sound(unsigned index);
void af_audio_load(unsigned slot,unsigned bytes){
 if(slot>=16)return;
 user_frames[slot]=0;
 if(bytes>=2&&bytes<=sizeof user_pcm[slot]&&!af_audio_read(slot,0,user_pcm[slot],bytes))
  user_frames[slot]=bytes;
 sd_refresh_sound(slot+1);
}
#endif
int sb_get(unsigned i,const uint8_t **data,uint32_t *frames,uint32_t *rate,unsigned *bits,float *gain){
 if(!i||i>SB_COUNT){return 0;}
#ifdef AF_HARDWARE
 if(i<=16&&user_frames[i-1]){
  *data=user_pcm[i-1];*frames=user_frames[i-1];*rate=11025;*bits=8;*gain=1;
  return 1;
 }
#endif
 const sb_entry*s=&sb_entries[i-1];
 *data=sb_data+s->offset;*frames=s->frames;*rate=s->rate;*bits=s->bits;*gain=s->gain*(1.f/256);return 1;}
uint32_t sb_check(unsigned i){return i&&i<=SB_COUNT?sb_entries[i-1].check:0;}
const char *sb_label(unsigned i){
#ifdef AF_HARDWARE
 static const char user[][5]={"U01","U02","U03","U04","U05","U06","U07","U08","U09","U10","U11","U12","U13","U14","U15","U16"};
 if(i&&i<=16&&user_frames[i-1])return user[i-1];
#endif
 return i&&i<=SB_COUNT?sb_entries[i-1].label:"NONE";
}
const char *sb_kit_name(unsigned k){return k<SB_KITS?sb_kit_names[k]:"";}
const uint8_t *sb_kit(unsigned k){return k<SB_KITS?sb_kits[k]:0;}
