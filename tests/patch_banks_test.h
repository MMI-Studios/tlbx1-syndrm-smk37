/* SPDX-License-Identifier: GPL-3.0-only */
#include <string.h>
#include <math.h>
#include "patch.h"
#include "storage.h"
static void patch_pad(unsigned p){af_pad(p,1);af_pad(p,0);}
static void patch_button(unsigned b){af_button(b,1,0);af_button(b,0,0);}
static void patch_banks_test(void){
 unsigned char saved[64][AF_PATCH_BYTES];unsigned size[64];
 af_init();
 for(unsigned i=0;i<64;i++){
  assert(af_patch_factory_name(i)[0]);assert(af_patch_load(i));assert(af_patch_current()==i);
  af_render(32);for(unsigned j=0;j<64;j++)assert(isfinite(af_output()[j])&&fabsf(af_output()[j])<=1.01f);
 }
 af_init();patch_button(AC_PATCH);assert(af_control_get(0)==9);
 patch_pad(3);assert(af_control_get(0)==11);patch_pad(3);assert(af_patch_selection()==48);
 af_encoder(0,15);assert(af_patch_selection()==63);patch_button(AC_RIGHT);assert(af_patch_selection()==63);
 patch_pad(2);assert(af_control_get(0)==11);patch_pad(0);assert(af_control_get(0)==11);
 patch_pad(11);assert(af_patch_selection()==112&&af_control_get(0)==9);
 patch_pad(0);af_button(AC_SHIFT,1,0);patch_button(AC_PARA);af_button(AC_SHIFT,0,0);
 assert(af_control_get(0)==10&&af_patch_pending()==0);patch_pad(1);
 patch_button(AC_PLAY);assert(af_control_get(4));
 for(unsigned slot=0;slot<64;slot++){
  assert(vf_fx_set(VF_PAN,(int)slot-32));
  assert(af_patch_save(slot));assert(af_patch_pending()==AF_PATCH_SAVE);
  size[slot]=af_patch_bytes();assert(size[slot]<=AF_STORE_PATCH_MAX);
  memcpy(saved[slot],af_patch_buffer(),size[slot]);unsigned id=af_patch_request_id();
  assert(!af_patch_complete(id+1,1,size[slot]));assert(af_patch_pending()==AF_PATCH_SAVE);
  assert(af_patch_complete(id,1,size[slot]));assert(af_patch_current()==64+slot);
 }
 vf_set_step(0,73);
 for(unsigned slot=0;slot<64;slot++){
  assert(af_patch_load(64+slot));memcpy(af_patch_buffer(),saved[slot],size[slot]);
  assert(af_patch_complete(af_patch_request_id(),1,size[slot]));
  assert(vf_fx_get(VF_PAN)==(int)slot-32);assert(vf_step(0)==73);assert(af_control_get(4));
 }
 int pan=vf_fx_get(VF_PAN);float param=vf_get(0);
 assert(af_patch_load(64));memcpy(af_patch_buffer(),saved[0],size[0]);af_patch_buffer()[20]^=1;
 assert(!af_patch_complete(af_patch_request_id(),1,size[0]));assert(vf_fx_get(VF_PAN)==pan&&vf_get(0)==param);
 assert(af_patch_load(64));assert(!af_patch_complete(af_patch_request_id(),0,0));assert(vf_fx_get(VF_PAN)==pan);
 assert(af_patch_save(0));assert(!af_patch_complete(af_patch_request_id(),0,0));assert(af_control_get(4));
 assert(!af_patch_load(128));assert(!af_patch_save(64));
 assert(af_patch_save(0));vf_set_setting(2,vf_setting(2)^1u);
 assert(af_patch_complete(af_patch_request_id(),1,af_patch_bytes()));assert(af_patch_dirty());
 af_init();
}

