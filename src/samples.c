/* SPDX-License-Identifier: GPL-3.0-only */
#include "samples.h"
typedef struct {uint32_t offset,frames,rate;uint8_t bits;uint16_t gain;char label[6];uint32_t check;} sb_entry;
#include "sample_bank.h"
int sb_get(unsigned i,const uint8_t **data,uint32_t *frames,uint32_t *rate,unsigned *bits,float *gain){
 if(!i||i>SB_COUNT){return 0;}
 const sb_entry*s=&sb_entries[i-1];
 *data=sb_data+s->offset;*frames=s->frames;*rate=s->rate;*bits=s->bits;*gain=s->gain*(1.f/256);return 1;}
uint32_t sb_check(unsigned i){return i&&i<=SB_COUNT?sb_entries[i-1].check:0;}
const char *sb_label(unsigned i){return i&&i<=SB_COUNT?sb_entries[i-1].label:"NONE";}
const char *sb_kit_name(unsigned k){return k<SB_KITS?sb_kit_names[k]:"";}
const uint8_t *sb_kit(unsigned k){return k<SB_KITS?sb_kits[k]:0;}
