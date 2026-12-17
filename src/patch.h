/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef TLBX_PATCH_H
#define TLBX_PATCH_H
#include <stdint.h>
enum {AF_PATCH_IDLE,AF_PATCH_LOAD,AF_PATCH_SAVE};
enum {AF_PATCH_READY,AF_PATCH_SAVED,AF_PATCH_LOADED,AF_PATCH_ERROR,AF_PATCH_BUSY};
#define AF_PATCH_BYTES 440u
void af_patch_reset(void);
void af_patch_origin(unsigned);
unsigned af_patch_pending(void),af_patch_request_id(void),af_patch_slot(void),af_patch_bytes(void);
unsigned af_patch_selection(void),af_patch_current(void),af_patch_status(void),af_patch_occupied(void),af_patch_dirty(void);
unsigned char *af_patch_buffer(void);
void af_patch_slots(unsigned),af_patch_slots_bank(unsigned,unsigned);
int af_patch_complete(unsigned,int,unsigned),af_patch_load(unsigned),af_patch_save(unsigned),af_patch_select(unsigned);
int af_patch_button(unsigned*,unsigned,unsigned),af_patch_pad(unsigned*,unsigned),af_patch_encoder(unsigned,unsigned,int);
int af_patch_draw(unsigned,unsigned),af_patch_lights(unsigned,unsigned,unsigned*);
int af_patch_factory_load(unsigned);
const char *af_patch_factory_name(unsigned);
unsigned af_patch_factory_sequence(unsigned);
void af_patch_sound_loaded(unsigned,int);
unsigned af_patch_sound_dirty(void);
#endif

